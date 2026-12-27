#include "RaceDialogs.h"

#include "Dialogs.h"
#include "GameDialogs.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/CustomLevels.h"
#include "../GameApp/GameSaves.h"
#include "../GameApp/Players.h"
#include "../Network/Race.h"

static const char* const BACKGROUND = "/STATES/RACING/SCREENS/BACKGND.PCX";
static const char* const STATS_BACKGROUND = "/STATES/RACING/SCREENS/STATS.PCX";
static const uint32 REFRESH_PERIOD = 20000;

template <class T> static void OpenDialog()
{
    DialogStack::Get().Open(shared_ptr<Dialog>(new T()));
}

static void ShowError(const std::string& text)
{
    DialogStack::Get().Open(shared_ptr<Dialog>(new MessageDialog(text, Dialog::Style_Plain)));
}

static std::string DescribeGoal(const Race::Options& options)
{
    return options.goal == Race::Goal_Treasure ? "Most Treasure" : options.goal == Race::Goal_Time ? "Fastest Time" :
        "Marathon " + ToStr(options.level) + "-" + ToStr(options.lastLevel);
}

//=================================================================================================
// La stanza prima del via
//=================================================================================================

class RaceStartDialog : public Dialog
{
public:
    RaceStartDialog()
        :
        Dialog(Style_Plain, 260, 200),
        m_ChatLines(0)
    {
        SetFullScreenImage(BACKGROUND);
        AddTitle("Session Start", 7, 7, 246, 10);
        AddLabel("Session:", 7, 22, 36, Align_Right);
        AddLabel("Options:", 7, 34, 36, Align_Right);
        m_Name = AddLabel("", 45, 22, 208);
        m_Info = AddLabel("", 45, 34, 208);
        AddGroup("Players", 7, 48, 75, 120);
        m_Players = AddList(14, 62, 60, 100);
        AddGroup("Chat", 88, 48, 165, 120);
        m_Chat = AddList(95, 62, 150, 80);
        m_Message = AddEdit("", 95, 148, 150, 14, 64);
        m_Start = AddButton("Start", 72, 179, 50, 14);
        m_Abort = AddButton("Abort", 138, 179, 50, 14);
        SetDefaultButton(m_Start);
        SetCancelButton(m_Abort);
        SetFocus(m_Message);
        OnUpdate(0);
    }

private:
    virtual void OnUpdate(uint32 msDiff) override
    {
        Race& race = Race::Get();
        if (race.GetState() != Race::State_Room && race.GetState() != Race::State_Joining)
        {
            Close();
            return;
        }

        const Race::Options& options = race.GetOptions();
        SetText(m_Name, options.name);
        std::string info = DescribeGoal(options);
        if (!options.custom.empty())
        {
            info += ", Custom: " + options.custom;
        }
        else if (options.goal != Race::Goal_Marathon)
        {
            info += ", Level: " + ToStr(options.level);
        }
        SetText(m_Info, info + (options.bCurses ? ", Curses: Yes" : ", Curses: No"));

        std::vector<std::string> players;
        for (const Race::Racer& racer : race.GetRacers())
        {
            players.push_back(racer.name);
        }
        if (players != m_ShownPlayers)
        {
            m_ShownPlayers = players;
            SetItems(m_Players, players, 0);
        }
        const std::vector<std::string>& chat = race.GetChat();
        for (; m_ChatLines < chat.size(); m_ChatLines++)
        {
            AppendItem(m_Chat, chat[m_ChatLines]);
        }
        // Solo chi comanda da' il via
        SetEnabled(m_Start, race.IsHost());
    }

    virtual bool OnEnterInEdit(int id) override
    {
        Race::Get().SendChat(GetText(m_Message));
        SetText(m_Message, "");
        return true;
    }

    virtual void OnPressed(int id) override
    {
        if (id == m_Start)
        {
            Race::Get().Start();
        }
        else
        {
            Close();
            Race::Get().Leave();
        }
    }

    int m_Name;
    int m_Info;
    int m_Players;
    int m_Chat;
    int m_Message;
    int m_Start;
    int m_Abort;
    size_t m_ChatLines;
    std::vector<std::string> m_ShownPlayers;
};

//=================================================================================================
// Una gara nuova
//=================================================================================================

class RaceCreateDialog : public Dialog
{
public:
    RaceCreateDialog()
        :
        Dialog(Style_Plain, 200, 180)
    {
        SetFullScreenImage(BACKGROUND);
        AddTitle("Create Level Racing Session", 7, 7, 186, 10);
        AddLabel("Session Name:", 7, 27, 52, Align_Right);
        m_Name = AddEdit(Players::GetCurrent().name + "'s game", 63, 25, 130, 12, 40);
        AddLabel("Level:", 7, 40, 52, Align_Right);
        m_Level = AddEdit("1", 63, 38, 25, 12, 2);
        AddLabel("Max Players:", 112, 40, 52, Align_Right);
        m_MaxPlayers = AddEdit("8", 168, 38, 25, 12, 2);
        m_ChooseCustom = AddButton("Custom...", 23, 52, 36, 12);
        m_Custom = AddEdit("", 63, 52, 130, 12, 40);
        AddLabel("Racing Goal:", 10, 72, 49, Align_Right);
        m_Treasure = AddRadio("Most Treasure", true, 67, 72, 80);
        m_Time = AddRadio("Fastest Time", false, 67, 83, 80);
        m_Marathon = AddRadio("Marathon:", false, 67, 94, 44);
        m_From = AddEdit("1", 112, 93, 20, 12, 2);
        AddLabel("to", 134, 95, 10);
        m_To = AddEdit(ToStr(LEVELS_COUNT), 144, 93, 20, 12, 2);
        m_CloseAfterStart = AddCheckBox("Close game after session start", false, 20, 114, 150);
        m_NoCurses = AddCheckBox("Disable curse powerups", false, 20, 126, 150);
        m_Ok = AddButton("OK", 42, 159, 50, 14);
        const int cancel = AddButton("Cancel", 108, 159, 55, 14);
        SetDefaultButton(m_Ok);
        SetCancelButton(cancel);
        SetFocus(m_Name);
    }

private:
    virtual void OnPressed(int id) override
    {
        if (id == m_ChooseCustom)
        {
            GameDialogs::ChooseCustomLevel([this](const CustomLevels::Info& level) { SetText(m_Custom, level.name); });
            return;
        }
        if (id != m_Ok)
        {
            Close();
            return;
        }

        Race::Options options;
        options.name = GetText(m_Name);
        options.goal = IsChecked(m_Treasure) ? Race::Goal_Treasure : IsChecked(m_Time) ? Race::Goal_Time : Race::Goal_Marathon;
        options.maxPlayers = (std::max)(2, atoi(GetText(m_MaxPlayers).c_str()));
        options.bCurses = !IsChecked(m_NoCurses);
        options.bCloseAfterStart = IsChecked(m_CloseAfterStart);
        options.level = atoi(GetText(m_Level).c_str());
        if (options.goal == Race::Goal_Marathon)
        {
            options.level = atoi(GetText(m_From).c_str());
            options.lastLevel = atoi(GetText(m_To).c_str());
            if (options.level < 1 || options.level > (int)LEVELS_COUNT)
            {
                ShowError("Invalid marathon starting level!");
                return;
            }
            if (options.lastLevel < options.level || options.lastLevel > (int)LEVELS_COUNT)
            {
                ShowError("Invalid marathon ending level!");
                return;
            }
        }
        else if (!GetText(m_Custom).empty())
        {
            CustomLevels::Info level;
            if (!CustomLevels::Find(GetText(m_Custom), level))
            {
                ShowError("Custom level: " + GetText(m_Custom) + ", does not exist!");
                return;
            }
            options.custom = level.name;
            options.checksum = level.checksum;
            options.level = level.baseLevel;
        }
        else if (options.level < 1 || options.level > (int)LEVELS_COUNT)
        {
            ShowError("Level #" + GetText(m_Level) + ", does not exist!");
            return;
        }

        Close();
        Race::Get().Host(options);
        OpenDialog<RaceStartDialog>();
    }

    int m_Name;
    int m_Level;
    int m_MaxPlayers;
    int m_ChooseCustom;
    int m_Custom;
    int m_Treasure;
    int m_Time;
    int m_Marathon;
    int m_From;
    int m_To;
    int m_CloseAfterStart;
    int m_NoCurses;
    int m_Ok;
};

//=================================================================================================
// Le gare aperte
//=================================================================================================

class RaceSessionsDialog : public Dialog
{
public:
    RaceSessionsDialog()
        :
        Dialog(Style_Plain, 200, 120),
        m_RefreshTime(0)
    {
        SetFullScreenImage(BACKGROUND);
        AddTitle("Available Sessions:", 7, 7, 186, 10);
        m_List = AddList(7, 21, 186, 42);
        static const struct { const char* m_pText; int m_X, m_Y, m_Width, m_ValueX, m_ValueWidth; } VALUES[] =
        {
            { "Creator:", 7, 65, 28, 38, 40 }, { "Goal:", 80, 65, 27, 110, 83 }, { "Level:", 7, 75, 28, 38, 40 },
            { "Custom:", 77, 75, 30, 110, 83 }, { "Curses:", 7, 85, 28, 38, 40 }, { "Players:", 77, 85, 30, 110, 83 }
        };
        for (int i = 0; i < 6; i++)
        {
            AddLabel(VALUES[i].m_pText, VALUES[i].m_X, VALUES[i].m_Y, VALUES[i].m_Width, Align_Right);
            m_Values[i] = AddLabel("", VALUES[i].m_ValueX, VALUES[i].m_Y, VALUES[i].m_ValueWidth);
        }
        m_Create = AddButton("Create", 13, 99, 50, 14);
        m_Join = AddButton("Join", 75, 99, 50, 14);
        m_Cancel = AddButton("Cancel", 137, 99, 50, 14);
        SetDefaultButton(m_Join);
        SetCancelButton(m_Cancel);
        SetFocus(m_List);
        Race::Get().RefreshSessions();
        ShowSessions();
    }

private:
    void ShowSessions()
    {
        const std::string selected = GetSelected(m_List) < (int)m_Sessions.size() ? m_Sessions[GetSelected(m_List)].channel : "";
        m_Sessions = Race::Get().GetSessions();
        std::vector<std::string> names;
        int index = 0;
        for (size_t i = 0; i < m_Sessions.size(); i++)
        {
            names.push_back(m_Sessions[i].options.name);
            if (m_Sessions[i].channel == selected)
            {
                index = (int)i;
            }
        }
        if (names != m_ShownNames)
        {
            m_ShownNames = names;
            SetItems(m_List, names, index);
        }
        OnChanged(m_List);
    }

    virtual void OnChanged(int id) override
    {
        const int selected = GetSelected(m_List);
        const bool bValid = selected >= 0 && selected < (int)m_Sessions.size();
        const Race::Session session = bValid ? m_Sessions[selected] : Race::Session();
        const Race::Options& options = session.options;
        const bool bClosed = session.bStarted && options.bCloseAfterStart;
        SetEnabled(m_Join, bValid && !bClosed && session.players < options.maxPlayers);
        SetText(m_Values[0], session.creator);
        SetText(m_Values[1], bValid ? DescribeGoal(options) : "");
        SetText(m_Values[2], bValid ? ToStr(options.level) : "");
        SetText(m_Values[3], bValid ? (options.custom.empty() ? "None" : options.custom) : "");
        SetText(m_Values[4], bValid ? (options.bCurses ? "Yes" : "No") : "");
        SetText(m_Values[5], bValid ? ToStr(session.players) + " of " + ToStr(options.maxPlayers) + (session.bStarted ? ", started" : "") : "");
    }

    virtual void OnUpdate(uint32 msDiff) override
    {
        if (Race::Get().GetState() == Race::State_Offline)
        {
            Close();
            return;
        }
        // L'elenco si aggiorna da solo, senza disturbare troppo la stanza
        m_RefreshTime += msDiff;
        if (m_RefreshTime > REFRESH_PERIOD)
        {
            m_RefreshTime = 0;
            Race::Get().RefreshSessions();
        }
        ShowSessions();
    }

    virtual void OnPressed(int id) override
    {
        if (id == m_Create)
        {
            Close();
            OpenDialog<RaceCreateDialog>();
        }
        else if (id == m_Join)
        {
            Close();
            Race::Get().Join(m_Sessions[GetSelected(m_List)]);
            OpenDialog<RaceStartDialog>();
        }
        else
        {
            Close();
        }
    }

    int m_List;
    int m_Values[6];
    int m_Create;
    int m_Join;
    int m_Cancel;
    uint32 m_RefreshTime;
    std::vector<Race::Session> m_Sessions;
    std::vector<std::string> m_ShownNames;
};

//=================================================================================================
// Creare o entrare
//=================================================================================================

class RaceTypeDialog : public Dialog
{
public:
    RaceTypeDialog()
        :
        Dialog(Style_Plain, 180, 110)
    {
        SetFullScreenImage(BACKGROUND);
        AddTitle("Select Session Type", 7, 7, 166, 10);
        m_Host = AddButton("Host a New Session", 40, 38, 100, 14);
        m_Join = AddButton("Join an Existing Session", 40, 57, 100, 14);
        m_Cancel = AddButton("Cancel", 65, 89, 50, 14);
        SetDefaultButton(m_Host);
        SetCancelButton(m_Cancel);
        SetFocus(m_Host);
    }

private:
    virtual void OnUpdate(uint32 msDiff) override
    {
        if (Race::Get().GetState() == Race::State_Offline)
        {
            Close();
        }
    }

    virtual void OnPressed(int id) override
    {
        // Resta aperta sotto le altre: annullando una gara si torna qui
        if (id == m_Host)
        {
            OpenDialog<RaceCreateDialog>();
        }
        else if (id == m_Join)
        {
            OpenDialog<RaceSessionsDialog>();
        }
        else
        {
            Close();
            Race::Get().Disconnect();
        }
    }

    int m_Host;
    int m_Join;
    int m_Cancel;
};

//=================================================================================================
// Collegamento al server
//=================================================================================================

class RaceConnectingDialog : public Dialog
{
public:
    RaceConnectingDialog()
        :
        Dialog(Style_Plain, 180, 70)
    {
        SetFullScreenImage(BACKGROUND);
        AddTitle("Level Racing", 7, 7, 166, 10);
        AddLabel("Connecting to " + Race::Get().GetSettings().server + "...", 7, 28, 166, Align_Center);
        SetCancelButton(AddButton("Cancel", 65, 49, 50, 14));
    }

private:
    virtual void OnUpdate(uint32 msDiff) override
    {
        const Race::State state = Race::Get().GetState();
        if (state != Race::State_Connecting)
        {
            Close();
            if (state != Race::State_Offline)
            {
                OpenDialog<RaceTypeDialog>();
            }
        }
    }

    virtual void OnPressed(int id) override
    {
        Close();
        Race::Get().Disconnect();
    }
};

class RaceConnectDialog : public Dialog
{
public:
    RaceConnectDialog()
        :
        Dialog(Style_Plain, 200, 110)
    {
        SetFullScreenImage(BACKGROUND);
        const Race::Settings& settings = Race::Get().GetSettings();
        AddTitle("Level Racing", 7, 7, 186, 10);
        AddLabel("Player:", 7, 27, 52, Align_Right);
        AddLabel(Players::GetCurrent().name, 63, 27, 130);
        AddLabel("IRC Server:", 7, 42, 52, Align_Right);
        m_Server = AddEdit(settings.server, 63, 40, 130, 12, 80);
        AddLabel("Room:", 7, 58, 52, Align_Right);
        m_Room = AddEdit(settings.room, 63, 56, 130, 12, 40);
        m_Ok = AddButton("Connect", 42, 89, 50, 14);
        const int cancel = AddButton("Cancel", 108, 89, 50, 14);
        SetDefaultButton(m_Ok);
        SetCancelButton(cancel);
        SetFocus(m_Ok);
    }

private:
    virtual void OnPressed(int id) override
    {
        if (id != m_Ok)
        {
            Close();
            return;
        }
        if (GetText(m_Server).empty() || GetText(m_Room).empty())
        {
            return;
        }
        Race& race = Race::Get();
        race.GetSettings().server = GetText(m_Server);
        race.GetSettings().room = GetText(m_Room);
        race.SaveSettings();
        Close();
        race.Connect(GetText(m_Server), GetText(m_Room));
        OpenDialog<RaceConnectingDialog>();
    }

    int m_Server;
    int m_Room;
    int m_Ok;
};

//=================================================================================================
// Risultati
//=================================================================================================

class RaceStatsDialog : public Dialog
{
public:
    RaceStatsDialog()
        :
        Dialog(Style_Plain, 200, 140)
    {
        SetFullScreenImage(STATS_BACKGROUND);
        AddTitle("Level Racing Results", 7, 4, 186, 10);
        const bool bTime = Race::Get().GetOptions().goal == Race::Goal_Time;
        AddLabel("Rank", 7, 19, 20);
        AddLabel("Name", 32, 19, 90);
        AddLabel(bTime ? "Time" : "Treasure", 128, 19, 65);
        for (int i = 0; i < ROWS; i++)
        {
            m_Ranks[i] = AddLabel("", 7, 31 + i * 10, 20);
            m_Names[i] = AddLabel("", 32, 31 + i * 10, 90);
            m_Values[i] = AddLabel("", 128, 31 + i * 10, 65);
        }
        m_Status = AddLabel("", 7, 107, 186, Align_Center);
        const int ok = AddButton("OK", 75, 122, 50, 14);
        SetDefaultButton(ok);
        SetCancelButton(ok);
        OnUpdate(0);
    }

private:
    static const int ROWS = 7;

    virtual void OnUpdate(uint32 msDiff) override
    {
        Race& race = Race::Get();
        if (race.GetState() != Race::State_Results)
        {
            return;
        }
        const std::vector<Race::Racer> results = race.GetResults(true);
        const bool bTime = race.GetOptions().goal == Race::Goal_Time;
        size_t finished = 0;
        for (size_t i = 0; i < results.size() || i < ROWS; i++)
        {
            const bool bValid = i < results.size();
            finished += bValid && results[i].bFinished ? 1 : 0;
            if (i >= ROWS)
            {
                continue;
            }
            std::string value;
            if (bValid && bTime && results[i].bFinished)
            {
                const uint32 time = results[i].time;
                char text[32];
                snprintf(text, sizeof(text), "%02u:%02u:%02u.%u", time / 3600000, time / 60000 % 60, time / 1000 % 60, time / 100 % 10);
                value = text;
            }
            else if (bValid && !bTime)
            {
                value = ToStr(results[i].score);
            }
            SetText(m_Ranks[i], bValid && (!bTime || results[i].bFinished) ? ToStr(i + 1) : "");
            SetText(m_Names[i], bValid ? results[i].name : "");
            SetText(m_Values[i], value);
        }
        SetText(m_Status, finished == results.size() ? "All Racers Have Finished!" :
            ToStr(finished) + " of " + ToStr(results.size()) + " Racers Have Finished!");
    }

    virtual void OnPressed(int id) override
    {
        Close();
        // Si resta collegati, pronti per un'altra gara
        Race::Get().Leave();
        if (Race::Get().GetState() == Race::State_Lobby)
        {
            OpenDialog<RaceTypeDialog>();
        }
    }

    int m_Ranks[ROWS];
    int m_Names[ROWS];
    int m_Values[ROWS];
    int m_Status;
};

//=================================================================================================
// Frasi pronte da F2 a F8
//=================================================================================================

class MacrosDialog : public Dialog
{
public:
    MacrosDialog()
        :
        Dialog(Style_Stone, 175, 150)
    {
        AddTitle("Chat Macros", 7, 7, 161, 10);
        static const int ROWS[] = { 28, 42, 56, 69, 84, 98, 112 };
        for (int i = 0; i < 7; i++)
        {
            AddLabel("F" + ToStr(i + 2) + ":", 4, ROWS[i], 13);
            m_Macros[i] = AddEdit(Race::Get().GetSettings().macros[i], 18, 26 + 14 * i, 150, 12, 55);
        }
        m_Ok = AddButton("OK", 29, 129, 50, 14);
        const int cancel = AddButton("Cancel", 95, 129, 50, 14);
        SetDefaultButton(m_Ok);
        SetCancelButton(cancel);
        SetFocus(m_Macros[0]);
    }

private:
    virtual void OnPressed(int id) override
    {
        Close();
        if (id == m_Ok)
        {
            for (int i = 0; i < 7; i++)
            {
                Race::Get().GetSettings().macros[i] = GetText(m_Macros[i]);
            }
            Race::Get().SaveSettings();
        }
    }

    int m_Macros[7];
    int m_Ok;
};

//=================================================================================================

namespace RaceDialogs
{
    static bool s_bResultsShown = false;
    static std::string s_Error;

    bool Open(const std::string& name)
    {
        if (name == "LevelRacing")
        {
            // Se si e' gia' collegati non si ricomincia da capo
            if (Race::Get().GetState() == Race::State_Lobby)
            {
                OpenDialog<RaceTypeDialog>();
            }
            else
            {
                OpenDialog<RaceConnectDialog>();
            }
            return true;
        }
        if (name == "EditMacros")
        {
            OpenDialog<MacrosDialog>();
            return true;
        }
        return false;
    }

    static void ReadError()
    {
        const std::string error = Race::Get().TakeError();
        if (!error.empty())
        {
            s_Error = error;
        }
    }

    bool IsWaitingToShow()
    {
        ReadError();
        return !s_Error.empty() || (Race::Get().GetState() == Race::State_Results && !s_bResultsShown);
    }

    void Update()
    {
        const bool bResults = Race::Get().GetState() == Race::State_Results;
        if (bResults && !s_bResultsShown)
        {
            DialogStack::Get().CloseAll();
            OpenDialog<RaceStatsDialog>();
        }
        s_bResultsShown = bResults;

        ReadError();
        if (!s_Error.empty())
        {
            ShowError(s_Error);
            s_Error.clear();
        }
    }
}
