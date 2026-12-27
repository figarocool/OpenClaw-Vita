#ifndef __BASEGAMEAPP_H__
#define __BASEGAMEAPP_H__

#include <tinyxml.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include "../SharedDefines.h"

#include "../UserInterface/Console.h"
#include "CommandHandler.h"
#include "../UserInterface/Touch/TouchManager.h"
#include "../UserInterface/KeyBindings.h"

const int DEFAULT_SCREEN_WIDTH = 1280;
const int DEFAULT_SCREEN_HEIGHT = 768;

#ifndef FAIL
#define FAIL(reason) do { LOG_ERROR(reason); IEventDataPtr pQuitEvent(new EventData_Quit_Game()); IEventMgr::Get()->VTriggerEvent(pQuitEvent); } while (0);
#endif

// Le opzioni scritte in config.xml: schermo, suono, lingua, percorsi
struct GameOptions
{
    void SetDefaults()
    {
        windowWidth = 1280;
        windowHeight = 780;
        scale = 1.0f;
        useVerticalSync = true;
#ifdef VITA
        wideScreen = 1;
#else
        wideScreen = 0;
#endif
        language = 0;
        isFullscreen = false;
        isFullscreenDesktop = false;

        frequency = 44100;
        soundChannels = 2;
        mixingChannels = 24;
        chunkSize = 2048;
        soundVolume = 50; // In percentuale
        musicVolume = 50; // In percentuale
        soundOn = true;
        musicOn = true;
        voiceOn = true;
        ambientOn = true;
        highDetail = true;
        frontLayer = true;
        stretchedMovies = true;
        gameArea = 10;
        midiRpcServerPath = "MidiProc.exe";

        fontNames.push_back("clacon.ttf");
        consoleFontName = "clacon.ttf";
        consoleFontSize = 20;

        rezArchive = "CLAW.REZ";
        customArchive = "ASSETS.ZIP";
        resourceCacheSize = 50;
        tempDir = ".";
        savesFile = "SAVES.XML";
        userDirectory = "";

        startupCommandsFile = "startup_commands.txt";

        moviesFile = "CLAW.FEC";
        playMovies = true;
        skipLogoMovies = false;
    }

    GameOptions()
    {
        SetDefaults();
    }

    void SetSavesFilePath(std::string savesPath) { savesFile = savesPath; }

    // Schermo
    int windowWidth;
    int windowHeight;
    double scale;
    bool useVerticalSync;
    int wideScreen;    // schermo 16:9: stessa altezza ma piu' livello ai lati, invece del 4:3
    int language;      // LanguageId: zero e' la lingua del sistema
    bool isFullscreen;
    bool isFullscreenDesktop;

    // Audio
    unsigned frequency;
    unsigned soundChannels;
    unsigned mixingChannels;
    unsigned chunkSize;
    int soundVolume;
    int musicVolume;
    bool soundOn;
    bool musicOn;

    // Scelte dei menu Audio e Display
    int voiceOn;            // frasi di Claw e dei nemici
    int ambientOn;          // suoni dell'ambiente
    int highDetail;         // luci e luccichii
    int frontLayer;         // piano davanti a tutto
    int stretchedMovies;    // se no filmati a righe alterne
    int gameArea;           // altezza del gioco, da 1 a 10

    std::string midiRpcServerPath;

    // Carattere
    std::vector<const char*> fontNames;
    std::string consoleFontName;
    unsigned consoleFontSize;

    // Dati del gioco
    std::string assetsFolder;
    std::string rezArchive;
    std::string customArchive;
    unsigned resourceCacheSize;
    std::string tempDir;
    std::string savesFile;
    // Solo per LINUX: di solito e' ~/.config/openclaw/
    std::string userDirectory;

    // Console
    ConsoleConfig consoleConfig;

    // File con i comandi da eseguire all'avvio del gioco
    std::string startupCommandsFile;

    // Filmati
    std::string moviesFile;
    bool playMovies;
    bool skipLogoMovies;
};

// Trucchi
struct GameCheats
{
    GameCheats()
    {
        showPhysicsDebug = false;

        clawInfiniteAmmo = false;
        clawInvincible = false;
        clawInfiniteJump = false;
        clawGodMode = false;
        clawRoidsMode = false;
        clawWimpMode = false;
        clawSuperJump = false;
        clawInfiniteLives = false;
        moonGoodies = false;
        superThrow = false;
        strongEnemies = false;
        noInfo = false;
        showObjects = false;
        showTime = false;
        ResetLevelLook();
    }

    // I codici che cambiano l'aspetto del livello finiscono col livello
    void ResetLevelLook()
    {
        hideFront = hideMain = hideBack = false;
        spookyClaw = haunted = devHeads = monolith = false;
        clawShadow = -1;
    }

    // Ambiente
    bool showPhysicsDebug;

    // Claw
    bool clawInfiniteAmmo;
    bool clawInvincible;
    bool clawInfiniteJump;

    // I codici dei trucchi
    bool clawGodMode;
    bool clawRoidsMode;
    bool clawWimpMode;
    bool clawSuperJump;
    bool clawInfiniteLives;
    bool moonGoodies;
    bool superThrow;
    bool strongEnemies;
    bool noInfo;
    bool showObjects;
    bool showTime;
    bool hideFront;
    bool hideMain;
    bool hideBack;
    bool spookyClaw;
    bool haunted;
    bool devHeads;
    bool monolith;
    int clawShadow;     // -1 spento, altrimenti quanto e' scura l'ombra (0-255)
};

// Qui va tutto quello che si vuole poter cambiare senza passare
// dall'XML. Lo usa soprattutto la console, per fare prove veloci
struct GlobalOptions
{
    GlobalOptions()
    {
        maxJumpSpeed = 8.8;
        maxFallSpeed = 14.0;
        idleSoundQuoteIntervalMs = 15000;
        platformSpeedModifier = 0.015;
        // Claw prima cammina, e dopo runningSpeedTime senza fermarsi comincia a correre.
        // Valori in metri al secondo, cioe' punti divisi per METERS_TO_PIXELS (75)
        runSpeed = 3.57f;           // passo
        runningSpeed = 4.41f;       // dopo runningSpeedTime
        runningSpeedTime = 1500;
        // Lasciando presto il tasto del salto, Claw tiene questa parte della velocita' che ha in quel
        // momento. E' una frazione e non una velocita' fissa perche' il salto accelera: con un valore
        // fisso i salti medi verrebbero troppo bassi.
        earlyJumpReleaseFactor = 0.70f;
        // Tenendo premuto il salto accelera: Claw parte con jumpStartSpeed e aumenta
        // di jumpHoldAcceleration, fino a maxJumpSpeed.
        jumpStartSpeed = 5.07f;         // 380 punti al secondo
        jumpHoldAcceleration = 8.19f;   // 614 punti al secondo quadrato
        // Altezza del salto piu' corto, in punti: con un tocco veloce si arriva sempre qui.
        // Da circa 65 ms in su conta quanto si tiene premuto (vedi PhysicsComponent).
        minJumpHeight = 45.0f;
        // Quanto frena Claw vicino alla cima, in multipli della sua gravita': cosi' non ci sbatte
        // contro ma rallenta. Con 0 non frena.
        jumpBrakeScale = 2.8f;
        // La cima a cui punta la frenata, in punti dello schermo da dove e' partito il salto.
        // Non e' m_MaxJumpHeight, che e' nella misura interna della fisica: 145 li' sono 136 punti qui.
        jumpBrakeApex = 136.0f;
        // Corpo di Claw in Box2D: quanto pesa e quanto e' alto in punti.
        // Trovati provando e legati a maxJumpSpeed: cambiare il peso cambia
        // anche l'altezza del salto, quindi dopo va riprovato.
        clawGravityScale = 3.3;
        clawBodyHeight = 101;
        powerupRunSpeed = 5.5f;
        maxJumpHeight = 150;
        powerupMaxJumpHeight = 200;
        startLookUpOrDownTime = 1500;
        freezeTime = 2000;
        maxLookUpOrDownDistance = 250;
        lookUpOrDownSpeed = 250;
        clawRunningSpeed = 5.0;
        //springBoardSpringHeight = 450;
        springBoardSpringSpeed = 11;
        clawHighFallPoseHeight = 600.0f;
        clawHardLandingHeight = 1000.0f;
        loadAllLevelSaves = false;
        showFps = true;
        showPosition = true;
    }

    double maxJumpSpeed;
    double maxFallSpeed;
    int idleSoundQuoteIntervalMs;
    double platformSpeedModifier;
    float runSpeed;
    float runningSpeed;
    int runningSpeedTime;
    float earlyJumpReleaseFactor;
    float jumpStartSpeed;
    float jumpHoldAcceleration;
    float minJumpHeight;
    float jumpBrakeScale;
    float jumpBrakeApex;
    double clawGravityScale;
    int clawBodyHeight;
    float powerupRunSpeed;
    float maxJumpHeight;
    float powerupMaxJumpHeight;
    int startLookUpOrDownTime;
    int freezeTime;
    int maxLookUpOrDownDistance;
    int lookUpOrDownSpeed; 
    std::string scoreScreenPalPath;
    double clawRunningSpeed;
    //int springBoardSpringHeight;
    double springBoardSpringSpeed;
    // Le due altezze di una lunga caduta, in punti. Oltre la prima Claw cambia posa mentre
    // e' ancora in aria. Dalla seconda in su, quando tocca terra prende una botta e per
    // 400 ms non si muove.
    float clawHighFallPoseHeight;
    float clawHardLandingHeight;
    bool loadAllLevelSaves;
    bool showFps;
    bool showPosition;
};

// Come si comanda il gioco: tasti e tocco
struct ControlOptions
{
    ControlOptions() {
        useAlternateControls = false;
        touchScreen.enable = false;
        touchScreen.distanceThreshold = 0.1;
        touchScreen.timeThreshold = 100;
    }
    bool useAlternateControls;
    // Quelli di partenza dipendono da useAlternateControls, poi valgono i tasti in config.xml
    KeyBindings keyBindings;
    struct {
        bool enable;
        float distanceThreshold;
        unsigned int timeThreshold;
    } touchScreen;
};

// Opzioni che servono per le prove
struct DebugOptions
{
    DebugOptions()
    {
        cpuDelayMs = 0;
        bSkipBossFightIntro = false;
        bSkipMenu = false;
        lastImplementedLevel = 7;
        skipMenuToLevel = 9;
        telemetryMode = false;
        telemetryObjects = false;
        noEnemies = false;
        // --start-pos X,Y: da dove parte Claw, per le prove. All'inizio del primo livello c'e' un arco
        // che taglia i salti alti: per misurarli bisogna andare altrove.
        startPosX = startPosY = 0.0;
        bHasStartPos = false;
    }

    int cpuDelayMs;
    bool bSkipMenu;
    int lastImplementedLevel;
    int skipMenuToLevel;
    std::string customLevel;    // livello personalizzato da aprire subito
    bool bSkipBossFightIntro;
    bool telemetryMode;
    bool telemetryObjects;
    bool noEnemies;
    double startPosX;
    double startPosY;
    bool bHasStartPos;
};

// Nome e dati di un livello
struct LevelMetadata
{
    int levelNumber;
    std::string levelName;
    std::map<std::string, ActorPrototype> logicToActorPrototypeMap;
    std::map<int, Point> checkpointNumberToSpawnPositionMap;
    std::map<int, Point> tileIdToTopLadderEndMap;
    std::string tileDeathEffectType;
    Point tileDeathEffectOffset;
};

class EventMgr;
class BaseGameLogic;
class HumanView;
class ResourceCache;
class IResourceMgr;
class Audio;

typedef std::map<std::string, std::string> LocalizedStringsMap;
typedef std::map<std::string, TTF_Font*> FontMap;
typedef std::map<ActorPrototype, const TiXmlElement*> ActorXmlPrototypeMap;
typedef std::map<int, shared_ptr<LevelMetadata>> LevelMetadataMap;

// Il programma: apre la finestra, carica le opzioni e fa girare il gioco
class BaseGameApp
{
    // Chi esegue i comandi puo' toccare tutto
    friend class CommandHandler;
    friend class CheatCodes;
    friend class BaseGameLogic;
    friend void Loop(void *instance);

public:
    BaseGameApp();

    // Va scritta nella classe derivata
    virtual const char* VGetGameTitle() = 0;
    virtual const char* VGetGameAppDirectory() = 0;
    virtual BaseGameLogic* VCreateGameAndView() = 0;

    // Icona?

    virtual bool Initialize(int argc, char** argv);
    virtual void VPostInitialize() { }
    virtual void Terminate();

    // Eventi di tastiera, mouse e joypad
    void OnEvent(SDL_Event& event);
    // Per le prove: un tasto premuto o lasciato, subito
    void PressKey(SDL_Keycode key, bool bDown);
    void OnDisplayChange(int newWidth, int newHeight);
    // Joypad
    void OnPadButton(int button, bool bPressed);
    void OnPadAxis(Sint16 value, int negButton, int posButton, bool& negHeld, bool& posHeld);
    void MapWindowPointToFrame(Sint32* pX, Sint32* pY);
    void VOnRestore();
    void VOnMinimized();

    // Ciclo principale
    int32 Run();
    void ReportObjects();
    bool WaitForStep();
    void StepLoop();

    // A disposizione del motore
    bool LoadStrings(std::string language);
    std::string GetString(std::string stringId);
    // Lingua dei dati del gioco (CLAW.REZ), per esempio "en", o "pl" per "Kapitan Pazur"
    const std::string& GetGameDataLanguage() const { return m_GameDataLanguage; }
    Point GetScale() { return m_Scale; }
    void SetScale(Point scale);
    uint32 GetWindowFlags();

    inline SDL_Renderer* GetRenderer() const { return m_pRenderer; }
    // TODO: probabilmente perde memoria
    inline WapPal* GetCurrentPalette() const { return m_pPalette; }
    void SetCurrentPalette(WapPal* palette) { m_pPalette = palette; }
    // Superata: usare GetResourceMgr()
    std::shared_ptr<ResourceCache> GetResourceCache() const;
    inline IResourceMgr* GetResourceMgr() const { return m_pResourceMgr; }

    BaseGameLogic* GetGameLogic() const { return m_pGame; }
    HumanView* GetHumanView() const;

    SDL_Window* GetWindow() const { return m_pWindow; }
    Point GetWindowSize() { return m_WindowSize; }
    void SetFullscreen(bool isFullscreen);
    bool IsFullscreen() const;
    void SetWindowSize(int width, int height, double scale);
    Point GetWindowSizeScaled() { return Point(m_WindowSize.x / GetScale().x, m_WindowSize.y / GetScale().y); }
    void RequestWindowSizeChange(Point newSize, bool fullscreen);

    inline EventMgr* GetEventMgr() const { return m_pEventMgr; }

    TTF_Font* GetConsoleFont() const { return m_pConsoleFont; }

    Audio* GetAudio() const { return m_pAudio; }

    bool LoadGameOptions(const char* inConfigFile = "config.xml");
    void SaveGameOptions();

    bool LoadLevel(const char* levelResource);

    const GameCheats* GetGameCheats() const { return &m_GameCheats; }
    const ConsoleConfig* GetConsoleConfig() const { return &m_GameOptions.consoleConfig; }
    GameOptions* GetGameConfig() { return &m_GameOptions; }
    // Scelte del menu per nome; NULL se il nome non esiste
    int* GetMenuOption(const std::string& name);
    // Mette in pratica la lingua e il formato dello schermo appena scelti
    void ApplyLanguage();
    void ApplyScreenFormat();
    const GlobalOptions* GetGlobalOptions() const { return &m_GlobalOptions; }
    const ControlOptions* GetControlOptions() const { return &m_ControlOptions; }
    KeyBindings* GetKeyBindings() { return &m_ControlOptions.keyBindings; }
    const DebugOptions* GetDebugOptions() const { return &m_DebugOptions; }

    TiXmlElement* GetActorPrototypeElem(ActorPrototype proto);

    // La scheda di chi nasce sempre uguale e cambia solo posto. Resta del gioco: non va cancellata,
    // e chi la usa deve scriverci la posizione ogni volta
    TiXmlElement* GetReusableActorElem(ActorPrototype proto);
    void PrepareLevelActors(int level);

    const shared_ptr<LevelMetadata> GetLevelMetadata(int levelNumber) const;

    void RegisterTouchRecognizers(ITouchHandler &touchHandler);

protected:
    virtual void VRegisterGameEvents() { }
    virtual bool VPerformStartupTests();

    BaseGameLogic* m_pGame;
    IResourceMgr* m_pResourceMgr;
    EventMgr* m_pEventMgr;
    TTF_Font* m_pConsoleFont;
    Audio* m_pAudio;
    TouchManager *m_pTouchManager;

    LocalizedStringsMap m_LocalizedStringsMap;
    std::string m_GameDataLanguage;
    FontMap m_FontMap;

    void ReadMenuOptions(TiXmlElement* pElem, bool bAudio);
    GameOptions m_GameOptions;

private:
    bool InitializeDisplay(GameOptions& gameOptions);
    bool InitializeAudio(GameOptions& gameOptions);
    bool InitializeResources(GameOptions& gameOptions);
    bool InitializeFont(GameOptions& gameOptions);
    bool InitializeLocalization(GameOptions& gameOptions);
    bool InitializeTouchManager(GameOptions& gameOptions);
    bool InitializeEventMgr();
    bool ReadConsoleConfig();
    bool ReadActorXmlPrototypes(GameOptions& gameOptions);
    bool ReadLevelMetadata(GameOptions& gameOptions);

    void RegisterEngineEvents();

    // Risposte agli eventi
    void RegisterAllDelegates();
    void RemoveAllDelegates();

    void QuitGameDelegate(IEventDataPtr pEventData);

    TiXmlDocument CreateAndReturnDefaultConfig(const char* inConfigFile);

    SDL_Window* m_pWindow;
    SDL_Renderer* m_pRenderer;
    SDL_Texture* m_pFrameTexture;
    SDL_Texture* m_pOtherFrameTexture;      // La stessa nell'altro formato, pronta per il cambio dal menu
    // L'immagine su cui disegna il gioco, grande come m_WindowSize
    bool CreateFrameTextures();
    WapPal* m_pPalette;

    bool m_IsRunning;
    bool m_QuitRequested;
    bool m_IsQuitting;

    Point m_WindowSize;
    // Tenuto qui: la SDL su Windows lo azzera quando si passa a schermo intero
    Point m_Scale = Point(1.0, 1.0);

    GameCheats m_GameCheats;
    GlobalOptions m_GlobalOptions;
    ControlOptions m_ControlOptions;
    DebugOptions m_DebugOptions;

    ActorXmlPrototypeMap m_ActorXmlPrototypeMap;
    std::map<ActorPrototype, TiXmlElement*> m_MergedPrototypeMap;      // Schede gia' unite a quelle da cui derivano
    std::map<ActorPrototype, TiXmlElement*> m_ReusableActorMap;   // Vedi GetReusableActorElem

    TiXmlElement* MergeActorPrototype(ActorPrototype proto);
    void ClearPrototypeCopies();
    LevelMetadataMap m_LevelMetadataMap;
};

extern BaseGameApp* g_pApp;

#endif
