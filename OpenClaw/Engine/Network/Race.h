#ifndef RACE_H_
#define RACE_H_

#include <deque>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../SharedDefines.h"
#include "../Interfaces.h"
#include "IrcClient.h"

// La gara fra piu' giocatori (Level Racing). Si parla in una stanza di un server IRC, senza nessun programma
// che faccia da arbitro: chi ha creato la gara decide il livello e da' il via, e se se ne va lo sostituisce
// il giocatore entrato dopo di lui.
//
// Tutti restano nella stanza comune, dove ci si scambia l'elenco delle gare; ogni gara ha poi una stanza sua.
// Quello che scrivono i giocatori e' testo normale, i messaggi del gioco cominciano con @ e una lettera.
class Race
{
public:
    enum Goal { Goal_Treasure = 1, Goal_Time = 2, Goal_Marathon = 3 };
    enum State
    {
        State_Offline,
        State_Connecting,
        State_Lobby,        // nella stanza comune
        State_Joining,      // entrato in una gara, si aspetta di sapere com'e' fatta
        State_Room,         // nella stanza della gara, prima del via
        State_Waiting,      // livello caricato, si aspettano gli altri
        State_Running,
        State_Results       // finito: gli altri possono essere ancora in gara
    };

    // Dove si gioca in rete
    struct Settings
    {
        std::string server;
        std::string room;
        std::string macros[7];      // F2..F8
    };

    // Le regole di una gara
    struct Options
    {
        std::string name;
        int goal = Goal_Treasure;
        int level = 1;
        int lastLevel = 1;          // solo nella maratona
        std::string custom;         // livello personalizzato, senza .WWD
        uint32 checksum = 0;
        int maxPlayers = 8;
        bool bCurses = true;
        bool bCloseAfterStart = false;
    };

    // Una gara aperta in cui si puo' entrare
    struct Session
    {
        Options options;
        std::string channel;
        std::string creator;
        int players = 0;
        bool bStarted = false;
        uint32 lastHeard = 0;
    };

    // Dove si trovava un avversario in un certo momento
    struct Sample
    {
        uint32 time;
        int x;
        int y;
        bool bMirrored;
    };

    // Un giocatore in gara
    struct Racer
    {
        std::string nick;
        std::string name;
        int score = 0;
        uint32 time = 0;            // quanto ci ha messo
        bool bFinished = false;
        int readyRound = 0;
        int rank = 0;               // da 1 in su, 0 se non ha ancora punti
        // La strada che ha fatto, da ripercorrere con un po' di ritardo
        std::deque<Sample> samples;
        double playTime = 0;
        bool bVisible = false;
        int x = 0;
        int y = 0;
        bool bMirrored = false;
    };

    static Race& Get();

    Settings& GetSettings();
    void SaveSettings();

    // Collegamento
    void Connect(const std::string& server, const std::string& room);
    void Disconnect();
    State GetState() const { return m_State; }
    // Perche' ci si e' fermati; vuoto se va tutto bene
    std::string TakeError();

    // Stanza comune
    void RefreshSessions();
    std::vector<Session> GetSessions() const;
    void Host(const Options& options);
    void Join(const Session& session);

    // Stanza della gara
    const Options& GetOptions() const { return m_Options; }
    const std::vector<Racer>& GetRacers() const { return m_Racers; }
    bool IsHost() const;
    bool IsSelf(const Racer& racer) const;
    void Start();
    void Leave();
    void SendChat(const std::string& text);
    // Le righe di chiacchiera della stanza, dalla prima
    const std::vector<std::string>& GetChat() const { return m_Chat; }

    // Durante il livello
    bool IsRacing() const { return m_State == State_Waiting || m_State == State_Running; }
    bool IsWaiting() const { return m_State == State_Waiting; }
    // Il livello e' pronto ma non si parte ancora: il gioco sta fermo
    bool IsHolding() const { return m_State == State_Waiting && m_ReadyTime != 0; }
    bool IsFrozen() const { return m_FreezeTime > 0; }
    bool HasCurses() const { return IsRacing() && m_Options.bCurses; }
    int GetStartScore() const { return m_StartScore; }
    uint32 GetTime() const { return m_Time; }
    // Il testo in alto a sinistra: classifica o tempo
    std::vector<std::string> GetStatusLines() const;
    const Racer* GetOwnRacer() const;
    void OnLevelLoaded();
    void OnLevelFinished();
    void OnCurseTaken(PickupType type, const Point& position);
    bool IsCurseTaken(const Point& position) const;
    // Messaggi da mostrare sul gioco, con quanto resta di ognuno
    struct News { std::string text; int timeLeft; };
    const std::deque<News>& GetNews() const { return m_News; }

    // I giocatori in ordine di arrivo o di punti
    std::vector<Racer> GetResults(bool bWithGone = false) const;

    void OnUpdate(uint32 msDiff);

private:
    Race();

    void LoadSettings();
    void OnMessage(const IrcClient::Message& message);
    void OnLobbyMessage(const std::string& sender, const std::string& text);
    void OnRaceMessage(const std::string& sender, const std::string& text);
    void OnGone(const std::string& nick);
    void SendToRace(const std::string& text, const std::string& key = "");
    void SendToLobby(const std::string& text, const std::string& key = "");
    void Announce();
    void SendOptions();
    void SendOrder();
    void BeginLevel(int level, int round);
    void CheckEveryoneReady();
    void FinishRound(const std::string& nick, uint32 time);
    void EndRace();
    void ShowNews(const std::string& text, bool bSound = true);
    void AddChat(const std::string& text);
    void Fail(const std::string& error);
    void ApplyCurse(int code);
    void CollectPosition(uint32 msDiff);
    void SendPositions();
    void ReadPositions(Racer& racer, const std::vector<std::string>& parts);
    void MoveRacers(uint32 msDiff);
    void UpdateRanks();
    void UpdateFreeze(uint32 msDiff);
    Racer* FindRacer(const std::string& nick);
    Racer& AddRacer(const std::string& nick, const std::string& name);
    void ReadOptions(const std::vector<std::string>& parts, size_t first, Options& options) const;
    std::string WriteOptions(const Options& options) const;

    IrcClient m_Irc;
    bool m_bSettingsLoaded = false;
    Settings m_Settings;
    State m_State = State_Offline;
    std::string m_Error;
    std::string m_Lobby;
    std::string m_Channel;
    bool m_bInLobby = false;

    std::vector<Session> m_Sessions;
    uint32 m_LastAnnounce = 0;
    bool m_bMustAnnounce = false;

    Options m_Options;
    bool m_bHosting = false;        // la stanza l'ho creata io
    bool m_bStarted = false;
    uint32 m_JoinTime = 0;
    std::vector<Racer> m_Racers;    // in ordine di arrivo nella stanza: il primo comanda
    std::vector<Racer> m_Gone;      // chi ha finito la gara e se n'e' andato
    std::vector<std::string> m_Chat;

    int m_Level = 0;
    int m_Round = 0;                // quale livello della gara, da 1
    uint32 m_ReadyTime = 0;
    uint32 m_Time = 0;
    uint32 m_LastTick = 0;
    int m_StartScore = 0;
    std::string m_RoundWinner;
    uint32 m_RoundWinnerTime = 0;
    std::string m_Leader;
    std::set<std::pair<int, int> > m_TakenCurses;
    int m_FreezeTime = 0;

    std::vector<Sample> m_Pending;
    uint32 m_SampleTime = 0;
    uint32 m_LastSent = 0;
    int m_LastSentScore = -1;

    std::deque<News> m_News;
};

#endif
