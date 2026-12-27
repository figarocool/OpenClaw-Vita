#include "../Util/SpeedLog.h"
#include "../Language/Language.h"
#include "../Actor/Components/EnemyAI/EnemyAIComponent.h"
#include "../Resource/ResourceCache.h"
#include "../Audio/Audio.h"
#include "../Events/EventMgr.h"
#include "../Events/EventMgrImpl.h"
#include "../Events/Events.h"
#include "BaseGameLogic.h"
#include "../UserInterface/HumanView.h"
#include "../Resource/ResourceMgr.h"
#include "../Graphics2D/Image.h"

// Resource loaders
#include "../Resource/Loaders/DefaultLoader.h"
#include "../Resource/Loaders/XmlLoader.h"
#include "../Resource/Loaders/WwdLoader.h"
#include "../Resource/Loaders/PalLoader.h"
#include "../Resource/Loaders/PidLoader.h"
#include "../Resource/Loaders/AniLoader.h"
#include "../Resource/Loaders/WavLoader.h"
#include "../Resource/Loaders/MidiLoader.h"
#include "../Resource/Loaders/PcxLoader.h"
#include "../Resource/Loaders/PngLoader.h"

#include "../Actor/Components/PositionComponent.h"
#include "../Actor/Components/PhysicsComponent.h"
#include "../Actor/Components/AnimationComponent.h"
#include "../Actor/Components/RenderComponent.h"
#include "../Physics/ClawPhysics.h"
#include "../Actor/Components/ControllerComponents/HealthComponent.h"
#include "../Actor/Components/ControllerComponents/ScoreComponent.h"
#include "../Actor/Components/ControllerComponents/AmmoComponent.h"
#include "../Actor/Components/ControllerComponents/LifeComponent.h"
#include "BaseGameApp.h"
#include "TestPlayer.h"
#include "../Audio/VitaMusic.h"

#ifdef VITA
#include <psp2/power.h>
#endif

#include <cctype>

#include "../Network/Race.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

TiXmlElement* CreateDefaultDisplayConfig();
TiXmlElement* CreateDefaultAudioConfig();
TiXmlElement* CreateDefaultFontConfig();
TiXmlElement* CreateDefaultAssetsConfig();
TiXmlDocument CreateDefaultConfig();

BaseGameApp* g_pApp = NULL;

BaseGameApp::BaseGameApp()
{
    g_pApp = this;

    m_pGame = NULL;
    m_pEventMgr = NULL;
    m_pWindow = NULL;
    m_pRenderer = NULL;
    m_pFrameTexture = NULL;
    m_pOtherFrameTexture = NULL;
    m_pPalette = NULL;
    m_pAudio = NULL;
    m_pConsoleFont = NULL;
    m_pTouchManager = nullptr;
    m_IsRunning = false;
    m_QuitRequested = false;
    m_IsQuitting = false;
}

bool BaseGameApp::Initialize(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--telemetry")
        {
            m_DebugOptions.telemetryMode = true;
        }
        else if (arg == "--telemetry-objects")
        {
            m_DebugOptions.telemetryObjects = true;
        }
        else if (arg == "--skip-menu")
        {
            m_DebugOptions.bSkipMenu = true;
        }
        else if (arg == "--level" && i + 1 < argc)
        {
            m_DebugOptions.bSkipMenu = true;
            m_DebugOptions.skipMenuToLevel = std::atoi(argv[++i]);
        }
        else if (arg == "--custom" && i + 1 < argc)
        {
            m_DebugOptions.bSkipMenu = true;
            m_DebugOptions.customLevel = argv[++i];
        }
        else if (arg == "--no-enemies")
        {
            m_DebugOptions.noEnemies = true;
        }
        else if (arg == "--start-pos" && i + 1 < argc)
        {
            // "X,Y" in world pixels, the same frame the Proton side's
            // ObjectA X/Y uses, so one coordinate serves all three builds.
            std::string spec = argv[++i];
            size_t comma = spec.find(',');
            if (comma != std::string::npos)
            {
                m_DebugOptions.startPosX = std::atof(spec.substr(0, comma).c_str());
                m_DebugOptions.startPosY = std::atof(spec.substr(comma + 1).c_str());
                m_DebugOptions.bHasStartPos = true;
            }
        }
    }

    RegisterEngineEvents();
    VRegisterGameEvents();

    // Initialization sequence
    if (!InitializeEventMgr()) return false;
    if (!InitializeDisplay(m_GameOptions)) return false;
    if (!InitializeAudio(m_GameOptions)) return false;
    if (!InitializeFont(m_GameOptions)) return false;

#ifdef VITA
    if (m_pRenderer && m_pConsoleFont)
    {
        SDL_SetRenderDrawColor(m_pRenderer, 0, 0, 0, 255);
        SDL_RenderClear(m_pRenderer);

        SDL_Color white = { 255, 255, 255, 255 };
        SDL_Surface* surface = TTF_RenderUTF8_Blended(m_pConsoleFont, Tr("Loading assets, please wait...").c_str(), white);
        if (surface)
        {
            SDL_Texture* texture = SDL_CreateTextureFromSurface(m_pRenderer, surface);
            if (texture)
            {
                int w = (int)m_WindowSize.x;
                int h = (int)m_WindowSize.y;
                int texW = 0;
                int texH = 0;
                SDL_QueryTexture(texture, NULL, NULL, &texW, &texH);
                SDL_Rect dstRect = { (w - texW) / 2, (h - texH) / 2, texW, texH };
                SDL_RenderCopy(m_pRenderer, texture, NULL, &dstRect);
                SDL_DestroyTexture(texture);
            }
            SDL_FreeSurface(surface);
        }
        Util::RenderPresent(m_pRenderer);
    }
#endif

    if (!InitializeResources(m_GameOptions)) return false;
#ifdef VITA
    // Dopo l'indice di CLAW.REZ: leggendo insieme dalla scheda si rallentano a vicenda.
    // Senza strumenti il gioco va avanti lo stesso, ma senza musica
    VitaMusic::Init();
#endif
    if (!InitializeLocalization(m_GameOptions)) return false;
    if (!InitializeTouchManager(m_GameOptions)) return false;
    if (!ReadActorXmlPrototypes(m_GameOptions)) return false;
    if (!ReadLevelMetadata(m_GameOptions)) return false;

    RegisterAllDelegates();

    m_pGame = VCreateGameAndView();
    if (!m_pGame)
    {
        LOG_ERROR("Failed to initialize game logic.");
        return false;
    }

#ifndef VITA
    // Sulla Vita durava mezzo minuto, e il primo livello butta via tutto (vedi VLoadGame)
    m_pResourceMgr->VPreload("/CLAW/*", NULL, ORIGINAL_RESOURCE);
    m_pResourceMgr->VPreload("/GAME/*", NULL, ORIGINAL_RESOURCE);
    m_pResourceMgr->VPreload("/STATES/*", NULL, ORIGINAL_RESOURCE);
#endif

    m_pResourceMgr->VPreload("*", NULL, CUSTOM_RESOURCE);

    if (!VPerformStartupTests())
    {
        LOG_ERROR("Failed to pass certain startup tests.");
        return false;
    }

    m_IsRunning = true;

    return true;
}

void BaseGameApp::Terminate()
{
    LOG("Terminating...");

    // Has to be done before audio and window are destroyed since current state is taken from them
    SaveGameOptions();

    RemoveAllDelegates();

    SAFE_DELETE(m_pGame);
    SAFE_DELETE(m_pAudio);
    SAFE_DELETE(m_pTouchManager);
    SAFE_DELETE(m_pEventMgr);
    SAFE_DELETE(m_pResourceMgr);
    if (m_pConsoleFont) {
        TTF_CloseFont(m_pConsoleFont);
        m_pConsoleFont = nullptr;
    }
    // Le immagini vanno liberate prima di chi le ha create, altrimenti il gioco puo' chiudersi con un errore
    SDL_DestroyTexture(m_pFrameTexture);
    SDL_DestroyTexture(m_pOtherFrameTexture);
    SDL_DestroyRenderer(m_pRenderer);
    SDL_DestroyWindow(m_pWindow);

    ClearPrototypeCopies();
    for (auto &actorProto : m_ActorXmlPrototypeMap) {
        delete actorProto.second;
    }
    m_ActorXmlPrototypeMap.clear();
}

#define STARTUP_TEST(condition, error) \
{ \
    if (!(condition)) \
    { \
       LOG_ERROR((error)); \
       bTestsOk = false; \
    } \
} \

#define STARTUP_TEST_FILE_PRESENCE_IN_RESCACHE(filePath, resCacheName, error) \
{ \
    std::vector<std::string> matchedFiles = m_pResourceMgr->VMatch((filePath), (resCacheName)); \
    STARTUP_TEST(matchedFiles.size() > 0, error); \
    if (bTestsOk) \
    { \
        std::string filePathCopy = (filePath); \
        std::transform(filePathCopy.begin(), filePathCopy.end(), filePathCopy.begin(), (int(*)(int)) std::tolower); \
        STARTUP_TEST(matchedFiles.size() == 1, "More than 1 file found"); \
        STARTUP_TEST(matchedFiles[0] == (filePathCopy), (error)); \
    } \
} \


// Durata di un fotogramma nelle prove a passi, in millesimi
static int s_StepTime = 16;

bool BaseGameApp::VPerformStartupTests()
{
    bool bTestsOk = true;

    // Base SDL video, audio and events
    STARTUP_TEST(SDL_WasInit(SDL_INIT_VIDEO), "SDL Video subsystem is unitialized");
    STARTUP_TEST(SDL_WasInit(SDL_INIT_AUDIO), "SDL Audio subsystem is unitialized");
    STARTUP_TEST(SDL_WasInit(SDL_INIT_EVENTS), "SDL Event subsystem is unitialized");
    STARTUP_TEST(m_pWindow != NULL, "SDL Window is NULL");
    STARTUP_TEST(m_pRenderer != NULL, "SDL Renderer is NULL");
    
    // Game logic
    STARTUP_TEST(m_pGame != NULL, "Game Logic is NULL");

    // Game view
    STARTUP_TEST(GetHumanView() != NULL, "Human View is NULL");

    // Event manager
    STARTUP_TEST(IEventMgr::Get() != NULL, "Event manager is unitialized");

    // Audio manager
    STARTUP_TEST(m_pAudio != NULL, "Audio manager is unitialized");

    // Resources
    STARTUP_TEST(m_pResourceMgr->VHasResourceCache(ORIGINAL_RESOURCE), std::string(ORIGINAL_RESOURCE) + " is not part of ResourceMgr");
    STARTUP_TEST(m_pResourceMgr->VHasResourceCache(CUSTOM_RESOURCE), std::string(CUSTOM_RESOURCE) + " is not part of ResourceMgr");

    // Files located in my custom ASSETS.ZIP
    STARTUP_TEST_FILE_PRESENCE_IN_RESCACHE(
        "/ACTOR_PROTOTYPES/LEVEL1/LEVEL1_SOLDIER.XML", 
        CUSTOM_RESOURCE, 
        "/ACTOR_PROTOTYPES/LEVEL1/LEVEL1_SOLDIER.XML not found in: " + std::string(CUSTOM_RESOURCE));

    STARTUP_TEST_FILE_PRESENCE_IN_RESCACHE(
        "/ACTOR_PROTOTYPES/LEVEL1/LEVEL1_OFFICER.XML",
        CUSTOM_RESOURCE,
        "/ACTOR_PROTOTYPES/LEVEL1/LEVEL1_OFFICER.XML not found in: " + std::string(CUSTOM_RESOURCE));

    return bTestsOk;
}

void BaseGameApp::StepLoop() {
    static uint32 lastTime = SDL_GetTicks();
    SDL_Event event;
    Touch_Event touchEvent;
    static int consecutiveLagSpikes = 0;

    if (m_IsRunning)
    {
        //PROFILE_CPU("MAINLOOP");
        SpeedLog::Get().StartFrame();

        uint32 now = SDL_GetTicks();
        uint32 elapsedTime = now - lastTime;
        if (const uint32 frameTime = Util::TakeFrameTime())
        {
            elapsedTime = frameTime;
        }
        lastTime = now;

        // This occurs when recovering program from background or after load
        // We want to ignore these situations
        if (elapsedTime > 1000)
        {
            consecutiveLagSpikes++;
            if (consecutiveLagSpikes > 10)
            {
                LOG_ERROR("Experiencing lag spikes, " + ToStr(consecutiveLagSpikes) + "high latency frames in a row");
            }
            return;
        }
        consecutiveLagSpikes = 0;

        if (m_DebugOptions.telemetryObjects && m_pGame && m_pGame->GetClawActor())
        {
            if (!WaitForStep())
            {
                m_IsRunning = false;
                return;
            }
            elapsedTime = s_StepTime;
            lastTime = SDL_GetTicks();
        }

        if (TestPlayer::Get().IsActive() && m_pGame)
        {
#ifndef VITA
            // Su PC si gioca piu' in fretta che si puo', sempre a 60 fotogrammi per ogni secondo di gioco
            // (OPENCLAW_PASSO cambia la durata di un fotogramma, per imitare una macchina lenta)
            static const char* s_pStep = SDL_getenv("OPENCLAW_PASSO");
            elapsedTime = s_pStep ? std::atoi(s_pStep) : 16;
#else
            if (TestPlayer::Get().IsFast())
            {
                elapsedTime = 17;
            }
#endif
            if (!TestPlayer::Get().Update(elapsedTime))
            {
                m_IsRunning = false;
            }
        }
        if (SpeedLog::Get().IsActive() && m_pGame && m_pGame->GetClawActor())
        {
            const Point position = m_pGame->GetClawActor()->GetPositionComponent()->GetPosition();
            bool bInWall = false;
            for (int y = -50; y <= 50 && m_pGame->VGetGamePhysics(); y += 25)
            {
                // Claw e' largo 33 punti: conta anche solo un fianco dentro il muro
                for (int x = -14; x <= 14; x += 14)
                {
                    bInWall |= m_pGame->VGetGamePhysics()->VGetTileType((int)position.x + x, (int)position.y + y) == CollisionType_Solid;
                }
            }
            SpeedLog::Get().SetPlace(m_DebugOptions.skipMenuToLevel, position.x, position.y, bInWall);
        }

        // Handle all input events
        {
            SpeedLog::Timer timer(SpeedLog::Part_Events);
            while (SDL_PollEvent(&event))
            {
                OnEvent(event);
            }
        }

        // Handle all touch events
        if (m_pTouchManager) {
            m_pTouchManager->Update();
            while (m_pTouchManager->PollEvent(&touchEvent)) {
                OnEvent(touchEvent.sdlEvent);
            }
        }

        if (m_pGame)
        {
            // Update game
            {
                //PROFILE_CPU("ONLY GAME UPDATE");
                SpeedLog::Timer timer(SpeedLog::Part_Logic);
                IEventMgr::Get()->VUpdate(20); // Allow event queue to process for up to 20 ms
                m_pGame->VOnUpdate(elapsedTime);
            }

            // --start-pos: move Claw once, on the first frame he exists.
            //
            // EventData_Teleport_Actor is the existing path and does all three
            // halves of the job -- ClawGameLogic::TeleportActorDelegate sets
            // the Box2D transform, sets the PositionComponent, and fires
            // EventData_Move_Actor so the camera follows. Doing any of those by
            // hand would leave one of the others behind.
            //
            // The flag is cleared rather than tracked separately, so this is a
            // one-shot: Claw is placed and then behaves normally, including
            // falling to whatever ground is under the destination.
            if (m_DebugOptions.bHasStartPos)
            {
                StrongActorPtr pClaw = m_pGame->GetClawActor();
                if (pClaw)
                {
                    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                        new EventData_Teleport_Actor(
                            pClaw->GetGUID(),
                            Point(m_DebugOptions.startPosX, m_DebugOptions.startPosY))));
                    m_DebugOptions.bHasStartPos = false;
                }
            }

            // Render game
            for (auto &pGameView : m_pGame->m_GameViews)
            {
                //PROFILE_CPU("ONLY RENDER");
                SpeedLog::Timer timer(SpeedLog::Part_Drawing);
                pGameView->VOnRender(elapsedTime);
            }
            
            //m_pGame->VRenderDiagnostics();

            if (m_DebugOptions.telemetryMode)
            {
                StrongActorPtr pClaw = m_pGame->GetClawActor();
                if (pClaw)
                {
                    auto pPos = MakeStrongPtr(pClaw->GetComponent<PositionComponent>(PositionComponent::g_Name));
                    auto pPhys = MakeStrongPtr(pClaw->GetComponent<PhysicsComponent>(PhysicsComponent::g_Name));
                    auto pAnim = MakeStrongPtr(pClaw->GetComponent<AnimationComponent>(AnimationComponent::g_Name));
                    if (pPos && pPhys)
                    {
                        // vx/vy are the body's real velocity. m_CurrentSpeed is the
                        // controller's movement intent, whose x is only read for its
                        // sign (PhysicsComponent picks +-runSpeed from it), so it is
                        // reported separately rather than passed off as a velocity.
                        Point velocity = pPhys->GetVelocity();
                        Point intent = pPhys->GetCurrentSpeed();

                        // The pose on screen, as an animation name and as the image
                        // id of the frame being shown. The image id is what makes the
                        // comparison three-way: the Proton builds have no animation
                        // names to read, but they do hold the current image id in
                        // ObjectA (+0x17C on the original), and all three builds draw
                        // it from the same CLAW.REZ, so the numbers mean the same
                        // thing on both sides.
                        std::string animName = "-";
                        int animImageId = -1;
                        if (pAnim && pAnim->GetCurrentAnimation())
                        {
                            animName = pAnim->GetCurrentAnimationName();
                            animImageId = (int)pAnim->GetCurrentAnimation()
                                ->GetCurrentAnimationFrame()->imageId;
                        }

                        printf("{\"telemetry\":true,\"t\":%u,\"x\":%.1f,\"y\":%.1f,\"vx\":%.2f,\"vy\":%.2f,\"cmd_x\":%.2f,\"cmd_y\":%.2f,\"sprint_ms\":%u,\"jumping\":%s,\"falling\":%s,\"fall_h\":%.1f,\"anim\":\"%s\",\"img\":%d}\n",
                            now, pPos->GetX(), pPos->GetY(),
                            MetersToPixels((float)velocity.x),
                            MetersToPixels((float)velocity.y),
                            MetersToPixels((float)intent.x),
                            MetersToPixels((float)intent.y),
                            (unsigned int)pPhys->GetRunningSpeedTimerMs(),
                            pPhys->IsJumping() ? "true" : "false",
                            pPhys->IsFalling() ? "true" : "false",
                            pPhys->GetFallHeight(),
                            animName.c_str(),
                            animImageId);
                        fflush(stdout);
                    }
                }
            }
        }

        // Artificially decrease fps. Configurable from console
        Util::Sleep(m_DebugOptions.cpuDelayMs);
    }
}

void Loop(void *instance) {
    auto self = static_cast<BaseGameApp*>(instance);
    self->StepLoop();
#ifdef __EMSCRIPTEN__
    if (!self->m_IsRunning) {
        emscripten_cancel_main_loop();
    }
#endif
}

// Un tasto premuto o lasciato dalle prove, subito
void BaseGameApp::PressKey(SDL_Keycode key, bool bDown)
{
    SDL_Event event;
    SDL_memset(&event, 0, sizeof(event));
    event.type = bDown ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.state = bDown ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.sym = key;
    event.key.keysym.scancode = SDL_GetScancodeFromKey(key);
    const_cast<Uint8*>(SDL_GetKeyboardState(NULL))[event.key.keysym.scancode] = event.key.state;
    OnEvent(event);
}

// Per le prove a confronto con l'originale: il gioco avanza solo quando riceve "passi N" e
// i tasti arrivano al fotogramma esatto ("giu NOME", "su NOME", "teleport X Y", "health N").
// Restituisce falso se non c'e' piu' nessuno a comandare.
bool BaseGameApp::WaitForStep()
{
    static int steps = 0;
    static bool bStarted = false;
    while (steps <= 0)
    {
        if (bStarted)
        {
            ReportObjects();
        }
        char line[128];
        if (!fgets(line, sizeof(line), stdin))
        {
            return false;
        }
        char name[32] = "";
        double x = 0, y = 0;
        int number = 0;
        StrongActorPtr pClaw = m_pGame->GetClawActor();
        if (sscanf(line, "passi %d", &number) == 1)
        {
            steps = number;
            bStarted = true;
            break;
        }
        bStarted = false;
        if (sscanf(line, "giu %31[^\n]", name) == 1 || sscanf(line, "su %31[^\n]", name) == 1)
        {
            PressKey(SDL_GetKeyFromName(name), line[0] == 'g');
        }
        else if (pClaw && sscanf(line, "teleport %lf %lf", &x, &y) == 2)
        {
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Teleport_Actor(pClaw->GetGUID(), Point(x, y))));
        }
        else if (pClaw && sscanf(line, "health %d", &number) == 1)
        {
            pClaw->GetRawComponent<HealthComponent>(true)->SetCurrentHealth(number);
        }
        else if (sscanf(line, "millesimi %d", &number) == 1 && number > 0)
        {
            // Passi piu' lunghi: come su una macchina lenta
            s_StepTime = number;
        }
        else if (strncmp(line, "senza nemici", 12) == 0)
        {
            // Per provare gli oggetti da soli
            for (const auto& entry : m_pGame->GetActors())
            {
                if (entry.second && entry.second->GetRawComponent<EnemyAIComponent>() != NULL)
                {
                    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(entry.first)));
                }
            }
        }
        else if (sscanf(line, "orologio %d", &number) == 1)
        {
            m_pGame->SetLevelTime(number);
        }
        else if (pClaw && sscanf(line, "vite %d", &number) == 1)
        {
            pClaw->GetRawComponent<LifeComponent>(true)->SetCurrentLives(number);
        }
    }
    steps--;
    return true;
}

// Scrive Claw e tutto quello che gli sta attorno
void BaseGameApp::ReportObjects()
{
    StrongActorPtr pClaw = m_pGame->GetClawActor();
    if (!pClaw)
    {
        return;
    }

    const Point center = pClaw->GetPositionComponent()->GetPosition();
    std::string line = "OBJ {\"t\":" + ToStr((int)SDL_GetTicks()) +
        ",\"score\":" + ToStr(pClaw->GetRawComponent<ScoreComponent>(true)->GetScore()) +
        ",\"lives\":" + ToStr(pClaw->GetRawComponent<LifeComponent>(true)->GetLives());
    AmmoComponent* pAmmo = pClaw->GetRawComponent<AmmoComponent>(true);
    line += ",\"ammo\":[" + ToStr(pAmmo->GetRemainingAmmo(AmmoType_Pistol)) + "," + ToStr(pAmmo->GetRemainingAmmo(AmmoType_Magic)) + "," +
        ToStr(pAmmo->GetRemainingAmmo(AmmoType_Dynamite)) + "],\"o\":[";
    bool bFirst = true;
    for (const auto& entry : m_pGame->GetActors())
    {
        const StrongActorPtr& pActor = entry.second;
        if (!pActor || !pActor->GetPositionComponent())
        {
            continue;
        }
        const Point position = pActor->GetPositionComponent()->GetPosition();
        if (pActor != pClaw && (fabs(position.x - center.x) > 900 || fabs(position.y - center.y) > 700))
        {
            continue;
        }
        int image = -1;
        std::string animation;
        AnimationComponent* pAnimation = pActor->GetRawComponent<AnimationComponent>();
        if (pAnimation && pAnimation->GetCurrentAnimation())
        {
            image = (int)pAnimation->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId;
            animation = pAnimation->GetCurrentAnimationName();
            // Gli oggetti a tempo cambiano immagine senza passare dall'animazione
            ActorRenderComponent* pRender = pActor->GetRawComponent<ActorRenderComponent>();
            for (const AnimationFrame& frame : pAnimation->GetCurrentAnimation()->GetAnimFrames())
            {
                if (pRender && frame.imageName == pRender->GetImageName())
                {
                    image = (int)frame.imageId;
                    break;
                }
            }
        }
        HealthComponent* pHealth = pActor->GetRawComponent<HealthComponent>();
        line += (bFirst ? "[" : ",[") + ToStr(entry.first) + ",\"" + pActor->GetName() + "\"," + ToStr((int)position.x) + "," +
            ToStr((int)position.y) + "," + ToStr(image) + "," + ToStr(pHealth ? pHealth->GetHealth() : -1) + ",\"" + animation + "\"," +
            ToStr(ActorRenderComponent::GetDepthOf(pActor)) + "]";
        bFirst = false;
    }
    printf("%s]}\n", line.c_str());
    fflush(stdout);
}

//=====================================================================================================================
// BaseGameApp::Run - Main game loop
//
//    Handle events -> update game -> render views
//=====================================================================================================================

int32 BaseGameApp::Run()
{
    // Some systems (like web browsers) does not support infinite loops.
    // We need to return control after each loop steps.
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(Loop, this, 0, 1);
    // Loop must call emscripten_cancel_main_loop() to exit
#else
    while (m_IsRunning) {
        Loop(this);
    }
#endif
    SpeedLog::Get().Write();
    Terminate();
    return 0;
}

//---------------------------------------------------------------------------------------------------------------------
// Joypad
//
// Il gioco capisce solo la tastiera: ogni pulsante diventa il tasto corrispondente. Nei menu e in pausa i
// tasti sono fissi; in partita il pulsante vale il tasto dell'azione scelta nella pagina dei comandi.
//---------------------------------------------------------------------------------------------------------------------

static SDL_GameController* s_pGameController = NULL;

static SDL_Keycode GamepadButtonToKey(int button, bool bPlaying)
{
    if (bPlaying)
    {
        const KeyBindings* pBindings = g_pApp->GetKeyBindings();
        const KeyBindingAction action = pBindings->GetPadAction(button);
        if (action != KeyBindingAction_None)
        {
            return SDL_GetKeyFromScancode(pBindings->GetKey(action));
        }
        switch (button)
        {
            case SDL_CONTROLLER_BUTTON_DPAD_UP:    return SDL_GetKeyFromScancode(pBindings->GetKey(KeyBindingAction_Up));
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  return SDL_GetKeyFromScancode(pBindings->GetKey(KeyBindingAction_Down));
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  return SDL_GetKeyFromScancode(pBindings->GetKey(KeyBindingAction_MoveLeft));
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return SDL_GetKeyFromScancode(pBindings->GetKey(KeyBindingAction_MoveRight));
            case SDL_CONTROLLER_BUTTON_BACK:
                if (Race::Get().IsRacing())
                {
                    return SDLK_RETURN;     // Apre la chiacchiera
                }
                return SDLK_ESCAPE;
            case SDL_CONTROLLER_BUTTON_START:      return SDLK_ESCAPE;  // Aprono la pausa
            default:                               return SDLK_UNKNOWN;
        }
    }

    switch (button)
    {
#ifdef VITA
        case SDL_CONTROLLER_BUTTON_A:             return SDLK_SPACE;    // La croce conferma
        case SDL_CONTROLLER_BUTTON_B:             return SDLK_ESCAPE;   // Il cerchio torna indietro
        case SDL_CONTROLLER_BUTTON_START:         return SDLK_RETURN;
#else
        case SDL_CONTROLLER_BUTTON_A:             return SDLK_RETURN;
        case SDL_CONTROLLER_BUTTON_B:             return SDLK_ESCAPE;
        case SDL_CONTROLLER_BUTTON_START:         return SDLK_ESCAPE;
#endif
        case SDL_CONTROLLER_BUTTON_BACK:          return SDLK_ESCAPE;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:       return SDLK_UP;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     return SDLK_DOWN;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     return SDLK_LEFT;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    return SDLK_RIGHT;
        default:                                  return SDLK_UNKNOWN;
    }
}

// Push a synthetic key so it flows through the normal SDL_KEYDOWN / SDL_KEYUP
// path below and reaches every view exactly as a real keypress would.
static void PushSyntheticKey(SDL_Keycode key, bool pressed)
{
    if (key == SDLK_UNKNOWN)
    {
        return;
    }

    SDL_Event ev;
    SDL_zero(ev);
    ev.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
    ev.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
    ev.key.repeat = 0;
    ev.key.keysym.sym = key;
    ev.key.keysym.scancode = SDL_GetScancodeFromKey(key);
    SDL_PushEvent(&ev);
}

// Un pulsante premuto o lasciato. Al rilascio si lascia lo stesso tasto di prima, anche se intanto si e' aperto un menu
void BaseGameApp::OnPadButton(int button, bool bPressed)
{
    static SDL_Keycode s_PressedKeys[KeyBindings::PAD_BUTTONS_COUNT] = { };
    if (button < 0 || button >= KeyBindings::PAD_BUTTONS_COUNT)
    {
        return;
    }

    if (bPressed)
    {
        if (ScreenElementMenuItem::CapturePadButton(button))
        {
            return;
        }
        const bool bPlaying = m_pGame != NULL && m_pGame->GetGameState() == GameState_IngameRunning && m_pGame->IsRunning();
        s_PressedKeys[button] = GamepadButtonToKey(button, bPlaying);
    }
    PushSyntheticKey(s_PressedKeys[button], bPressed);
    if (!bPressed)
    {
        s_PressedKeys[button] = SDLK_UNKNOWN;
    }
}

// La levetta vale come la croce. Si accende oltre la prima soglia e si spegne sotto la seconda, piu' bassa:
// cosi' vicino al limite non parte una raffica di pressioni
void BaseGameApp::OnPadAxis(Sint16 value, int negButton, int posButton, bool& negHeld, bool& posHeld)
{
    static const int AXIS_ON = 16000;
    static const int AXIS_OFF = 10000;

    if (negHeld ? value > -AXIS_OFF : value < -AXIS_ON)
    {
        negHeld = !negHeld;
        OnPadButton(negButton, negHeld);
    }
    if (posHeld ? value < AXIS_OFF : value > AXIS_ON)
    {
        posHeld = !posHeld;
        OnPadButton(posButton, posHeld);
    }
}

void BaseGameApp::OnEvent(SDL_Event& event)
{
    // Stick state has to persist between events; SDL only reports an axis when
    // it moves, so the held flags cannot be recomputed from a single event.
    static bool s_LeftHeld = false;
    static bool s_RightHeld = false;
    static bool s_UpHeld = false;
    static bool s_DownHeld = false;

    switch (event.type)
    {
        case SDL_CONTROLLERDEVICEADDED:
        {
            if (s_pGameController == NULL)
            {
                s_pGameController = SDL_GameControllerOpen(event.cdevice.which);
                if (s_pGameController != NULL)
                {
                    LOG("Gamepad connected: " + std::string(SDL_GameControllerName(s_pGameController)));
                }
                else
                {
                    LOG_ERROR("Failed to open gamepad: " + std::string(SDL_GetError()));
                }
            }
            break;
        }

        case SDL_CONTROLLERDEVICEREMOVED:
        {
            if (s_pGameController != NULL &&
                event.cdevice.which == SDL_JoystickInstanceID(
                    SDL_GameControllerGetJoystick(s_pGameController)))
            {
                SDL_GameControllerClose(s_pGameController);
                s_pGameController = NULL;
                LOG("Gamepad disconnected");
            }
            break;
        }

        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
        {
            OnPadButton(event.cbutton.button, event.type == SDL_CONTROLLERBUTTONDOWN);
            break;
        }

        case SDL_CONTROLLERAXISMOTION:
        {
            // SDL's Y axis is negative upwards, hence UP as the "negative" key.
            if (event.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX)
            {
                OnPadAxis(event.caxis.value, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, s_LeftHeld, s_RightHeld);
            }
            else if (event.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY)
            {
                OnPadAxis(event.caxis.value, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, s_UpHeld, s_DownHeld);
            }
            break;
        }

        case SDL_QUIT:
        case SDL_APP_TERMINATING:
        {
            m_IsRunning = false;
            break;
        }

        case SDL_WINDOWEVENT:
        {
            if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED /*||
                event.window.event == SDL_WINDOWEVENT_RESIZED*/)
            {
                OnDisplayChange(event.window.data1, event.window.data2);
            }
            else if (event.window.event == SDL_WINDOWEVENT_RESTORED)
            {
                VOnRestore();
            }
            else if (event.window.event == SDL_WINDOWEVENT_MINIMIZED)
            {
                void VOnMinimized();
            }
            break;
        }

        case SDL_APP_LOWMEMORY:
        {
            LOG_WARNING("Running low on memory");
            break;
        }

        case SDL_APP_DIDENTERBACKGROUND:
        {
            LOG("Entered background");
            break;
        }

        case SDL_APP_DIDENTERFOREGROUND:
        {
            LOG("Entered foreground");
            break;
        }

        case SDL_KEYDOWN:
        case SDL_KEYUP:
        case SDL_TEXTEDITING:
        case SDL_TEXTINPUT:
        case SDL_MOUSEMOTION:
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
        case SDL_MOUSEWHEEL:
        case SDL_UserTouchEvent:
        {
#ifndef VITA
            // F11 oppure Alt+Invio: schermo intero si' / no
            if (event.type == SDL_KEYDOWN &&
                (event.key.keysym.sym == SDLK_F11 ||
                 (event.key.keysym.sym == SDLK_RETURN && (event.key.keysym.mod & KMOD_ALT))))
            {
                if (event.key.repeat == 0)
                {
                    SetFullscreen(!IsFullscreen());
                }
                break;
            }
#endif
            if (event.type == SDL_MOUSEMOTION)
            {
                MapWindowPointToFrame(&event.motion.x, &event.motion.y);
            }
            else if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP)
            {
                MapWindowPointToFrame(&event.button.x, &event.button.y);
            }

            bool bUsed = false;
            if (m_pGame)
            {
                for (GameViewList::reverse_iterator iter = m_pGame->m_GameViews.rbegin();
                    iter != m_pGame->m_GameViews.rend(); ++iter)
                {
                    bUsed |= (*iter)->VOnEvent(event);
                }
            }
#ifndef VITA
            // Doppio clic sulla finestra: schermo intero si' / no. Non vale se uno dei due clic e' servito
            // a qualcosa, per esempio a scegliere una voce del menu
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT)
            {
                static bool s_bFreeClick = false;
                if (event.button.clicks == 2 && s_bFreeClick && !bUsed)
                {
                    SetFullscreen(!IsFullscreen());
                }
                s_bFreeClick = !bUsed;
            }
#endif
            break;
        }
        case SDL_FINGERUP:
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
        {
            if (m_pTouchManager) {
                switch (event.type) {
                    case SDL_FINGERUP:
                        m_pTouchManager->OnFingerUp(event.tfinger);
                        break;
                    case SDL_FINGERDOWN:
                        m_pTouchManager->OnFingerDown(event.tfinger);
                        break;
                    case SDL_FINGERMOTION:
                        m_pTouchManager->OnFingerMotion(event.tfinger);
                        break;
                }
            }
            break;
        }
    }
}

void BaseGameApp::OnDisplayChange(int newWidth, int newHeight)
{
    LOG("Display changed. New Width-Height: " + ToStr(newWidth) + "-" + ToStr(newHeight));
}

// Mouse events come in window coordinates, game expects coordinates within the rendered frame
void BaseGameApp::MapWindowPointToFrame(Sint32* pX, Sint32* pY)
{
    if (m_pFrameTexture == NULL)
    {
        return;
    }

    int windowWidth, windowHeight;
    SDL_GetWindowSize(m_pWindow, &windowWidth, &windowHeight);
    SDL_Rect frameRect = Util::GetLetterboxRect((int)m_WindowSize.x, (int)m_WindowSize.y, windowWidth, windowHeight);
    if (frameRect.w <= 0 || frameRect.h <= 0)
    {
        return;
    }

    *pX = (Sint32)((*pX - frameRect.x) * m_WindowSize.x / frameRect.w);
    *pY = (Sint32)((*pY - frameRect.y) * m_WindowSize.y / frameRect.h);
}

void BaseGameApp::VOnRestore()
{
    LOG("Window restored.");
}

void BaseGameApp::VOnMinimized()
{
    LOG("Window minimized");
}

bool BaseGameApp::LoadStrings(std::string language)
{
    return true;
}

std::string BaseGameApp::GetString(std::string stringId)
{
    return "";
}

void BaseGameApp::SetWindowSize(int width, int height, double scale)
{
    Point newScale;
    if (scale > 0.0)
    {
        newScale = Point(scale, scale);
    }
    else
    {
        newScale = Point(((double)width / 640.0),
                    (double)height / 480.0);
    }

    SDL_SetWindowSize(m_pWindow, width, height);
    m_WindowSize.Set(width, height);

    printf("newscale: %s - %f\n", newScale.ToString().c_str(), scale);

    SetScale(newScale);

    GetHumanView()->GetCamera()->SetSize(width, height);

    //if (scale)
    GetHumanView()->GetCamera()->SetScale(1, 1);
}

HumanView* BaseGameApp::GetHumanView() const
{
    HumanView *pView = NULL;
    for (auto &view : m_pGame->m_GameViews)
    {
        if (view->VGetType() == GameView_Human)
        {
            pView = static_cast<HumanView *>(view.get());
            break;
        }
    }

    return pView;
}

// Larghezza dell'immagine per una certa altezza
static int GetFrameWidth(int height, bool bWide)
{
    return height * (bWide ? 848 : 640) / 480;
}

// Le scelte dei menu Audio e Display, con il nome usato in config.xml e nei menu
struct MenuOption
{
    const char* m_pName;
    int GameOptions::*m_pValue;
    bool m_bAudio;
};
static const MenuOption s_MenuOptions[] =
{
    { "Voice", &GameOptions::voiceOn, true },
    { "Ambient", &GameOptions::ambientOn, true },
    { "Detail", &GameOptions::highDetail, false },
    { "FrontLayer", &GameOptions::frontLayer, false },
    { "StretchedMovies", &GameOptions::stretchedMovies, false },
    { "GameArea", &GameOptions::gameArea, false },
    { "WideScreen", &GameOptions::wideScreen, false },
    { "Language", &GameOptions::language, false }
};

int* BaseGameApp::GetMenuOption(const std::string& name)
{
    for (const MenuOption& option : s_MenuOptions)
    {
        if (name == option.m_pName)
        {
            return &(m_GameOptions.*option.m_pValue);
        }
    }
    return NULL;
}

void BaseGameApp::ReadMenuOptions(TiXmlElement* pElem, bool bAudio)
{
    for (const MenuOption& option : s_MenuOptions)
    {
        if (option.m_bAudio == bAudio)
        {
            ParseValueFromXmlElem(&(m_GameOptions.*option.m_pValue), pElem->FirstChildElement(option.m_pName));
        }
    }
    m_GameOptions.gameArea = (std::max)(1, (std::min)(10, m_GameOptions.gameArea));
    if (m_GameOptions.language < 0 || m_GameOptions.language >= Language_Count)
    {
        m_GameOptions.language = Language_System;
    }
}

bool BaseGameApp::LoadGameOptions(const char* inConfigFile)
{
    TiXmlDocument m_XmlConfiguration;
    if (!m_XmlConfiguration.LoadFile(inConfigFile))
    {
        LOG_WARNING("Configuration file: " + std::string(inConfigFile)
            + " not found - creating default configuration");
        m_XmlConfiguration = CreateAndReturnDefaultConfig(inConfigFile);
    }

    TiXmlElement* configRoot = m_XmlConfiguration.RootElement();
    if (configRoot == NULL)
    {
        LOG_ERROR("Could not load root element for config file");
        return false;
    }

    //-------------------------------------------------------------------------
    // Display
    //-------------------------------------------------------------------------
    TiXmlElement* displayElem = configRoot->FirstChildElement("Display");
    if (displayElem)
    {
        TiXmlElement* windowSizeElem = displayElem->FirstChildElement("Size");
        if (windowSizeElem)
        {
            windowSizeElem->Attribute("width", &m_GameOptions.windowWidth);
            windowSizeElem->Attribute("height", &m_GameOptions.windowHeight);
        }

        ParseValueFromXmlElem(&m_GameOptions.scale,
            displayElem->FirstChildElement("Scale"));
        ParseValueFromXmlElem(&m_GameOptions.useVerticalSync,
            displayElem->FirstChildElement("UseVerticalSync"));
        // Nei file di prima c'era scritto true o false
        if (TiXmlElement* pWideElem = displayElem->FirstChildElement("WideScreen"))
        {
            const std::string wide = pWideElem->GetText() ? pWideElem->GetText() : "";
            pWideElem->Clear();
            pWideElem->LinkEndChild(new TiXmlText(wide == "true" || wide == "1" ? "1" : "0"));
        }
        ParseValueFromXmlElem(&m_GameOptions.isFullscreen,
            displayElem->FirstChildElement("IsFullscreen"));
        ParseValueFromXmlElem(&m_GameOptions.isFullscreenDesktop,
            displayElem->FirstChildElement("IsFullscreenDesktop"));
        ReadMenuOptions(displayElem, false);
    }

#ifdef __EMSCRIPTEN__
    SDL_Point canvasSize;
    if (Util::GetCanvasSize(canvasSize)) {
        LOG(ToStr("Config window size is replaced by canvas size: ") + ToStr(canvasSize.x) + ToStr("x") + ToStr(canvasSize.y));
        m_GameOptions.windowWidth = canvasSize.x;
        m_GameOptions.windowHeight = canvasSize.y;
    }


    int savedWidth = EM_ASM_INT(if (window && window.localStorage && window.localStorage.width) {
        return parseInt(window.localStorage.width);
    } else {
        return -1;
    });
    int savedHeight = EM_ASM_INT(if (window && window.localStorage && window.localStorage.height) {
        return parseInt(window.localStorage.height);
    } else {
        return -1;
    });
    float savedScale = EM_ASM_INT(if (window && window.localStorage && window.localStorage.scale) {
        return parseFloat(window.localStorage.scale);
    } else {
        return -1.0;
    });

    if (savedWidth > 0 && savedHeight > 0)
    {
        m_GameOptions.windowWidth = savedWidth;
        m_GameOptions.windowHeight = savedHeight;

        if (savedScale > 0)
        {
            m_GameOptions.scale = savedScale;
        }
        else
        {
            m_GameOptions.scale = (double)savedWidth / 640.0;
        }
    }

    printf("Saved resolution: %d x %d @ %f\n", savedWidth, savedHeight, savedScale);

#endif

    //-------------------------------------------------------------------------
    // Audio
    //-------------------------------------------------------------------------
    TiXmlElement* audioElem = configRoot->FirstChildElement("Audio");
    if (audioElem)
    {
        ParseValueFromXmlElem(&m_GameOptions.frequency,
            audioElem->FirstChildElement("Frequency"));
        ParseValueFromXmlElem(&m_GameOptions.soundChannels,
            audioElem->FirstChildElement("SoundChannels"));
        ParseValueFromXmlElem(&m_GameOptions.mixingChannels,
            audioElem->FirstChildElement("MixingChannels"));
        ParseValueFromXmlElem(&m_GameOptions.chunkSize,
            audioElem->FirstChildElement("ChunkSize"));
        ParseValueFromXmlElem(&m_GameOptions.midiRpcServerPath,
            audioElem->FirstChildElement("MusiscRpcServerPath"));
        ParseValueFromXmlElem(&m_GameOptions.soundVolume,
            audioElem->FirstChildElement("SoundVolume"));
        ParseValueFromXmlElem(&m_GameOptions.musicVolume,
            audioElem->FirstChildElement("MusicVolume"));
        ParseValueFromXmlElem(&m_GameOptions.soundOn,
            audioElem->FirstChildElement("SoundOn"));
        ReadMenuOptions(audioElem, true);
        ParseValueFromXmlElem(&m_GameOptions.musicOn,
            audioElem->FirstChildElement("MusicOn"));
    }

    //-------------------------------------------------------------------------
    // Assets
    //-------------------------------------------------------------------------
    TiXmlElement* assetsElem = configRoot->FirstChildElement("Assets");
    if (assetsElem)
    {
        ParseValueFromXmlElem(&m_GameOptions.assetsFolder,
            assetsElem->FirstChildElement("AssetsFolder"));
        DO_AND_CHECK(ParseValueFromXmlElem(&m_GameOptions.rezArchive,
            assetsElem->FirstChildElement("RezArchive")));
        DO_AND_CHECK(ParseValueFromXmlElem(&m_GameOptions.customArchive,
            assetsElem->FirstChildElement("CustomArchive")));
        DO_AND_CHECK(ParseValueFromXmlElem(&m_GameOptions.resourceCacheSize,
            assetsElem->FirstChildElement("ResourceCacheSize")));
        ParseValueFromXmlElem(&m_GameOptions.tempDir,
            assetsElem->FirstChildElement("TempDir"));
        DO_AND_CHECK(ParseValueFromXmlElem(&m_GameOptions.savesFile,
            assetsElem->FirstChildElement("SavesFile")));
    }

#ifdef VITA
    m_GameOptions.assetsFolder = "ux0:data/openclaw/";
    m_GameOptions.tempDir = "ux0:data/openclaw/";
    m_GameOptions.savesFile = "SAVES.XML";
    // La memoria del programma e' 224 MB (vedi main.cpp): meglio non usarne troppa per i file gia' letti
    m_GameOptions.resourceCacheSize = std::min(m_GameOptions.resourceCacheSize, 64u);
#endif

    //-------------------------------------------------------------------------
    // Movies
    //-------------------------------------------------------------------------
    TiXmlElement* moviesElem = configRoot->FirstChildElement("Movies");
    if (moviesElem)
    {
        ParseValueFromXmlElem(&m_GameOptions.moviesFile,
            moviesElem->FirstChildElement("MoviesFile"));
        ParseValueFromXmlElem(&m_GameOptions.playMovies,
            moviesElem->FirstChildElement("PlayMovies"));
        ParseValueFromXmlElem(&m_GameOptions.skipLogoMovies,
            moviesElem->FirstChildElement("SkipLogoMovies"));
    }

    //-------------------------------------------------------------------------
    // Font
    //-------------------------------------------------------------------------
    TiXmlElement* fontRootElem = configRoot->FirstChildElement("Font");
    if (fontRootElem)
    {
        for (TiXmlElement* fontElem = fontRootElem->FirstChildElement("Font");
            fontElem != NULL;
            fontElem = fontElem->NextSiblingElement("Font"))
        {
            if (fontElem->GetText())
            {
                std::string fontPath = m_GameOptions.assetsFolder + std::string(fontElem->GetText());
                m_GameOptions.fontNames.push_back(fontPath.c_str());
            }
        }

        TiXmlElement* consoleFontElem = fontRootElem->FirstChildElement("ConsoleFont");
        if (consoleFontElem)
        {
            consoleFontElem->Attribute("size", (int*)&m_GameOptions.consoleFontSize);
            if (const char* fontName = consoleFontElem->Attribute("font"))
            {
                m_GameOptions.consoleFontName = m_GameOptions.assetsFolder + fontName;
            }
        }
    }

    //-------------------------------------------------------------------------
    // Console
    //-------------------------------------------------------------------------
    if (TiXmlElement* pConsoleRootElem = configRoot->FirstChildElement("Console"))
    {
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.backgroundImagePath,
            pConsoleRootElem->FirstChildElement("BackgroundImagePath"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.stretchBackgroundImage,
            pConsoleRootElem->FirstChildElement("StretchBackgroundImage"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.widthRatio,
            pConsoleRootElem->FirstChildElement("WidthRatio"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.heightRatio,
            pConsoleRootElem->FirstChildElement("HeightRatio"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.lineSeparatorHeight,
            pConsoleRootElem->FirstChildElement("LineSeparatorHeight"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.commandPromptOffsetY,
            pConsoleRootElem->FirstChildElement("CommandPromptOffsetY"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.consoleAnimationSpeed,
            pConsoleRootElem->FirstChildElement("ConsoleAnimationSpeed"));
        if (TiXmlElement* pElem = pConsoleRootElem->FirstChildElement("FontColor"))
        {
            int r, g, b;
            pElem->Attribute("r", &r);
            pElem->Attribute("g", &g);
            pElem->Attribute("b", &b);
            m_GameOptions.consoleConfig.fontColor.r = r;
            m_GameOptions.consoleConfig.fontColor.g = g;
            m_GameOptions.consoleConfig.fontColor.b = b;
        }
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.fontHeight,
            pConsoleRootElem->FirstChildElement("FontHeight"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.leftOffset,
            pConsoleRootElem->FirstChildElement("LeftOffset"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.commandPrompt,
            pConsoleRootElem->FirstChildElement("CommandPrompt"));
        ParseValueFromXmlElem(&m_GameOptions.consoleConfig.fontPath,
            pConsoleRootElem->FirstChildElement("FontPath"));

        m_GameOptions.consoleConfig.backgroundImagePath =
            m_GameOptions.assetsFolder + m_GameOptions.consoleConfig.backgroundImagePath;
        m_GameOptions.consoleConfig.fontPath =
            m_GameOptions.assetsFolder + m_GameOptions.consoleConfig.fontPath;
    }
    else
    {
        LOG_ERROR("Console configuration is missing.");
        return false;
    }
    //-------------------------------------------------------------------------
    // Global options
    //-------------------------------------------------------------------------
    if (TiXmlElement* pGlobalOptionsRootElem = configRoot->FirstChildElement("GlobalOptions"))
    {
        ParseValueFromXmlElem(&m_GlobalOptions.maxJumpSpeed,
            pGlobalOptionsRootElem->FirstChildElement("MaxJumpSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.maxFallSpeed,
            pGlobalOptionsRootElem->FirstChildElement("MaxFallSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.idleSoundQuoteIntervalMs,
            pGlobalOptionsRootElem->FirstChildElement("IdleSoundQuoteInterval"));
        ParseValueFromXmlElem(&m_GlobalOptions.platformSpeedModifier,
            pGlobalOptionsRootElem->FirstChildElement("PlatformSpeedModifier"));
        ParseValueFromXmlElem(&m_GlobalOptions.runSpeed,
            pGlobalOptionsRootElem->FirstChildElement("RunSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.runningSpeed,
            pGlobalOptionsRootElem->FirstChildElement("RunningSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.runningSpeedTime,
            pGlobalOptionsRootElem->FirstChildElement("RunningSpeedTime"));
        ParseValueFromXmlElem(&m_GlobalOptions.earlyJumpReleaseFactor,
            pGlobalOptionsRootElem->FirstChildElement("EarlyJumpReleaseFactor"));
        ParseValueFromXmlElem(&m_GlobalOptions.jumpStartSpeed,
            pGlobalOptionsRootElem->FirstChildElement("JumpStartSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.jumpHoldAcceleration,
            pGlobalOptionsRootElem->FirstChildElement("JumpHoldAcceleration"));
        ParseValueFromXmlElem(&m_GlobalOptions.minJumpHeight,
            pGlobalOptionsRootElem->FirstChildElement("MinJumpHeight"));
        ParseValueFromXmlElem(&m_GlobalOptions.jumpBrakeScale,
            pGlobalOptionsRootElem->FirstChildElement("JumpBrakeScale"));
        ParseValueFromXmlElem(&m_GlobalOptions.jumpBrakeApex,
            pGlobalOptionsRootElem->FirstChildElement("JumpBrakeApex"));
        ParseValueFromXmlElem(&m_GlobalOptions.clawGravityScale,
            pGlobalOptionsRootElem->FirstChildElement("ClawGravityScale"));
        ParseValueFromXmlElem(&m_GlobalOptions.clawBodyHeight,
            pGlobalOptionsRootElem->FirstChildElement("ClawBodyHeight"));
        ParseValueFromXmlElem(&m_GlobalOptions.powerupRunSpeed,
            pGlobalOptionsRootElem->FirstChildElement("PowerupRunSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.maxJumpHeight,
            pGlobalOptionsRootElem->FirstChildElement("MaxJumpHeight"));
        ParseValueFromXmlElem(&m_GlobalOptions.powerupMaxJumpHeight,
            pGlobalOptionsRootElem->FirstChildElement("PowerupMaxJumpHeight"));
        ParseValueFromXmlElem(&m_GlobalOptions.startLookUpOrDownTime,
            pGlobalOptionsRootElem->FirstChildElement("StartLookUpOrDownTime"));
        ParseValueFromXmlElem(&m_GlobalOptions.freezeTime,
            pGlobalOptionsRootElem->FirstChildElement("FreezeTime"));
        ParseValueFromXmlElem(&m_GlobalOptions.maxLookUpOrDownDistance,
            pGlobalOptionsRootElem->FirstChildElement("MaxLookUpOrDownDistance"));
        ParseValueFromXmlElem(&m_GlobalOptions.lookUpOrDownSpeed,
            pGlobalOptionsRootElem->FirstChildElement("LookUpOrDownSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.scoreScreenPalPath,
            pGlobalOptionsRootElem->FirstChildElement("ScoreScreenPalPath"));
        ParseValueFromXmlElem(&m_GlobalOptions.clawRunningSpeed,
            pGlobalOptionsRootElem->FirstChildElement("ClawRunningSpeed"));
        /*ParseValueFromXmlElem(&m_GlobalOptions.springBoardSpringHeight,
            pGlobalOptionsRootElem->FirstChildElement("SpringBoardSpringHeight"));*/
        ParseValueFromXmlElem(&m_GlobalOptions.springBoardSpringSpeed,
            pGlobalOptionsRootElem->FirstChildElement("SpringBoardSpringSpeed"));
        ParseValueFromXmlElem(&m_GlobalOptions.clawHighFallPoseHeight,
            pGlobalOptionsRootElem->FirstChildElement("ClawHighFallPoseHeight"));
        ParseValueFromXmlElem(&m_GlobalOptions.clawHardLandingHeight,
            pGlobalOptionsRootElem->FirstChildElement("ClawHardLandingHeight"));
        ParseValueFromXmlElem(&m_GlobalOptions.loadAllLevelSaves,
            pGlobalOptionsRootElem->FirstChildElement("LoadAllLevelSaves"));
        ParseValueFromXmlElem(&m_GlobalOptions.showFps,
            pGlobalOptionsRootElem->FirstChildElement("ShowFps"));
        ParseValueFromXmlElem(&m_GlobalOptions.showPosition,
            pGlobalOptionsRootElem->FirstChildElement("ShowPosition"));
    }

    //-------------------------------------------------------------------------
    // Control options
    //-------------------------------------------------------------------------
    if (TiXmlElement* pControlOptionsRootElem = configRoot->FirstChildElement("ControlOptions"))
    {
        ParseValueFromXmlElem(&m_ControlOptions.useAlternateControls,
                              pControlOptionsRootElem->FirstChildElement("UseAlternateControls"));
        m_ControlOptions.keyBindings.SetDefaults(m_ControlOptions.useAlternateControls);
        if (TiXmlElement* pKeyBindingsElem = pControlOptionsRootElem->FirstChildElement("KeyBindings"))
        {
            for (TiXmlElement* pKeyElem = pKeyBindingsElem->FirstChildElement();
                pKeyElem != NULL;
                pKeyElem = pKeyElem->NextSiblingElement())
            {
                KeyBindingAction action = KeyBindings::ConfigNameToAction(pKeyElem->Value());
                const char* keyName = pKeyElem->GetText();
                SDL_Scancode key = keyName != NULL ? KeyBindings::ConfigNameToKey(keyName) : SDL_SCANCODE_UNKNOWN;
                if (action == KeyBindingAction_None || !KeyBindings::IsKeyBindable(key))
                {
                    LOG_WARNING("Invalid key binding in config: " + std::string(pKeyElem->Value()));
                    continue;
                }
                m_ControlOptions.keyBindings.SetKey(action, key);
            }
        }
        if (TiXmlElement* pPadElem = pControlOptionsRootElem->FirstChildElement("PadButtons"))
        {
            for (TiXmlElement* pElem = pPadElem->FirstChildElement(); pElem != NULL; pElem = pElem->NextSiblingElement())
            {
                int button = -1;
                ParseValueFromXmlElem(&button, pElem);
                m_ControlOptions.keyBindings.SetPadButton(KeyBindings::ConfigNameToAction(pElem->Value()), button);
            }
        }
        if (TiXmlElement* pTouchScreenOptionsRootElem = pControlOptionsRootElem->FirstChildElement("TouchScreen"))
        {
            ParseValueFromXmlElem(&m_ControlOptions.touchScreen.enable,
                                  pTouchScreenOptionsRootElem->FirstChildElement("Enable"));
            ParseValueFromXmlElem(&m_ControlOptions.touchScreen.distanceThreshold,
                                  pTouchScreenOptionsRootElem->FirstChildElement("DistanceThreshold"));
            ParseValueFromXmlElem(&m_ControlOptions.touchScreen.timeThreshold,
                                  pTouchScreenOptionsRootElem->FirstChildElement("TimeThreshold"));
        }
    }

    //-------------------------------------------------------------------------
    // Debug options
    //-------------------------------------------------------------------------
    if (TiXmlElement* pDebugOptionsRootElem = configRoot->FirstChildElement("DebugOptions"))
    {
        ParseValueFromXmlElem(&m_DebugOptions.bSkipBossFightIntro,
            pDebugOptionsRootElem->FirstChildElement("SkipBossFightIntro"));
        ParseValueFromXmlElem(&m_DebugOptions.bSkipMenu,
            pDebugOptionsRootElem->FirstChildElement("SkipMenu"));
        ParseValueFromXmlElem(&m_DebugOptions.cpuDelayMs,
            pDebugOptionsRootElem->FirstChildElement("CpuDelay"));
        ParseValueFromXmlElem(&m_DebugOptions.lastImplementedLevel,
            pDebugOptionsRootElem->FirstChildElement("LastImplementedLevel"));
        ParseValueFromXmlElem(&m_DebugOptions.skipMenuToLevel,
            pDebugOptionsRootElem->FirstChildElement("SkipMenuToLevel"));
    }

    return true;
}

static void SetXmlChildElementText(TiXmlElement* pParentElem, const char* elemName, const std::string& value)
{
    TiXmlElement* pElem = pParentElem->FirstChildElement(elemName);
    if (pElem == NULL)
    {
        pElem = new TiXmlElement(elemName);
        pParentElem->LinkEndChild(pElem);
    }

    pElem->Clear();
    pElem->LinkEndChild(new TiXmlText(value.c_str()));
}

static TiXmlElement* GetOrCreateXmlChildElement(TiXmlElement* pParentElem, const char* elemName)
{
    TiXmlElement* pElem = pParentElem->FirstChildElement(elemName);
    if (pElem == NULL)
    {
        pElem = new TiXmlElement(elemName);
        pParentElem->LinkEndChild(pElem);
    }

    return pElem;
}

// Only options which can be changed from within the game are written back,
// the rest of the config file (including comments) is kept as it is
void BaseGameApp::SaveGameOptions()
{
    // Si salva nello stesso file da cui le opzioni sono state lette
    const std::string configPath = m_GameOptions.userDirectory + "config.xml";
    const char* outConfigFile = configPath.c_str();

    if (m_pAudio)
    {
        m_GameOptions.soundVolume = m_pAudio->GetSoundVolume();
        m_GameOptions.musicVolume = m_pAudio->GetMusicVolume();
        m_GameOptions.soundOn = m_pAudio->IsSoundActive();
        m_GameOptions.musicOn = m_pAudio->IsMusicActive();
    }

    if (m_pWindow)
    {
        if (!IsFullscreen())
        {
            m_GameOptions.isFullscreen = false;
            m_GameOptions.isFullscreenDesktop = false;
        }
        else if (!m_GameOptions.isFullscreen)
        {
            m_GameOptions.isFullscreenDesktop = true;
        }
    }

    // Keep whitespace inside values (e.g. console prompt) as it is in the file
    TiXmlDocument xmlConfig;
    const bool wasWhiteSpaceCondensed = TiXmlBase::IsWhiteSpaceCondensed();
    TiXmlBase::SetCondenseWhiteSpace(false);
    const bool isConfigLoaded = xmlConfig.LoadFile(outConfigFile);
    TiXmlBase::SetCondenseWhiteSpace(wasWhiteSpaceCondensed);
    if (!isConfigLoaded)
    {
        xmlConfig = CreateAndReturnDefaultConfig(outConfigFile);
    }

    TiXmlElement* pConfigRoot = xmlConfig.RootElement();
    if (pConfigRoot == NULL)
    {
        LOG_ERROR("Could not save game options - config file has no root element");
        return;
    }

    TiXmlElement* pDisplayElem = GetOrCreateXmlChildElement(pConfigRoot, "Display");
    SetXmlChildElementText(pDisplayElem, "IsFullscreen", m_GameOptions.isFullscreen ? "true" : "false");
    SetXmlChildElementText(pDisplayElem, "IsFullscreenDesktop", m_GameOptions.isFullscreenDesktop ? "true" : "false");

    TiXmlElement* pAudioElem = GetOrCreateXmlChildElement(pConfigRoot, "Audio");
    for (const MenuOption& option : s_MenuOptions)
    {
        SetXmlChildElementText(option.m_bAudio ? pAudioElem : pDisplayElem, option.m_pName, ToStr(m_GameOptions.*option.m_pValue));
    }
    SetXmlChildElementText(pAudioElem, "SoundVolume", ToStr(m_GameOptions.soundVolume));
    SetXmlChildElementText(pAudioElem, "MusicVolume", ToStr(m_GameOptions.musicVolume));
    SetXmlChildElementText(pAudioElem, "SoundOn", m_GameOptions.soundOn ? "true" : "false");
    SetXmlChildElementText(pAudioElem, "MusicOn", m_GameOptions.musicOn ? "true" : "false");

    TiXmlElement* pControlOptionsElem = GetOrCreateXmlChildElement(pConfigRoot, "ControlOptions");
    TiXmlElement* pKeyBindingsElem = GetOrCreateXmlChildElement(pControlOptionsElem, "KeyBindings");
    for (int action = 0; action < KeyBindingAction_Count; action++)
    {
        SDL_Scancode key = m_ControlOptions.keyBindings.GetKey((KeyBindingAction)action);
        SetXmlChildElementText(pKeyBindingsElem, KeyBindings::GetActionConfigName((KeyBindingAction)action),
            KeyBindings::KeyToConfigName(key));
    }
    // Solo i pulsanti cambiati: chi non tocca niente tiene quelli di fabbrica, con due pulsanti per la spada sulla Vita
    KeyBindings defaults;
    defaults.SetDefaults(m_ControlOptions.useAlternateControls);
    TiXmlElement* pPadElem = GetOrCreateXmlChildElement(pControlOptionsElem, "PadButtons");
    pPadElem->Clear();
    for (int button = 0; button < KeyBindings::PAD_BUTTONS_COUNT; button++)
    {
        const KeyBindingAction action = m_ControlOptions.keyBindings.GetPadAction(button);
        if (action != KeyBindingAction_None && action != defaults.GetPadAction(button))
        {
            XML_ADD_TEXT_ELEMENT(KeyBindings::GetActionConfigName(action), ToStr(button).c_str(), pPadElem);
        }
    }

    // Same indentation as the shipped config file so that only changed values differ
    TiXmlPrinter printer;
    printer.SetIndent("  ");
    xmlConfig.Accept(&printer);

    FILE* pConfigFile = fopen(outConfigFile, "w");
    if (pConfigFile == NULL || fwrite(printer.CStr(), 1, printer.Size(), pConfigFile) != printer.Size())
    {
        LOG_ERROR("Failed to save game options to: " + std::string(outConfigFile));
    }
    if (pConfigFile != NULL)
    {
        fclose(pConfigFile);
    }
}

void BaseGameApp::SetFullscreen(bool isFullscreen)
{
    if (m_pWindow == NULL || isFullscreen == IsFullscreen())
    {
        return;
    }

    // Game is rendered into a fixed size frame which is letterboxed into the window,
    // so switching between windowed and desktop fullscreen needs no further changes
    if (SDL_SetWindowFullscreen(m_pWindow, isFullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) != 0)
    {
        LOG_ERROR("Failed to change fullscreen mode: " + std::string(SDL_GetError()));
        return;
    }

    m_GameOptions.isFullscreen = false;
    m_GameOptions.isFullscreenDesktop = isFullscreen;
}

bool BaseGameApp::IsFullscreen() const
{
    if (m_pWindow == NULL)
    {
        return false;
    }

    // SDL_WINDOW_FULLSCREEN_DESKTOP contains SDL_WINDOW_FULLSCREEN bit
    return (SDL_GetWindowFlags(m_pWindow) & SDL_WINDOW_FULLSCREEN) != 0;
}

//=====================================================================================================================
// Private implementations
//=====================================================================================================================

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::RegisterEngineEvents
//---------------------------------------------------------------------------------------------------------------------
void BaseGameApp::RegisterEngineEvents()
{
    /*REGISTER_EVENT(EventData_Environment_Loaded);
    REGISTER_EVENT(EventData_New_Actor);
    REGISTER_EVENT(EventData_Move_Actor);
    REGISTER_EVENT(EventData_Destroy_Actor);
    REGISTER_EVENT(EventData_Request_New_Actor);
    REGISTER_EVENT(EventData_Network_Player_Actor_Assignment);
    REGISTER_EVENT(EventData_Attach_Actor);
    REGISTER_EVENT(EventData_Collideable_Tile_Created);
    REGISTER_EVENT(EventData_Start_Climb);
    REGISTER_EVENT(EventData_Actor_Fire);
    REGISTER_EVENT(EventData_Actor_Attack);
    REGISTER_EVENT(EventData_New_HUD_Element);
    REGISTER_EVENT(EventData_New_Life);
    REGISTER_EVENT(EventData_Updated_Score);
    REGISTER_EVENT(EventData_Updated_Lives);
    REGISTER_EVENT(EventData_Updated_Health);
    REGISTER_EVENT(EventData_Updated_Ammo);
    REGISTER_EVENT(EventData_Updated_Ammo_Type);
    REGISTER_EVENT(EventData_Request_Change_Ammo_Type);
    REGISTER_EVENT(EventData_Teleport_Actor);*/
}

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::InitializeDisplay
//
// Initializes SDL2 main game window and creates SDL2 renderer
//---------------------------------------------------------------------------------------------------------------------
bool BaseGameApp::InitializeDisplay(GameOptions& gameOptions)
{
    LOG(">>>>> Initializing display...");

#ifdef VITA
    // Porta processore, bus e grafica alla velocita' massima permessa ai giochi
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);

    // Disegna con la grafica nativa della console
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "VITA gxm");
    // Scegliendo il driver la SDL manda le figure una per una, e ognuna costa mezzo millesimo: tutte insieme
    SDL_SetHint(SDL_HINT_RENDER_BATCHING, "1");
    // Stessa inquadratura del gioco originale: 640x480 punti, poi ingranditi sullo
    // schermo senza deformarli (vedi Util::RenderPresent). Con WideScreen si vede
    // la stessa altezza ma piu' livello ai lati, senza bande nere.
    gameOptions.windowWidth = gameOptions.wideScreen ? 848 : 640;
    gameOptions.windowHeight = 480;
    gameOptions.scale = 1.0;
    gameOptions.useVerticalSync = false;     // Lo schermo lo aspetta Util::RenderPresent
#else
    if (gameOptions.wideScreen)
    {
        gameOptions.windowWidth = GetFrameWidth(gameOptions.windowHeight, true);
    }
#endif

    if (SDL_Init(SDL_INIT_TIMER | SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0)
    {
        LOG_ERROR("Failed to initialize SDL2 library. Error: %s" + std::string(SDL_GetError()));
        return false;
    }

    uint32 windowFlags = SDL_WINDOW_SHOWN;
#if !defined(__EMSCRIPTEN__) && !defined(ANDROID) && !defined(VITA)
    windowFlags |= SDL_WINDOW_RESIZABLE;
#endif

    m_pWindow = SDL_CreateWindow(VGetGameTitle(), SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
#ifdef VITA
        960, 544, windowFlags);
#else
        gameOptions.windowWidth, gameOptions.windowHeight, windowFlags);
#endif
    if (m_pWindow == NULL)
    {
        LOG_ERROR("Failed to create main window");
        return false;
    }

    // Come nell'originale: nei menu c'e' la sciabola, in partita nessun puntatore
    SDL_ShowCursor(SDL_DISABLE);

    if (gameOptions.isFullscreen)
    {
        SDL_SetWindowFullscreen(m_pWindow, SDL_WINDOW_FULLSCREEN);
    }
    else if (gameOptions.isFullscreenDesktop)
    {
        SDL_SetWindowFullscreen(m_pWindow, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    // La misura del gioco non cambia: a schermo intero l'immagine viene solo ingrandita
    // (Util::RenderPresent), se no si vedrebbe piu' livello che nell'originale

    m_WindowSize.Set(gameOptions.windowWidth, gameOptions.windowHeight);

    uint32 rendererFlags = SDL_RENDERER_ACCELERATED;
    if (gameOptions.useVerticalSync)
    {
        rendererFlags |= SDL_RENDERER_PRESENTVSYNC;
    }

    m_pRenderer = SDL_CreateRenderer(m_pWindow, -1, rendererFlags);
#ifdef VITA
    // Chiesto qui e non creando il renderer: la SDL altrimenti lo simula con attese di 16 millesimi invece
    // di 16,7, e ogni tanto per qualche secondo il gioco scendeva a 40 immagini al secondo
    if (m_pRenderer)
    {
        SDL_RenderSetVSync(m_pRenderer, 1);
    }
#endif
    if (m_pRenderer == NULL)
    {
        // Computer senza driver della scheda video o macchina virtuale: disegna il processore
        LOG_WARNING("No accelerated renderer, using the software one: " + std::string(SDL_GetError()));
        m_pRenderer = SDL_CreateRenderer(m_pWindow, -1, SDL_RENDERER_SOFTWARE);
    }
    if (m_pRenderer == NULL)
    {
        LOG_ERROR("Failed to create SDL2 Renderer. Error: " + std::string(SDL_GetError()));
        return false;
    }

#if !defined(__EMSCRIPTEN__) && !defined(ANDROID)
    // Game is laid out for configured window size, so it is rendered into a frame of that size
    // which is then scaled into the (resizable) window - see Util::RenderPresent
    if (CreateFrameTextures())
    {
        SDL_SetWindowMinimumSize(m_pWindow, 320, 240);
    }
#endif

    SetScale(Point(gameOptions.scale, gameOptions.scale));

    LOG("Display successfully initialized.");

    return true;
}

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::InitializeAudio
//
// Initializes SDL Mixer as audio device
//---------------------------------------------------------------------------------------------------------------------
bool BaseGameApp::InitializeAudio(GameOptions& gameOptions)
{
    LOG(">>>>> Initializing audio...");

    m_pAudio = new Audio();
    if (!m_pAudio->Initialize(gameOptions))
    {
        LOG_ERROR("Failed to initialize SDL Mixer audio subsystem");
        return false;
    }

    LOG("Audio successfully initialized.");

    return true;
}

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::InitializeResources
//
// Register CLAW.REZ resource file as resource cache for assets the game is going to use
//---------------------------------------------------------------------------------------------------------------------
bool BaseGameApp::InitializeResources(GameOptions& gameOptions)
{
    LOG(">>>>> Initializing resource cache...");

    if (gameOptions.rezArchive.empty())
    {
        LOG_ERROR("No specified assets resource files in configuration.");
        return false;
    }

    std::string rezArchivePath = gameOptions.assetsFolder + gameOptions.rezArchive;

    IResourceFile* rezArchive = new ResourceRezArchive(rezArchivePath);
    std::shared_ptr<ResourceCache> m_pResourceCache { new ResourceCache(gameOptions.resourceCacheSize, rezArchive, ORIGINAL_RESOURCE) };
    if (!m_pResourceCache->Init())
    {
        LOG_ERROR("Failed to initialize resource cachce from resource file: " + std::string(rezArchivePath));
        return false;
    }

    m_pResourceCache->RegisterLoader(DefaultResourceLoader::Create());
    m_pResourceCache->RegisterLoader(XmlResourceLoader::Create());
    m_pResourceCache->RegisterLoader(WwdResourceLoader::Create());
    m_pResourceCache->RegisterLoader(PalResourceLoader::Create());
    m_pResourceCache->RegisterLoader(PidResourceLoader::Create());
    m_pResourceCache->RegisterLoader(AniResourceLoader::Create());
    m_pResourceCache->RegisterLoader(WavResourceLoader::Create());
    m_pResourceCache->RegisterLoader(MidiResourceLoader::Create());
    m_pResourceCache->RegisterLoader(PcxResourceLoader::Create());

    std::string customArchivePath = gameOptions.assetsFolder + gameOptions.customArchive;

    IResourceFile* pCustomArchive = new ResourceZipArchive(customArchivePath);
    std::shared_ptr<ResourceCache> pCustomCache{ new ResourceCache(50, pCustomArchive, CUSTOM_RESOURCE) };
    if (!pCustomCache->Init())
    {
        LOG_ERROR("Failed to initialize resource cachce from resource file: " + customArchivePath);
        return false;
    }

    pCustomCache->RegisterLoader(DefaultResourceLoader::Create());
    pCustomCache->RegisterLoader(XmlResourceLoader::Create());
    pCustomCache->RegisterLoader(WavResourceLoader::Create());
    pCustomCache->RegisterLoader(PcxResourceLoader::Create());
    pCustomCache->RegisterLoader(PngResourceLoader::Create());

    m_pResourceMgr = new ResourceMgrImpl();
    m_pResourceMgr->VAddResourceCache(m_pResourceCache);
    m_pResourceMgr->VAddResourceCache(pCustomCache);

    LOG("Resource cache successfully initialized");

    return true;
}

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::InitializeFont
//---------------------------------------------------------------------------------------------------------------------
bool BaseGameApp::InitializeFont(GameOptions& gameOptions)
{
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, ">>>>> Initializing font...");

    if (TTF_Init() < 0)
    {
        LOG_ERROR("Failed to initialize SDL TTF font subsystem");
        return false;
    }

    m_pConsoleFont = TTF_OpenFont(gameOptions.consoleFontName.c_str(), gameOptions.consoleFontSize);
    if (m_pConsoleFont == NULL)
    {
        LOG_ERROR("Failed to load TTF font");
        return false;
    }

    LOG("Font successfully initialized...");

    return true;
}

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::InitializeLocalization
//---------------------------------------------------------------------------------------------------------------------
bool BaseGameApp::InitializeLocalization(GameOptions& gameOptions)
{
    // Localized releases replace the menu captions in CLAW.REZ, so e.g. underlined menu hotkeys
    // differ. The release is recognized by its credits, which name the localized title.
    m_GameDataLanguage = "en";

    Resource creditsResource("/STATES/CREDITS/CREDITS.TXT");
    if (shared_ptr<ResourceHandle> pHandle = m_pResourceMgr->VGetHandle(&creditsResource, ORIGINAL_RESOURCE))
    {
        std::string credits(pHandle->GetDataBuffer(), pHandle->GetSize());
        if (credits.find("Kapitan Pazur") != std::string::npos)
        {
            m_GameDataLanguage = "pl";
        }
    }

    // Le scritte tradotte si compongono con quelle inglesi: un'edizione gia' tradotta resta nella sua lingua
    Language::Load(m_GameDataLanguage == "en");
    ApplyLanguage();
    LOG("Game data language: " + m_GameDataLanguage + ", menu language: " + Language::GetCode());

    return true;
}

void BaseGameApp::ApplyLanguage()
{
    Language::Set(m_GameDataLanguage == "en" ? m_GameOptions.language : Language_English);
}

bool BaseGameApp::CreateFrameTextures()
{
    // Tutte e due subito, 4:3 e 16:9: sulla Vita un'immagine creata a gioco avviato restava nera
    const int height = (int)m_WindowSize.y;
    const int otherWidth = GetFrameWidth(height, (int)m_WindowSize.x == GetFrameWidth(height, false));

    // Scale quality hint applies to textures created after it is set
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    m_pFrameTexture = SDL_CreateTexture(m_pRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
        (int)m_WindowSize.x, height);
    m_pOtherFrameTexture = SDL_CreateTexture(m_pRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
        otherWidth, height);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    if (m_pFrameTexture == NULL || m_pOtherFrameTexture == NULL || SDL_SetRenderTarget(m_pRenderer, m_pFrameTexture) != 0)
    {
        LOG_WARNING("Failed to create frame texture, resized window will not be scaled: " + std::string(SDL_GetError()));
        SDL_DestroyTexture(m_pFrameTexture);
        SDL_DestroyTexture(m_pOtherFrameTexture);
        m_pFrameTexture = NULL;
        m_pOtherFrameTexture = NULL;
        return false;
    }
    return true;
}

void BaseGameApp::ApplyScreenFormat()
{
    const int width = GetFrameWidth(m_GameOptions.windowHeight, m_GameOptions.wideScreen != 0);
    if (width == (int)m_WindowSize.x)
    {
        return;
    }
    m_GameOptions.windowWidth = width;
    m_WindowSize.Set(width, m_GameOptions.windowHeight);
#ifndef VITA
    if (!IsFullscreen())
    {
        int windowWidth, windowHeight;
        SDL_GetWindowSize(m_pWindow, &windowWidth, &windowHeight);
        const int newWidth = GetFrameWidth(windowHeight, m_GameOptions.wideScreen != 0);
        // Si allarga da tutte e due le parti
        int windowX, windowY;
        SDL_GetWindowPosition(m_pWindow, &windowX, &windowY);
        SDL_SetWindowSize(m_pWindow, newWidth, windowHeight);
        SDL_SetWindowPosition(m_pWindow, (std::max)(0, windowX - (newWidth - windowWidth) / 2), windowY);
    }
#endif
    if (m_pFrameTexture)
    {
        int otherWidth = 0;
        SDL_QueryTexture(m_pOtherFrameTexture, NULL, NULL, &otherWidth, NULL);
        if (otherWidth == width)
        {
            std::swap(m_pFrameTexture, m_pOtherFrameTexture);
            SDL_SetRenderTarget(m_pRenderer, m_pFrameTexture);
        }
        else
        {
            // In config.xml c'era una misura diversa dalle due solite: si rifanno
            SDL_SetRenderTarget(m_pRenderer, NULL);
            SDL_DestroyTexture(m_pFrameTexture);
            SDL_DestroyTexture(m_pOtherFrameTexture);
            CreateFrameTextures();
        }
    }
    SetScale(GetScale());
    if (GetHumanView() && GetHumanView()->GetCamera())
    {
        GetHumanView()->GetCamera()->SetSize(width, m_GameOptions.windowHeight);
    }
}

bool BaseGameApp::InitializeTouchManager(GameOptions& gameOptions)
{
    auto& touchScreenConfig = GetControlOptions()->touchScreen;
    if (touchScreenConfig.enable) {
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, ">>>>> Initializing touch resolver...");

        m_pTouchManager = new TouchManager{};

        LOG("Touch resolver successfully initialized...");
    }

    return true;
}

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::ReadActorXmlPrototypes
// 
//     Reads XML documents containing various actor prototypes which are then used to instantiate
//     concrete actors
//---------------------------------------------------------------------------------------------------------------------
bool BaseGameApp::ReadActorXmlPrototypes(GameOptions& gameOptions)
{
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, ">>>>> Loading actor prototypes...");

    // In case of reload
    ClearPrototypeCopies();
    if (!m_ActorXmlPrototypeMap.empty())
    {
        LOG_TRACE("Detected reload of actor prototypes !");
        m_ActorXmlPrototypeMap.clear();
    }

    std::vector<std::string> xmlActorPrototypeFiles = m_pResourceMgr->VMatch("/ACTOR_PROTOTYPES/*.XML");

    for (const std::string& protoFile : xmlActorPrototypeFiles)
    {
        TiXmlElement* pActorProtoElem = XmlResourceLoader::LoadAndReturnRootXmlElement(protoFile.c_str());
        std::string protoName;
        if (!ParseAttributeFromXmlElem(&protoName, "ActorPrototypeName", pActorProtoElem))
        {
            LOG_ERROR(protoFile + " is missing ActorPrototypeName attribute in its root node !");
        }
        else
        {
            //LOG(protoFile + ": " + protoName);
            ActorPrototype actorProto = StringToEnum_ActorPrototype(protoName);

            // Create our own pointer
            TiXmlNode* pDuplicateNode = pActorProtoElem->Clone();
            assert(pDuplicateNode);
            TiXmlElement* pActorProtoElemDuplicate = pDuplicateNode->ToElement();
            assert(pActorProtoElemDuplicate);

            auto iter = m_ActorXmlPrototypeMap.insert(std::make_pair(actorProto, pActorProtoElemDuplicate));
            if (!iter.second) {
                LOG_WARNING("Multi " + EnumToString_ActorPrototype(actorProto) + " actor prototype definitions! Fix ASSETS!");
                std::string typeName;
                if (ParseAttributeFromXmlElem(&typeName, "Type", pActorProtoElem))
                {
                    LOG_WARNING(typeName + " type won't be used!");
                }
            }
        }
    }

    bool loadedAllRequired = true;

    // When I provide specific purpose API, I should be very dilligent
    for (int actorPrototypeIdx = ActorPrototype_Start + 1;
        actorPrototypeIdx < ActorPrototype_Max;
        actorPrototypeIdx++)
    {
        auto findIt = m_ActorXmlPrototypeMap.find(ActorPrototype(actorPrototypeIdx));
        if (findIt == m_ActorXmlPrototypeMap.end())
        {
            LOG_ERROR("Actor prototype: \"" + 
                EnumToString_ActorPrototype(ActorPrototype(actorPrototypeIdx)) +
                std::string("\" was not found !"));
            loadedAllRequired = false;
        }
    }

    if (loadedAllRequired)
    {
        LOG("Actor prototypes loaded successfully.");
    }
    else
    {
        LOG_ERROR("Some of the actor prototypes were not loaded.");
    }

    return loadedAllRequired;
}

bool BaseGameApp::ReadLevelMetadata(GameOptions& gameOptions)
{
    static const std::string LEVEL_METADATA_ARCHIVE_FOLDER = "/LEVEL_METADATA";

    // In case of reload
    if (!m_LevelMetadataMap.empty())
    {
        LOG_TRACE("Detected reload of level metadata !");
        m_LevelMetadataMap.clear();
    }

    std::vector<std::string> xmlLevelMetadataFiles = m_pResourceMgr->VMatch(LEVEL_METADATA_ARCHIVE_FOLDER + "/*.XML");
    for (const std::string& metadataFile : xmlLevelMetadataFiles)
    {
        TiXmlElement* pRootElem = XmlResourceLoader::LoadAndReturnRootXmlElement(metadataFile.c_str());
        if (pRootElem == NULL)
        {
            LOG_ERROR("Failed to parse level metadata file: " + metadataFile);
            return false;
        }

        shared_ptr<LevelMetadata> pLevelMetadata = shared_ptr<LevelMetadata>(new LevelMetadata);

        // LevelMetadata.LevelNumber
        if (!ParseValueFromXmlElem(&pLevelMetadata->levelNumber, pRootElem->FirstChildElement("LevelNumber")))
        {
            LOG_ERROR("Missing \"LevelNumber\" element in metadata file: " + metadataFile);
            return false;
        }

        // LevelMetadata.LevelName
        if (!ParseValueFromXmlElem(&pLevelMetadata->levelName, pRootElem->FirstChildElement("LevelName")))
        {
            LOG_ERROR("Missing \"LevelName\" element in metadata file: " + metadataFile);
            return false;
        }

        // LevelMetadata.LogicsToActorPrototypes.*
        TiXmlElement* pLogicToProtoRootElem = pRootElem->FirstChildElement("LogicsToActorPrototypes");
        if (pLogicToProtoRootElem == NULL)
        {
            LOG_ERROR("Missing \"LogicsToActorPrototypes\" element in metadata file: " + metadataFile);
            return false;
        }

        for (TiXmlElement* pLogicToProtoElem = pLogicToProtoRootElem->FirstChildElement("LogicToActorPrototype");
            pLogicToProtoElem != NULL;
            pLogicToProtoElem = pLogicToProtoElem->NextSiblingElement("LogicToActorPrototype"))
        {
            std::string logic;
            std::string protoStr;

            if (!ParseAttributeFromXmlElem(&logic, "logic", pLogicToProtoElem))
            {
                LOG_ERROR("Missing \"logic\" in LogicToActorPrototype element in metadata file: " + metadataFile);
                return false;
            }
            if (!ParseAttributeFromXmlElem(&protoStr, "actorPrototype", pLogicToProtoElem))
            {
                LOG_ERROR("Missing \"actorPrototype\" in LogicToActorPrototype element in metadata file: " + metadataFile);
                return false;
            }

            ActorPrototype proto = StringToEnum_ActorPrototype(protoStr);
            pLevelMetadata->logicToActorPrototypeMap.insert(std::make_pair(logic, proto));
        }

        // LevelMetadata.ClawSpawnPositions.*
        TiXmlElement* pSpawnPositionsRootElem = pRootElem->FirstChildElement("ClawSpawnPositions");
        if (pSpawnPositionsRootElem == NULL)
        {
            LOG_ERROR("Missing \"ClawSpawnPositions\" element in metadata file: " + metadataFile);
            return false;
        }

        for (TiXmlElement* pSpawnPositionElem = pSpawnPositionsRootElem->FirstChildElement("ClawSpawnPosition");
            pSpawnPositionElem != NULL;
            pSpawnPositionElem = pSpawnPositionElem->NextSiblingElement("ClawSpawnPosition"))
        {
            std::string spawnNumberStr;
            int spawnNumber;
            Point spawnPosition;

            if (!ParseAttributeFromXmlElem(&spawnNumberStr, "spawnNumber", pSpawnPositionElem))
            {
                LOG_ERROR("Missing \"spawnNumber\" in ClawSpawnPosition element in metadata file: " + metadataFile);
                return false;
            }

            spawnNumber = std::stoi(spawnNumberStr);

            if (!ParseValueFromXmlElem(&spawnPosition, pSpawnPositionElem, "x", "y"))
            {
                LOG_ERROR("Missing spawn positon x and y in ClawSpawnPosition element in metadata file: "
                    + metadataFile + " for spawnNumber: " + ToStr(spawnNumber));
                return false;
            }

            pLevelMetadata->checkpointNumberToSpawnPositionMap.insert(std::make_pair(spawnNumber, spawnPosition));
        }

        // LevelMetadata.TopLadderEnds.*
        TiXmlElement* pTopLadderEndsRootElem = pRootElem->FirstChildElement("TopLadderEnds");
        if (pTopLadderEndsRootElem == NULL)
        {
            LOG_ERROR("Missing \"TopLadderEnds\" element in metadata file: " + metadataFile);
            return false;
        }

        for (TiXmlElement* pTopLadderEndElem = pTopLadderEndsRootElem->FirstChildElement("TopLadderEnd");
            pTopLadderEndElem != NULL;
            pTopLadderEndElem = pTopLadderEndElem->NextSiblingElement("TopLadderEnd"))
        {
            std::string tileIdStr;
            int tileId;
            Point offset;

            if (!ParseAttributeFromXmlElem(&tileIdStr, "tileId", pTopLadderEndElem))
            {
                LOG_ERROR("Missing \"tileId\" in TopLadderEnd element in metadata file: " + metadataFile);
                return false;
            }

            tileId = std::stoi(tileIdStr);

            if (!ParseValueFromXmlElem(&offset, pTopLadderEndElem, "offsetX", "offsetY"))
            {
                LOG_ERROR("Missing ladder positon x and y in TopLadderEnd element in metadata file: "
                    + metadataFile + " for tileId: " + ToStr(tileId));
                return false;
            }

            pLevelMetadata->tileIdToTopLadderEndMap.insert(std::make_pair(tileId, offset));
        }

        // LevelMetadata.TileDeathEffect
        TiXmlElement* pTileDeathEffectElem = pRootElem->FirstChildElement("TileDeathEffect");
        if (pTileDeathEffectElem == NULL)
        {
            LOG_ERROR("Missing \"TileDeathEffect\" element in metadata file: " + metadataFile);
            return false;
        }

        if (!ParseAttributeFromXmlElem(&pLevelMetadata->tileDeathEffectType, "type", pTileDeathEffectElem))
        {
            LOG_ERROR("Missing \"type\" in TileDeathEffect element in metadata file: " + metadataFile);
            return false;
        }
        
        if (pLevelMetadata->tileDeathEffectType != "NONE")
        {
            if (!ParseValueFromXmlElem(&pLevelMetadata->tileDeathEffectOffset, pTileDeathEffectElem, "offsetX", "offsetY"))
            {
                LOG_ERROR("Missing death effect positon x and y in TileDeathEffect element in metadata file: "
                    + metadataFile + " for type: " + pLevelMetadata->tileDeathEffectType);
                return false;
            }
        }

        m_LevelMetadataMap.insert(std::make_pair(pLevelMetadata->levelNumber, pLevelMetadata));

        LOG("\"" + metadataFile + "\": level metadata file successfully loaded.");
    }

    if (m_LevelMetadataMap.empty())
    {
        LOG_ERROR("Failed to load any level metadatas from \"" + LEVEL_METADATA_ARCHIVE_FOLDER + "\" archive folder !");
        return false;
    }

    return true;
}

const shared_ptr<LevelMetadata> BaseGameApp::GetLevelMetadata(int levelNumber) const
{
    auto findIt = m_LevelMetadataMap.find(levelNumber);
    if (findIt == m_LevelMetadataMap.end())
    {
        LOG_ASSERT("LevelMetadata not found for level: " + ToStr(levelNumber));
        return NULL;
    }

    return findIt->second;
}

//---------------------------------------------------------------------------------------------------------------------
// BaseGameApp::InitializeEventMgr
//---------------------------------------------------------------------------------------------------------------------
bool BaseGameApp::InitializeEventMgr()
{
    m_pEventMgr = new EventMgr("BaseGameApp Event Mgr", true);
    if (!m_pEventMgr)
    {
        LOG_ERROR("Failed to create EventMgr.");
        return false;
    }

    return true;
}

void BaseGameApp::SetScale(Point scale)
{
    m_Scale = scale;
    SDL_RenderSetScale(m_pRenderer, (float)scale.x, (float)scale.y);
}

uint32 BaseGameApp::GetWindowFlags()
{
    return SDL_GetWindowFlags(m_pWindow);
}

class TiXmlMergeVisitor : public TiXmlVisitor
{
public:

    TiXmlMergeVisitor(TiXmlElement* pParentRootElem)
        :
        m_pParentRootElem(pParentRootElem)
    {

    }

    virtual bool VisitEnter(const TiXmlElement& elem, const TiXmlAttribute* pAttribute) override
    {
        std::string elemPath = GeTiXmlElementElementPath(&elem);
        /*LOG("Visiting element: " + std::string(elem.Value()) + " with path: " + elemPath);
        if (pAttribute != NULL)
        {
            LOG("Attribute value: " + std::string(pAttribute->Name()));
        }*/

        if (TiXmlElement* pParentElemToBeModified = GetTiXmlElementFromPath(m_pParentRootElem, elemPath))
        {
            // Check for attributes and text to be changed
            UpdateTiXmlElementAttributes(pParentElemToBeModified, &elem);
            UpdateTiXmlElementText(pParentElemToBeModified, &elem);
        }
        else
        {
            // Parent does not contain this element, so add it with all its descendants

            // First get parented node to which we will add the new one
            elemPath = elemPath.substr(0, elemPath.find_last_of("."));
            TiXmlElement* pParentElemToWhichAdd = GetTiXmlElementFromPath(m_pParentRootElem, elemPath);
            assert(pParentElemToWhichAdd != NULL);

            // Clone and add
            TiXmlElement* pChildElemCopy = elem.Clone()->ToElement();
            pParentElemToWhichAdd->LinkEndChild(pChildElemCopy);

            // We just added the whole subtree
            return false;
        }

        return true;
    }

    virtual bool VisitExit(const TiXmlElement& elem) override
    {
        /*if (elem.Parent() == NULL)
        {
            m_pParentRootElem->Print(stdout, -1);
            LOG("Visiting DONE");
        }*/

        return true;
    }

private:
    std::string GeTiXmlElementElementPath(const TiXmlElement* pElem)
    {
        assert(pElem != NULL);
        std::string path = pElem->Value();

        while (pElem->Parent() && pElem->Parent()->ToElement())
        {
            pElem = pElem->Parent()->ToElement();
            path.insert(0, std::string(pElem->Value()) + ".");
        }

        return path;
    }

    int UpdateTiXmlElementAttributes(TiXmlElement* updateThis, const TiXmlElement* withThis)
    {
        int numModifiedAttributes = 0;
        for (const TiXmlAttribute* pNewAttr = withThis->FirstAttribute();
            pNewAttr != NULL;
            pNewAttr = pNewAttr->Next())
        {
            updateThis->SetAttribute(pNewAttr->Name(), pNewAttr->Value());
            //LOG("Updated parent's [" + std::string(pNewAttr->Name()) + "] attribute with value [" + std::string(pNewAttr->Value()) + "]");
            numModifiedAttributes++;
        }

        return numModifiedAttributes;
    }

    bool UpdateTiXmlElementText(TiXmlElement* updateThis, const TiXmlElement* withThis)
    {
        if (withThis->GetText() == NULL)
        {
            return false;
        }

        return SetTiXmlElementText(withThis->GetText(), updateThis);
    }

    TiXmlElement* m_pParentRootElem;
};

// Remark: Caller is getting a NEW copy of the prototype -> caller is responsible for freeing this copy !
// Unire un nemico alla scheda di base durava 1.6 millesimi sulla Vita, e tre granchi escono insieme dalla tana:
// l'unione da' sempre lo stesso risultato, si fa una volta e poi si copia
TiXmlElement* BaseGameApp::GetActorPrototypeElem(ActorPrototype proto)
{
    TiXmlElement*& pMerged = m_MergedPrototypeMap[proto];
    if (pMerged == NULL)
    {
        pMerged = MergeActorPrototype(proto);
    }
    return pMerged->Clone()->ToElement();
}

TiXmlElement* BaseGameApp::GetReusableActorElem(ActorPrototype proto)
{
    TiXmlElement*& pElem = m_ReusableActorMap[proto];
    if (pElem == NULL)
    {
        pElem = GetActorPrototypeElem(proto);
    }
    return pElem;
}

void BaseGameApp::PrepareLevelActors(int level)
{
    const std::string prefix = "ActorPrototype_Level" + ToStr(level) + "_";
    for (auto& proto : m_ActorXmlPrototypeMap)
    {
        const char* pName = proto.second->Attribute("ActorPrototypeName");
        if (pName != NULL && std::string(pName).find(prefix) == 0)
        {
            GetReusableActorElem(proto.first);
        }
    }
}

void BaseGameApp::ClearPrototypeCopies()
{
    for (auto* pMap : { &m_MergedPrototypeMap, &m_ReusableActorMap })
    {
        for (auto& proto : *pMap)
        {
            delete proto.second;
        }
        pMap->clear();
    }
}

TiXmlElement* BaseGameApp::MergeActorPrototype(ActorPrototype proto)
{
    auto findIt = m_ActorXmlPrototypeMap.find(proto);
    if (findIt == m_ActorXmlPrototypeMap.end())
    {
        LOG_ERROR("Failed to find ActorPrototype: " + ToStr((int)proto));
    }
    assert(findIt != m_ActorXmlPrototypeMap.end());

    TiXmlElement* pCopy = findIt->second->Clone()->ToElement();
    assert(pCopy != NULL);

    TiXmlElement* pRootElem = pCopy;
    assert(pRootElem != NULL);

    // If this is derived XML, load its parent and apply its changes
    if (pRootElem->Attribute("Parent") != NULL)
    {
        ActorPrototype parentProto = StringToEnum_ActorPrototype(pRootElem->Attribute("Parent"));
        TiXmlElement* pParentRootElem = GetActorPrototypeElem(parentProto);
        assert(pParentRootElem != NULL);

        // Merge changes from child to parent (child contains only delta changes)
        // IE. Child applies changes to Parent
        // * New attributes are added
        // * Existing attributes are overwritten
        // * New nodes are added
        // * Existing node text is overwritten
        TiXmlMergeVisitor mergeVisitor(pParentRootElem);
        pRootElem->Accept(&mergeVisitor);

        SAFE_DELETE(pRootElem);

        //pParentRootElem->Print(stdout, -1);

        return pParentRootElem;
    }

    return pCopy;
}

//=====================================================================================================================
// Events
//=====================================================================================================================


void BaseGameApp::RegisterAllDelegates()
{
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &BaseGameApp::QuitGameDelegate), EventData_Quit_Game::sk_EventType);
}

void BaseGameApp::RemoveAllDelegates()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &BaseGameApp::QuitGameDelegate), EventData_Quit_Game::sk_EventType);
}

void BaseGameApp::QuitGameDelegate(IEventDataPtr pEventData)
{
    Terminate();
    exit(0);
}

//=====================================================================================================================
// XML config management
//=====================================================================================================================

TiXmlElement* CreateDefaultDisplayConfig()
{
    TiXmlElement* display = new TiXmlElement("Display");

    XML_ADD_2_PARAM_ELEMENT("Size", "width", ToStr(1280).c_str(), "height", ToStr(768).c_str(), display);
    XML_ADD_TEXT_ELEMENT("Scale", "1", display);
    XML_ADD_TEXT_ELEMENT("UseVerticalSync", "true", display);
    XML_ADD_TEXT_ELEMENT("IsFullscreen", "false", display);
    XML_ADD_TEXT_ELEMENT("IsFullscreenDesktop", "false", display);

    return display;
}

TiXmlElement* CreateDefaultAudioConfig()
{
    TiXmlElement* audio = new TiXmlElement("Audio");

    XML_ADD_TEXT_ELEMENT("Frequency", "44100", audio);
    XML_ADD_TEXT_ELEMENT("SoundChannels", "1", audio);
    XML_ADD_TEXT_ELEMENT("MixingChannels", "24", audio);
    XML_ADD_TEXT_ELEMENT("ChunkSize", "2048", audio);
    XML_ADD_TEXT_ELEMENT("SoundVolume", "50", audio);
    XML_ADD_TEXT_ELEMENT("MusicVolume", "50", audio);
    XML_ADD_TEXT_ELEMENT("MusicRpcServerPath", "MidiProc.exe", audio);

    return audio;
}

TiXmlElement* CreateDefaultFontConfig()
{
    TiXmlElement* font = new TiXmlElement("Font");

    XML_ADD_TEXT_ELEMENT("Font", "clacon.ttf", font);
    XML_ADD_2_PARAM_ELEMENT("ConsoleFont", "font", "clacon.ttf", "size", "20", font);

    return font;
}

TiXmlElement* CreateDefaultAssetsConfig()
{
    TiXmlElement* assets = new TiXmlElement("Assets");

    XML_ADD_TEXT_ELEMENT("RezArchive", "CLAW.REZ", assets);
    XML_ADD_TEXT_ELEMENT("ResourceCacheSize", "50", assets);
    XML_ADD_TEXT_ELEMENT("TempDir", ".", assets);
    XML_ADD_TEXT_ELEMENT("SavesFile", "SAVES.XML", assets);

    return assets;
}

TiXmlElement* CreateDefaultConsoleConfig()
{
TiXmlElement* pConsoleConfig = new TiXmlElement("Console");

    // Assume that the default constructor has default values set
    ConsoleConfig defaultConfig;

    XML_ADD_TEXT_ELEMENT("BackgroundImagePath",
        defaultConfig.backgroundImagePath.c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("StretchBackgroundImage",
        ToStr(defaultConfig.stretchBackgroundImage).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("WidthRatio",
        ToStr(defaultConfig.widthRatio).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("HeightRatio",
        ToStr(defaultConfig.heightRatio).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("LineSeparatorHeight",
        ToStr(defaultConfig.lineSeparatorHeight).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("CommandPromptOffsetY",
        ToStr(defaultConfig.commandPromptOffsetY).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("ConsoleAnimationSpeed",
        ToStr(defaultConfig.consoleAnimationSpeed).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("FontPath",
        defaultConfig.fontPath.c_str(), pConsoleConfig);

    TiXmlElement* pColorElem = new TiXmlElement("FontColor");
    pColorElem->SetAttribute("r", defaultConfig.fontColor.r);
    pColorElem->SetAttribute("g", defaultConfig.fontColor.g);
    pColorElem->SetAttribute("b", defaultConfig.fontColor.b);
    pConsoleConfig->LinkEndChild(pColorElem);

    XML_ADD_TEXT_ELEMENT("FontHeight",
        ToStr(defaultConfig.fontHeight).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("LeftOffset",
        ToStr(defaultConfig.leftOffset).c_str(), pConsoleConfig);
    XML_ADD_TEXT_ELEMENT("CommandPrompt",
        defaultConfig.commandPrompt.c_str(), pConsoleConfig);

    return pConsoleConfig;
}

TiXmlDocument BaseGameApp::CreateAndReturnDefaultConfig(const char* inConfigFile)
{
    TiXmlDocument xmlConfig;

    //----- [Configuration]
    TiXmlElement* root = new TiXmlElement("Configuration");
    xmlConfig.LinkEndChild(root);

    root->LinkEndChild(CreateDefaultDisplayConfig());
    root->LinkEndChild(CreateDefaultAudioConfig());
    root->LinkEndChild(CreateDefaultFontConfig());
    root->LinkEndChild(CreateDefaultAssetsConfig());
    root->LinkEndChild(CreateDefaultConsoleConfig());

    xmlConfig.SaveFile(inConfigFile);

    return xmlConfig;
}

void BaseGameApp::RegisterTouchRecognizers(ITouchHandler &touchHandler) {
    if (m_pTouchManager) {
        m_pTouchManager->RemoveAllRecognizers();
        m_pTouchManager->AddRecognizers(touchHandler.VRegisterRecognizers());
    }
}

std::shared_ptr<ResourceCache> BaseGameApp::GetResourceCache() const {
    return m_pResourceMgr->VGetResourceCacheFromName(ORIGINAL_RESOURCE);
}
