#include "GameDialogs.h"

#include "../Language/Language.h"
#include "Dialogs.h"
#include "RaceDialogs.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../GameApp/CustomLevels.h"
#include "../GameApp/GameSaves.h"
#include "../GameApp/Players.h"

//=================================================================================================
// Finestra dei livelli aggiunti
//=================================================================================================

class CustomLevelDialog : public Dialog
{
public:
    CustomLevelDialog(std::function<void(const CustomLevels::Info&)> onChosen)
        :
        Dialog(Style_Stone, 177, 157),
        m_OnChosen(onChosen),
        m_Levels(CustomLevels::GetAll())
    {
        AddTitle(Tr("Load Custom Level"), 7, 7, 163, 10);
        m_List = AddList(7, 23, 163, 61);
        static const char* const LABELS[] = { "Name:", "Author:", "Base Level:", "Creation:" };
        static const int ROWS[] = { 89, 101, 113, 124 };
        for (int i = 0; i < 4; i++)
        {
            AddLabel(Tr(LABELS[i]), 7, ROWS[i], 50, Align_Right);
            m_Values[i] = AddLabel("", 60, ROWS[i], 103);
        }
        m_Ok = AddButton(Tr("OK"), 12, 137, 44, 14);
        const int cancel = AddButton(Tr("Cancel"), 124, 137, 44, 14);
        SetDefaultButton(m_Ok);
        SetCancelButton(cancel);

        std::vector<std::string> names;
        for (const CustomLevels::Info& level : m_Levels)
        {
            names.push_back(level.name);
        }
        SetItems(m_List, names, 0);
        SetEnabled(m_Ok, !m_Levels.empty());
        OnChanged(m_List);
        if (m_Levels.empty())
        {
            SetText(m_Values[0], Tr("Put .WWD files in CUSTOM"));
        }
    }

private:
    virtual void OnChanged(int id) override
    {
        if (m_Levels.empty())
        {
            return;
        }
        const CustomLevels::Info& level = m_Levels[GetSelected(m_List)];
        SetText(m_Values[0], level.name);
        SetText(m_Values[1], level.author);
        SetText(m_Values[2], ToStr(level.baseLevel));
        SetText(m_Values[3], level.created);
    }

    virtual void OnPressed(int id) override
    {
        Close();
        if (id == m_Ok)
        {
            m_OnChosen(m_Levels[GetSelected(m_List)]);
        }
    }

    std::function<void(const CustomLevels::Info&)> m_OnChosen;
    std::vector<CustomLevels::Info> m_Levels;
    int m_List;
    int m_Values[4];
    int m_Ok;
};

//=================================================================================================
// Finestra dei giocatori
//=================================================================================================

class NewPlayerDialog : public Dialog
{
public:
    NewPlayerDialog(std::function<void()> onAdded)
        :
        Dialog(Style_Stone, 180, 109),
        m_OnAdded(onAdded)
    {
        AddTitle(Tr("New Player"), 7, 7, 166, 10);
        AddLabel(Tr("Name:"), 7, 28, 32, Align_Right);
        AddLabel(Tr("Location:"), 8, 44, 32, Align_Right);
        AddLabel(Tr("Email:"), 8, 59, 32, Align_Right);
        m_Name = AddEdit("", 42, 26, 120, 14, 20);
        m_Location = AddEdit("", 42, 42, 120, 14, 40);
        m_Email = AddEdit("", 42, 57, 120, 14, 40);
        m_Ok = AddButton(Tr("OK"), 32, 88, 50, 14);
        const int cancel = AddButton(Tr("Cancel"), 98, 88, 50, 14);
        SetDefaultButton(m_Ok);
        SetCancelButton(cancel);
        SetFocus(m_Name);
    }

private:
    virtual void OnPressed(int id) override
    {
        if (id != m_Ok)
        {
            Close();
        }
        else if (Players::Add(GetText(m_Name), GetText(m_Location), GetText(m_Email)))
        {
            Close();
            m_OnAdded();
        }
        else
        {
            // Senza nome, o con un nome gia' preso, si resta qui
            SetFocus(m_Name);
        }
    }

    std::function<void()> m_OnAdded;
    int m_Name;
    int m_Location;
    int m_Email;
    int m_Ok;
};

// La finestra per aggiungere, togliere e scegliere i giocatori
class EditPlayersDialog : public Dialog
{
public:
    EditPlayersDialog()
        :
        Dialog(Style_Stone, 200, 228)
    {
        m_Title = AddTitle("", 7, 7, 186, 10);

        AddGroup(Tr("Players"), 7, 20, 76, 123);
        m_List = AddList(17, 31, 57, 53);
        m_Remove = AddButton(Tr("Remove"), 20, 93, 50, 14);
        m_New = AddButton(Tr("New"), 20, 112, 50, 14);

        m_Stats = AddGroup("", 90, 20, 103, 123);
        AddLabel(Tr("Saved:"), 119, 31, 25, Align_Right);
        AddLabel(Tr("High Score:"), 107, 43, 37, Align_Right);
        m_Saved = AddLabel("", 148, 31, 40);
        m_LevelScore = AddLabel("", 148, 43, 40);

        static const char* const FOLDER = "/STATES/DIALOGS/IMAGES/EDITPLAYERS/";
        auto frames = [](const char* pFolder, const std::vector<const char*>& files, const std::vector<std::pair<int, int> >& steps)
        {
            IconFrames result;
            for (const std::pair<int, int>& step : steps)
            {
                result.push_back(std::make_pair(std::string(FOLDER) + pFolder + "/" + files[step.first - 1] + ".PID", step.second));
            }
            return result;
        };
        // Le animazioni: quale immagine e per quanto
        AddIcon(frames("TREASURECHEST",
            { "CHEST001", "CHEST002", "CHEST003", "CHEST004", "CHEST005", "CHEST006", "CHEST007", "CHEST008", "CHEST009", "CHEST010", "CHEST011", "CHEST012" },
            { {1, 1100}, {2, 200}, {3, 100}, {4, 100}, {5, 100}, {5, 1250}, {6, 100}, {7, 100}, {8, 100}, {9, 100}, {10, 100}, {11, 100}, {12, 100} }), 96, 66);
        AddIcon(frames("LIVESHEAD",
            { "CLAWLIVES1", "CLAWBROWS2", "CLAWMOUTH3", "CLAWWINK4", "CLAWBROWSWINK5", "CLAWWINKMOUTH6", "CLAWBROWSMOUTH7", "CLAWBROWSMOUTHWINK8" },
            { {1, 2500}, {2, 700}, {1, 1500}, {3, 650}, {1, 2000}, {4, 550}, {1, 1500}, {5, 1000}, {1, 3000}, {6, 750}, {1, 1750}, {7, 1000}, {1, 1500},
              {8, 750}, {1, 3000}, {6, 1250}, {1, 2250}, {3, 1500}, {1, 1500}, {5, 650}, {1, 1800}, {4, 600}, {1, 2500}, {2, 750}, {1, 1500}, {7, 1250} }), 96, 81);
        AddIcon(frames("HEALTHHEART", { "HEART1", "HEART2", "HEART3" }, { {1, 200}, {2, 200}, {3, 200} }), 95, 96);
        AddIcon(frames("PISTOL", { "PISTOL1", "PISTOL2", "PISTOL3", "PISTOL4", "PISTOL5", "PISTOL6" },
            { {1, 1650}, {2, 150}, {3, 150}, {4, 150}, {5, 150}, {6, 150} }), 152, 66);
        AddIcon(frames("MAGIC", { "MAGICCLAW1", "MAGICCLAW2", "MAGICCLAW3", "MAGICCLAW4" },
            { {1, 1500}, {4, 125}, {3, 125}, {2, 500}, {3, 125}, {4, 125} }), 153, 82);
        AddIcon(frames("DYNAMITE", { "DYNAMITE1", "DYNAMITE2", "DYNAMITE3", "DYNAMITE4" }, { {2, 75}, {3, 75}, {4, 75} }), 152, 95);

        static const struct { const char* m_pSign; int m_SignX; int m_ValueX; int m_Y; } VALUES[] =
        {
            { ":", 100, 118, 60 }, { "x", 103, 118, 75 }, { "x", 102, 118, 90 },
            { "x", 147, 175, 60 }, { "x", 147, 175, 75 }, { "x", 147, 175, 90 }
        };
        for (int i = 0; i < 6; i++)
        {
            const int signWidth = VALUES[i].m_ValueX - 3 - VALUES[i].m_SignX;
            AddLabel(VALUES[i].m_pSign, VALUES[i].m_SignX, VALUES[i].m_Y, signWidth, Align_Right);
            m_Values[i] = AddLabel("", VALUES[i].m_ValueX, VALUES[i].m_Y, 33);
        }

        std::vector<std::string> levels;
        for (uint32 level = 1; level <= LEVELS_COUNT; level++)
        {
            levels.push_back(Tr("Level ") + ToStr(level));
        }
        m_Level = AddCombo(levels, 102, 110, 79);
        m_Point = AddCombo({ Tr("Start"), Tr("Save Point 1"), Tr("Save Point 2") }, 102, 123, 79);

        AddGroup(Tr("Current Player"), 8, 148, 186, 52);
        static const char* const LABELS[] = { "Name:", "Location:", "Email:", "Overall High Score:" };
        for (int i = 0; i < 4; i++)
        {
            AddLabel(Tr(LABELS[i]), 14, 156 + i * 10, 68, Align_Right);
            m_Info[i] = AddLabel("", 85, 156 + i * 10, 103);
        }

        m_Ok = AddButton(Tr("OK"), 72, 207, 50, 14);
        SetDefaultButton(m_Ok);
        SetCancelButton(m_Ok);
        ShowPlayers();
    }

private:
    void ShowPlayers()
    {
        std::vector<std::string> names;
        for (const Players::Info& player : Players::GetAll())
        {
            names.push_back(player.name);
        }
        SetItems(m_List, names, Players::GetCurrentIndex());
        ShowCurrent();
    }

    void ShowCurrent()
    {
        const Players::Info& player = Players::GetCurrent();
        SetText(m_Title, Tr("Info for ") + player.name);
        SetText(m_Info[0], player.name);
        SetText(m_Info[1], player.location);
        SetText(m_Info[2], player.email);
        SetText(m_Info[3], ToStr(g_pApp->GetGameLogic()->GetGameSaveMgr()->GetHighScore(0)));
        SetEnabled(m_Remove, player.name != Players::DEFAULT_NAME);
        ShowStats();
    }

    void ShowStats()
    {
        shared_ptr<GameSaveMgr> pSaves = g_pApp->GetGameLogic()->GetGameSaveMgr();
        const int level = GetSelected(m_Level) + 1;
        const int point = GetSelected(m_Point);
        SetText(m_Stats, Tr("Level ") + ToStr(level) + Tr(" Stats"));
        SetText(m_LevelScore, ToStr(pSaves->GetHighScore(level)));

        // L'inizio del gioco non e' un salvataggio
        const CheckpointSave* pSave = level == 1 && point == 0 ? NULL : pSaves->GetCheckpointSave(level, point);
        SetText(m_Saved, pSave != NULL ? Tr("Yes") : Tr("No"));
        const uint32 values[] = { pSave ? pSave->score : 0, pSave ? pSave->lives : 0, pSave ? pSave->health : 0,
            pSave ? pSave->bulletCount : 0, pSave ? pSave->magicCount : 0, pSave ? pSave->dynamiteCount : 0 };
        for (int i = 0; i < 6; i++)
        {
            SetText(m_Values[i], pSave != NULL ? ToStr(values[i]) : "N/A");
        }
    }

    virtual void OnChanged(int id) override
    {
        if (id == m_List)
        {
            // Chi e' scelto nell'elenco e' chi gioca
            Players::Select(GetSelected(m_List));
            ShowCurrent();
        }
        else
        {
            ShowStats();
        }
    }

    virtual void OnPressed(int id) override
    {
        if (id == m_Ok)
        {
            Close();
        }
        else if (id == m_New)
        {
            DialogStack::Get().Open(shared_ptr<Dialog>(new NewPlayerDialog([this]() { ShowPlayers(); })));
        }
        else if (id == m_Remove)
        {
            DialogStack::Get().Open(shared_ptr<Dialog>(new QuestionDialog(Tr("Remove Player"),
                Tr("Remove ") + Players::GetCurrent().name + Tr("?  Are you sure?"), [this]()
            {
                Players::Remove(Players::GetCurrentIndex());
                ShowPlayers();
            })));
        }
    }

    int m_Title;
    int m_List;
    int m_Remove;
    int m_New;
    int m_Stats;
    int m_Saved;
    int m_LevelScore;
    int m_Values[6];
    int m_Level;
    int m_Point;
    int m_Info[4];
    int m_Ok;
};

//=================================================================================================

namespace GameDialogs
{
    void ChooseCustomLevel(std::function<void(const CustomLevels::Info&)> onChosen)
    {
        DialogStack::Get().Open(shared_ptr<Dialog>(new CustomLevelDialog(onChosen)));
    }

    void Open(const std::string& name)
    {
        shared_ptr<Dialog> pDialog;
        if (name == "CustomLevel")
        {
            ChooseCustomLevel([](const CustomLevels::Info& level) { CustomLevels::Start(level); });
            return;
        }
        else if (name == "EditPlayers")
        {
            pDialog.reset(new EditPlayersDialog());
        }
        else if (RaceDialogs::Open(name))
        {
            return;
        }

        if (pDialog)
        {
            DialogStack::Get().Open(pDialog);
        }
        else
        {
            LOG_ERROR("Finestra sconosciuta: " + name);
        }
    }
}
