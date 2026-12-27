#include "Players.h"

#include <algorithm>
#include <cstdio>

#include "BaseGameApp.h"
#include "BaseGameLogic.h"
#include "GameSaves.h"
#include "TestPlayer.h"

namespace Players
{
    const char* const DEFAULT_NAME = "Player";

    static const char* const PLAYERS_FILE = "PLAYERS.XML";

    static std::vector<Info> s_Players;
    static int s_Current = 0;

    static std::string GetPath(const std::string& file)
    {
        return g_pApp->GetGameConfig()->userDirectory + file;
    }

    static bool HasSaves()
    {
        return IS_SAVE_SUPPORTED && !g_pApp->GetGlobalOptions()->loadAllLevelSaves;
    }

    static void Sort()
    {
        const std::string current = s_Players[s_Current].name;
        std::sort(s_Players.begin(), s_Players.end(), [](const Info& a, const Info& b)
        {
            return SDL_strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
        });
        for (size_t i = 0; i < s_Players.size(); i++)
        {
            if (s_Players[i].name == current)
            {
                s_Current = (int)i;
            }
        }
    }

    static void LoadList()
    {
        Info first;
        first.name = DEFAULT_NAME;
        first.savesFile = g_pApp->GetGameConfig()->savesFile;
        s_Players.assign(1, first);
        s_Current = 0;

        TiXmlDocument document(GetPath(PLAYERS_FILE).c_str());
        if (!document.LoadFile() || document.RootElement() == NULL)
        {
            return;
        }

        std::string current;
        ParseValueFromXmlElem(&current, document.RootElement()->FirstChildElement("Current"));
        for (TiXmlElement* pElem = document.RootElement()->FirstChildElement("Player"); pElem != NULL;
            pElem = pElem->NextSiblingElement("Player"))
        {
            Info player;
            ParseValueFromXmlElem(&player.name, pElem->FirstChildElement("Name"));
            ParseValueFromXmlElem(&player.location, pElem->FirstChildElement("Location"));
            ParseValueFromXmlElem(&player.email, pElem->FirstChildElement("Email"));
            ParseValueFromXmlElem(&player.savesFile, pElem->FirstChildElement("SavesFile"));
            if (player.name.empty() || player.savesFile.empty() || player.name == DEFAULT_NAME)
            {
                continue;
            }
            s_Players.push_back(player);
            if (player.name == current)
            {
                s_Current = (int)s_Players.size() - 1;
            }
        }
        Sort();
    }

    static void AddText(TiXmlElement* pParent, const char* pName, const std::string& text)
    {
        TiXmlElement* pElem = new TiXmlElement(pName);
        // Un elemento senza testo non si rileggerebbe
        if (!text.empty())
        {
            pElem->LinkEndChild(new TiXmlText(text.c_str()));
            pParent->LinkEndChild(pElem);
        }
        else
        {
            delete pElem;
        }
    }

    static void SaveList()
    {
        TiXmlDocument document;
        TiXmlElement* pRoot = new TiXmlElement("Players");
        document.LinkEndChild(pRoot);
        AddText(pRoot, "Current", GetCurrent().name);
        for (const Info& player : s_Players)
        {
            if (player.name == DEFAULT_NAME)
            {
                continue;
            }
            TiXmlElement* pElem = new TiXmlElement("Player");
            AddText(pElem, "Name", player.name);
            AddText(pElem, "Location", player.location);
            AddText(pElem, "Email", player.email);
            AddText(pElem, "SavesFile", player.savesFile);
            pRoot->LinkEndChild(pElem);
        }
        document.SaveFile(GetPath(PLAYERS_FILE).c_str());
    }

    static bool LoadProgress()
    {
        shared_ptr<GameSaveMgr> pSaves(new GameSaveMgr());
        g_pApp->GetGameLogic()->SetGameSaveMgr(pSaves);
        if (!HasSaves())
        {
            return pSaves->Initialize(NULL);
        }

        const std::string path = GetPath(GetCurrent().savesFile);
        TiXmlDocument document(path.c_str());
        if (!document.LoadFile())
        {
            if (GetCurrent().name != DEFAULT_NAME)
            {
                // Un giocatore nuovo comincia dal primo livello
                pSaves->InitializeNewPlayer();
                return true;
            }
            /* Un file dei salvataggi troncato (corrente mancata o chiusura improvvisa)
             * non deve bloccare il gioco: si rifanno i salvataggi di partenza.
             * Quello che c'era dentro e' comunque perso. */
            LOG_ERROR("Error while loading " + path + ": " + std::string(document.ErrorDesc()) + " - rebuilding default saves");
            pSaves->InitializeWithAllLevels();
            return true;
        }
        return pSaves->Initialize(document.RootElement());
    }

    bool Initialize()
    {
        LoadList();
        return LoadProgress();
    }

    const std::vector<Info>& GetAll()
    {
        return s_Players;
    }

    const Info& GetCurrent()
    {
        if (s_Players.empty())
        {
            LoadList();
        }
        return s_Players[s_Current];
    }

    int GetCurrentIndex()
    {
        return s_Current;
    }

    void Select(int index)
    {
        if (index < 0 || index >= (int)s_Players.size() || index == s_Current)
        {
            return;
        }
        s_Current = index;
        SaveList();
        LoadProgress();
    }

    bool Add(const std::string& name, const std::string& location, const std::string& email)
    {
        if (name.find_first_not_of(' ') == std::string::npos)
        {
            return false;
        }
        for (const Info& player : s_Players)
        {
            if (SDL_strcasecmp(player.name.c_str(), name.c_str()) == 0)
            {
                return false;
            }
        }

        Info player;
        player.name = name;
        player.location = location;
        player.email = email;
        // Il primo nome di file libero
        for (int number = 2; player.savesFile.empty(); number++)
        {
            const std::string file = "SAVES_" + ToStr(number) + ".XML";
            const bool bTaken = std::any_of(s_Players.begin(), s_Players.end(),
                [&file](const Info& other) { return other.savesFile == file; });
            if (!bTaken)
            {
                player.savesFile = file;
            }
        }
        // Se era rimasto un file di un giocatore tolto non deve ereditarlo
        std::remove(GetPath(player.savesFile).c_str());

        s_Players.push_back(player);
        s_Current = (int)s_Players.size() - 1;
        Sort();
        SaveList();
        LoadProgress();
        SaveProgress();
        return true;
    }

    void Remove(int index)
    {
        if (index < 0 || index >= (int)s_Players.size() || s_Players[index].name == DEFAULT_NAME)
        {
            return;
        }
        std::remove(GetPath(s_Players[index].savesFile).c_str());
        s_Players.erase(s_Players.begin() + index);
        s_Current = 0;
        for (size_t i = 0; i < s_Players.size(); i++)
        {
            if (s_Players[i].name == DEFAULT_NAME)
            {
                s_Current = (int)i;
            }
        }
        SaveList();
        LoadProgress();
    }

    void SaveProgress()
    {
        // Mai durante le prove: il giocatore automatico rovinerebbe le partite salvate
        if (!HasSaves() || TestPlayer::Get().IsActive())
        {
            return;
        }
        TiXmlDocument document;
        document.LinkEndChild(g_pApp->GetGameLogic()->GetGameSaveMgr()->ToXml());
        document.SaveFile(GetPath(GetCurrent().savesFile).c_str());
    }
}
