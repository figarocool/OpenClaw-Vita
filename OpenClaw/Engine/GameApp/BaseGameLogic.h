#ifndef __BASE_GAME_LOGIC__
#define __BASE_GAME_LOGIC__

#include "../SharedDefines.h"
#include "../Process/ProcessMgr.h"
#include "../Actor/Actor.h"
#include "CommandHandler.h"

typedef std::map<uint32, StrongActorPtr> ActorMap;

class GameSaveMgr;
class LevelData;
class ActorFactory;
class BaseGameApp;
// La partita: attori, livello, fisica e salvataggi
class BaseGameLogic : public IGameLogic
{
    // Solo per far arrivare il gioco alle sue viste
    friend class BaseGameApp;

    // Chi esegue i comandi puo' toccare tutto
    friend class CommandHandler;

public:
    BaseGameLogic();
    virtual ~BaseGameLogic();

    bool Initialize();

    /*// IGameLogic interface
    virtual WeakActorPtr VGetActorPtr(const uint32 actorId);
    virtual StrongActorPtr VCreateActor(const std::string& xmlActorResource, TiXmlElement* overrides);
    virtual void VDestroyActor(const uint32 actorId);
    virtual bool VLoadGame(const char* xmlLevelResource);
    virtual void VSetProxy();
    virtual void VOnUpdate(uint32 msDiff);
    virtual void VChangeState(enum GameState newState);
    virtual void VMoveActor(const uint32 actorId, Point newPosition);
    virtual shared_ptr<IGamePhysics> VGetGamePhysics();

    // BaseGameLogic*/

    // Gestione delle viste
    virtual void VAddView(shared_ptr<IGameView> pView, uint32 actorId = INVALID_ACTOR_ID);
    virtual void VRemoveView(shared_ptr<IGameView> pView);

    // Gestione degli attori
    virtual StrongActorPtr VCreateActor(const std::string& xmlActorResource, TiXmlElement* overrides);
    virtual StrongActorPtr VCreateActor(TiXmlElement* pActorRoot, TiXmlElement* overrides);
    virtual void VDestroyActor(const uint32 actorId);
    virtual WeakActorPtr VGetActor(const uint32 actorId);
    virtual void VModifyActor(const uint32 actorId, TiXmlElement* overrides);

    virtual void VMoveActor(const uint32_t actorId, Point newPosition) { }

    std::string GetActorXml(uint32 actorId);

    // Gestione dei livelli

    // Le classi derivate non riscrivono questa: devono usare VLoadGameDelegate()
    virtual bool VLoadGame(const char* xmlLevelResource);
    virtual bool VLoadScoreScreen(const char* xmlScoreScreenResource);
    virtual bool VEnterMenu(const char* xmlMenuResource);
    virtual void VSetProxy();

    // Aggiornamento del gioco
    virtual void VOnUpdate(uint32 msDiff);

    // Cambio di stato del gioco
    virtual void VChangeState(GameState newState);
    const GameState GetGameState() const { return m_GameState; }

    // ???
    virtual void VResetLevel();

    // Disegni per le prove
    void ToggleRenderDiagnostics() { m_RenderDiagnostics = !m_RenderDiagnostics; }
    virtual void VRenderDiagnostics(SDL_Renderer* pRenderer, shared_ptr<CameraNode> pCamera);
    virtual shared_ptr<IGamePhysics> VGetGamePhysics() { return m_pPhysics; }

    void AttachProcess(StrongProcessPtr pProcess) { if (m_pProcessMgr) { m_pProcessMgr->AttachProcess(pProcess); } }

    shared_ptr<LevelData> GetCurrentLevelData() { return m_pCurrentLevel; }
    shared_ptr<GameSaveMgr> GetGameSaveMgr() { return m_pGameSaveMgr; }
    // Quando cambia il giocatore
    void SetGameSaveMgr(shared_ptr<GameSaveMgr> pGameSaveMgr) { m_pGameSaveMgr = pGameSaveMgr; }

    void UnloadLevel();
    void SetLevelData(shared_ptr<LevelData> pLevelData) { m_pCurrentLevel = pLevelData; }

    /* I caricamenti chiesti da un evento aspettano il prossimo VOnUpdate:
     * li' UnloadLevel puo' togliere il livello vecchio senza problemi
     * prima di caricare quello nuovo. */
    void RequestLevelLoad() { m_bLevelLoadPending = true; }

    void SetRunning(bool running) { m_bRunning = running; }
    bool IsRunning() { return m_bRunning; }

    StrongActorPtr GetClawActor();

    // Millisecondi di gioco, fermi quando il gioco e' in pausa
    uint32 GetLevelTime() const { return m_LevelTime; }
    void SetLevelTime(uint32 levelTime) { m_LevelTime = levelTime; }
    // Grandezza del livello in punti, zero quando non ce n'e' uno
    Point GetLevelSize() const { return m_LevelSize; }
    void SetLevelSize(const Point& levelSize) { m_LevelSize = levelSize; }
    int GetActorCount() const { return (int)m_ActorMap.size(); }
    const ActorMap& GetActors() const { return m_ActorMap; }
    // Chi puo' trovarsi a meno di quella distanza, nello stesso ordine di GetActors. Chi dorme lontano e' gia'
    // escluso; per gli altri la distanza vera va controllata
    std::vector<Actor*> GetActorsNear(const Point& position, double distanceX, double distanceY) const;
    // Un personaggio nato in anticipo: resta fermo, nascosto e intoccabile finche' non viene rilasciato
    void HoldActor(const StrongActorPtr& pActor);
    void ReleaseActor(const StrongActorPtr& pActor);

    StrongActorPtr FindActorByName(const std::string& name, bool bIsUnique);
    ActorList FindActorByName(const std::string& name);

protected:
    virtual ActorFactory* VCreateActorFactory();

    virtual bool VLoadGameDelegate(TiXmlElement* pLevelData) { return true; }

    void UpdateSleepingActors();
    void MoveActorDelegate(IEventDataPtr pEventData);
    void RequestNewActorDelegate(IEventDataPtr pEventData);
    void CollideableTileCreatedDelegate(IEventDataPtr pEventData);
    void CreateStaticGeometryDelegate(IEventDataPtr pEventData);
    void RequestDestroyActorDelegate(IEventDataPtr pEventData);
    void ItemPickedUpDelegate(IEventDataPtr pEventData);
    void FinishedLevelDelegate(IEventDataPtr pEventData);
    void ActorEnteredBossAreaDelegate(IEventDataPtr pEventData);
    void BossFightStartedDelegate(IEventDataPtr pEventData);
    void IngameMenuEndLifeDelegate(IEventDataPtr pEventData);
    void WorldFinishedLoadingDelegate(IEventDataPtr pEventData);

    uint32 m_Lifetime;
    uint32 m_LevelTime;
    ProcessMgr* m_pProcessMgr;
    uint32 UpdateActors(uint32 msDiff);
    void AddToUpdateList(const StrongActorPtr& pActor);
    void RemoveFromUpdateList(uint32 actorId);

    ActorMap m_ActorMap;

    // Gli stessi personaggi di m_ActorMap, nello stesso ordine ma tutti in fila: un livello ne ha fino a
    // 4500 e quasi tutti dormono. Ripassare la mappa a ogni fotogramma costava 4 millesimi sulla Vita
    struct UpdateEntry
    {
        uint32 id;
        Actor* pActor;              // NULL: distrutto, da togliere
        double x, y;                // Dove dorme
        float zoneWidth, zoneHeight;
        bool bSleeping;
    };
    std::vector<UpdateEntry> m_UpdateList;
    std::vector<UpdateEntry>::iterator FindInUpdateList(uint32 actorId);
    std::vector<uint32> m_ReleasedList;
    std::vector<uint32> m_AwakeList;    // Righe di m_UpdateList da aggiornare in questo fotogramma
    bool m_bUpdateListHasHoles = false;
    Point m_ZoneCenter;
    Point m_LevelSize;
    uint32 m_LastActorId;
    GameState m_GameState;

    int m_HumanPlayersAttached;
    int m_HumanGamesLoaded;
    int m_AIPlayersAttached;

    GameViewList m_GameViews;
    ActorFactory* m_pActorFactory;

    bool m_Proxy;
    bool m_bRunning;
    bool m_bLevelLoadPending = false;

    bool m_RenderDiagnostics;
    shared_ptr<IGamePhysics> m_pPhysics;
    shared_ptr<LevelData> m_pCurrentLevel;
    shared_ptr<GameSaveMgr> m_pGameSaveMgr;

    int m_SelectedLevel;

    Point m_CurrentSpawnPosition;

    WeakActorPtr m_pClawActor;

private:
    void ExecuteStartupCommands(const std::string& startupCommandsFile);
    void CreateSinglePhysicsTile(int x, int y, const TileCollisionPrototype& proto);
    //void LoadGameWorkerThread(const char* pXmlLevelPath, float* pProgress, bool* pRet);

    void RegisterAllDelegates();
    void RemoveAllDelegates();
};

//=====================================================================================================================
// LevelData
//=====================================================================================================================

struct TileCollisionRectangle
{
    CollisionType collisionType;
    SDL_Rect collisionRect;
};

// Le parti solide di un quadretto
struct TileCollisionPrototype
{
    int32 id;
    uint32 width;
    uint32 height;
    std::vector<TileCollisionRectangle> collisionRectangles;
};

// Un riquadro dentro il quadretto
struct TileRect
{
    int32 left;
    int32 top;
    int32 right;
    int32 bottom;
};

// Come si comporta un quadretto: solido, scala, mortale...
struct TileDescription
{
    int tileId;
    int type;
    int width;
    int height;
    int insideAttrib;
    int outsideAttrib;
    TileRect rect;
    bool bUnderPlank;   // Sotto un'asse che si rompe
};

typedef std::map<int32, TileDescription> TileDescriptionMap;
typedef std::map<int32, TileCollisionPrototype> TileCollisionPrototypeMap;
typedef std::map<PickupType, int> PickupMap;

// Dati del livello
class LevelData
{
    friend class BaseGameLogic;

public:
    LevelData(int levelNumber, bool isNewGame, int loadedCheckpoint, const std::string& customLevel = "")
    {
        m_CustomLevel = customLevel;
        m_bIsNewGame = isNewGame;
        m_LeveNumber = levelNumber;
        m_LoadedCheckpoint = loadedCheckpoint;
    }

    LevelData()
    {
        m_LevelName = "Unknown";
        m_LevelAuthor = "Unknown";
        m_LevelCreatedDate = "Unknown";

        m_bIsNewGame = true;
        m_LeveNumber = -1;
        m_LoadedCheckpoint = -1;
    }

    std::string GetLevelName() const { return m_LevelName; }
    std::string GetLevelAuthor() const { return m_LevelAuthor; }
    std::string GetLevelCreatedDate() const { return m_LevelCreatedDate; }
    uint32 GetLevelNumber() const { return m_LeveNumber; }
    uint32 GetLoadedCheckpointNumber() const { return m_LoadedCheckpoint; }

    // I livelli personalizzati usano immagini e suoni di un livello del gioco; non si salvano
    bool IsCustom() const { return !m_CustomLevel.empty(); }
    const std::string& GetCustomLevel() const { return m_CustomLevel; }

    const PickupMap* GetLootedItems() { return &m_LootedPickupsMap; }

private:
    std::string m_LevelName;
    std::string m_LevelAuthor;
    std::string m_LevelCreatedDate;
    std::string m_CustomLevel;

    bool m_bIsNewGame;
    uint32 m_LeveNumber;
    uint32 m_LoadedCheckpoint;

    TileDescriptionMap m_TileDescriptionMap;
    TileCollisionPrototypeMap m_TileCollisionPrototypeMap;

    // Quante volte e' stato raccolto ogni oggetto
    PickupMap m_LootedPickupsMap;
    PickupMap m_TotalPickupsMap;
};

#endif
