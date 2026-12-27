#ifndef IRC_CLIENT_H_
#define IRC_CLIENT_H_

#include <SDL2/SDL.h>
#include <deque>
#include <string>
#include <vector>

// Collegamento a un server IRC. Il lavoro di rete sta in un filo a parte: il gioco non aspetta mai.
class IrcClient
{
public:
    enum State { State_Off, State_Connecting, State_Connected, State_Failed };

    // Una riga arrivata dal server
    struct Message
    {
        std::string sender;                 // soprannome di chi scrive
        std::string command;                // PRIVMSG, JOIN, 353...
        std::vector<std::string> params;
    };

    IrcClient();
    ~IrcClient();

    void Connect(const std::string& server, int port, const std::string& nick);
    void Disconnect();

    State GetState();
    // Puo' essere diverso da quello chiesto, se era gia' preso
    std::string GetNick();
    std::string GetError();

    // I server cacciano chi scrive troppo in fretta: le righe partono distanziate.
    // Quelle con la stessa chiave si sostituiscono: di una posizione vecchia non importa a nessuno.
    void Send(const std::string& line, const std::string& key = "");
    bool IsIdle();

    // Il prossimo messaggio arrivato
    bool Poll(Message& message);

    // Solo lettere, cifre e pochi segni; mai una cifra all'inizio
    static std::string MakeNick(const std::string& name);

private:
    // Una riga da mandare
    struct Line
    {
        std::string text;
        std::string key;
    };

    static int ThreadMain(void* pData);
    void Run();
    bool OpenSocket();
    void OnLine(const std::string& line);
    bool Write(const std::string& line);
    void Fail(const std::string& error);

    SDL_Thread* m_pThread;
    SDL_mutex* m_pMutex;
    SDL_atomic_t m_Stop;

    // Sotto il lucchetto
    State m_State;
    std::string m_Nick;
    std::string m_Error;
    std::deque<Line> m_Outgoing;
    std::deque<Message> m_Incoming;

    // Solo del filo di rete
    std::string m_Server;
    int m_Port;
    int m_Socket;
    std::string m_AskedNick;
    int m_NickAttempts;
};

#endif
