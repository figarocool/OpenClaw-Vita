#include "Race.h"

#include "../Language/Language.h"
#include <algorithm>
#include <cstdlib>

#include "../Actor/Actor.h"
#include "../Actor/Components/ControllableComponent.h"
#include "../Actor/Components/ControllerComponents/AmmoComponent.h"
#include "../Actor/Components/ControllerComponents/HealthComponent.h"
#include "../Actor/Components/ControllerComponents/ScoreComponent.h"
#include "../Actor/Components/PositionComponent.h"
#include "../Actor/Components/RenderComponent.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../GameApp/CustomLevels.h"
#include "../GameApp/GameSaves.h"
#include "../GameApp/Players.h"
#include "../XmlMacros.h"

static const char* const SETTINGS_FILE = "RACE.XML";
static const char* const DEFAULT_SERVER = "irc.quakenet.org:6667";
static const char* const DEFAULT_ROOM = "#openclaw-vita";
static const int DEFAULT_PORT = 6667;

// Chi arriva primo prende un premio
static const int FINISH_BONUS = 5050;
static const uint32 JOIN_TIMEOUT = 20000;
// Chi non ha ancora caricato il livello non puo' tenere fermi gli altri per sempre
static const uint32 READY_TIMEOUT = 45000;
static const uint32 SESSION_LIFETIME = 60000;
static const uint32 ANNOUNCE_PAUSE = 3000;

// La posizione si annota quattro volte al secondo e parte a gruppi: IRC permette pochi messaggi.
// Gli avversari si vedono quindi con qualche secondo di ritardo, ma si muovono in modo continuo.
static const uint32 SAMPLE_PERIOD = 250;
static const uint32 SEND_PERIOD = 3500;
static const uint32 STILL_SEND_PERIOD = 10000;
static const size_t MAX_SAMPLES_SENT = 20;
static const double PLAY_DELAY = 1000;
static const double MAX_PLAY_LAG = 9000;

static const int NEWS_TIME = 5000;
static const int NEWS_TIME_WHEN_MANY = 2000;
static const size_t MANY_NEWS = 4;
static const size_t MAX_NAME = 20;
static const size_t MAX_CHAT = 200;
static const int FREEZE_TIME = 5000;

// Le maledizioni con i loro nomi, suoni e frasi
static const struct { PickupType type; const char* pSound; const char* pText; } CURSES[] =
{
    { PickupType_Curse_Ammo,     "/GAME/SOUNDS/CURSE3.WAV", "You lost all your ammo!" },
    { PickupType_Curse_Magic,    "/GAME/SOUNDS/CURSE2.WAV", "You lost all your magic!" },
    { PickupType_Curse_Health,   "/GAME/SOUNDS/CURSE6.WAV", "You lost half your health!" },
    { PickupType_Curse_Death,    "/GAME/SOUNDS/CURSE5.WAV", "You lost all your health!" },
    { PickupType_Curse_Treasure, "/GAME/SOUNDS/CURSE4.WAV", "You lost some treasure!" },
    { PickupType_Curse_Freeze,   "/GAME/SOUNDS/CURSE1.WAV", "You have been frozen!" }
};
static const int CURSES_COUNT = sizeof(CURSES) / sizeof(CURSES[0]);

//=================================================================================================
// Aiuti
//=================================================================================================

static void PlaySound(const std::string& path)
{
    SoundInfo soundInfo(path);
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));
}

// Divide un testo dove c'e' il separatore
static std::vector<std::string> Split(const std::string& text, char separator)
{
    std::vector<std::string> parts;
    size_t start = 0;
    while (true)
    {
        const size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos)
        {
            return parts;
        }
        start = end + 1;
    }
}

static int ToInt(const std::vector<std::string>& parts, size_t index)
{
    return index < parts.size() ? atoi(parts[index].c_str()) : 0;
}

static std::string ToText(const std::vector<std::string>& parts, size_t index)
{
    return index < parts.size() ? parts[index] : "";
}

// Un nome dentro un messaggio del gioco: senza i segni che separano i pezzi
static std::string Clean(const std::string& text, size_t maxLength = MAX_NAME)
{
    std::string result;
    for (char c : text)
    {
        if ((unsigned char)c >= ' ' && c != '|' && c != ';' && c != '=')
        {
            result += c;
        }
    }
    if (result.size() > maxLength)
    {
        // Non si taglia una lettera accentata a meta'
        size_t end = maxLength;
        while (end > 0 && ((unsigned char)result[end] & 0xC0) == 0x80)
        {
            end--;
        }
        result.erase(end);
    }
    return result;
}

static bool SameName(const std::string& a, const std::string& b)
{
    return SDL_strcasecmp(a.c_str(), b.c_str()) == 0;
}

static ScoreComponent* GetClawScore()
{
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    return pClaw ? pClaw->GetRawComponent<ScoreComponent>() : NULL;
}

static bool IsInLevel()
{
    return g_pApp->GetGameLogic()->GetGameState() == GameState_IngameRunning && g_pApp->GetGameLogic()->GetClawActor() != nullptr;
}

//=================================================================================================
// Impostazioni
//=================================================================================================

Race& Race::Get()
{
    static Race s_Race;
    return s_Race;
}

Race::Race()
{
}

// Le opzioni delle gare, lette la prima volta che servono
Race::Settings& Race::GetSettings()
{
    if (!m_bSettingsLoaded)
    {
        m_bSettingsLoaded = true;
        LoadSettings();
    }
    return m_Settings;
}

// Legge server, stanza e frasi pronte
void Race::LoadSettings()
{
    m_Settings.server = DEFAULT_SERVER;
    m_Settings.room = DEFAULT_ROOM;
    TiXmlDocument document((g_pApp->GetGameConfig()->userDirectory + SETTINGS_FILE).c_str());
    if (!document.LoadFile() || document.RootElement() == NULL)
    {
        return;
    }
    TiXmlElement* pRoot = document.RootElement();
    ParseValueFromXmlElem(&m_Settings.server, pRoot->FirstChildElement("Server"));
    ParseValueFromXmlElem(&m_Settings.room, pRoot->FirstChildElement("Room"));
    for (int i = 0; i < 7; i++)
    {
        ParseValueFromXmlElem(&m_Settings.macros[i], pRoot->FirstChildElement(("MacroF" + ToStr(i + 2)).c_str()));
    }
}

void Race::SaveSettings()
{
    TiXmlDocument document;
    TiXmlElement* pRoot = new TiXmlElement("Race");
    document.LinkEndChild(pRoot);
    auto add = [pRoot](const std::string& name, const std::string& text)
    {
        // Un elemento senza testo non si rileggerebbe
        if (!text.empty())
        {
            TiXmlElement* pElem = new TiXmlElement(name.c_str());
            pElem->LinkEndChild(new TiXmlText(text.c_str()));
            pRoot->LinkEndChild(pElem);
        }
    };
    add("Server", GetSettings().server);
    add("Room", m_Settings.room);
    for (int i = 0; i < 7; i++)
    {
        add("MacroF" + ToStr(i + 2), m_Settings.macros[i]);
    }
    document.SaveFile((g_pApp->GetGameConfig()->userDirectory + SETTINGS_FILE).c_str());
}

//=================================================================================================
// Collegamento e stanza comune
//=================================================================================================

void Race::Connect(const std::string& server, const std::string& room)
{
    Disconnect();

    std::string host = server;
    int port = DEFAULT_PORT;
    const size_t colon = server.find(':');
    if (colon != std::string::npos)
    {
        host = server.substr(0, colon);
        port = atoi(server.c_str() + colon + 1);
    }

    m_Lobby.clear();
    for (char c : room)
    {
        if ((unsigned char)c > ' ' && c != ',' && c != ':')
        {
            m_Lobby += c;
        }
    }
    if (m_Lobby.empty() || m_Lobby[0] != '#')
    {
        m_Lobby = "#" + m_Lobby;
    }

    m_Error.clear();
    m_State = State_Connecting;
    m_JoinTime = SDL_GetTicks();
    m_Irc.Connect(host, port, IrcClient::MakeNick(Players::GetCurrent().name));
}

// Esce dalla gara e dal server
void Race::Disconnect()
{
    Leave();
    m_Irc.Disconnect();
    m_State = State_Offline;
    m_bInLobby = false;
    m_Sessions.clear();
}

std::string Race::TakeError()
{
    const std::string error = m_Error;
    m_Error.clear();
    return error;
}

// La gara e' finita male: si scollega e, se si stava giocando, torna al menu
void Race::Fail(const std::string& error)
{
    const bool bWasRacing = IsRacing();
    m_Irc.Disconnect();
    m_State = State_Offline;
    m_bInLobby = false;
    m_Sessions.clear();
    m_Racers.clear();
    m_Channel.clear();
    m_bStarted = false;
    m_FreezeTime = 0;
    m_Error = error;
    if (bWasRacing)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Enter_Menu()));
    }
}

// Scrive a tutti quelli della gara
void Race::SendToRace(const std::string& text, const std::string& key)
{
    if (!m_Channel.empty())
    {
        m_Irc.Send("PRIVMSG " + m_Channel + " :" + text, key);
    }
}

void Race::SendToLobby(const std::string& text, const std::string& key)
{
    m_Irc.Send("PRIVMSG " + m_Lobby + " :" + text, key);
}

// Chiede l'elenco delle gare aperte
void Race::RefreshSessions()
{
    if (m_bInLobby)
    {
        SendToLobby("@?", "query");
    }
}

std::vector<Race::Session> Race::GetSessions() const
{
    return m_Sessions;
}

std::string Race::WriteOptions(const Options& options) const
{
    const int flags = (options.bCurses ? 1 : 0) | (options.bCloseAfterStart ? 2 : 0);
    return Clean(options.name, 40) + "|" + ToStr(options.goal) + "|" + ToStr(options.level) + "|" + ToStr(options.lastLevel) + "|" +
        Clean(options.custom, 40) + "|" + ToStr(options.checksum) + "|" + ToStr(options.maxPlayers) + "|" + ToStr(flags);
}

// Legge le regole della gara mandate da chi l'ha creata, correggendo i valori sbagliati
void Race::ReadOptions(const std::vector<std::string>& parts, size_t first, Options& options) const
{
    options.name = Clean(ToText(parts, first), 40);
    options.goal = (std::min)((std::max)(ToInt(parts, first + 1), (int)Goal_Treasure), (int)Goal_Marathon);
    options.level = (std::min)((std::max)(ToInt(parts, first + 2), 1), (int)LEVELS_COUNT);
    options.lastLevel = (std::min)((std::max)(ToInt(parts, first + 3), options.level), (int)LEVELS_COUNT);
    options.custom = Clean(ToText(parts, first + 4), 40);
    options.checksum = (uint32)strtoul(ToText(parts, first + 5).c_str(), NULL, 10);
    options.maxPlayers = (std::min)((std::max)(ToInt(parts, first + 6), 2), 64);
    const int flags = ToInt(parts, first + 7);
    options.bCurses = (flags & 1) != 0;
    options.bCloseAfterStart = (flags & 2) != 0;
}

// Chi comanda dice nella stanza comune com'e' la sua gara
void Race::Announce()
{
    m_bMustAnnounce = false;
    m_LastAnnounce = SDL_GetTicks();
    SendToLobby("@S " + m_Channel + "|" + ToStr(m_Racers.size()) + "|" + (m_bStarted ? "1" : "0") + "|" +
        Clean(m_Racers[0].name) + "|" + WriteOptions(m_Options), "session");
}

void Race::OnLobbyMessage(const std::string& sender, const std::string& text)
{
    if (text.size() < 2 || text[0] != '@')
    {
        return;
    }
    if (text[1] == '?')
    {
        if (IsHost())
        {
            m_bMustAnnounce = true;
        }
        return;
    }

    const std::vector<std::string> parts = Split(text.size() > 3 ? text.substr(3) : "", '|');
    const std::string channel = parts[0];
    // Le stanze delle gare cominciano tutte come quella comune: non ci si fa mandare altrove
    if (channel.size() <= m_Lobby.size() || !SameName(channel.substr(0, m_Lobby.size()), m_Lobby) ||
        channel.find_first_of(" ,\a") != std::string::npos)
    {
        return;
    }
    auto findIt = std::find_if(m_Sessions.begin(), m_Sessions.end(), [&](const Session& session) { return session.channel == channel; });
    if (text[1] == 'D')
    {
        if (findIt != m_Sessions.end())
        {
            m_Sessions.erase(findIt);
        }
    }
    else if (text[1] == 'S' && parts.size() >= 12)
    {
        if (findIt == m_Sessions.end())
        {
            if (m_Sessions.size() >= 50)
            {
                return;
            }
            m_Sessions.push_back(Session());
            findIt = m_Sessions.end() - 1;
        }
        findIt->channel = channel;
        findIt->players = ToInt(parts, 1);
        findIt->bStarted = parts[2] == "1";
        findIt->creator = Clean(parts[3]);
        ReadOptions(parts, 4, findIt->options);
        findIt->lastHeard = SDL_GetTicks();
    }
}

//=================================================================================================
// La stanza della gara
//=================================================================================================

bool Race::IsHost() const
{
    return m_State >= State_Room && !m_Racers.empty() && IsSelf(m_Racers[0]);
}

bool Race::IsSelf(const Racer& racer) const
{
    return SameName(racer.nick, const_cast<IrcClient&>(m_Irc).GetNick());
}

// Chi gioca qui, NULL se non e' in gara
const Race::Racer* Race::GetOwnRacer() const
{
    for (const Racer& racer : m_Racers)
    {
        if (IsSelf(racer))
        {
            return &racer;
        }
    }
    return NULL;
}

// Un avversario dato il soprannome, NULL se non c'e'
Race::Racer* Race::FindRacer(const std::string& nick)
{
    for (Racer& racer : m_Racers)
    {
        if (SameName(racer.nick, nick))
        {
            return &racer;
        }
    }
    return NULL;
}

// Aggiunge un giocatore, o aggiorna il nome se c'era gia'
Race::Racer& Race::AddRacer(const std::string& nick, const std::string& name)
{
    Racer* pRacer = FindRacer(nick);
    if (pRacer == NULL)
    {
        m_Racers.push_back(Racer());
        pRacer = &m_Racers.back();
        pRacer->nick = nick;
    }
    const std::string cleanName = Clean(name);
    pRacer->name = cleanName.empty() ? nick : cleanName;
    return *pRacer;
}

// Crea una gara in una stanza sua, col nome scelto a caso
void Race::Host(const Options& options)
{
    if (m_State != State_Lobby)
    {
        return;
    }
    m_Options = options;
    m_bHosting = true;
    static const char LETTERS[] = "abcdefghijkmnpqrstuvwxyz23456789";
    unsigned int number = SDL_GetTicks() * 2654435761u + (unsigned int)time(NULL);
    m_Channel = m_Lobby + "-";
    for (int i = 0; i < 5; i++)
    {
        m_Channel += LETTERS[number % 32];
        number /= 32;
    }
    m_State = State_Joining;
    m_JoinTime = SDL_GetTicks();
    m_Irc.Send("JOIN " + m_Channel);
}

// Entra nella gara di un altro
void Race::Join(const Session& session)
{
    if (m_State != State_Lobby)
    {
        return;
    }
    m_Options = session.options;
    m_bHosting = false;
    m_Channel = session.channel;
    m_State = State_Joining;
    m_JoinTime = SDL_GetTicks();
    m_Irc.Send("JOIN " + m_Channel);
}

// Esce dalla gara e torna all'elenco. Se chi l'ha creata era rimasto solo, avvisa che non c'e' piu'
void Race::Leave()
{
    if (m_Channel.empty())
    {
        return;
    }
    if (IsHost() && m_Racers.size() == 1)
    {
        SendToLobby("@D " + m_Channel);
    }
    m_Irc.Send("PART " + m_Channel);
    m_Channel.clear();
    m_Racers.clear();
    m_Gone.clear();
    m_Chat.clear();
    m_News.clear();
    m_TakenCurses.clear();
    m_Pending.clear();
    m_Leader.clear();
    m_RoundWinner.clear();
    m_FreezeTime = 0;
    m_Round = 0;
    m_StartScore = 0;
    m_bStarted = false;
    m_bHosting = false;
    m_bMustAnnounce = false;
    if (m_State > State_Lobby)
    {
        m_State = State_Lobby;
    }
}

void Race::SendOptions()
{
    SendToRace("@O " + WriteOptions(m_Options), "options");
}

// Chi c'e' e in che ordine e' entrato: serve a tutti per sapere chi comanda se il primo se ne va
void Race::SendOrder()
{
    std::string line = "@L ";
    for (const Racer& racer : m_Racers)
    {
        const std::string entry = racer.nick + "=" + Clean(racer.name) + "|";
        if (line.size() + entry.size() > 380)
        {
            // Il seguito aggiunge, non ricomincia
            SendToRace(line);
            line = "@L +|";
        }
        line += entry;
    }
    SendToRace(line);
}

void Race::SendChat(const std::string& text)
{
    if (text.empty() || m_Channel.empty())
    {
        return;
    }
    // Una chiacchiera che comincia con @ non deve sembrare un messaggio del gioco
    SendToRace((text[0] == '@' ? " " : "") + text);
    const std::string line = Players::GetCurrent().name + ": " + text;
    AddChat(line);
    if (IsRacing())
    {
        ShowNews(line, false);
    }
}

// Aggiunge una riga alla chiacchierata e toglie le piu' vecchie
void Race::AddChat(const std::string& text)
{
    m_Chat.push_back(text);
    if (m_Chat.size() > MAX_CHAT)
    {
        m_Chat.erase(m_Chat.begin());
    }
}

// Mostra una notizia durante la gara
void Race::ShowNews(const std::string& text, bool bSound)
{
    News news = { text, NEWS_TIME };
    m_News.push_back(news);
    if (bSound && IsInLevel())
    {
        PlaySound("/GAME/SOUNDS/NEWMESSAGE.WAV");
    }
}

void Race::OnGone(const std::string& nick)
{
    Racer* pRacer = FindRacer(nick);
    if (pRacer == NULL)
    {
        return;
    }
    const std::string name = pRacer->name;
    const bool bWasHost = pRacer == &m_Racers[0];
    if (pRacer->bFinished)
    {
        m_Gone.push_back(*pRacer);
    }
    m_Racers.erase(m_Racers.begin() + (pRacer - &m_Racers[0]));
    AddChat(name + Tr(" left the game"));
    if (IsRacing())
    {
        ShowNews(name + Tr(" left the game"));
    }
    if (bWasHost && IsHost())
    {
        // Adesso comando io
        SendOrder();
    }
    if (IsHost())
    {
        m_bMustAnnounce = true;
    }
}

// Chi ha creato la gara la fa partire per tutti
void Race::Start()
{
    if (!IsHost() || m_State != State_Room)
    {
        return;
    }
    m_bStarted = true;
    m_bMustAnnounce = true;
    SendToRace("@G *|" + ToStr(m_Options.level) + "|1");
    BeginLevel(m_Options.level, 1);
}

// Prepara il livello e aspetta gli altri. Un livello speciale deve essere uguale per tutti
void Race::BeginLevel(int level, int round)
{
    std::string customPath;
    if (!m_Options.custom.empty())
    {
        CustomLevels::Info info;
        std::string error;
        if (!CustomLevels::Find(m_Options.custom, info))
        {
            error = Tr("Custom level: ") + m_Options.custom + Tr(", does not exist!");
        }
        else if (info.checksum != m_Options.checksum)
        {
            error = Tr("ERROR - Level CRC does not match the host's level!");
        }
        if (!error.empty())
        {
            Leave();
            m_Error = error;
            return;
        }
        customPath = info.path;
        level = info.baseLevel;
    }

    m_bStarted = true;
    m_Gone.clear();
    m_Level = level;
    m_Round = round;
    m_RoundWinner.clear();
    m_TakenCurses.clear();
    m_Pending.clear();
    m_FreezeTime = 0;
    m_Time = 0;
    m_LastSentScore = -1;
    m_ReadyTime = 0;
    for (Racer& racer : m_Racers)
    {
        racer.bFinished = false;
        racer.bVisible = false;
        racer.samples.clear();
    }
    m_State = State_Waiting;
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Menu_LoadGame(level, true, 0, customPath)));
}

// Il livello e' pronto: lo dice agli altri e aspetta
void Race::OnLevelLoaded()
{
    if (m_State != State_Waiting)
    {
        return;
    }
    m_ReadyTime = (std::max)(SDL_GetTicks(), (Uint32)1);
    if (Racer* pSelf = const_cast<Racer*>(GetOwnRacer()))
    {
        pSelf->readyRound = m_Round;
        pSelf->score = m_StartScore;
    }
    SendToRace("@R " + ToStr(m_Round));

    std::string text = Tr("Racing with ") + (m_Racers.empty() ? std::string("") : m_Racers[0].name);
    text += m_Options.custom.empty() ? Tr(" on level ") + ToStr(m_Level) :
        Tr(" on custom level ") + ToStr(m_Level) + " (" + m_Options.custom + ")";
    ShowNews(text, false);
    CheckEveryoneReady();
}

// Quando tutti sono pronti si parte. Chi ci mette troppo non si aspetta
void Race::CheckEveryoneReady()
{
    if (m_State != State_Waiting || m_ReadyTime == 0 || !IsHost())
    {
        return;
    }
    if (SDL_GetTicks() - m_ReadyTime < READY_TIMEOUT)
    {
        for (const Racer& racer : m_Racers)
        {
            if (racer.readyRound < m_Round)
            {
                return;
            }
        }
    }
    SendToRace("@B " + ToStr(m_Round));
    m_State = State_Running;
}

//=================================================================================================
// Messaggi
//=================================================================================================

void Race::OnMessage(const IrcClient::Message& message)
{
    const std::string channel = message.params.empty() ? "" : message.params[0];
    const bool bIsRace = !m_Channel.empty() && SameName(channel, m_Channel);
    const bool bIsSelf = SameName(message.sender, m_Irc.GetNick());

    if (message.command == "PRIVMSG" && message.params.size() >= 2)
    {
        if (bIsRace)
        {
            OnRaceMessage(message.sender, message.params[1]);
        }
        else if (SameName(channel, m_Lobby))
        {
            OnLobbyMessage(message.sender, message.params[1]);
        }
    }
    else if (message.command == "JOIN" && bIsSelf)
    {
        if (bIsRace && m_State == State_Joining)
        {
            if (m_bHosting)
            {
                AddRacer(m_Irc.GetNick(), Players::GetCurrent().name);
                m_State = State_Room;
                m_bMustAnnounce = true;
            }
            else
            {
                SendToRace("@J " + Clean(Players::GetCurrent().name));
            }
        }
        else if (SameName(channel, m_Lobby))
        {
            m_bInLobby = true;
            if (m_State == State_Connecting)
            {
                m_State = State_Lobby;
            }
            RefreshSessions();
        }
    }
    else if (message.command == "PART" && bIsRace && !bIsSelf)
    {
        OnGone(message.sender);
    }
    else if (message.command == "QUIT" && !bIsSelf)
    {
        OnGone(message.sender);
    }
    else if (message.command == "KICK" && bIsRace && message.params.size() >= 2)
    {
        if (SameName(message.params[1], m_Irc.GetNick()))
        {
            Fail(Tr("The game session has been terminated"));
        }
        else
        {
            OnGone(message.params[1]);
        }
    }
    else if (message.command == "NICK" && !message.params.empty())
    {
        if (Racer* pRacer = FindRacer(message.sender))
        {
            pRacer->nick = message.params[0];
        }
    }
    else if (message.command == "403" || message.command == "405" || message.command == "437" || message.command == "471" ||
        message.command == "473" || message.command == "474" || message.command == "475" || message.command == "476" ||
        message.command == "477")
    {
        // Il server non fa entrare nella stanza, e di solito spiega perche'
        const std::string reason = message.params.empty() ? "" : message.params.back();
        if (m_State == State_Connecting)
        {
            Fail(Tr("Unable to enter the room: ") + reason);
        }
        else if (m_State == State_Joining)
        {
            m_Channel.clear();
            m_State = State_Lobby;
            m_Error = Tr("Unable to enter the session: ") + reason;
        }
    }
}

void Race::OnRaceMessage(const std::string& sender, const std::string& text)
{
    if (text.empty())
    {
        return;
    }
    Racer* pSender = FindRacer(sender);
    if (text[0] != '@')
    {
        const size_t start = text.find_first_not_of(' ');
        if (start == std::string::npos)
        {
            return;
        }
        const std::string line = (pSender != NULL ? pSender->name : sender) + ": " + Clean(text.substr(start), 200);
        AddChat(line);
        if (IsRacing())
        {
            ShowNews(line);
        }
        return;
    }

    const char command = text.size() > 1 ? text[1] : 0;
    const std::vector<std::string> parts = Split(text.size() > 3 ? text.substr(3) : "", '|');
    const bool bFromHost = !m_Racers.empty() && SameName(m_Racers[0].nick, sender);

    if (command == 'J')
    {
        if (m_State < State_Room)
        {
            return;
        }
        const bool bNew = pSender == NULL;
        if (IsHost() && bNew && ((int)m_Racers.size() >= m_Options.maxPlayers || (m_bStarted && m_Options.bCloseAfterStart)))
        {
            SendToRace("@K " + sender);
            return;
        }
        const std::string name = AddRacer(sender, parts[0]).name;
        if (bNew)
        {
            AddChat(name + Tr(" is entering the game"));
            if (IsRacing())
            {
                ShowNews(name + Tr(" is entering the game"));
            }
            else if (m_State == State_Room)
            {
                PlaySound("/STATES/RACING/SOUNDS/NEWPLAYER.WAV");
            }
        }
        if (IsHost())
        {
            SendOptions();
            SendOrder();
            if (m_bStarted && m_State != State_Results)
            {
                SendToRace("@G " + sender + "|" + ToStr(m_Level) + "|" + ToStr(m_Round));
            }
            m_bMustAnnounce = true;
        }
    }
    else if (command == 'O' && (m_State == State_Joining || (m_State == State_Room && bFromHost)))
    {
        ReadOptions(parts, 0, m_Options);
    }
    else if (command == 'L' && (m_State == State_Joining || (m_State >= State_Room && bFromHost)))
    {
        // Si riordina senza perdere quello che si sa gia' di ognuno
        const bool bMore = parts[0] == "+";
        std::vector<Racer> old = m_Racers;
        if (!bMore)
        {
            m_Racers.clear();
        }
        for (const std::string& part : parts)
        {
            const size_t equal = part.find('=');
            if (equal == std::string::npos || equal == 0 || m_Racers.size() >= 64)
            {
                continue;
            }
            const std::string nick = part.substr(0, equal);
            for (const Racer& racer : old)
            {
                if (SameName(racer.nick, nick) && FindRacer(nick) == NULL)
                {
                    m_Racers.push_back(racer);
                }
            }
            AddRacer(nick, part.substr(equal + 1));
        }
        if (m_State == State_Joining && GetOwnRacer() != NULL)
        {
            m_State = State_Room;
        }
    }
    else if (command == 'K' && SameName(parts[0], m_Irc.GetNick()) && (m_State == State_Joining || bFromHost))
    {
        const bool bWasRacing = IsRacing();
        Leave();
        m_Error = Tr("The game creator has closed this session.");
        if (bWasRacing)
        {
            IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Enter_Menu()));
        }
    }
    else if (command == 'G' && bFromHost && m_State == State_Room)
    {
        if (parts[0] == "*" || SameName(parts[0], m_Irc.GetNick()))
        {
            const int level = ToInt(parts, 1);
            if (level < 1 || level > (int)LEVELS_COUNT)
            {
                Leave();
                m_Error = Tr("Level #") + ToStr(level) + Tr(", does not exist!");
                return;
            }
            BeginLevel(level, (std::max)(ToInt(parts, 2), 1));
        }
    }
    else if (pSender == NULL)
    {
        return;
    }
    else if (command == 'R')
    {
        pSender->readyRound = ToInt(parts, 0);
        // Chi entra a gara cominciata parte subito
        if (IsHost() && m_State == State_Running && pSender->readyRound == m_Round)
        {
            SendToRace("@B " + ToStr(m_Round));
        }
        CheckEveryoneReady();
    }
    else if (command == 'B' && bFromHost)
    {
        if (m_State == State_Waiting && m_ReadyTime != 0 && ToInt(parts, 0) == m_Round)
        {
            m_State = State_Running;
        }
    }
    else if (command == 'P' && parts.size() >= 4 && ToInt(parts, 0) == m_Round)
    {
        pSender->score = ToInt(parts, 1);
        ReadPositions(*pSender, parts);
    }
    else if (command == 'F' && ToInt(parts, 0) == m_Round)
    {
        pSender->time = (uint32)ToInt(parts, 1);
        pSender->score = ToInt(parts, 2);
        pSender->bFinished = true;
        pSender->bVisible = false;
        FinishRound(sender, pSender->time);
    }
    else if (command == 'E')
    {
        pSender->score = ToInt(parts, 0);
        pSender->bFinished = true;
    }
    else if (command == 'C' && parts.size() >= 3)
    {
        const int curse = ToInt(parts, 0);
        m_TakenCurses.insert(std::make_pair(ToInt(parts, 1), ToInt(parts, 2)));
        if (m_State == State_Running && m_Options.bCurses && curse >= 0 && curse < CURSES_COUNT)
        {
            const std::string name = pSender->name;
            ApplyCurse(curse);
            ShowNews(name + Tr(" just cursed you!"));
        }
    }
}

//=================================================================================================
// Durante la gara
//=================================================================================================

void Race::OnLevelFinished()
{
    if (m_State != State_Running)
    {
        return;
    }
    Racer* pSelf = const_cast<Racer*>(GetOwnRacer());
    if (pSelf == NULL)
    {
        return;
    }

    ScoreComponent* pScore = GetClawScore();
    pSelf->score = pScore != NULL ? (int)pScore->GetScore() : pSelf->score;
    if (m_Options.goal != Goal_Time)
    {
        pSelf->score += FINISH_BONUS;
    }
    pSelf->time = m_Time;
    pSelf->bFinished = true;
    SendToRace("@F " + ToStr(m_Round) + "|" + ToStr(m_Time) + "|" + ToStr(pSelf->score));
    FinishRound(pSelf->nick, m_Time);
}

// Qualcuno ha finito il livello: nella gara a tempo gli altri continuano, nelle altre finisce per tutti
void Race::FinishRound(const std::string& nick, uint32 time)
{
    Racer* pWinner = FindRacer(nick);
    Racer* pSelf = const_cast<Racer*>(GetOwnRacer());
    if (pWinner == NULL || pSelf == NULL)
    {
        return;
    }
    const bool bIsMe = pWinner == pSelf;

    if (m_Options.goal == Goal_Time)
    {
        if (bIsMe)
        {
            EndRace();
        }
        else if (m_State == State_Running)
        {
            ShowNews(pWinner->name + Tr(" reached the end of the level!"), false);
            PlaySound("/GAME/SOUNDS/CATNMAG.WAV");
        }
        return;
    }

    if (!m_RoundWinner.empty())
    {
        // Due arrivati insieme, prima di sapere l'uno dell'altro: il premio va a chi ci ha messo meno
        if (SameName(m_RoundWinner, pSelf->nick) && !bIsMe &&
            (time < m_RoundWinnerTime || (time == m_RoundWinnerTime && nick < m_RoundWinner)))
        {
            m_RoundWinner = nick;
            m_RoundWinnerTime = time;
            pSelf->score -= FINISH_BONUS;
            m_StartScore = pSelf->score;
            SendToRace("@E " + ToStr(pSelf->score));
        }
        return;
    }
    m_RoundWinner = nick;
    m_RoundWinnerTime = time;

    if (!bIsMe)
    {
        PlaySound("/GAME/SOUNDS/CATNMAG.WAV");
        if (ScoreComponent* pScore = GetClawScore())
        {
            pSelf->score = (int)pScore->GetScore();
        }
        pSelf->bFinished = true;
        SendToRace("@E " + ToStr(pSelf->score));
    }
    m_StartScore = pSelf->score;

    if (m_Options.goal == Goal_Marathon && m_Level < m_Options.lastLevel)
    {
        const std::string winner = pWinner->name;
        UpdateRanks();
        BeginLevel(m_Level + 1, m_Round + 1);
        ShowNews(winner + Tr(" finished the last level"), false);
        const std::vector<Racer> results = GetResults();
        ShowNews(results[0].name + Tr(" is in the lead with ") + ToStr(results[0].score) + "!", false);
        return;
    }
    EndRace();
}

void Race::EndRace()
{
    m_State = State_Results;
    m_FreezeTime = 0;
    if (IsHost())
    {
        // Non ci si puo' piu' entrare
        SendToLobby("@D " + m_Channel);
    }
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Enter_Menu()));
}

// La classifica: vince chi ha piu' punti, o chi arriva prima nelle gare a tempo
std::vector<Race::Racer> Race::GetResults(bool bWithGone) const
{
    std::vector<Racer> racers = m_Racers;
    if (bWithGone)
    {
        racers.insert(racers.end(), m_Gone.begin(), m_Gone.end());
    }
    const bool bTime = m_Options.goal == Goal_Time;
    std::stable_sort(racers.begin(), racers.end(), [bTime](const Racer& a, const Racer& b)
    {
        if (bTime)
        {
            return a.bFinished != b.bFinished ? a.bFinished : (a.bFinished && a.time < b.time);
        }
        return a.score > b.score;
    });
    return racers;
}

// Aggiorna i posti in classifica e avvisa quando cambia il primo
void Race::UpdateRanks()
{
    if (m_Options.goal == Goal_Time)
    {
        return;
    }
    const std::vector<Racer> results = GetResults();
    for (size_t i = 0; i < results.size(); i++)
    {
        FindRacer(results[i].nick)->rank = results[i].score > 0 ? (int)i + 1 : 0;
    }
    if (m_State == State_Running && results.size() > 1 && results[0].score > results[1].score && results[0].nick != m_Leader)
    {
        m_Leader = results[0].nick;
        ShowNews(results[0].name + Tr(" is in the lead with ") + ToStr(results[0].score) + "!");
    }
}

std::vector<std::string> Race::GetStatusLines() const
{
    std::vector<std::string> lines;
    const std::string count = m_Racers.size() == 1 ? Tr("1 Racer") : ToStr(m_Racers.size()) + Tr(" Racers");
    if (m_Options.goal == Goal_Time)
    {
        const uint32 seconds = m_Time / 1000;
        char time[32];
        snprintf(time, sizeof(time), Tr("Time %02u:%02u:%02u").c_str(), seconds / 3600, seconds / 60 % 60, seconds % 60);
        lines.push_back(time);
        lines.push_back(count);
        return lines;
    }

    // Il primo, poi chi mi sta intorno
    const std::vector<Racer> results = GetResults();
    int own = 0;
    for (size_t i = 0; i < results.size(); i++)
    {
        if (IsSelf(results[i]))
        {
            own = (int)i;
        }
    }
    for (int i = 0; i < (int)results.size(); i++)
    {
        if ((i == 0 || abs(i - own) <= 1) && results[i].score > 0)
        {
            char rank[16];
            snprintf(rank, sizeof(rank), "#%02i: ", i + 1);
            lines.push_back(rank + results[i].name + Tr(" with ") + ToStr(results[i].score));
        }
    }
    if (!lines.empty())
    {
        lines.push_back("");
    }
    lines.push_back(count);
    return lines;
}

//=================================================================================================
// Maledizioni
//=================================================================================================

bool Race::IsCurseTaken(const Point& position) const
{
    return m_TakenCurses.count(std::make_pair((int)position.x, (int)position.y)) > 0;
}

// Chi la prende maledice tutti gli altri
void Race::OnCurseTaken(PickupType type, const Point& position)
{
    for (int i = 0; i < CURSES_COUNT; i++)
    {
        if (CURSES[i].type == type)
        {
            m_TakenCurses.insert(std::make_pair((int)position.x, (int)position.y));
            SendToRace("@C " + ToStr(i) + "|" + ToStr((int)position.x) + "|" + ToStr((int)position.y));
            ShowNews(Tr("You just cursed the other players!"), false);
            PlaySound("/GAME/SOUNDS/CASTCURSE.WAV");
        }
    }
}

void Race::ApplyCurse(int curse)
{
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    if (!pClaw || !IsInLevel())
    {
        return;
    }
    HealthComponent* pHealth = pClaw->GetRawComponent<HealthComponent>(true);
    if (pHealth->GetHealth() <= 0)
    {
        // Sta gia' morendo
        return;
    }

    switch (CURSES[curse].type)
    {
        case PickupType_Curse_Ammo:
            pClaw->GetRawComponent<AmmoComponent>(true)->SetAmmo(AmmoType_Pistol, 0);
            break;
        case PickupType_Curse_Magic:
            pClaw->GetRawComponent<AmmoComponent>(true)->SetAmmo(AmmoType_Magic, 0);
            break;
        case PickupType_Curse_Health:
            pHealth->SetCurrentHealth((std::max)(pHealth->GetHealth() / 2, 1));
            break;
        case PickupType_Curse_Death:
            pHealth->SetCurrentHealth(-1);
            break;
        case PickupType_Curse_Treasure:
        {
            ScoreComponent* pScore = pClaw->GetRawComponent<ScoreComponent>(true);
            pScore->SetCurrentScore((uint32)((uint64)pScore->GetScore() * 8 / 10));
            break;
        }
        default:
            m_FreezeTime += FREEZE_TIME;
            break;
    }
    PlaySound("/GAME/SOUNDS/CURSED.WAV");
    PlaySound(CURSES[curse].pSound);
    ShowNews(Tr(CURSES[curse].pText), false);
}

// Una maledizione ha bloccato Claw: lo libera quando il tempo e' finito
void Race::UpdateFreeze(uint32 msDiff)
{
    if (m_FreezeTime <= 0 || !IsInLevel())
    {
        return;
    }
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    ClawControllableComponent* pControl = pClaw->GetRawComponent<ClawControllableComponent>(true);
    m_FreezeTime -= msDiff;
    if (m_FreezeTime <= 0 || pClaw->GetRawComponent<HealthComponent>(true)->GetHealth() <= 0)
    {
        m_FreezeTime = 0;
        pControl->SetFrozen(false);
        return;
    }
    pControl->SetFrozen(true);
}

//=================================================================================================
// Posizioni
//=================================================================================================

void Race::CollectPosition(uint32 msDiff)
{
    m_SampleTime += msDiff;
    if (m_SampleTime < SAMPLE_PERIOD)
    {
        return;
    }
    m_SampleTime %= SAMPLE_PERIOD;

    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    const Point position = pClaw->GetPositionComponent()->GetPosition();
    Sample sample;
    sample.time = m_Time;
    sample.x = (int)position.x;
    sample.y = (int)position.y;
    sample.bMirrored = pClaw->GetRawComponent<ActorRenderComponent>(true)->IsMirrored();
    m_Pending.push_back(sample);
    if (m_Pending.size() > MAX_SAMPLES_SENT)
    {
        m_Pending.erase(m_Pending.begin());
    }
}

// @P giro|punti|tempo del primo|x,y,verso;spostamento;...  Chi sta fermo non occupa posto
void Race::SendPositions()
{
    const uint32 now = SDL_GetTicks();
    if (m_Pending.empty() || now - m_LastSent < SEND_PERIOD || !m_Irc.IsIdle())
    {
        return;
    }
    const Racer* pSelf = GetOwnRacer();
    const bool bStill = std::all_of(m_Pending.begin(), m_Pending.end(), [&](const Sample& sample)
    {
        return sample.x == m_Pending[0].x && sample.y == m_Pending[0].y && sample.bMirrored == m_Pending[0].bMirrored;
    });
    if (pSelf == NULL || (bStill && pSelf->score == m_LastSentScore && now - m_LastSent < STILL_SEND_PERIOD))
    {
        return;
    }

    std::string line = "@P " + ToStr(m_Round) + "|" + ToStr(pSelf->score) + "|" + ToStr(m_Pending[0].time) + "|";
    const Sample* pLast = NULL;
    for (const Sample& sample : m_Pending)
    {
        std::string step;
        if (pLast == NULL)
        {
            step = ToStr(sample.x) + "," + ToStr(sample.y) + (sample.bMirrored ? "L" : "R");
        }
        else
        {
            step = ";";
            if (sample.x != pLast->x || sample.y != pLast->y)
            {
                step += ToStr(sample.x - pLast->x);
                if (sample.y != pLast->y)
                {
                    step += "," + ToStr(sample.y - pLast->y);
                }
            }
            if (sample.bMirrored != pLast->bMirrored)
            {
                step += sample.bMirrored ? "L" : "R";
            }
        }
        line += step;
        pLast = &sample;
    }
    SendToRace(line, "position");
    m_LastSent = now;
    m_LastSentScore = pSelf->score;
    m_Pending.clear();
}

// Legge la strada fatta da un avversario
void Race::ReadPositions(Racer& racer, const std::vector<std::string>& parts)
{
    const bool bFirst = racer.samples.empty() && !racer.bVisible;
    Sample sample = { (uint32)ToInt(parts, 2), 0, 0, false };
    const std::vector<std::string> steps = Split(parts[3], ';');
    for (size_t i = 0; i < steps.size() && i < MAX_SAMPLES_SENT; i++)
    {
        const std::string& step = steps[i];
        const size_t comma = step.find(',');
        sample.x += atoi(step.c_str());
        sample.y += comma == std::string::npos ? 0 : atoi(step.c_str() + comma + 1);
        if (!step.empty() && (step[step.size() - 1] == 'L' || step[step.size() - 1] == 'R'))
        {
            sample.bMirrored = step[step.size() - 1] == 'L';
        }
        if (racer.samples.empty() || sample.time > racer.samples.back().time)
        {
            racer.samples.push_back(sample);
        }
        sample.time += SAMPLE_PERIOD;
    }
    if (bFirst && !racer.samples.empty())
    {
        racer.playTime = racer.samples.front().time - PLAY_DELAY;
    }
}

void Race::MoveRacers(uint32 msDiff)
{
    for (Racer& racer : m_Racers)
    {
        if (racer.samples.empty() || IsSelf(racer))
        {
            continue;
        }
        const Sample& last = racer.samples.back();
        const double lag = last.time - racer.playTime;
        if (lag > MAX_PLAY_LAG * 2)
        {
            // Troppo indietro: si salta avanti
            racer.playTime = last.time - SEND_PERIOD;
        }
        racer.playTime += lag > MAX_PLAY_LAG ? msDiff * 1.5 : msDiff;
        racer.playTime = (std::min)(racer.playTime, (double)last.time);
        while (racer.samples.size() > 1 && racer.samples[1].time <= racer.playTime)
        {
            racer.samples.pop_front();
        }

        const Sample& from = racer.samples.front();
        if (racer.playTime < from.time)
        {
            continue;
        }
        racer.bVisible = !racer.bFinished;
        racer.x = from.x;
        racer.y = from.y;
        racer.bMirrored = from.bMirrored;
        if (racer.samples.size() > 1)
        {
            const Sample& to = racer.samples[1];
            // Un salto lungo e' un teletrasporto o una nuova vita: non si attraversa il livello volando
            if (abs(to.x - from.x) < 400 && abs(to.y - from.y) < 600)
            {
                const double part = (racer.playTime - from.time) / (double)(to.time - from.time);
                racer.x += (int)((to.x - from.x) * part);
                racer.y += (int)((to.y - from.y) * part);
            }
        }
    }
}

//=================================================================================================

void Race::OnUpdate(uint32 msDiff)
{
    if (m_State == State_Offline)
    {
        return;
    }

    if (m_Irc.GetState() == IrcClient::State_Failed)
    {
        Fail(m_State > State_Lobby ? Tr("Communication to the game session has been lost.") : m_Irc.GetError());
        return;
    }
    const uint32 now = SDL_GetTicks();
    if (m_State == State_Connecting && m_Irc.GetState() == IrcClient::State_Connected && !m_bInLobby && m_JoinTime != 0)
    {
        m_JoinTime = 0;
        m_Irc.Send("JOIN " + m_Lobby);
    }

    IrcClient::Message message;
    while (m_State != State_Offline && m_Irc.Poll(message))
    {
        OnMessage(message);
    }

    if (m_State == State_Joining && now - m_JoinTime > JOIN_TIMEOUT)
    {
        Leave();
        m_State = State_Lobby;
        m_Error = Tr("Communication to the game session has been lost.");
    }
    m_Sessions.erase(std::remove_if(m_Sessions.begin(), m_Sessions.end(), [now](const Session& session)
    {
        return now - session.lastHeard > SESSION_LIFETIME;
    }), m_Sessions.end());

    if (m_bMustAnnounce && IsHost() && m_State != State_Results && now - m_LastAnnounce > ANNOUNCE_PAUSE)
    {
        Announce();
    }
    CheckEveryoneReady();

    for (News& news : m_News)
    {
        news.timeLeft -= msDiff;
    }
    // Quando se ne accumulano tanti ognuno resta meno
    while (!m_News.empty() && m_News.front().timeLeft <= (m_News.size() >= MANY_NEWS ? NEWS_TIME - NEWS_TIME_WHEN_MANY : 0))
    {
        m_News.pop_front();
    }

    // Il cronometro va con l'orologio vero, anche nel menu della pausa
    if (m_State == State_Running)
    {
        m_Time += (std::min)(now - m_LastTick, (uint32)10000);
        if (IsInLevel())
        {
            if (ScoreComponent* pScore = GetClawScore())
            {
                const_cast<Racer*>(GetOwnRacer())->score = (int)pScore->GetScore();
            }
            CollectPosition(msDiff);
            SendPositions();
            UpdateRanks();
        }
        MoveRacers(msDiff);
        UpdateFreeze(msDiff);
    }
    m_LastTick = now;
}
