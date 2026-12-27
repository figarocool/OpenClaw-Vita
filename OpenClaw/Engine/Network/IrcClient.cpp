#include "IrcClient.h"

#include "../Language/Language.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#ifdef VITA
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#endif

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static const Uint32 CONNECT_TIMEOUT = 15000;
// Senza notizie per tanto tempo si chiede al server se c'e' ancora, poi si lascia perdere
static const Uint32 SILENCE_BEFORE_PING = 60000;
static const Uint32 SILENCE_BEFORE_GIVING_UP = 120000;
// I server contano due secondi per ogni riga, piu' qualcosa per la lunghezza, e perdonano una decina di secondi
static const double MAX_CREDIT = 9000;
static const double LINE_COST = 2000;
static const double CHARACTER_COST = 9;
// Le posizioni non consumano il credito che serve ai messaggi importanti
static const double CREDIT_KEPT = 4500;
static const size_t MAX_LINE = 480;
static const int MAX_NICK_ATTEMPTS = 8;

// Chiude il collegamento, in modo diverso su Windows
static void CloseSocket(int socket)
{
#ifdef _WIN32
    closesocket(socket);
#else
    close(socket);
#endif
}

// Accende la rete, una volta sola
static void StartNetwork()
{
    static bool s_bStarted = false;
    if (s_bStarted)
    {
        return;
    }
    s_bStarted = true;
#ifdef _WIN32
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
#elif defined(VITA)
    static char s_Memory[256 * 1024];
    sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    SceNetInitParam param;
    param.memory = s_Memory;
    param.size = sizeof(s_Memory);
    param.flags = 0;
    sceNetInit(&param);
    sceNetCtlInit();
#endif
}

IrcClient::IrcClient()
    :
    m_pThread(NULL),
    m_pMutex(SDL_CreateMutex()),
    m_State(State_Off),
    m_Port(0),
    m_Socket(-1),
    m_NickAttempts(0)
{
    SDL_AtomicSet(&m_Stop, 0);
}

IrcClient::~IrcClient()
{
    Disconnect();
    SDL_DestroyMutex(m_pMutex);
}

// Si collega al server. Il lavoro lo fa un thread a parte, cosi' il gioco non si ferma
void IrcClient::Connect(const std::string& server, int port, const std::string& nick)
{
    Disconnect();
    StartNetwork();
    m_Server = server;
    m_Port = port;
    m_AskedNick = nick;
    m_NickAttempts = 0;
    m_Nick = nick;
    m_Error.clear();
    m_Outgoing.clear();
    m_Incoming.clear();
    m_State = State_Connecting;
    SDL_AtomicSet(&m_Stop, 0);
    m_pThread = SDL_CreateThread(&IrcClient::ThreadMain, "irc", this);
    if (m_pThread == NULL)
    {
        Fail(Tr("Unable to start the network"));
    }
}

// Chiude il collegamento e aspetta che il thread finisca
void IrcClient::Disconnect()
{
    if (m_pThread != NULL)
    {
        SDL_AtomicSet(&m_Stop, 1);
        SDL_WaitThread(m_pThread, NULL);
        m_pThread = NULL;
    }
    m_State = State_Off;
}

// A che punto e' il collegamento
IrcClient::State IrcClient::GetState()
{
    SDL_LockMutex(m_pMutex);
    const State state = m_State;
    SDL_UnlockMutex(m_pMutex);
    return state;
}

// Il soprannome in uso
std::string IrcClient::GetNick()
{
    SDL_LockMutex(m_pMutex);
    const std::string nick = m_Nick;
    SDL_UnlockMutex(m_pMutex);
    return nick;
}

// L'ultimo errore
std::string IrcClient::GetError()
{
    SDL_LockMutex(m_pMutex);
    const std::string error = m_Error;
    SDL_UnlockMutex(m_pMutex);
    return error;
}

void IrcClient::Send(const std::string& line, const std::string& key)
{
    Line entry;
    entry.key = key;
    // Un a capo dentro il testo sarebbe un altro comando per il server
    for (char c : line)
    {
        if (c != '\r' && c != '\n' && c != '\0' && entry.text.size() < MAX_LINE)
        {
            entry.text += c;
        }
    }

    SDL_LockMutex(m_pMutex);
    if (!key.empty())
    {
        for (Line& waiting : m_Outgoing)
        {
            if (waiting.key == key)
            {
                waiting.text = entry.text;
                SDL_UnlockMutex(m_pMutex);
                return;
            }
        }
    }
    m_Outgoing.push_back(entry);
    SDL_UnlockMutex(m_pMutex);
}

// Vero se non c'e' piu' niente da mandare
bool IrcClient::IsIdle()
{
    SDL_LockMutex(m_pMutex);
    const bool bIdle = m_Outgoing.empty();
    SDL_UnlockMutex(m_pMutex);
    return bIdle;
}

// Prende il prossimo messaggio arrivato, falso se non ce ne sono
bool IrcClient::Poll(Message& message)
{
    SDL_LockMutex(m_pMutex);
    const bool bFound = !m_Incoming.empty();
    if (bFound)
    {
        message = m_Incoming.front();
        m_Incoming.pop_front();
    }
    SDL_UnlockMutex(m_pMutex);
    return bFound;
}

std::string IrcClient::MakeNick(const std::string& name)
{
    std::string nick;
    for (char c : name)
    {
        if (isalnum((unsigned char)c) || c == '_' || c == '-')
        {
            nick += c;
        }
        else if (c == ' ')
        {
            nick += '_';
        }
    }
    if (nick.empty() || !isalpha((unsigned char)nick[0]))
    {
        nick = "Claw" + nick;
    }
    // Il piu' corto dei limiti ancora in giro e' nove lettere, quasi tutti ne permettono almeno dodici
    return nick.substr(0, 12);
}

//=================================================================================================
// Il filo di rete
//=================================================================================================

int IrcClient::ThreadMain(void* pData)
{
    ((IrcClient*)pData)->Run();
    return 0;
}

// Il collegamento non e' riuscito
void IrcClient::Fail(const std::string& error)
{
    SDL_LockMutex(m_pMutex);
    m_Error = error;
    m_State = State_Failed;
    SDL_UnlockMutex(m_pMutex);
}

bool IrcClient::OpenSocket()
{
    addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* pAddresses = NULL;
    if (getaddrinfo(m_Server.c_str(), std::to_string(m_Port).c_str(), &hints, &pAddresses) != 0 || pAddresses == NULL)
    {
        Fail(Tr("Server not found: ") + m_Server);
        return false;
    }

    for (addrinfo* pAddress = pAddresses; pAddress != NULL && m_Socket < 0 && !SDL_AtomicGet(&m_Stop); pAddress = pAddress->ai_next)
    {
        const int socketId = (int)socket(pAddress->ai_family, SOCK_STREAM, IPPROTO_TCP);
        if (socketId < 0)
        {
            continue;
        }

        // Senza attesa: cosi' si puo' annullare mentre si collega
#ifdef _WIN32
        u_long nonBlocking = 1;
        ioctlsocket(socketId, FIONBIO, &nonBlocking);
#else
        fcntl(socketId, F_SETFL, fcntl(socketId, F_GETFL, 0) | O_NONBLOCK);
#endif
        int noDelay = 1;
        setsockopt(socketId, IPPROTO_TCP, TCP_NODELAY, (const char*)&noDelay, sizeof(noDelay));

        bool bConnected = connect(socketId, pAddress->ai_addr, (int)pAddress->ai_addrlen) == 0;
        const Uint32 start = SDL_GetTicks();
        while (!bConnected && SDL_GetTicks() - start < CONNECT_TIMEOUT && !SDL_AtomicGet(&m_Stop))
        {
            fd_set writable, failed;
            FD_ZERO(&writable);
            FD_ZERO(&failed);
            FD_SET(socketId, &writable);
            FD_SET(socketId, &failed);
            timeval wait = { 0, 100000 };
            if (select(socketId + 1, NULL, &writable, &failed, &wait) > 0)
            {
                int error = 0;
                socklen_t length = sizeof(error);
                getsockopt(socketId, SOL_SOCKET, SO_ERROR, (char*)&error, &length);
                bConnected = error == 0 && FD_ISSET(socketId, &writable);
                break;
            }
        }

        if (bConnected)
        {
            m_Socket = socketId;
        }
        else
        {
            CloseSocket(socketId);
        }
    }
    freeaddrinfo(pAddresses);

    if (m_Socket < 0)
    {
        Fail(Tr("Unable to connect to ") + m_Server);
        return false;
    }
    return true;
}

// Manda una riga al server. Rinuncia se dopo 5 secondi non e' passata
bool IrcClient::Write(const std::string& line)
{
    const std::string data = line + "\r\n";
    size_t sent = 0;
    const Uint32 start = SDL_GetTicks();
    while (sent < data.size())
    {
        const int count = (int)send(m_Socket, data.c_str() + sent, (int)(data.size() - sent), MSG_NOSIGNAL);
        if (count > 0)
        {
            sent += count;
            continue;
        }
#ifdef _WIN32
        const bool bBusy = WSAGetLastError() == WSAEWOULDBLOCK;
#else
        const bool bBusy = errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
        if (!bBusy || SDL_GetTicks() - start > 5000)
        {
            return false;
        }
        SDL_Delay(5);
    }
    return true;
}

void IrcClient::Run()
{
    if (!OpenSocket())
    {
        return;
    }

    Write("NICK " + m_AskedNick);
    Write("USER claw 0 * :Captain Claw");

    std::string received;
    double credit = MAX_CREDIT - 2 * LINE_COST;
    Uint32 lastTick = SDL_GetTicks();
    Uint32 lastNews = lastTick;
    bool bAskedForNews = false;

    while (!SDL_AtomicGet(&m_Stop))
    {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(m_Socket, &readable);
        timeval wait = { 0, 20000 };
        if (select(m_Socket + 1, &readable, NULL, NULL, &wait) > 0)
        {
            char buffer[2048];
            const int count = (int)recv(m_Socket, buffer, sizeof(buffer), 0);
            if (count <= 0)
            {
                Fail(GetError().empty() ? Tr("The connection has been closed") : GetError());
                break;
            }
            received.append(buffer, count);
            lastNews = SDL_GetTicks();
            bAskedForNews = false;

            size_t end;
            while ((end = received.find('\n')) != std::string::npos)
            {
                std::string line = received.substr(0, end);
                received.erase(0, end + 1);
                if (!line.empty() && line[line.size() - 1] == '\r')
                {
                    line.erase(line.size() - 1);
                }
                OnLine(line);
            }
            if (received.size() > 8192)
            {
                received.clear();
            }
        }

        const Uint32 now = SDL_GetTicks();
        credit = (std::min)(MAX_CREDIT, credit + (now - lastTick));
        lastTick = now;

        if (now - lastNews > SILENCE_BEFORE_GIVING_UP)
        {
            Fail(Tr("The server does not answer"));
            break;
        }
        if (now - lastNews > SILENCE_BEFORE_PING && !bAskedForNews)
        {
            bAskedForNews = true;
            Write("PING :claw");
        }

        while (credit >= LINE_COST && GetState() == State_Connected)
        {
            SDL_LockMutex(m_pMutex);
            // Le posizioni passano dopo, e lasciano sempre un posto a quello che conta
            auto next = std::find_if(m_Outgoing.begin(), m_Outgoing.end(), [](const Line& line) { return line.key.empty(); });
            if (next == m_Outgoing.end() && credit >= CREDIT_KEPT)
            {
                next = m_Outgoing.begin();
            }
            std::string text;
            if (next != m_Outgoing.end())
            {
                text = next->text;
                m_Outgoing.erase(next);
            }
            SDL_UnlockMutex(m_pMutex);

            if (text.empty())
            {
                break;
            }
            credit -= LINE_COST + CHARACTER_COST * text.size();
            if (!Write(text))
            {
                Fail(Tr("The connection has been closed"));
                SDL_AtomicSet(&m_Stop, 1);
            }
        }
    }

    if (GetState() == State_Connected)
    {
        Write("QUIT :Bye");
    }
    CloseSocket(m_Socket);
    m_Socket = -1;
}

void IrcClient::OnLine(const std::string& line)
{
    // :soprannome!utente@posto COMANDO parametro parametro :ultimo parametro con spazi
    Message message;
    size_t position = 0;
    if (!line.empty() && line[0] == '@')
    {
        position = line.find(' ');
        position = position == std::string::npos ? line.size() : position + 1;
    }
    if (position < line.size() && line[position] == ':')
    {
        const size_t end = (std::min)(line.find(' ', position), line.size());
        const std::string prefix = line.substr(position + 1, end - position - 1);
        message.sender = prefix.substr(0, prefix.find('!'));
        position = end + 1;
    }
    while (position < line.size())
    {
        if (line[position] == ':' && !message.command.empty())
        {
            message.params.push_back(line.substr(position + 1));
            break;
        }
        const size_t end = (std::min)(line.find(' ', position), line.size());
        if (end > position)
        {
            const std::string word = line.substr(position, end - position);
            if (message.command.empty())
            {
                message.command = word;
            }
            else
            {
                message.params.push_back(word);
            }
        }
        position = end + 1;
    }

    if (message.command == "PING")
    {
        Write("PONG :" + (message.params.empty() ? std::string("claw") : message.params.back()));
        return;
    }
    if (message.command == "001")
    {
        // Il server conferma il soprannome, a volte accorciato
        SDL_LockMutex(m_pMutex);
        if (!message.params.empty())
        {
            m_Nick = message.params[0];
        }
        m_State = State_Connected;
        SDL_UnlockMutex(m_pMutex);
        return;
    }
    if ((message.command == "433" || message.command == "432" || message.command == "436") && GetState() == State_Connecting)
    {
        if (++m_NickAttempts > MAX_NICK_ATTEMPTS)
        {
            Fail(Tr("This name is already in use"));
            SDL_AtomicSet(&m_Stop, 1);
            return;
        }
        // Gia' preso: se ne prova uno con un numero in fondo
        const std::string nick = (message.command == "432" ? std::string("Claw") : m_AskedNick.substr(0, 6)) + std::to_string(100 + rand() % 900);
        Write("NICK " + nick);
        return;
    }
    if (message.command == "ERROR" && !message.params.empty())
    {
        SDL_LockMutex(m_pMutex);
        m_Error = message.params.back();
        SDL_UnlockMutex(m_pMutex);
        return;
    }
    if (message.command == "NICK" && !message.params.empty())
    {
        SDL_LockMutex(m_pMutex);
        if (message.sender == m_Nick)
        {
            m_Nick = message.params[0];
        }
        SDL_UnlockMutex(m_pMutex);
    }

    SDL_LockMutex(m_pMutex);
    if (m_Incoming.size() < 500)
    {
        m_Incoming.push_back(message);
    }
    SDL_UnlockMutex(m_pMutex);
}
