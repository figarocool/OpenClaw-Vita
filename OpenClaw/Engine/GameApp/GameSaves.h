#ifndef __GAME_SAVES_H__
#define __GAME_SAVES_H__

#include "../SharedDefines.h"
#include "BaseGameApp.h"

#ifdef __EMSCRIPTEN__
#define IS_SAVE_SUPPORTED false
#else
#define IS_SAVE_SUPPORTED true
#endif

// Si potrebbe dividere in classi, ma funziona e non c'e' fretta

const uint32 LEVELS_COUNT = 14;

// TODO: andrebbe letto da un file
Point GetSpawnPosition(uint32 levelNumber, uint32 checkpointNumber);

// Salvataggio a una bandiera: punti, salute, vite, munizioni
struct CheckpointSave
{
    CheckpointSave()
    {
        checkpointIdx = 0;
        score = 0;
        health = 0;
        lives = 0;
        bulletCount = 0;
        magicCount = 0;
        dynamiteCount = 0;
    }

    TiXmlElement* ToXml()
    {
        TiXmlElement* pCheckpointXml = new TiXmlElement("Checkpoint");
        XML_ADD_TEXT_ELEMENT("CheckpointNumber", ToStr(checkpointIdx).c_str(), pCheckpointXml);
        XML_ADD_TEXT_ELEMENT("Score", ToStr(score).c_str(), pCheckpointXml);
        XML_ADD_TEXT_ELEMENT("Health", ToStr(health).c_str(), pCheckpointXml);
        XML_ADD_TEXT_ELEMENT("Lives", ToStr(lives).c_str(), pCheckpointXml);
        XML_ADD_TEXT_ELEMENT("BulletCount", ToStr(bulletCount).c_str(), pCheckpointXml);
        XML_ADD_TEXT_ELEMENT("MagicCount", ToStr(magicCount).c_str(), pCheckpointXml);
        XML_ADD_TEXT_ELEMENT("DynamiteCount", ToStr(dynamiteCount).c_str(), pCheckpointXml);

        return pCheckpointXml;
    }

    void LoadFromXml(TiXmlElement* pCheckpointXml)
    {
        assert(pCheckpointXml);

        if (TiXmlElement* pElem = pCheckpointXml->FirstChildElement("CheckpointNumber"))
        {
            checkpointIdx = std::stoi(pElem->GetText());
        }
        if (TiXmlElement* pElem = pCheckpointXml->FirstChildElement("Score"))
        {
            score = std::stoi(pElem->GetText());
        }
        if (TiXmlElement* pElem = pCheckpointXml->FirstChildElement("Health"))
        {
            health = std::stoi(pElem->GetText());
        }
        if (TiXmlElement* pElem = pCheckpointXml->FirstChildElement("Lives"))
        {
            lives = std::stoi(pElem->GetText());
        }
        if (TiXmlElement* pElem = pCheckpointXml->FirstChildElement("BulletCount"))
        {
            bulletCount = std::stoi(pElem->GetText());
        }
        if (TiXmlElement* pElem = pCheckpointXml->FirstChildElement("MagicCount"))
        {
            magicCount = std::stoi(pElem->GetText());
        }
        if (TiXmlElement* pElem = pCheckpointXml->FirstChildElement("DynamiteCount"))
        {
            dynamiteCount = std::stoi(pElem->GetText());
        }

        assert(checkpointIdx <= 2);
    }

    // 0 - inizio o partita nuova,
    // 1 - primo salvataggio
    // 2 - secondo salvataggio
    uint32 checkpointIdx; 

    uint32 score;
    uint32 health;
    uint32 lives;
    uint32 bulletCount;
    uint32 magicCount;
    uint32 dynamiteCount;
};

// Salvataggi di un livello
struct LevelSave
{
    LevelSave()
    {
        levelNumber = -1; // Non definito
        bFinished = false;
    }

    LevelSave(uint32 levelNumber, std::string levelName)
    {
        this->levelNumber = levelNumber;
        bFinished = false;
        this->levelName = levelName;
    }

    LevelSave(TiXmlElement* pLevelXml)
    {
        levelNumber = -1;
        bFinished = false;
        LoadFromXml(pLevelXml);
    }

    TiXmlElement* ToXml()
    {
        TiXmlElement* pLevelXml = new TiXmlElement("Level");
        XML_ADD_TEXT_ELEMENT("LevelNumber", ToStr(levelNumber).c_str(), pLevelXml);
        XML_ADD_TEXT_ELEMENT("LevelName", levelName.c_str(), pLevelXml);
        if (bFinished)
        {
            XML_ADD_TEXT_ELEMENT("Finished", "true", pLevelXml);
        }
        for (auto saveIter : checkpointMap)
        {
            pLevelXml->LinkEndChild(saveIter.second.ToXml());
        }

        return pLevelXml;
    }

    void LoadFromXml(TiXmlElement* pLevelXml)
    {
        if (TiXmlElement* pElem = pLevelXml->FirstChildElement("LevelNumber"))
        {
            levelNumber = std::stoi(pElem->GetText());
        }

        if (TiXmlElement* pElem = pLevelXml->FirstChildElement("LevelName"))
        {
            levelName = pElem->GetText();
        }

        ParseValueFromXmlElem(&bFinished, pLevelXml->FirstChildElement("Finished"));

        for (TiXmlElement* pCheckpoint = pLevelXml->FirstChildElement("Checkpoint");
            pCheckpoint; pCheckpoint = pCheckpoint->NextSiblingElement("Checkpoint"))
        {
            CheckpointSave save;
            save.LoadFromXml(pCheckpoint);
            checkpointMap[save.checkpointIdx] = save;
        }

        //assert(!levelName.empty());
        if (levelName.empty())
        {
            LOG_WARNING("Leve name is empty ! Level number: " + ToStr(levelNumber));
        }
        LOG(ToStr(levelNumber));
    }

    void AddCheckpointSave(CheckpointSave& checkpointSave)
    {
        checkpointMap[checkpointSave.checkpointIdx] = checkpointSave;
    }

    CheckpointSave* GetLastCheckpointSave()
    {
        assert(!checkpointMap.empty());

        // Con la mappa e' un po' scomodo
        uint32 lastCheckpoint = 0;

        for (auto checkpointIter : checkpointMap)
        {
            if (checkpointIter.second.checkpointIdx > lastCheckpoint)
            {
                lastCheckpoint = checkpointIter.second.checkpointIdx;
            }
        }

        return &checkpointMap[lastCheckpoint];
    }

    // Puo' restituire NULL
    CheckpointSave* GetCheckpointSave(uint32 checkpointNumber)
    {
        auto findIt = checkpointMap.find(checkpointNumber);
        if (findIt == checkpointMap.end())
        {
            return NULL;
        }

        return &(findIt->second);
    }

    uint32 levelNumber;
    std::string levelName;
    bool bFinished;
    std::map<uint32, CheckpointSave> checkpointMap;
};

typedef std::map<uint32, LevelSave> LevelSaveMap;
// Le partite salvate di un giocatore
class GameSaveMgr
{
public:
    bool Initialize(TiXmlElement* pGameSaveData)
    {
        if (g_pApp->GetGlobalOptions()->loadAllLevelSaves || !IsSaveSupported())
        {
            InitializeWithAllLevels();
            return true;
        }

        if (!pGameSaveData)
        {
            return false;
        }

        for (TiXmlElement* pLevel = pGameSaveData->FirstChildElement("Level");
            pLevel; pLevel = pLevel->NextSiblingElement("Level"))
        {
            LevelSave levelSave(pLevel);
            /* Un file dei salvataggi rovinato o modificato a mano non deve chiudere
             * il gioco: i livelli fuori elenco si saltano. */
            if (levelSave.levelNumber > LEVELS_COUNT)
            {
                LOG_ERROR("Skipping save for out-of-range level: "
                    + ToStr(levelSave.levelNumber));
                continue;
            }

            m_LevelSaveMap[levelSave.levelNumber] = levelSave;
        }

        for (TiXmlElement* pScore = pGameSaveData->FirstChildElement("HighScore"); pScore; pScore = pScore->NextSiblingElement("HighScore"))
        {
            int level = 0;
            int score = 0;
            if (pScore->QueryIntAttribute("level", &level) == TIXML_SUCCESS && ParseValueFromXmlElem(&score, pScore))
            {
                AddHighScore(level, score);
            }
        }

        if (m_LevelSaveMap.empty())
        {
            /* Il file si legge ma non ha livelli validi: come se mancasse,
             * si comincia dal livello 1. */
            LOG_ERROR("No saves were found. There should always be atleast first level.");
            InitializeWithAllLevels();
        }

        return true;
    }

    // Solo l'inizio del primo livello, con quello che si ha all'inizio del gioco
    void InitializeNewPlayer()
    {
        CheckpointSave start;
        start.health = 100;
        start.lives = 2;
        start.bulletCount = 10;
        start.magicCount = 5;
        start.dynamiteCount = 3;

        AddLevelEntry(1, "La Roca");
        AddCheckpointSave(1, start);
    }

    // Il miglior punteggio di un livello. Il livello zero e' il gioco intero
    int GetHighScore(int level) const
    {
        auto findIt = m_HighScores.find(level);
        return findIt == m_HighScores.end() ? 0 : findIt->second;
    }

    void AddHighScore(int level, int score)
    {
        if (score > GetHighScore(level))
        {
            m_HighScores[level] = score;
        }
    }

    void InitializeWithAllLevels()
    {
        int lastLevel = LEVELS_COUNT;

        CheckpointSave fullCheckpoint0;
        fullCheckpoint0.bulletCount = 15;
        fullCheckpoint0.checkpointIdx = 0;
        fullCheckpoint0.dynamiteCount = 10;
        fullCheckpoint0.health = 100;
        fullCheckpoint0.lives = 7;
        fullCheckpoint0.magicCount = 5;
        fullCheckpoint0.score = 0;

        CheckpointSave fullCheckpoint1;
        fullCheckpoint1.bulletCount = 15;
        fullCheckpoint1.checkpointIdx = 1;
        fullCheckpoint1.dynamiteCount = 10;
        fullCheckpoint1.health = 100;
        fullCheckpoint1.lives = 7;
        fullCheckpoint1.magicCount = 5;
        fullCheckpoint1.score = 0;

        CheckpointSave fullCheckpoint2;
        fullCheckpoint2.bulletCount = 15;
        fullCheckpoint2.checkpointIdx = 2;
        fullCheckpoint2.dynamiteCount = 10;
        fullCheckpoint2.health = 100;
        fullCheckpoint2.lives = 7;
        fullCheckpoint2.magicCount = 5;
        fullCheckpoint2.score = 0;

        for (int levelIdx = 1; levelIdx <= lastLevel; levelIdx++)
        {
            LevelSave levelSave;
            switch (levelIdx)
            {
                case 1: levelSave.levelName = "La Roca"; break;
                case 2: levelSave.levelName = "Battlements"; break;
                case 3: levelSave.levelName = "Thief's Forest"; break;
                case 4: levelSave.levelName = "Dark Woods"; break;
                case 5: levelSave.levelName = "Town"; break;
                case 6: levelSave.levelName = "Puerto De Lobo"; break;
                case 7: levelSave.levelName = "Docks"; break;
                case 8: levelSave.levelName = "Shipyards"; break;
                case 9: levelSave.levelName = "Pirate's Cove"; break;
                case 10: levelSave.levelName = "Cliffs"; break;
                case 11: levelSave.levelName = "Caverns"; break;
                case 12: levelSave.levelName = "Undersea Caves"; break;
                case 13: levelSave.levelName = "Tiger Island"; break;
                case 14: levelSave.levelName = "Temple"; break;
                default: assert(false); break;
            }
            levelSave.levelNumber = levelIdx;
            levelSave.bFinished = true;

            levelSave.checkpointMap[0] = fullCheckpoint0;
            levelSave.checkpointMap[1] = fullCheckpoint1;
            levelSave.checkpointMap[2] = fullCheckpoint2;

            m_LevelSaveMap[levelIdx] = levelSave;
        }
    }

    TiXmlElement* ToXml()
    {
        TiXmlElement* pGameSaves = new TiXmlElement("GameSaves");
        for (auto levelSave : m_LevelSaveMap)
        {
            pGameSaves->LinkEndChild(levelSave.second.ToXml());
        }
        for (const auto& highScore : m_HighScores)
        {
            TiXmlElement* pScore = new TiXmlElement("HighScore");
            pScore->SetAttribute("level", highScore.first);
            pScore->LinkEndChild(new TiXmlText(ToStr(highScore.second).c_str()));
            pGameSaves->LinkEndChild(pScore);
        }

        return pGameSaves;
    }

    void AddLevelEntry(uint32 levelNumber, std::string levelName)
    {
        assert(levelNumber <= LEVELS_COUNT);

        m_LevelSaveMap[levelNumber] = LevelSave(levelNumber, levelName);
    }

    void AddCheckpointSave(uint32 levelNumber, CheckpointSave& save)
    {
        assert(levelNumber <= LEVELS_COUNT);

        auto findIt = m_LevelSaveMap.find(levelNumber);
        if (findIt == m_LevelSaveMap.end())
        {
            LOG_ERROR("Creating checkpoint for level save which is unitialized !");
            m_LevelSaveMap[levelNumber] = LevelSave(levelNumber, "Unknown");
        }

        m_LevelSaveMap[levelNumber].checkpointMap[save.checkpointIdx] = save;
    }

    // Puo' restituire NULL
    LevelSave* GetLevelSave(uint32 levelNumber)
    {
        assert(levelNumber <= LEVELS_COUNT);

        auto findIt = m_LevelSaveMap.find(levelNumber);
        if (findIt == m_LevelSaveMap.end())
        {
            return NULL;
        }

        return &(findIt->second);
    }

    bool HasLevelSave(uint32 levelNumber)
    {
        return (GetLevelSave(levelNumber) != NULL);
    }

    // Puo' restituire NULL
    const CheckpointSave* GetCheckpointSave(uint32 levelNumber, uint32 checkpointNumber)
    {
        LevelSave* pLevelSave = GetLevelSave(levelNumber);
        if (pLevelSave == NULL)
        {
            return NULL;
        }
        
        return pLevelSave->GetCheckpointSave(checkpointNumber);
    }

    bool HasCheckpointSave(uint32 levelNumber, uint32 checkpointNumber)
    {
        return (GetCheckpointSave(levelNumber, checkpointNumber) != NULL);
    }

    void SetLevelFinished(uint32 levelNumber)
    {
        LevelSave& save = m_LevelSaveMap[levelNumber];
        save.levelNumber = levelNumber;
        save.bFinished = true;
    }

    // Nei salvataggi di prima il segno non c'era: basta essere arrivati al livello dopo
    bool IsLevelFinished(uint32 levelNumber)
    {
        LevelSave* pLevelSave = GetLevelSave(levelNumber);
        return (pLevelSave != NULL && pLevelSave->bFinished) ||
            (levelNumber < LEVELS_COUNT && HasCheckpointSave(levelNumber + 1, 0));
    }

    bool IsSaveSupported()
    {
        return IS_SAVE_SUPPORTED;
    }

private:
    LevelSaveMap m_LevelSaveMap;
    std::map<int, int> m_HighScores;
};


#endif
