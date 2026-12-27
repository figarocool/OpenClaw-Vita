#include <set>
#include "TestPlayer.h"
#ifdef VITA
#include <malloc.h>
#endif
#include "../Actor/Components/RenderComponent.h"
#include "../Actor/ActorFactory.h"
#include "../UserInterface/HumanView.h"
#include "../UserInterface/Cutscene.h"
#include "../Events/Events.h"
#include "../Resource/Loaders/XmlLoader.h"
#include "../Resource/Loaders/PidLoader.h"
#include "../Resource/Loaders/PalLoader.h"
#include "../Resource/Loaders/WwdLoader.h"
#include "../Resource/Loaders/PcxLoader.h"
#include "../Events/EventMgr.h"
#include "../Graphics2D/Image.h"
#include "../Audio/Audio.h"

#include "../Actor/Components/PositionComponent.h"
#include "../Actor/Components/PickupComponents/PickupComponent.h"
#include "../Actor/Components/LootComponent.h"
#include "../Actor/Components/ControllerComponents/HealthComponent.h"
#include "../Actor/Components/ControllerComponents/ScoreComponent.h"
#include "../Actor/Components/ControllerComponents/LifeComponent.h"
#include "../Actor/Components/ControllerComponents/AmmoComponent.h"
#include "../Actor/Components/ControllableComponent.h"

#include "../Util/Converters.h"
#include "../Util/SpeedLog.h"
#include "../Util/ClawLevelUtil.h"

#include "GameSaves.h"
#include "CustomLevels.h"
#include "BaseGameLogic.h"
#include "GameSaves.h"

#include "../Physics/ClawPhysics.h"

#include <algorithm>
#include <fstream>
//#include <thread>
#include <iostream>

//=================================================================================================
//
// BaseGameLogic implementation
//
//=================================================================================================

BaseGameLogic::BaseGameLogic()
{
    m_Lifetime = 0;
    m_LevelTime = 0;
    m_pProcessMgr = NULL;
    m_LastActorId = 0;
    m_GameState = GameState_Initializing;
    m_HumanPlayersAttached = 0;
    m_AIPlayersAttached = 0;
    m_HumanGamesLoaded = 0;
    m_pActorFactory = NULL;
    m_Proxy = false;
    m_RenderDiagnostics = true;
    m_SelectedLevel = -1;
    m_bRunning = true;

    m_pGameSaveMgr.reset(new GameSaveMgr());

    //RegisterEngineScriptEvents();
    RegisterAllDelegates();
}

BaseGameLogic::~BaseGameLogic()
{
    while (!m_GameViews.empty())
    {
        m_GameViews.pop_front();
    }

    SAFE_DELETE(m_pProcessMgr);
    SAFE_DELETE(m_pActorFactory);

    // Destroy all actors
    for (auto &actorIter : m_ActorMap)
    {
        actorIter.second->Destroy();
    }
    m_ActorMap.clear();
    m_UpdateList.clear();

    RemoveAllDelegates();
}

bool BaseGameLogic::Initialize()
{
    m_pActorFactory = VCreateActorFactory();

    // TODO: Add saves to Emscripten indexed DB
    if (!m_pGameSaveMgr->IsSaveSupported()) {
        return m_pGameSaveMgr->Initialize(nullptr);
    }

    std::string savesFilePath = g_pApp->GetGameConfig()->userDirectory + g_pApp->GetGameConfig()->savesFile;

    TiXmlDocument gameSaves(savesFilePath.c_str());
    gameSaves.LoadFile();
    if (gameSaves.Error())
    {
        /* A saves file truncated by a crash or a power cut must not brick
         * the core: rebuild the default level saves and keep booting. The
         * stored progress is unrecoverable anyway. */
        LOG_ERROR("Error while loading " + savesFilePath
             + ": " + std::string(gameSaves.ErrorDesc())
             + " - rebuilding default saves");
        m_pGameSaveMgr->InitializeWithAllLevels();
        return true;
    }

    if (!m_pGameSaveMgr->Initialize(gameSaves.RootElement()))
    {
        return false;
    }

    return true;
}

std::string BaseGameLogic::GetActorXml(uint32 actorId)
{
    StrongActorPtr pActor = MakeStrongPtr(VGetActor(actorId));
    if (pActor)
    {
        return pActor->ToXML();
    }
    else
    {
        LOG_ERROR("Could not find actor: " + ToStr(actorId));
    }

    return "";
}

bool BaseGameLogic::VEnterMenu(const char* xmlMenuResource)
{
    TiXmlElement* pXmlLevelRoot = XmlResourceLoader::LoadAndReturnRootXmlElement(xmlMenuResource);
    if (pXmlLevelRoot == NULL)
    {
        LOG_ERROR("Could not load menu resource file: " + std::string(xmlMenuResource));
        return false;
    }

    for (auto pGameView : m_GameViews)
    {
        if (pGameView->VGetType() == GameView_Human)
        {
            shared_ptr<HumanView> pHumanView = static_pointer_cast<HumanView>(pGameView);
            if (!pHumanView->EnterMenu(pXmlLevelRoot))
            {
                return false;
            }
        }
    }

    return true;
}

void RenderLoadingScreen(shared_ptr<Image> pBackground, SDL_Rect& renderRect, Point& scale, float progress)
{
    // While we are at it, eat incoming events
    SDL_Event evt;
    while (SDL_PollEvent(&evt))
    {
        g_pApp->OnEvent(evt);
    }

    SDL_Renderer* pRenderer = g_pApp->GetRenderer();
    SDL_RenderClear(pRenderer);

    // Explicit destination rect - a NULL one is not reliably in logical (scaled) coordinates
    // with SDL3/sdl2-compat and would draw the background zoomed in by the render scale
    SDL_RenderCopy(pRenderer, pBackground->GetTexture(), NULL, &renderRect);

    // Progress bar
    int progressFullLength = renderRect.w / 2;
    int progressCurrLength = (int)((progressFullLength * progress) / 100.0f);
    // renderRect is in logical (already scaled) coordinates
    int progressHeight = renderRect.h / 32;
    SDL_Rect totalProgressBarRect = { renderRect.w / 4, (int)(renderRect.h * 0.75), progressFullLength, progressHeight };
    SDL_Rect remainingProgressBarRect = { renderRect.w / 4, (int)(renderRect.h * 0.75), progressCurrLength, progressHeight };

    SDL_Texture* pTotalProgressBar = Util::CreateSDLTextureRect(
        progressFullLength, progressHeight, COLOR_BLACK, pRenderer);
    SDL_Texture* pRemainingProgressBar = Util::CreateSDLTextureRect(
        remainingProgressBarRect.w, remainingProgressBarRect.h, COLOR_RED, pRenderer);

    SDL_RenderCopy(pRenderer, pTotalProgressBar, NULL, &totalProgressBarRect);
    SDL_RenderCopy(pRenderer, pRemainingProgressBar, NULL, &remainingProgressBarRect);

    Util::RenderForcePresent(pRenderer);

    SDL_DestroyTexture(pTotalProgressBar);
    SDL_DestroyTexture(pRemainingProgressBar);
}

//-----------------------------------------------------------------------------
// Actor filter behind the debug-only --no-enemies flag.
//
// This is a NAME HEURISTIC, not a classification: it matches substrings of the
// actor element's "Parent" (the ActorPrototype it derives from) and "Type"
// (the imageSet name). It can both miss enemies whose imageSet is spelled
// differently and drop harmless actors that happen to share a substring --
// "Crab", for instance, would also match a decorative crab.
//
// That is tolerable only because the flag exists to clear a runway for
// movement benchmarking and never affects a normal game. Do not build
// anything load-bearing on it. A real fix would test for the presence of an
// EnemyAIComponent in the actor XML instead of guessing from names.
//
// Kept as a table rather than the 24-clause boolean chain it used to be, so
// adding a type is a data edit.
static bool IsEnemyOrHazardActorElem(TiXmlElement* pActorElem)
{
    // Matched against the "Parent" attribute (ActorPrototype name).
    static const char* const s_ParentFragments[] =
    {
        "BaseEnemy", "Boss", "Projectile"
    };
    // Matched against the "Type" attribute (imageSet name).
    static const char* const s_TypeFragments[] =
    {
        "Enemy", "Guard", "Officer", "Soldier", "Rat", "Seagull", "Robber",
        "CutThroat", "Chameleon", "Crab", "PegLeg", "Mercat", "Siren",
        "Tiger", "Bear", "RedTail", "Gabriel", "Wolvington", "Marrow",
        "Aquatis", "Cannon", "Spike", "Katherine"
    };

    const char* pParent = pActorElem->Attribute("Parent");
    if (pParent != NULL)
    {
        const std::string parent(pParent);
        for (const char* pFragment : s_ParentFragments)
        {
            if (parent.find(pFragment) != std::string::npos)
            {
                return true;
            }
        }
    }

    const char* pType = pActorElem->Attribute("Type");
    if (pType != NULL)
    {
        const std::string type(pType);
        for (const char* pFragment : s_TypeFragments)
        {
            if (type.find(pFragment) != std::string::npos)
            {
                return true;
            }
        }
    }

    return false;
}

// Molti nemici usano suoni e immagini di un altro livello (i soldati del livello 2 parlano con la voce
// di quelli del livello 1): qui si cercano, per leggerli durante il caricamento e non in piena partita
static void AddBorrowedFile(const char* pText, int level, std::set<std::string>& files)
{
    if (pText == NULL || SDL_strncasecmp(pText, "/LEVEL", 6) != 0 || std::atoi(pText + 6) == level)
    {
        return;
    }
    const std::string name(pText);
    if (name.find_first_of(".*") != std::string::npos)
    {
        files.insert(name);
    }
}

static void FindBorrowedFiles(TiXmlElement* pElem, int level, std::set<std::string>& files)
{
    AddBorrowedFile(pElem->GetText(), level, files);
    for (TiXmlAttribute* pAttribute = pElem->FirstAttribute(); pAttribute != NULL; pAttribute = pAttribute->Next())
    {
        AddBorrowedFile(pAttribute->Value(), level, files);
    }
    for (TiXmlElement* pChild = pElem->FirstChildElement(); pChild != NULL; pChild = pChild->NextSiblingElement())
    {
        FindBorrowedFiles(pChild, level, files);
    }
}

bool BaseGameLogic::VLoadGame(const char* xmlLevelResource)
{
    PROFILE_CPU("GAME LOADING");
    PROFILE_MEMORY("GAME LOADING");

    // La musica del menu si spegne in un secondo
    g_pApp->GetAudio()->StopAllSounds(1000);

    // Via immagini e suoni del livello di prima: sulla Vita dopo tre o quattro livelli finirebbe la memoria video
    g_pApp->GetResourceCache()->FlushLevel();

    m_pPhysics.reset(CreateClawPhysics());
    g_pApp->m_GameCheats.ResetLevelLook();

    float loadingProgress = 0.0f;
    float lastProgress = 0.0f;
    uint32 lastDrawTime = 0;

    // Preload level resources
    std::string levelPath = "/LEVEL" + ToStr(m_pCurrentLevel->GetLevelNumber()) + "/*";
    g_pApp->GetResourceCache()->Preload(levelPath, NULL);
    // La prima volta si leggono anche le cose di Claw e del gioco, poi restano in memoria
    g_pApp->GetResourceCache()->Preload("/CLAW/*", NULL);
    g_pApp->GetResourceCache()->Preload("/GAME/*", NULL);
    LOG("File in memoria: " + ToStr((int)(g_pApp->GetResourceCache()->GetAllocatedSize() >> 20)) + " MB");

    // ============== LOADING SCREEN RENDERING ==============

    // Start rendering the loading screen
    Point windowSize = g_pApp->GetWindowSize();
    Point scale = g_pApp->GetScale();
    int targetWidth = (int)(windowSize.x / scale.x);
    int targetHeight = (int)(windowSize.y / scale.y);
    SDL_Rect backgroundRect = { 0, 0, targetWidth, targetHeight };
    // Background loading image
    std::string backgroundPath = "/LEVEL" + ToStr(m_pCurrentLevel->m_LeveNumber) + "/SCREENS/LOADING.PCX";
    shared_ptr<Image> pBackgroundImage = PcxResourceLoader::LoadAndReturnImage(backgroundPath.c_str());
    assert(pBackgroundImage != nullptr);
    assert(pBackgroundImage->GetTexture() != NULL);

    RenderLoadingScreen(pBackgroundImage, backgroundRect, scale, loadingProgress);

    // ============== LEVEL LOADING ==============

    WapWwd* pWwd = m_pCurrentLevel->IsCustom() ?
        CustomLevels::Load(m_pCurrentLevel->GetCustomLevel()) :
        WwdResourceLoader::LoadAndReturnWwd(xmlLevelResource);
    if (pWwd == NULL)
    {
        LOG_ERROR("Livello non valido: " + m_pCurrentLevel->GetCustomLevel());
        return false;
    }
    // Il posto di partenza dei livelli del gioco e' in una tabella, quello degli altri e' scritto nel file
    const Point customStart(pWwd->properties.startX, pWwd->properties.startY);

    TiXmlElement* pXmlLevelRoot = WwdToXml(pWwd, m_pCurrentLevel->GetLevelNumber());
    if (pXmlLevelRoot == NULL)
    {
        LOG_ERROR("Could not load level resource file: " + std::string(xmlLevelResource));
        return false;
    }

    // Get level palette
    TiXmlElement* pLevelProperties = pXmlLevelRoot->FirstChildElement("LevelProperties");
    if (!pLevelProperties)
    {
        LOG_ERROR("Level does not have level properties node.");
        SAFE_DELETE(pXmlLevelRoot);
        return false;
    }

    if (TiXmlElement* pLevelNameElem = pLevelProperties->FirstChildElement("LevelName"))
    {
        m_pCurrentLevel->m_LevelName = pLevelNameElem->GetText();
    }
    if (TiXmlElement* pLevelAuthorElem = pLevelProperties->FirstChildElement("Author"))
    {
        m_pCurrentLevel->m_LevelAuthor = pLevelAuthorElem->GetText();
    }
    if (TiXmlElement* pLevelCreatedDateElem = pLevelProperties->FirstChildElement("Created"))
    {
        m_pCurrentLevel->m_LevelCreatedDate = pLevelCreatedDateElem->GetText();
    }

    // Tile descriptions
    if (TiXmlElement* pTileDescRootElem = pLevelProperties->FirstChildElement("TileDescriptions"))
    {
        for (TiXmlElement* pTileDescElem = pTileDescRootElem->FirstChildElement("TileDescription");
            pTileDescElem; pTileDescElem = pTileDescElem->NextSiblingElement("TileDescription"))
        {

            // Maybe code more deffensively here, revisit in future probably.. right now I dont want to
            // add 10000 conditions to assert correct xml format

            // TileDescription will maybe be used by editor, it is not used directly by game
            //    but only to parse TileCollisionPrototype from it which is used by physics subsystem
            TileDescription tileDesc;
            tileDesc.tileId = std::stoi(pTileDescElem->FirstChildElement("TileId")->GetText());
            tileDesc.bUnderPlank = pTileDescElem->Attribute("UnderPlank") != NULL;

            TiXmlElement* pTileSizeElem = pTileDescElem->FirstChildElement("Size");
            tileDesc.width = std::stoi(pTileSizeElem->Attribute("width"));
            tileDesc.height = std::stoi(pTileSizeElem->Attribute("height"));

            if (std::string(pTileDescElem->FirstChildElement("Type")->GetText()) == "single")
            {
                tileDesc.type = WAP_TILE_TYPE_SINGLE;
            }
            else
            {
                tileDesc.type = WAP_TILE_TYPE_DOUBLE;
                tileDesc.outsideAttrib = std::stoi(pTileDescElem->FirstChildElement("OutsideAttrib")->GetText());
            }
            tileDesc.insideAttrib = std::stoi(pTileDescElem->FirstChildElement("InsideAttrib")->GetText());

            TiXmlElement* pTileRectElem = pTileDescElem->FirstChildElement("TileRect");
            tileDesc.rect.left = std::stoi(pTileRectElem->Attribute("left"));
            tileDesc.rect.top = std::stoi(pTileRectElem->Attribute("top"));
            tileDesc.rect.right = std::stoi(pTileRectElem->Attribute("right"));
            tileDesc.rect.bottom = std::stoi(pTileRectElem->Attribute("bottom"));

            m_pCurrentLevel->m_TileDescriptionMap.insert(std::make_pair(tileDesc.tileId, tileDesc));

            // This structure is actually used in game in order to prevent recalculating the collision rects
            //    over and over again
            TileCollisionPrototype tileProto;
            tileProto.id = tileDesc.tileId;
            tileProto.width = tileDesc.width;
            tileProto.height = tileDesc.height;
            Util::ParseCollisionRectanglesFromTile(&tileProto, &tileDesc);

            m_pCurrentLevel->m_TileCollisionPrototypeMap.insert(std::make_pair(tileProto.id, tileProto));
        }
    }
    else
    {
        assert(false && "Tile descriptions element not found.");
    }

    loadingProgress = 10.0f;
    RenderLoadingScreen(pBackgroundImage, backgroundRect, scale, loadingProgress);

    // Get number of actors to estimate loading progress
    int numActors = 0;
    for (TiXmlElement* pActorElem = pXmlLevelRoot->FirstChildElement("Actor");
        pActorElem != NULL;
        pActorElem = pActorElem->NextSiblingElement("Actor"), numActors++);

    // Leave 90% for actor's processing
    float actorToPercent = (100.0f - loadingProgress - 5.0f) / (float)numActors;

    std::string palettePath = pLevelProperties->FirstChildElement("Palette")->GetText();
    std::replace(palettePath.begin(), palettePath.end(), '\\', '/');
    g_pApp->SetCurrentPalette(PalResourceLoader::LoadAndReturnPal(palettePath.c_str()));

    uint32 clawId = -1;
    std::set<std::string> borrowedFiles;
    int numFilteredActors = 0;
    TiXmlElement* pActorElem = pXmlLevelRoot->FirstChildElement("Actor");
    while (pActorElem != NULL)
    {
        TiXmlElement* pNextActorElem = pActorElem->NextSiblingElement("Actor");

        //LOG("Creating actor: " + std::string(pActorElem->Attribute("Type")));
        //if (std::string(pActorElem->Attribute("Type")) != "Plane") break;

        // Opzione di prova: salta nemici e trappole, liberando comunque il nodo
        if (g_pApp->GetDebugOptions()->noEnemies && IsEnemyOrHazardActorElem(pActorElem))
        {
            numFilteredActors++;
            pXmlLevelRoot->RemoveChild(pActorElem);
            pActorElem = pNextActorElem;
            continue;
        }

        FindBorrowedFiles(pActorElem, m_pCurrentLevel->GetLevelNumber(), borrowedFiles);
        StrongActorPtr pActor = VCreateActor(pActorElem, NULL);
        if (pActor)
        {
            shared_ptr<EventData_New_Actor> pNewActorEvent(new EventData_New_Actor(pActor->GetGUID()));
            IEventMgr::Get()->VQueueEvent(pNewActorEvent);

            // Get Claw's GUID
            if (pActor->GetName() == "Claw")
            {
                assert(clawId == -1 && "Multiple Captain Claws in this level - not supported at this time !");
                clawId = pActor->GetGUID();
            }
        }
        else
        {
            SAFE_DELETE(pXmlLevelRoot);
            return false;
        }

        /* Free this actor's DOM nodes the moment they are consumed. Holding
         * the full DOM (~13MB of small allocations on level 1) until spawn
         * ends interleaves it with the actors' large texture allocations;
         * on the handheld heap the freed small blocks then sit as holes
         * that sbrk can never give back (~19MB retained at steady state).
         * Consuming nodes as we go lets later small allocations recycle
         * them. RemoveChild deletes the node; nothing past VCreateActor
         * references it (components copy their values at init). */
        pXmlLevelRoot->RemoveChild(pActorElem);

        pActorElem = pNextActorElem;

        loadingProgress += actorToPercent;
        // Ogni disegno della barra aspetta lo schermo: farlo a ogni punto percentuale costava secondi
        if ((loadingProgress - lastProgress) > 1.0f && SDL_GetTicks() - lastDrawTime > 150)
        {
            lastDrawTime = SDL_GetTicks();
            RenderLoadingScreen(pBackgroundImage, backgroundRect, scale, loadingProgress);
            lastProgress = loadingProgress;
        }
    }

    // Questi invece non sono scritti nel livello: li chiede un nemico quando spara, o l'arrivo del boss.
    // Trovati dal giocatore automatico: ognuno fermava il gioco 20-45 millesimi
    static const struct { int level; const char* pPattern; } s_LateFiles[] =
    {
        { 4, "/LEVEL3/IMAGES/ARROW/*" }, { 4, "/LEVEL3/IMAGES/RATBOMB/*" }, { 4, "/LEVEL3/ANIS/RATBOMB/*" },
        { 6, "/LEVEL3/IMAGES/RATBOMB/*" }, { 6, "/LEVEL3/ANIS/RATBOMB/*" },
        { 10, "/LEVEL9/SOUNDS/BLOWDART.WAV" },
        { 12, "/LEVEL11/IMAGES/SIRENPROJECTILE/*" }, { 12, "/LEVEL11/IMAGES/TRIDENT/*" },
    };
    for (const auto& late : s_LateFiles)
    {
        if (late.level == m_pCurrentLevel->GetLevelNumber())
        {
            borrowedFiles.insert(late.pPattern);
        }
    }
    // Esplosioni, colpi, tesori e tiri compaiono solo in partita: le loro immagini si preparano adesso,
    // se no la prima dinamite ne preparava 18 in un fotogramma
    const uint32 imagesStart = SDL_GetTicks();
    int numImages = 0;
    for (const std::string& folder : { std::string("/GAME"), "/LEVEL" + ToStr(m_pCurrentLevel->GetLevelNumber()) })
    {
        for (const std::string& name : g_pApp->GetResourceCache()->Match(folder + "/IMAGES/*.PID"))
        {
            PidResourceLoader::LoadAndReturnImage(name.c_str(), g_pApp->GetCurrentPalette());
            numImages++;
        }
    }
    LOG("Immagini pronte: " + ToStr(numImages) + " in " + ToStr((int)(SDL_GetTicks() - imagesStart)) + " ms");

    // Anche le schede di chi puo' nascere in questo livello: se no la prima tana di granchi le univa in partita
    g_pApp->PrepareLevelActors(m_pCurrentLevel->GetLevelNumber());

    // Con lo stesso nome usato all'arrivo del boss (HumanView::ActorEnteredBossAreaDelegate), senza barra davanti
    if (!g_pApp->GetResourceCache()->Match("/LEVEL" + ToStr(m_pCurrentLevel->GetLevelNumber()) + "/MUSIC/BOSS.XMI").empty())
    {
        Resource bossMusic("LEVEL" + ToStr(m_pCurrentLevel->GetLevelNumber()) + "/MUSIC/BOSS.XMI");
        g_pApp->GetResourceCache()->GetHandle(&bossMusic);
    }

    for (const std::string& pattern : borrowedFiles)
    {
        for (const std::string& name : g_pApp->GetResourceCache()->Match(pattern))
        {
            // Le immagini vanno anche preparate, non solo lette: la bomba dei topi del livello 6 ne ha 23
            const std::string extension = name.length() > 4 ? name.substr(name.length() - 4) : "";
            if (extension == ".pid" || extension == ".PID")
            {
                PidResourceLoader::LoadAndReturnImage(name.c_str(), g_pApp->GetCurrentPalette());
                continue;
            }
            Resource resource(name);
            g_pApp->GetResourceCache()->GetHandle(&resource);
        }
    }

    if (g_pApp->GetDebugOptions()->noEnemies)
    {
        // Report the count so the flag cannot silently do nothing -- it is a
        // name heuristic, and a level whose actors are named unexpectedly
        // would otherwise look filtered when it was not.
        LOG("--no-enemies filtered " + ToStr(numFilteredActors) + " of "
            + ToStr(numActors) + " actors");
    }

    /* The DOM tile elements alias the parsed WapWwd's tile arrays through
     * tinyxml userData (see WwdToXml), so the parsed level must outlive actor
     * spawning; by now every plane component has copied its tile ids into its
     * own containers. Release the parsed WapWwd (thousands of object/string
     * structs duplicating the DOM) before the save/physics phase - the next
     * load (respawn, continue) re-parses it from the raw bytes the cache
     * handle still carries. */
    if (m_pCurrentLevel->IsCustom())
    {
        WAP_WwdDestroy(pWwd);
    }
    else
    {
        WwdResourceLoader::ReleaseCachedWwd(xmlLevelResource);
    }

    // Load game save data. A new game starts with fresh stats on any level, only loading
    // a game continues with the stats Claw had when he reached the level / checkpoint.
    const CheckpointSave* pCheckpointSave = NULL;
    if (!m_pCurrentLevel->m_bIsNewGame)
    {
        pCheckpointSave = m_pGameSaveMgr->GetCheckpointSave(
            m_pCurrentLevel->m_LeveNumber, m_pCurrentLevel->m_LoadedCheckpoint);
        if (pCheckpointSave == NULL)
        {
            // Can happen e.g. when skipping menu to a level which was not reached yet
            LOG_WARNING("No save for level " + ToStr(m_pCurrentLevel->m_LeveNumber) + ", checkpoint " +
                ToStr(m_pCurrentLevel->m_LoadedCheckpoint) + " - using new game stats");
        }
    }
    CheckpointSave defaultCheckpointSave;
    if (pCheckpointSave == NULL)
    {
        defaultCheckpointSave.checkpointIdx = m_pCurrentLevel->m_LoadedCheckpoint;
        defaultCheckpointSave.health = 100;
        // Come nell'originale: si gioca anche con 0 vite di scorta
        defaultCheckpointSave.lives = 2;
        defaultCheckpointSave.bulletCount = 10;
        defaultCheckpointSave.magicCount = 5;
        defaultCheckpointSave.dynamiteCount = 3;
        pCheckpointSave = &defaultCheckpointSave;
    }

    const int score = pCheckpointSave->score;
    const int health = pCheckpointSave->health;
    const int lives = pCheckpointSave->lives;
    const int bullets = pCheckpointSave->bulletCount;
    const int magic = pCheckpointSave->magicCount;
    const int dynamite = pCheckpointSave->dynamiteCount;

    loadingProgress = 95.0f;
    RenderLoadingScreen(pBackgroundImage, backgroundRect, scale, loadingProgress);

    // Load claw stats: Score, Health, Lives, Ammo: Bullets, Magic, Dynamite
    IEventMgr* pEventMgr = IEventMgr::Get();
    pEventMgr->VQueueEvent(IEventDataPtr(new EventData_Modify_Player_Stat(clawId, PlayerStat_Score, score, false)));
    pEventMgr->VQueueEvent(IEventDataPtr(new EventData_Modify_Player_Stat(clawId, PlayerStat_Health, health, false)));
    pEventMgr->VQueueEvent(IEventDataPtr(new EventData_Modify_Player_Stat(clawId, PlayerStat_Lives, lives, false)));
    pEventMgr->VQueueEvent(IEventDataPtr(new EventData_Modify_Player_Stat(clawId, PlayerStat_Bullets, bullets, false)));
    pEventMgr->VQueueEvent(IEventDataPtr(new EventData_Modify_Player_Stat(clawId, PlayerStat_Magic, magic, false)));
    pEventMgr->VQueueEvent(IEventDataPtr(new EventData_Modify_Player_Stat(clawId, PlayerStat_Dynamite, dynamite, false)));

    // Set claw to spawn location
    m_CurrentSpawnPosition = m_pCurrentLevel->IsCustom() ? customStart :
        GetSpawnPosition(m_pCurrentLevel->m_LeveNumber, m_pCurrentLevel->m_LoadedCheckpoint);
    pEventMgr->VTriggerEvent(IEventDataPtr(new EventData_Teleport_Actor(clawId, m_CurrentSpawnPosition)));

    // Save possible pickup items
    for (auto &actorIter : m_ActorMap)
    {
        shared_ptr<TreasurePickupComponent> pTreasurePickupComponent =
            MakeStrongPtr(actorIter.second->GetComponent<TreasurePickupComponent>());
        if (pTreasurePickupComponent != nullptr)
        {
            PickupType treasurePickupType = pTreasurePickupComponent->GetPickupType();
            assert(treasurePickupType != PickupType_None);

            m_pCurrentLevel->m_TotalPickupsMap[treasurePickupType]++;
        }

        shared_ptr<LootComponent> pLootComponent =
            MakeStrongPtr(actorIter.second->GetComponent<LootComponent>());
        if (pLootComponent)
        {
            const std::vector<PickupType>* pLootList = pLootComponent->GetLoot();
            for (PickupType pickup : (*pLootList))
            {
                assert(pickup != PickupType_None);

                m_pCurrentLevel->m_TotalPickupsMap[pickup]++;
            }
        }
    }

    // Notify all human views
    for (auto pGameView : m_GameViews)
    {
        if (pGameView->VGetType() == GameView_Human)
        {
            shared_ptr<HumanView> pHumanView = static_pointer_cast<HumanView>(pGameView);
            pHumanView->LoadGame(pXmlLevelRoot, m_pCurrentLevel.get());
        }
    }

    loadingProgress = 100.0f;   
    RenderLoadingScreen(pBackgroundImage, backgroundRect, scale, loadingProgress);

    LOG("Level loaded !");
    LOG("Level name: " + m_pCurrentLevel->m_LevelName);
    LOG("Level author: " + m_pCurrentLevel->m_LevelAuthor);
    LOG("Level created date: " + m_pCurrentLevel->m_LevelCreatedDate);

    // TODO: This is a bit hacky but it helps with development (prevents entering cheats over and over again). It can be data driven.
    LOG("Loading startup ingame commands...");
    ExecuteStartupCommands(g_pApp->GetGameConfig()->startupCommandsFile);

    /*int skullsCount = m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Blue] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Red] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Purple] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Green];
    LOG("Skull count: " + ToStr(skullsCount));

    int crownsCount = m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Blue] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Red] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Purple] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Green];
    LOG("crownsCount count: " + ToStr(crownsCount));

    int geckoCount = m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Blue] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Red] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Purple] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Green];
    LOG("geckoCount count: " + ToStr(geckoCount));

    int coinsCount = m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Coins] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Default];
    LOG("coinsCount count: " + ToStr(coinsCount));

    int Rings = m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Blue] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Red] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Purple] +
        m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Green];
    LOG("Rings count: " + ToStr(Rings));*/

    pEventMgr->VTriggerEvent(IEventDataPtr(new EventData_World_Finished_Loading()));

    SAFE_DELETE(pXmlLevelRoot);

    return true;
}

bool BaseGameLogic::VLoadScoreScreen(const char* xmlScoreScreenResource)
{
    TiXmlElement* pScoreScreenRootElem = XmlResourceLoader::LoadAndReturnRootXmlElement(xmlScoreScreenResource);
    if (pScoreScreenRootElem == NULL)
    {
        LOG_ERROR("Failed to load score screen XML resource: " + std::string(xmlScoreScreenResource));
        return false;
    }

    // Save game progress
    // When Claw finishes level, the saved checkpoint is (CurrentLevel + 1) level start

    // For convinience
    StrongActorPtr pClaw = GetClawActor();
    assert(pClaw != nullptr);

    auto pScoreComponent = MakeStrongPtr(pClaw->GetComponent<ScoreComponent>(ScoreComponent::g_Name));
    auto pHealthComponent = MakeStrongPtr(pClaw->GetComponent<HealthComponent>(HealthComponent::g_Name));
    auto pLifeComponent = MakeStrongPtr(pClaw->GetComponent<LifeComponent>(LifeComponent::g_Name));
    auto pAmmoComponent = MakeStrongPtr(pClaw->GetComponent<AmmoComponent>(AmmoComponent::g_Name));
    assert(pScoreComponent);
    assert(pHealthComponent);
    assert(pLifeComponent);
    assert(pAmmoComponent);

    CheckpointSave nextLevelCheckpoint;

    nextLevelCheckpoint.checkpointIdx = 0;
    nextLevelCheckpoint.score = pScoreComponent->GetScore();
    nextLevelCheckpoint.health = pHealthComponent->GetHealth();
    nextLevelCheckpoint.lives = pLifeComponent->GetLives();
    nextLevelCheckpoint.bulletCount = pAmmoComponent->GetRemainingAmmo(AmmoType_Pistol);
    nextLevelCheckpoint.magicCount = pAmmoComponent->GetRemainingAmmo(AmmoType_Magic);
    nextLevelCheckpoint.dynamiteCount = pAmmoComponent->GetRemainingAmmo(AmmoType_Dynamite);

    int finishedLevelNumber = m_pCurrentLevel->GetLevelNumber();
    // Dopo un livello personalizzato si torna al menu e non si salva niente
    const bool bCustom = m_pCurrentLevel->IsCustom();
    int nextLevelNumber = bCustom ? 0 : m_pCurrentLevel->GetLevelNumber() + 1;

    if (!bCustom)
    {
        m_pGameSaveMgr->SetLevelFinished(finishedLevelNumber);
        if (nextLevelNumber <= (int)LEVELS_COUNT)
        {
            m_pGameSaveMgr->AddCheckpointSave(nextLevelNumber, nextLevelCheckpoint);
        }
    }

    // Mai durante le prove: il giocatore automatico rovinerebbe le partite salvate
    if (!bCustom && m_pGameSaveMgr->IsSaveSupported() && !g_pApp->GetGlobalOptions()->loadAllLevelSaves && !TestPlayer::Get().IsActive())
    {
        TiXmlDocument saveGamesDoc;
        saveGamesDoc.LinkEndChild(m_pGameSaveMgr->ToXml());
        std::string savesFilePath = g_pApp->GetGameConfig()->userDirectory + g_pApp->GetGameConfig()->savesFile;
        saveGamesDoc.SaveFile(savesFilePath.c_str());
    }

    // Unload the finished level
    UnloadLevel();

    // Gather information about collected treasure items
    for (TiXmlElement* pScoreRowElem = pScoreScreenRootElem->FirstChildElement("ScoreRow");
        pScoreRowElem != NULL;
        pScoreRowElem = pScoreRowElem->NextSiblingElement("ScoreRow"))
    {
        std::string treasureTypeStr;
        DO_AND_CHECK(ParseAttributeFromXmlElem(&treasureTypeStr, "Treasure", pScoreRowElem));

        int pickedUpCount = 0;
        int totalCount = 0;
        // Better solution ?
        if (treasureTypeStr == "Skull")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Skull_Red];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Skull_Green];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Skull_Blue];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Skull_Purple];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Red];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Green];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Blue];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Skull_Purple];


        }
        else if (treasureTypeStr == "Crown")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crowns_Red];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crowns_Green];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crowns_Blue];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crowns_Purple];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Red];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Green];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Blue];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crowns_Purple];
        }
        else if (treasureTypeStr == "Gecko")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Geckos_Red];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Geckos_Green];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Geckos_Blue];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Geckos_Purple];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Red];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Green];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Blue];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Geckos_Purple];
        }
        else if (treasureTypeStr == "Scepter")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Scepters_Red];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Scepters_Green];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Scepters_Blue];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Scepters_Purple];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Scepters_Red];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Scepters_Green];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Scepters_Blue];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Scepters_Purple];
        }
        else if (treasureTypeStr == "Cross")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crosses_Red];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crosses_Green];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crosses_Blue];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Crosses_Purple];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crosses_Red];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crosses_Green];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crosses_Blue];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Crosses_Purple];
        }
        else if (treasureTypeStr == "Chalice")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Chalices_Red];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Chalices_Green];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Chalices_Blue];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Chalices_Purple];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Chalices_Red];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Chalices_Green];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Chalices_Blue];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Chalices_Purple];
        }
        else if (treasureTypeStr == "Ring")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Rings_Red];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Rings_Green];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Rings_Blue];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Rings_Purple];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Red];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Green];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Blue];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Rings_Purple];
        }
        else if (treasureTypeStr == "Goldbar")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Goldbars];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Goldbars];
        }
        else if (treasureTypeStr == "Coin")
        {
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Default];
            pickedUpCount += m_pCurrentLevel->m_LootedPickupsMap[PickupType_Treasure_Coins];

            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Default];
            totalCount += m_pCurrentLevel->m_TotalPickupsMap[PickupType_Treasure_Coins];
        }
        else
        {
            LOG_ERROR("Offending treasure type: " + treasureTypeStr);
            assert(false && "Unknown treasuretype");
        }

        /*LOG("[TOTAL] " + treasureTypeStr + ": " + ToStr(totalCount));
        LOG("[PICKED UP] " + treasureTypeStr + ": " + ToStr(pickedUpCount));*/

        DO_AND_CHECK(SetTiXmlNodeValue(pScoreRowElem, "ScoreRow.CountOfPickedUpScoreItems", pickedUpCount));
        DO_AND_CHECK(SetTiXmlNodeValue(pScoreRowElem, "ScoreRow.CountOfTotalScoreItemsInLevel", totalCount));
    }

    const CheckpointSave* pStartLevelSave = bCustom ? NULL : m_pGameSaveMgr->GetCheckpointSave(finishedLevelNumber, 0);

    // Se il livello e' stato aperto senza un salvataggio (menu di prova) si parte da zero punti
    int startLevelScore = pStartLevelSave != NULL ? pStartLevelSave->score : 0;
    int levelScoreCollected = nextLevelCheckpoint.score - startLevelScore;

    //<ScorePointsCollectedInLevel>0<ScorePointsCollectedInLevel>
    DO_AND_CHECK(SetTiXmlNodeValue(pScoreScreenRootElem, "FinishedLevelScreen.NextLevelNumber", nextLevelNumber));
    DO_AND_CHECK(SetTiXmlNodeValue(pScoreScreenRootElem, "FinishedLevelScreen.ScorePointsOnLevelStart", startLevelScore));
    DO_AND_CHECK(SetTiXmlNodeValue(pScoreScreenRootElem, "FinishedLevelScreen.ScorePointsCollectedInLevel", levelScoreCollected));

    if (bCustom)
    {
        // Subito il conteggio, su uno sfondo suo
        const char* const pBackground = "/STATES/BOOTY/SCREENS/030CUSTOM.PCX";
        DO_AND_CHECK(SetTiXmlNodeValue(pScoreScreenRootElem, "FinishedLevelScreen.InitialBackgroundScreen", pBackground));
        DO_AND_CHECK(SetTiXmlNodeValue(pScoreScreenRootElem, "FinishedLevelScreen.ScoreBackgroundScreen", pBackground));
        for (const char* pName : { "ClawCommentSound", "AcquiredPiece" })
        {
            if (TiXmlElement* pElem = pScoreScreenRootElem->FirstChildElement(pName))
            {
                pScoreScreenRootElem->RemoveChild(pElem);
            }
        }
    }

    // Load the ScoreScreen
    g_pApp->GetHumanView()->LoadScoreScreen(pScoreScreenRootElem);

    return true;
}

void BaseGameLogic::VSetProxy()
{
    m_Proxy = true;
}

StrongActorPtr BaseGameLogic::VCreateActor(const std::string& xmlActorResource, TiXmlElement* overrides)
{
    assert(m_pActorFactory);
    
    SpeedLog::WorkTimer timer(SpeedLog::Work_Actor, xmlActorResource.c_str());
    StrongActorPtr pActor = m_pActorFactory->CreateActor(xmlActorResource.c_str(), overrides);
    if (pActor)
    {
        m_ActorMap.insert(std::make_pair(pActor->GetGUID(), pActor));
        AddToUpdateList(pActor);
        if (m_GameState == GameState_IngameRunning)
        {
            // Create event that actor was created
        }
        return pActor;
    }
    else
    {
        return StrongActorPtr();
    }
}

StrongActorPtr BaseGameLogic::VCreateActor(TiXmlElement* pActorRoot, TiXmlElement* overrides)
{
    SpeedLog::WorkTimer timer(SpeedLog::Work_Actor, "da xml");
    assert(m_pActorFactory);

    StrongActorPtr pActor = m_pActorFactory->CreateActor(pActorRoot, overrides);
    if (pActor)
    {
        m_ActorMap.insert(std::make_pair(pActor->GetGUID(), pActor));
        AddToUpdateList(pActor);
        if (m_GameState == GameState_IngameRunning)
        {
            // Create event that actor was created
        }
        return pActor;
    }
    else
    {
        return StrongActorPtr();
    }
}

void BaseGameLogic::VDestroyActor(const uint32 actorId)
{
    // Trigger actor destroyed event prior removing it here

    auto findIter = m_ActorMap.find(actorId);
    if (findIter != m_ActorMap.end())
    {
        //LOG("Destroying: " + ToStr(actorId));
        RemoveFromUpdateList(actorId);
        findIter->second->Destroy();
        m_ActorMap.erase(findIter);
    }
}

WeakActorPtr BaseGameLogic::VGetActor(const uint32 actorId)
{
    auto findIter = m_ActorMap.find(actorId);
    if (findIter != m_ActorMap.end())
    {
        return findIter->second;
    }

    return WeakActorPtr();
}

void BaseGameLogic::VModifyActor(const uint32 actorId, TiXmlElement* overrides)
{
    assert(m_pActorFactory);

    auto findIter = m_ActorMap.begin();
    if (findIter != m_ActorMap.end())
    {
        m_pActorFactory->ModifyActor(findIter->second, overrides);
    }
}

void BaseGameLogic::AddToUpdateList(const StrongActorPtr& pActor)
{
    UpdateEntry entry = { pActor->GetGUID(), pActor.get(), 0, 0, (float)pActor->GetZoneWidth(), (float)pActor->GetZoneHeight(), pActor->IsSleeping() };
    if (pActor->GetPositionComponent())
    {
        entry.x = pActor->GetPositionComponent()->GetX();
        entry.y = pActor->GetPositionComponent()->GetY();
    }
    // I numeri crescono sempre: di solito si aggiunge in fondo
    auto where = m_UpdateList.end();
    if (!m_UpdateList.empty() && m_UpdateList.back().id > entry.id)
    {
        where = std::lower_bound(m_UpdateList.begin(), m_UpdateList.end(), entry.id,
            [](const UpdateEntry& other, uint32 id) { return other.id < id; });
    }
    m_UpdateList.insert(where, entry);
}

std::vector<BaseGameLogic::UpdateEntry>::iterator BaseGameLogic::FindInUpdateList(uint32 actorId)
{
    auto found = std::lower_bound(m_UpdateList.begin(), m_UpdateList.end(), actorId,
        [](const UpdateEntry& entry, uint32 id) { return entry.id < id; });
    return found != m_UpdateList.end() && found->id == actorId ? found : m_UpdateList.end();
}

std::vector<Actor*> BaseGameLogic::GetActorsNear(const Point& position, double distanceX, double distanceY) const
{
    // Se qualcuno e' stato spostato nel sonno in questo fotogramma, la sua riga non e' ancora aggiornata
    const bool bPlacesValid = PositionComponent::GetMovedSleepers().empty();
    std::vector<Actor*> actors;
    for (const UpdateEntry& entry : m_UpdateList)
    {
        if (entry.pActor == NULL || (bPlacesValid && entry.bSleeping &&
            (fabs(entry.x - position.x) > distanceX || fabs(entry.y - position.y) > distanceY)))
        {
            continue;
        }
        actors.push_back(entry.pActor);
    }
    return actors;
}

void BaseGameLogic::HoldActor(const StrongActorPtr& pActor)
{
    auto found = FindInUpdateList(pActor->GetGUID());
    if (found != m_UpdateList.end())
    {
        found->bSleeping = true;
        found->zoneWidth = 0;       // Cosi' la telecamera non lo sveglia
        pActor->SetHeld(true);
        pActor->SetSleeping(true);
        pActor->GetRawComponent<ActorRenderComponent>(true)->SetVisible(false);
    }
}

void BaseGameLogic::ReleaseActor(const StrongActorPtr& pActor)
{
    auto found = FindInUpdateList(pActor->GetGUID());
    if (found != m_UpdateList.end())
    {
        found->bSleeping = false;
        found->zoneWidth = (float)pActor->GetZoneWidth();
        pActor->SetHeld(false);
        pActor->SetSleeping(false);
        pActor->GetRawComponent<ActorRenderComponent>(true)->SetVisible(true);
        // Si muove gia' in questo fotogramma, come se fosse nato adesso
        m_ReleasedList.push_back(pActor->GetGUID());
    }
}

void BaseGameLogic::RemoveFromUpdateList(uint32 actorId)
{
    auto found = FindInUpdateList(actorId);
    if (found != m_UpdateList.end())
    {
        // Puo' capitare mentre l'elenco viene ripassato: la riga si toglie al prossimo giro
        found->pActor = NULL;
        m_bUpdateListHasHoles = true;
    }
}

// Addormenta gli oggetti usciti dalla loro zona e sveglia quelli che ci sono entrati
void BaseGameLogic::UpdateSleepingActors()
{
    // Vale dov'era la telecamera alla fine del fotogramma prima
    const Point center = m_ZoneCenter;
    HumanView* pHumanView = g_pApp->GetHumanView();
    if (shared_ptr<CameraNode> pCamera = pHumanView ? pHumanView->GetCamera() : nullptr)
    {
        const SDL_Rect view = pCamera->GetCameraRect();
        m_ZoneCenter = Point(view.x + view.w / 2, view.y + view.h / 2);
    }
    // Chi dorme resta dov'era, a meno che qualcuno non l'abbia spostato
    for (uint32 actorId : PositionComponent::GetMovedSleepers())
    {
        auto found = FindInUpdateList(actorId);
        if (found != m_UpdateList.end() && found->pActor != NULL)
        {
            PositionComponent* pPosition = found->pActor->GetPositionComponent().get();
            found->x = pPosition->GetX();
            found->y = pPosition->GetY();
            pPosition->WatchSleeper();
        }
    }
    PositionComponent::GetMovedSleepers().clear();

    for (UpdateEntry& entry : m_UpdateList)
    {
        if (entry.pActor == NULL || entry.zoneWidth <= 0)
        {
            continue;
        }
        PositionComponent* pPosition = NULL;
        if (!entry.bSleeping)
        {
            pPosition = entry.pActor->GetPositionComponent().get();
            if (pPosition == NULL)
            {
                continue;
            }
            entry.x = pPosition->GetX();
            entry.y = pPosition->GetY();
        }
        const bool bSleeping = !(fabs(entry.x - center.x) <= entry.zoneWidth && fabs(entry.y - center.y) <= entry.zoneHeight);
        if (bSleeping != entry.bSleeping)
        {
            entry.bSleeping = bSleeping;
            entry.pActor->SetSleeping(bSleeping);
            if (bSleeping)
            {
                pPosition->WatchSleeper();
            }
        }
    }
}

void BaseGameLogic::UpdateActors(uint32 msDiff)
{
    // Al massimo 200 volte al secondo
    static int msAccumulation = 0;
    msAccumulation += msDiff;
    if (msAccumulation >= 5)
    {
        if (m_GameState == GameState_IngameRunning)
        {
            UpdateSleepingActors();
        }
        m_AwakeList.clear();
        for (size_t i = 0; i < m_UpdateList.size(); i++)
        {
            if (!m_UpdateList[i].bSleeping)
            {
                m_AwakeList.push_back((uint32)i);
            }
        }
        const size_t oldSize = m_UpdateList.size();
        for (uint32 i : m_AwakeList)
        {
            if (m_UpdateList[i].pActor != NULL)
            {
                m_UpdateList[i].pActor->Update(msAccumulation);
            }
        }
        // Quelli nati nel frattempo, in fondo all'elenco
        for (size_t i = oldSize; i < m_UpdateList.size(); i++)
        {
            if (m_UpdateList[i].pActor != NULL)
            {
                m_UpdateList[i].pActor->Update(msAccumulation);
            }
        }
        for (size_t i = 0; i < m_ReleasedList.size(); i++)
        {
            auto found = FindInUpdateList(m_ReleasedList[i]);
            if (found != m_UpdateList.end() && found->pActor != NULL)
            {
                found->pActor->Update(msAccumulation);
            }
        }
        m_ReleasedList.clear();
        if (m_bUpdateListHasHoles)
        {
            m_UpdateList.erase(std::remove_if(m_UpdateList.begin(), m_UpdateList.end(),
                [](const UpdateEntry& entry) { return entry.pActor == NULL; }), m_UpdateList.end());
            m_bUpdateListHasHoles = false;
        }
        msAccumulation = 0;
    }
}

void BaseGameLogic::VOnUpdate(uint32 msDiff)
{
    // In un fotogramma lentissimo il gioco rallenta. La fisica non fa piu' di un decimo di secondo per volta:
    // se i personaggi ne contassero di piu', Claw finirebbe dentro il pavimento e cadrebbe senza fine
    if (m_GameState == GameState_IngameRunning)
    {
        msDiff = (std::min)(msDiff, (uint32)100);
    }

    m_Lifetime += msDiff;

    /* Deferred level (re)load: delegates only flag the request because they
     * run inside event processing, where UnloadLevel is not allowed. Doing
     * it here drops the previous level before the new one is loaded - two
     * full levels do not fit the 52MB handheld heap at once, which is what
     * the game-over / respawn reloads died on in sbrk. */
    if (m_bLevelLoadPending)
    {
        m_bLevelLoadPending = false;
        UnloadLevel();
        VChangeState(GameState_LoadingLevel);
    }

    // TODO: This is code duplication, should think of better way
    if (!m_bRunning)
    {
        for (auto &pGameView : m_GameViews)
        {
            pGameView->VOnUpdate(msDiff);
        }

        return;
    }

    switch (m_GameState)
    {
        case GameState_Initializing:
        {
#ifdef ANDROID
            VChangeState(GameState_LoadingLevel);
#else
            if (g_pApp->GetDebugOptions()->bSkipMenu)
            {
                VChangeState(GameState_LoadingLevel);
            }
            else
            {
                // Play logo and intro movies, then enter menu
                std::vector<int> startupMovies = Cutscenes::GetStartupMovies();
                if (!startupMovies.empty())
                {
                    VChangeState(GameState_Cutscene);
                    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Play_Cutscene(
                        startupMovies, IEventDataPtr(new EventData_Enter_Menu()))));
                }
                else
                {
                    VChangeState(GameState_Menu);
                }
            }
#endif
            break;
        }

        case GameState_LoadingMenu:
        {
            VChangeState(GameState_Menu);
            break;
        }

        case GameState_Menu:
        {
            break;
        }

        case GameState_LoadingLevel:
        {
            LOG("Memoria video delle immagini: " + ToStr((int)(Image::GetTexturesSize() >> 20)) + " MB");
#ifdef VITA
            {
                const struct mallinfo memory = mallinfo();
                LOG("Memoria usata: " + ToStr((int)(memory.uordblks >> 20)) + " MB, presa in tutto: " +
                    ToStr((int)(memory.arena >> 20)) + " MB di 224");
            }
#endif
            VChangeState(GameState_IngameRunning);
            break;
        }

        case GameState_LoadingScoreScreen:
        {
            VChangeState(GameState_ScoreScreen);
            break;
        }

        case GameState_ScoreScreen:
        {
            break;
        }

        case GameState_Cutscene:
        {
            break;
        }

        case GameState_IngameRunning:
        {
            m_LevelTime += msDiff;

            if (m_pProcessMgr)
            {
                m_pProcessMgr->UpdateProcesses(msDiff);
            }
            
            if (m_pPhysics)
            {
                //PROFILE_CPU("PHYSICS");
                // Prima decidono i personaggi, poi si muovono: i comandi valgono subito, come nell'originale
                for (auto &pGameView : m_GameViews)
                {
                    pGameView->VReadControls(msDiff);
                }
                {
                    SpeedLog::Timer timer(SpeedLog::Part_Actors);
                    UpdateActors(msDiff);
                }
                SpeedLog::Timer timer(SpeedLog::Part_Physics);
                m_pPhysics->VOnUpdate(msDiff);
                m_pPhysics->VSyncVisibleScene();
                break;
            }

            break;
        }

        default:
        {
            LOG_ERROR("Unknown state: " + ToStr(m_GameState));
            break;
        }
    }

    if (m_GameState != GameState_IngameRunning || !m_pPhysics)
    {
        UpdateActors(msDiff);
    }

    // Update all game views
    for (auto &pGameView : m_GameViews)
    {
        pGameView->VOnUpdate(msDiff);
    }
}

void BaseGameLogic::VChangeState(GameState newState)
{
    if (newState == GameState_Menu)
    {
        // Unload level if applicable
        UnloadLevel();
        if (!VEnterMenu("MENU.XML"))
        {
            LOG_ERROR("Failed to enter menu");
            g_pApp->Terminate();
            exit(1);
        }
    }
    else if (newState == GameState_LoadingLevel)
    {
        // In case of debugging
        if (m_pCurrentLevel == nullptr)
        {
            m_pCurrentLevel = ClawLevelUtil::GetDebugLoadLevelData();
        }

        int levelNumber = m_pCurrentLevel->GetLevelNumber();

        assert(levelNumber >= 0 && levelNumber <= 14);

        std::string levelName = "LEVEL" + ToStr(levelNumber);
        std::string wwdLevelPath = "/" + levelName + "/WORLDS/WORLD.WWD";

        // Load saved level file, e.g. LEVEL1.xml
        if (!VLoadGame(wwdLevelPath.c_str()))
        {
            LOG_ERROR("Could not load level");
            exit(1);
        }
    }
    else if (newState == GameState_ScoreScreen)
    {
        // Dummy for testing
        if (m_pCurrentLevel == nullptr)
        {
            m_pCurrentLevel.reset(new LevelData(1, false, 2));
        }

        std::string finishedLevelXmlDescPath = "/FINISHED_LEVEL_SCENES/LEVEL" + ToStr(m_pCurrentLevel->m_LeveNumber) + ".XML";

        if (!VLoadScoreScreen(finishedLevelXmlDescPath.c_str()))
        {
            LOG_ERROR("Could not load score screen");
            exit(1);
        }
    }

    LOG("Changing to: " + ToStr(newState));
    m_GameState = newState;
}

void BaseGameLogic::VRenderDiagnostics(SDL_Renderer* pRenderer, shared_ptr<CameraNode> pCamera)
{
    if (m_RenderDiagnostics && m_pPhysics)
    {
        m_pPhysics->VRenderDiagnostics(pRenderer, pCamera);
    }
}

void BaseGameLogic::VAddView(shared_ptr<IGameView> pView, uint32 actorId)
{
    int viewId = static_cast<int>(m_GameViews.size());
    m_GameViews.push_back(pView);
    pView->VOnAttach(viewId, actorId);
}

void BaseGameLogic::VRemoveView(shared_ptr<IGameView> pView)
{
    m_GameViews.remove(pView);
}

ActorFactory* BaseGameLogic::VCreateActorFactory()
{
    return new ActorFactory();
}

void BaseGameLogic::RequestDestroyActorDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Destroy_Actor> pCastEventData = static_pointer_cast<EventData_Destroy_Actor>(pEventData);
    VDestroyActor(pCastEventData->GetActorId());
    if (m_pPhysics != nullptr)
    {
        m_pPhysics->VRemoveActor(pCastEventData->GetActorId());
    }
}

void BaseGameLogic::MoveActorDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Move_Actor> pCastEventData = static_pointer_cast<EventData_Move_Actor>(pEventData);

    StrongActorPtr pActor = MakeStrongPtr(VGetActor(pCastEventData->GetActorId()));
    if (pActor != nullptr)
    {
        shared_ptr<PositionComponent> pPositionComponent = pActor->GetPositionComponent();
        assert(pPositionComponent != nullptr);

        pPositionComponent->SetPosition(pCastEventData->GetMove());
    }
}

void BaseGameLogic::RequestNewActorDelegate(IEventDataPtr pEventData)
{

}

std::map<CollisionType, FixtureType> g_CollisionToFixtureTypeMap =
{
    { CollisionType_None, FixtureType_None },
    { CollisionType_Solid, FixtureType_Solid },
    { CollisionType_Ground, FixtureType_Ground },
    { CollisionType_Climb, FixtureType_Climb },
    { CollisionType_Death, FixtureType_Death }
};

static FixtureType CollisonToFixtureType(CollisionType collisionType)
{
    auto findIt = g_CollisionToFixtureTypeMap.find(collisionType);
    assert(findIt != g_CollisionToFixtureTypeMap.end());

    return findIt->second;
}

// Helper function
void BaseGameLogic::CreateSinglePhysicsTile(int x, int y, const TileCollisionPrototype& proto)
{
    for (const auto &tileCollisionRect : proto.collisionRectangles)
    {
        Point position = Point(x + tileCollisionRect.collisionRect.x,
            y + tileCollisionRect.collisionRect.y);
        Point size = Point(tileCollisionRect.collisionRect.w, tileCollisionRect.collisionRect.h);

        m_pPhysics->VAddStaticGeometry(
            position, 
            size, 
            tileCollisionRect.collisionType, 
            CollisonToFixtureType(tileCollisionRect.collisionType));
    }

    Point topLadderOffset;
    if (ClawLevelUtil::TryGetTopLadderInfo(m_pCurrentLevel->GetLevelNumber(), proto.id, topLadderOffset))
    {
        Point position = Point(x, y) + topLadderOffset;
        Point size(64, 10);

        m_pPhysics->VAddStaticGeometry(position, size, CollisionType_Ground, FixtureType_TopLadderGround);
    }
}

void BaseGameLogic::CollideableTileCreatedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Collideable_Tile_Created> pCastEventData = static_pointer_cast<EventData_Collideable_Tile_Created>(pEventData);

    //-------------------------------------------------------------------------
    // (1) First get all info about the tile, its position etc we want to create
    //-------------------------------------------------------------------------

    int tileId = pCastEventData->GetTileId();
    int tileX = pCastEventData->GetPositionX();
    int tileY = pCastEventData->GetPositionY();
    int numTiles = pCastEventData->GetTilesCount();
    assert(numTiles >= 1);

    auto findIt = m_pCurrentLevel->m_TileCollisionPrototypeMap.find(tileId);
    if (findIt == m_pCurrentLevel->m_TileCollisionPrototypeMap.end())
    {
        LOG_ERROR("Unknown tile! Id = " + ToStr(tileId));
        assert(false && "Unknown tile");
    }

    const TileCollisionPrototype& tileProto = findIt->second;

    const TileDescription& tileDesc = m_pCurrentLevel->m_TileDescriptionMap[tileId];
    const SDL_Rect tileSize = { 0, 0, tileDesc.width, tileDesc.height };
    SDL_Rect tileInside = tileSize;
    if (tileDesc.type == WAP_TILE_TYPE_DOUBLE)
    {
        tileInside = { tileDesc.rect.left, tileDesc.rect.top,
            tileDesc.rect.right - tileDesc.rect.left + 1, tileDesc.rect.bottom - tileDesc.rect.top + 1 };
    }
    for (int tileIdx = 0; tileIdx < numTiles; tileIdx++)
    {
        m_pPhysics->VSetTile(tileX + tileIdx * tileDesc.width, tileY, tileSize, tileInside, tileDesc.insideAttrib, tileDesc.outsideAttrib);
    }
    if (tileDesc.bUnderPlank)
    {
        // Il corpo solido per gli altri oggetti lo porta l'asse, che poi si rompe
        return;
    }

    //-------------------------------------------------------------------------
    // (2) Create the tile in the physics world appropriately
    //    - If its single tile, create it simply from prototype
    //    - If its multiple same tiles, check if we can merge them, if yes, 
    //      merge and create, if not, create them separately
    //-------------------------------------------------------------------------

    if (numTiles == 1)
    {
        CreateSinglePhysicsTile(tileX, tileY, tileProto);
    }
    else
    {
        // Multiple tiles in a row, check if we can marge them
        bool bCanBeMerged = true;

        int countAttrTiles = 0;
        TileCollisionRectangle mergedRect;
        for (const TileCollisionRectangle& colRect : tileProto.collisionRectangles)
        {
            if (colRect.collisionType != CollisionType_None)
            {
                countAttrTiles++;
                mergedRect = colRect;

                if (colRect.collisionRect.w != tileProto.width)
                {
                    bCanBeMerged = false;
                }
            }
        }

        if (countAttrTiles != 1)
        {
            bCanBeMerged = false;
        }

        // If they can be merged, merge them
        if (bCanBeMerged)
        {
            assert(mergedRect.collisionRect.x == 0);
            assert(mergedRect.collisionRect.w == tileProto.width);
            assert(mergedRect.collisionRect.h > 0);

            Point mergedPosition(tileX + mergedRect.collisionRect.x, tileY + mergedRect.collisionRect.y);
            Point mergedSize(tileProto.width * numTiles, mergedRect.collisionRect.h);

            m_pPhysics->VAddStaticGeometry(
                mergedPosition, 
                mergedSize, 
                mergedRect.collisionType,
                CollisonToFixtureType(mergedRect.collisionType));
        }
        else
        {
            // If not, create them one by one
            for (int tileNumIdx = 0; tileNumIdx < numTiles; tileNumIdx++)
            {
                CreateSinglePhysicsTile(tileX + tileNumIdx * tileProto.width, tileY, tileProto);
            }
        }
    }
}

void BaseGameLogic::CreateStaticGeometryDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Add_Static_Geometry> pCastEventData =
        static_pointer_cast<EventData_Add_Static_Geometry>(pEventData);
}

void BaseGameLogic::ItemPickedUpDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Item_Picked_Up> pCastEventData =
        static_pointer_cast<EventData_Item_Picked_Up>(pEventData);

    //LOG("Picked up: " + ActorTemplates::EnumToString_PickupTypeToImageSet(pCastEventData->GetPickupType()));
    m_pCurrentLevel->m_LootedPickupsMap[pCastEventData->GetPickupType()]++;
}

void BaseGameLogic::FinishedLevelDelegate(IEventDataPtr pEventData)
{
    VChangeState(GameState_LoadingScoreScreen);
}

void BaseGameLogic::ActorEnteredBossAreaDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Entered_Boss_Area> pCastEventData =
        static_pointer_cast<EventData_Entered_Boss_Area>(pEventData);

    auto findIt = m_ActorMap.find(pCastEventData->GetControllerId());
    assert(findIt != m_ActorMap.end());

    StrongActorPtr pClaw = findIt->second;

    shared_ptr<ClawControllableComponent> pClawComponent = 
        MakeStrongPtr(pClaw->GetComponent<ClawControllableComponent>());
    assert(pClawComponent != nullptr);

    pClawComponent->SetFrozen(true);
}

void BaseGameLogic::BossFightStartedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Boss_Fight_Started> pCastEventData =
        static_pointer_cast<EventData_Boss_Fight_Started>(pEventData);

    auto findIt = m_ActorMap.find(pCastEventData->GetControllerId());
    assert(findIt != m_ActorMap.end());

    StrongActorPtr pClaw = findIt->second;

    shared_ptr<ClawControllableComponent> pClawComponent =
        MakeStrongPtr(pClaw->GetComponent<ClawControllableComponent>());
    assert(pClawComponent != nullptr);

    pClawComponent->SetFrozen(false);
}

void BaseGameLogic::IngameMenuEndLifeDelegate(IEventDataPtr pEventData)
{
    StrongActorPtr pClaw = GetClawActor();
    assert(pClaw != nullptr);

    shared_ptr<HealthComponent> pClawHealthComponent = MakeStrongPtr(pClaw->GetComponent<HealthComponent>());
    assert(pClawHealthComponent != nullptr);

    pClawHealthComponent->SetCurrentHealth(-1);
}

void BaseGameLogic::WorldFinishedLoadingDelegate(IEventDataPtr pEventData)
{
    for (const auto& actorPair : m_ActorMap)
    {
        actorPair.second->OnWorldFinishedLoading();
    }
}

StrongActorPtr BaseGameLogic::GetClawActor()
{
    StrongActorPtr claw = MakeStrongPtr(m_pClawActor);
    if (claw) {
        return claw;
    }

    for (auto &actorIter : m_ActorMap)
    {
        if (actorIter.second->GetName() == "Claw")
        {
            m_pClawActor = actorIter.second;
            return actorIter.second;
        }
    }

    return nullptr;
}

StrongActorPtr BaseGameLogic::FindActorByName(const std::string& name, bool bIsUnique)
{
    StrongActorPtr pFoundActor = nullptr;
    for (auto &actorIter : m_ActorMap)
    {
        if (actorIter.second->GetName() == name)
        {
            if (pFoundActor != nullptr && bIsUnique)
            {
                LOG_ASSERT("Actor with name: \"" + name + "\" was marked as unique but occured more than once !");
            }
            pFoundActor = actorIter.second;
        }
    }

    return pFoundActor;
}

ActorList BaseGameLogic::FindActorByName(const std::string& name)
{
    ActorList actorList;

    for (auto &actorIter : m_ActorMap)
    {
        if (actorIter.second->GetName() == name)
        {
            actorList.push_back(actorIter.second.get());
        }
    }

    return actorList;
}

void BaseGameLogic::UnloadLevel()
{
    // We cannot do this inside event update loop
    assert(IEventMgr::Get()->VIsUpdating() == false);

    // Handle all pending events before reset
    IEventMgr::Get()->VUpdate(IEventMgr::kINFINITE);

    // We need to create a copy here because the m_ActorMap will be modified by future events will
    // will arise
    ActorMap actorMapCopy = m_ActorMap;

    for (const auto &actor : actorMapCopy)
    {
        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(actor.second->GetGUID()));
        IEventMgr::Get()->VTriggerEvent(pEvent);
    }

    m_LevelSize = Point(0, 0);

    // These events have to ensure that the map will be in fact empty
    assert(m_ActorMap.empty());

    // Process any pending events which could have arose from deleting all actors
    IEventMgr::Get()->VUpdate(IEventMgr::kINFINITE);

    //m_pCurrentLevel.reset();

    m_pPhysics.reset();
}

void BaseGameLogic::VResetLevel()
{
    // Handle all pending events before reset
    IEventMgr::Get()->VUpdate(IEventMgr::kINFINITE);

    // Destroying an actor erases it from m_ActorMap, so the map cannot be iterated meanwhile
    std::vector<uint32> actorIds;
    actorIds.reserve(m_ActorMap.size());
    for (auto &actorIter : m_ActorMap)
    {
        actorIds.push_back(actorIter.first);
    }

    for (uint32 actorId : actorIds)
    {
        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(actorId));
        IEventMgr::Get()->VTriggerEvent(pEvent);
    }

    assert(m_ActorMap.empty());
    assert(m_pClawActor.expired());

    // Process any pending events which could have arose from deleting all actors
    IEventMgr::Get()->VUpdate(IEventMgr::kINFINITE);

    // Reset physics. TODO: is replacing pointer which is shared between multiple classes OK like this ?
    m_pPhysics.reset(CreateClawPhysics());

    // Load new level
    VChangeState(GameState_LoadingLevel);
}

//=====================================================================================================================
// Private
//=====================================================================================================================

void BaseGameLogic::RegisterAllDelegates()
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::CollideableTileCreatedDelegate), EventData_Collideable_Tile_Created::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::RequestDestroyActorDelegate), EventData_Destroy_Actor::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::CreateStaticGeometryDelegate), EventData_Add_Static_Geometry::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::ItemPickedUpDelegate), EventData_Item_Picked_Up::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::FinishedLevelDelegate), EventData_Finished_Level::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::MoveActorDelegate), EventData_Move_Actor::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::ActorEnteredBossAreaDelegate), EventData_Entered_Boss_Area::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::IngameMenuEndLifeDelegate), EventData_IngameMenu_End_Life::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BaseGameLogic::WorldFinishedLoadingDelegate), EventData_World_Finished_Loading::sk_EventType);
}

void BaseGameLogic::RemoveAllDelegates()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::CollideableTileCreatedDelegate), EventData_Collideable_Tile_Created::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::RequestDestroyActorDelegate), EventData_Destroy_Actor::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::CreateStaticGeometryDelegate), EventData_Add_Static_Geometry::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::ItemPickedUpDelegate), EventData_Item_Picked_Up::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::FinishedLevelDelegate), EventData_Finished_Level::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::MoveActorDelegate), EventData_Move_Actor::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::ActorEnteredBossAreaDelegate), EventData_Entered_Boss_Area::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::IngameMenuEndLifeDelegate), EventData_IngameMenu_End_Life::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BaseGameLogic::WorldFinishedLoadingDelegate), EventData_World_Finished_Loading::sk_EventType);
}

void BaseGameLogic::ExecuteStartupCommands(const std::string& startupCommandsFile)
{
    std::ifstream commandsFile(startupCommandsFile);
    if (commandsFile.is_open())
    {
        std::string line;
        while (std::getline(commandsFile, line))
        {
            CommandHandler::HandleCommand(line.c_str(), (void*)g_pApp->GetHumanView()->GetConsole().get());
        }
    }
}
