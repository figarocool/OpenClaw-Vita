#include "HumanView.h"
#include "../Language/Language.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../GameApp/GameSaves.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"
#include "../Audio/Audio.h"
#include "../Resource/Loaders/MidiLoader.h"
#include "../Resource/Loaders/WavLoader.h"
#include "../Resource/Loaders/XmlLoader.h"
#include "../Util/PrimeSearch.h"
#include "ScoreScreen/EndLevelScoreScreen.h"
#include "Cutscene.h"
#include "../GameApp/TestPlayer.h"
#include "../Actor/Components/ControllableComponent.h"
#include "RaceView.h"
#include "../Network/Race.h"

const uint32 g_InvalidGameViewId = 0xFFFFFFFF;

HumanView::HumanView(SDL_Renderer* renderer)
    :
    m_bRendering(true),
    m_bPostponeRenderPresent(false),
    m_pMessageTexture(NULL),
    m_MessageTimeLeftMs(0)
{
    m_pProcessMgr = new ProcessMgr();

    m_ViewId = INVALID_GAME_VIEW_ID;

    RegisterAllDelegates();

    if (renderer)
    {
        m_pScene.reset(new ScreenElementScene(renderer));
        m_pCamera.reset(new CameraNode(Point(0, 0), 0, 0));
        m_pHUD.reset(new ScreenElementHUD());

        m_pScene->AddChild(INVALID_ACTOR_ID, m_pCamera);
        m_pScene->SetCamera(m_pCamera);

        //m_pConsole = unique_ptr<Console>(new Console(g_pApp->GetWindowSize().x, g_pApp->GetWindowSize().y / 2,
            //g_pApp->GetConsoleFont(), renderer, "console02.tga"));

        m_pConsole = unique_ptr<Console>(new Console(g_pApp->GetConsoleConfig(), renderer, g_pApp->GetWindow()));
    }
}

// Chiude menu e barra e smette di ascoltare gli eventi
HumanView::~HumanView()
{
    RemoveAllDelegates();

    while (!m_ScreenElements.empty())
    {
        m_ScreenElements.pop_front();
    }

    SAFE_DELETE(m_pProcessMgr);

    if (m_pMessageTexture)
    {
        SDL_DestroyTexture(m_pMessageTexture);
    }
}

// Decide chi esegue i comandi della console
void HumanView::RegisterConsoleCommandHandler(void(*handler)(const char*, void*), void* userdata)
{
    if (m_pConsole)
    {
        m_pConsole->SetCommandHandler(handler, (void*)m_pConsole.get());
    }
}

// Righe nere sopra e sotto il gioco: a ogni passo il due per cento dello schermo
int HumanView::GetGameAreaBorder()
{
    const int steps = 10 - g_pApp->GetGameConfig()->gameArea;
    return steps > 0 ? (int)(g_pApp->GetWindowSizeScaled().y * 0.02 * steps) : 0;
}

void HumanView::VOnRender(uint32 msDiff)
{
    //PROFILE_CPU("HumanView Render");

    m_CurrentTick = SDL_GetTicks();
    if (m_CurrentTick == m_LastDraw)
    {
        return;
    }

    if (!m_bRendering)
    {
        return;
    }

    SDL_Renderer* renderer = g_pApp->GetRenderer();

    if (m_RunFullSpeed || true)
    {
        //PROFILE_CPU(".");

        // Fuori dal livello si riempie di nero
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);

        SDL_RenderClear(renderer);

        // Mette in ordine gli elementi
        m_ScreenElements.sort(SortBy_SharedPtr_Content<IScreenElement>());

        for (shared_ptr<IScreenElement>& screenElement : m_ScreenElements)
        {
            if (screenElement->VIsVisible())
            {
                // Il gioco si puo' abbassare dal menu Display, i menu restano a schermo intero
                const int border = GetGameAreaBorder();
                const bool bIsGame = border > 0 && (screenElement == m_pScene || screenElement == m_pHUD);
                if (bIsGame)
                {
                    const Point size = g_pApp->GetWindowSizeScaled();
                    const SDL_Rect area = { 0, border, (int)size.x, (int)size.y - 2 * border };
                    SDL_RenderSetClipRect(renderer, &area);
                }
                screenElement->VOnRender(msDiff);
                if (bIsGame)
                {
                    SDL_RenderSetClipRect(renderer, NULL);
                }
            }
        }
        //LOG("SCREEN ELEMENTS: " + ToStr(m_ScreenElements.size()))

        g_pApp->GetGameLogic()->VRenderDiagnostics(renderer, m_pCamera);

        RaceView::Render(renderer);
        RenderMessage(renderer);

        m_pConsole->OnRender(renderer);

        if (!m_bPostponeRenderPresent)
        {
            Util::RenderPresent(renderer);
        }
    }
}

// Un passo di tutto quello che si vede
void HumanView::VOnUpdate(uint32 msDiff)
{
    if (m_bRecreateMenu)
    {
        RecreateMenu();
    }
    m_CheatCodes.Update();
    m_pProcessMgr->UpdateProcesses(msDiff);

    RaceView::Update(msDiff);

    m_pConsole->OnUpdate(msDiff);

    if (m_MessageTimeLeftMs > 0)
    {
        m_MessageTimeLeftMs -= msDiff;
    }

    for (shared_ptr<IScreenElement> &element : m_ScreenElements)
    {
        element->VOnUpdate(msDiff);
    }
}

bool HumanView::VOnEvent(SDL_Event& evt)
{
    // Mentre il livello si srotola i tasti premuti non contano
    if (LevelUnrollProcess::IsRunning() && (evt.type == SDL_KEYDOWN || evt.type == SDL_MOUSEBUTTONDOWN))
    {
        return true;
    }

    // Prima prova la console
    if (m_pConsole->OnEvent(evt))
    {
        //LOG("command eaten !");
        return true;
    }

    // Poi gli altri elementi, da quello piu' davanti
    for (ScreenElementList::reverse_iterator i = m_ScreenElements.rbegin(); i != m_ScreenElements.rend(); ++i)
    {
        if ((*i)->VIsVisible())
        {
            if ((*i)->VOnEvent(evt))
            {
                return true;
            }
        }
    }

    

    if (RaceView::OnEvent(evt))
    {
        return true;
    }

    switch (evt.type)
    {
        case SDL_KEYDOWN:
        {
            if (evt.key.repeat == 0)
            {
                if (SDL_GetScancodeFromKey(evt.key.keysym.sym) == SDL_SCANCODE_ESCAPE &&
                    g_pApp->GetGameLogic()->GetGameState() == GameState_IngameRunning &&
                    m_pIngameMenu &&
                    !m_pIngameMenu->VIsVisible())
                {
                    m_pIngameMenu->VSetVisible(true);
                    return true;
                }

                if (StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor())
                {
                    pClaw->GetRawComponent<ClawControllableComponent>(true)->OnAnyKeyPressed();
                    if (g_pApp->GetGameLogic()->GetGameState() == GameState_IngameRunning && !Race::Get().IsRacing())
                    {
                        m_CheatCodes.OnKey(evt.key.keysym.sym);
                    }
                }

                return m_pKeyboardHandler->VOnKeyDown(evt.key.keysym.sym);
            }
            break;
        }
        case SDL_KEYUP:
        {
            if (evt.key.repeat == 0)
            {
                return m_pKeyboardHandler->VOnKeyUp(evt.key.keysym.sym);
            }
            break;
        }

        case SDL_UserTouchEvent:
        {
            if (m_pTouchHandler) {
                const Touch_Event &touchEvent = *((Touch_Event *)evt.user.data1);
                return m_pTouchHandler->VOnTouch(touchEvent);
            }
            break;
        }

        case SDL_MOUSEMOTION:
        {
            return m_pPointerHandler->VOnPointerMove(evt.motion);
        }
        case SDL_MOUSEBUTTONDOWN:
        {
            return m_pPointerHandler->VOnPointerButtonDown(evt.button);
        }
        case SDL_MOUSEBUTTONUP:
        {
            return m_pPointerHandler->VOnPointerButtonUp(evt.button);
        }
        default:
            return false;
    }

    return false;
}

void HumanView::VOnLostDevice()
{

}

// Apre il menu principale, o cambia la pagina se era gia' aperto
bool HumanView::EnterMenu(TiXmlElement* pMenuData)
{
    const bool bNew = m_pMenu == nullptr;
    if (bNew)
    {
        m_pMenu.reset(new ScreenElementMenu(g_pApp->GetRenderer()));
        if (!m_pMenu->Initialize(pMenuData))
        {
            LOG_ERROR("Could not initialize ScreenElementMenu");
            return false;
        }
    }

    m_ScreenElements.clear();
    VPushElement(m_pMenu);
    m_pMenu->OnEnter(bNew);

    return true;
}

// Chiude il livello e apre la schermata del punteggio
void HumanView::LoadScoreScreen(TiXmlElement* pScoreScreenRootElem)
{
    m_ScreenElements.clear();
    m_pScene.reset();
    m_pHUD.reset();

    m_pCamera->SetParent(nullptr);
    Point defaultCameraPos(0, 0);
    m_pCamera->VSetPosition(defaultCameraPos);
    m_pCamera->SetTarget(nullptr);

    g_pApp->GetAudio()->StopAllSounds();

    LOG("Initializing score screen ...");
    shared_ptr<ScreenElementScoreScreen> pScoreScreen(new ScreenElementScoreScreen(g_pApp->GetRenderer()));
    if (pScoreScreen->Initialize(pScoreScreenRootElem))
    {
        LOG("Score screen initialized OK");
        pScoreScreen->SetCamera(m_pCamera);
        VPushElement(pScoreScreen);
        assert(m_ScreenElements.size() == 1);
    }
    else
    {
        LOG_ERROR("Failed to inizialize Score Screen !");
    }
}

bool HumanView::LoadGame(TiXmlElement* pLevelXmlElem, LevelData* pLevelData)
{
    m_pScene->SortSceneNodesByZCoord();

    m_CurrentLevelMusic = "/LEVEL" + ToStr(pLevelData->GetLevelNumber()) +
        "/MUSIC/PLAY.XMI";

    // Le prove automatiche contano i fotogrammi: per loro il livello comincia subito
    if (TestPlayer::Get().IsActive() || g_pApp->GetDebugOptions()->telemetryObjects)
    {
        StartLevelMusic();
    }
    else
    {
        m_pProcessMgr->AttachProcess(StrongProcessPtr(new LevelUnrollProcess()));
    }

    return VLoadGameDelegate(pLevelXmlElem, pLevelData);
}

// Fa partire la musica del livello, che si ripete sempre
void HumanView::StartLevelMusic()
{
    SoundInfo soundInfo(m_CurrentLevelMusic);
    soundInfo.isMusic = true;
    soundInfo.loops = -1;
    soundInfo.soundVolume = g_pApp->GetGameConfig()->musicVolume;
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));
}

void HumanView::VPushElement(shared_ptr<IScreenElement> element)
{
    m_ScreenElements.push_front(element);
}

void HumanView::VRemoveElement(shared_ptr<IScreenElement> element)
{
    m_ScreenElements.remove(element);
}

// Sposta l'inquadratura, per esempio quando trema
void HumanView::VSetCameraOffset(int32 offsetX, int32 offsetY)
{
    if (m_pCamera)
    {
        m_pCamera->SetCameraOffset(offsetX, offsetY);
    }
    else
    {
        LOG_WARNING("Trying to set offset to nonexistant camera");
    }
}

// Eventi che cambiano quello che si vede e si sente
void HumanView::RegisterAllDelegates()
{
    IEventMgr* pEventMgr = IEventMgr::Get();
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::NewHUDElementDelegate), EventData_New_HUD_Element::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::ScoreUpdatedDelegate), EventData_Updated_Score::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::LivesUpdatedDelegate), EventData_Updated_Lives::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::HealthUpdatedDelegate), EventData_Updated_Health::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::AmmoUpdatedDelegate), EventData_Updated_Ammo::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::AmmoTypeUpdatedDelegate), EventData_Updated_Ammo_Type::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::PowerupUpdatedTimeDelegate), EventData_Updated_Powerup_Time::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::PowerupUpdatedStatusDelegate), EventData_Updated_Powerup_Status::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::RequestPlaySoundDelegate), EventData_Request_Play_Sound::sk_EventType);
    pEventMgr->VAddListener(MakeDelegate(this, &HumanView::RequestResetLevelDelegate), EventData_Request_Reset_Level::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::LoadGameDelegate), EventData_Menu_LoadGame::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::SetVolumeDelegate), EventData_Set_Volume::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::SoundEnabledChangedDelegate), EventData_Sound_Enabled_Changed::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::FullscreenChangedDelegate), EventData_Fullscreen_Changed::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::ChangeMenuOptionDelegate), EventData_Change_Menu_Option::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::TeleportActorDelegate), EventData_Teleport_Actor::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::EnterMenuDelegate), EventData_Enter_Menu::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::FinishedLevelDelegate), EventData_Finished_Level::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::ActorEnteredBossAreaDelegate), EventData_Entered_Boss_Area::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::IngameMenuEndGameDelegate), EventData_IngameMenu_End_Game::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::PlayCutsceneDelegate), EventData_Play_Cutscene::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::ShowMessageDelegate), EventData_Show_Message::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(
        this, &HumanView::RestoreDefaultKeyBindingsDelegate), EventData_Restore_Default_Key_Bindings::sk_EventType);
    
}

// Smette di ascoltare gli eventi
void HumanView::RemoveAllDelegates()
{
    IEventMgr* pEventMgr = IEventMgr::Get();
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::NewHUDElementDelegate), EventData_New_HUD_Element::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::ScoreUpdatedDelegate), EventData_Updated_Score::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::LivesUpdatedDelegate), EventData_Updated_Lives::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::HealthUpdatedDelegate), EventData_Updated_Health::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::AmmoUpdatedDelegate), EventData_Updated_Ammo::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::AmmoTypeUpdatedDelegate), EventData_Updated_Ammo_Type::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::PowerupUpdatedTimeDelegate), EventData_Updated_Powerup_Time::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::PowerupUpdatedStatusDelegate), EventData_Updated_Powerup_Status::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::RequestPlaySoundDelegate), EventData_Request_Play_Sound::sk_EventType);
    pEventMgr->VRemoveListener(MakeDelegate(this, &HumanView::RequestResetLevelDelegate), EventData_Request_Reset_Level::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::LoadGameDelegate), EventData_Menu_LoadGame::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::SetVolumeDelegate), EventData_Set_Volume::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::SoundEnabledChangedDelegate), EventData_Sound_Enabled_Changed::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::FullscreenChangedDelegate), EventData_Fullscreen_Changed::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::ChangeMenuOptionDelegate), EventData_Change_Menu_Option::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::TeleportActorDelegate), EventData_Teleport_Actor::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::EnterMenuDelegate), EventData_Enter_Menu::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::FinishedLevelDelegate), EventData_Finished_Level::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::ActorEnteredBossAreaDelegate), EventData_Entered_Boss_Area::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::PlayCutsceneDelegate), EventData_Play_Cutscene::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::ShowMessageDelegate), EventData_Show_Message::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(
        this, &HumanView::RestoreDefaultKeyBindingsDelegate), EventData_Restore_Default_Key_Bindings::sk_EventType);
}

//=====================================================================================================================
// Risposte agli eventi
//=====================================================================================================================

void HumanView::NewHUDElementDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_New_HUD_Element> pCastEventData = static_pointer_cast<EventData_New_HUD_Element>(pEventData);
    if (m_pHUD)
    {
        m_pHUD->AddHUDElement(pCastEventData->GetHUDKey(), pCastEventData->GetHUDElement());
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}

void HumanView::ScoreUpdatedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Updated_Score> pCastEventData = static_pointer_cast<EventData_Updated_Score>(pEventData);
    if (m_pHUD)
    {
        m_pHUD->UpdateScore(pCastEventData->GetNewScore());
        if (!pCastEventData->IsInitialScore())
        {
            if ((pCastEventData->GetOldScore() / 1000000) != (pCastEventData->GetNewScore() / 1000000))
            {
                shared_ptr<EventData_New_Life> pEvent(new EventData_New_Life(pCastEventData->GetActorId(), 1));
                IEventMgr::Get()->VQueueEvent(pEvent);

                // Suono della vita in piu'
                SoundInfo soundInfo(SOUND_GAME_EXTRA_LIFE);
                IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                    new EventData_Request_Play_Sound(soundInfo)));
            }
        }
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}

// Aggiorna le vite sulla barra
void HumanView::LivesUpdatedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Updated_Lives> pCastEventData = static_pointer_cast<EventData_Updated_Lives>(pEventData);
    if (m_pHUD)
    {
        m_pHUD->UpdateLives(pCastEventData->GetNewLivesCount());
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}

// Aggiorna la salute sulla barra
void HumanView::HealthUpdatedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Updated_Health> pCastEventData = static_pointer_cast<EventData_Updated_Health>(pEventData);
    if (m_pHUD)
    {
        m_pHUD->UpdateHealth(max(0, pCastEventData->GetNewHealth()));
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}

void HumanView::AmmoUpdatedDelegate(IEventDataPtr pEventData)
{
    if (m_pHUD)
    {
        shared_ptr<EventData_Updated_Ammo> pCastEventData = static_pointer_cast<EventData_Updated_Ammo>(pEventData);

        // TODO: renderlo piu' generale
        if ((pCastEventData->GetAmmoType() == AmmoType_Pistol && m_pHUD->IsElementVisible("pistol")) ||
            (pCastEventData->GetAmmoType() == AmmoType_Magic && m_pHUD->IsElementVisible("magic")) ||
            (pCastEventData->GetAmmoType() == AmmoType_Dynamite && m_pHUD->IsElementVisible("dynamite")))
        { 
            m_pHUD->UpdateAmmo(pCastEventData->GetAmmoCount());
        }
        else if (pCastEventData->GetAmmoType() <= AmmoType_None || pCastEventData->GetAmmoType() >= AmmoType_Max)
        {
            LOG_ERROR("Unknown ammo type: " + ToStr(pCastEventData->GetAmmoType()));
        }
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}

void HumanView::AmmoTypeUpdatedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Updated_Ammo_Type> pCastEventData = static_pointer_cast<EventData_Updated_Ammo_Type>(pEventData);
    if (pCastEventData->GetAmmoType() >= AmmoType_Max)
    {
        return;
    }

    if (m_pHUD)
    {
        // TODO: renderlo piu' generale
        m_pHUD->SetElementVisible("pistol", false);
        m_pHUD->SetElementVisible("magic", false);
        m_pHUD->SetElementVisible("dynamite", false);

        if (pCastEventData->GetAmmoType() == AmmoType_Pistol) { m_pHUD->SetElementVisible("pistol", true); }
        else if (pCastEventData->GetAmmoType() == AmmoType_Magic) { m_pHUD->SetElementVisible("magic", true); }
        else if (pCastEventData->GetAmmoType() == AmmoType_Dynamite) { m_pHUD->SetElementVisible("dynamite", true); }
        else
        {
            LOG_ERROR("Unknown ammo type: " + ToStr(pCastEventData->GetAmmoType()));
        }
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}

// Aggiorna il tempo del potere sulla barra
void HumanView::PowerupUpdatedTimeDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Updated_Powerup_Time> pCastEventData = static_pointer_cast<EventData_Updated_Powerup_Time>(pEventData);
    if (m_pHUD)
    {
        m_pHUD->UpdateStopwatchTime(pCastEventData->GetSecondsRemaining());
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}


void HumanView::PowerupUpdatedStatusDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Updated_Powerup_Status> pCastEventData = static_pointer_cast<EventData_Updated_Powerup_Status>(pEventData);
    if (m_pHUD)
    {
        bool hadPowerup = m_pHUD->IsElementVisible("stopwatch");

        if (!m_pHUD->SetElementVisible("stopwatch", !pCastEventData->IsPowerupFinished()))
        {
            LOG_ERROR("Could not set visibility to HUD element \"stopwatch\"");
        }

        if (!hadPowerup && m_pHUD->IsElementVisible("stopwatch"))
        {
            // Potere preso
            SoundInfo soundInfo("/GAME/MUSIC/POWERUP.XMI");
            soundInfo.isMusic = true;
            soundInfo.loops = -1;
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Request_Play_Sound(soundInfo)));

            if (pCastEventData->GetPowerupType() == PowerupType_Invisibility)
            {

            }
        }
        else if (hadPowerup && !m_pHUD->IsElementVisible("stopwatch"))
        {
            // Potere finito
            assert(!m_CurrentLevelMusic.empty());
            SoundInfo soundInfo(m_CurrentLevelMusic);
            soundInfo.isMusic = true;
            soundInfo.loops = -1;
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Request_Play_Sound(soundInfo)));
        }
    }
    else
    {
        LOG_ERROR("HUD is unitialized");
    }
}

#include <cmath>
// TODO: gestire il volume di ogni traccia.
// Mix_VolumeChunk vale per un suono; la musica ha un canale solo,
// quindi va bene un volume unico
void HumanView::RequestPlaySoundDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Request_Play_Sound> pCastEventData = static_pointer_cast<EventData_Request_Play_Sound>(pEventData);
    if (pCastEventData)
    {
        const SoundInfo* pSoundInfo = pCastEventData->GetSoundInfo();

        if ((pSoundInfo->soundToPlay.empty()) || (pSoundInfo->soundToPlay == "/GAME/SOUNDS/NULL.WAV"))
        {
            return;
        }

        if (pSoundInfo->isMusic) // Musica di sottofondo
        {
#ifdef __EMSCRIPTEN__
            // TODO: [EMSCRIPTEN] per ora niente musiche MIDI:
            // andrebbero convertite in MP3 o in un altro formato letto dai browser
            return;
#endif
            shared_ptr<MidiFile> pMidiFile = MidiResourceLoader::LoadAndReturnMidiFile(pSoundInfo->soundToPlay.c_str());
            assert(pMidiFile != nullptr);

            g_pApp->GetAudio()->PlayMusic(pMidiFile->data, pMidiFile->size, pSoundInfo->loops != 0);
        }
        else // Effetti, voci e cosi' via - WAV
        {
            SoundProperties soundProperties;
            soundProperties.volume = pSoundInfo->soundVolume;
            soundProperties.loops = pSoundInfo->loops;

            // Il volume non cambia con la distanza: un suono si sente intero o non si sente
            Point soundSourcePos = pSoundInfo->soundSourcePosition;
            bool play = true;
            if (!soundSourcePos.IsZeroXY())
            {
                const float paddingRatio = 150.0f / (float)m_pCamera->GetWidth();
                play = m_pCamera->IntersectsWithPoint(soundSourcePos, 1.0f + paddingRatio);
                if (pSoundInfo->setPositionEffect)
                {
                    const int side = (int)m_pCamera->GetWidth() / 3;
                    const int pan = (int)(soundSourcePos.x - m_pCamera->GetCenterPosition().x) * 100 / side;
                    soundProperties.pan = (std::max)(-100, (std::min)(100, pan));
                }
            }

            if (play)
            {
                // Per le prove: con questa variabile ogni suono che parte finisce nel registro
                static const bool s_bLogSounds = SDL_getenv("OPENCLAW_SOUND_LOG") != NULL;
                if (s_bLogSounds && g_pApp->GetAudio()->IsSoundActive())
                {
                    LOG("SUONO " + ToStr((int)SDL_GetTicks()) + " " + pSoundInfo->soundToPlay +
                        " " + ToStr(soundProperties.volume) + " " + ToStr(soundProperties.pan));
                }
                shared_ptr<Mix_Chunk> pSound = WavResourceLoader::LoadAndReturnSound(pSoundInfo->soundToPlay.c_str());
                if (pSound != nullptr)
                {
                    g_pApp->GetAudio()->PlaySound(pSound.get(), soundProperties);
                }
            }
        }
    }
}

void HumanView::RequestResetLevelDelegate(IEventDataPtr pEventData)
{
    // Questo evento dice solo che qualcuno ha chiesto di ricominciare il livello
    shared_ptr<EventData_Request_Reset_Level> pCastEventData = 
        static_pointer_cast<EventData_Request_Reset_Level>(pEventData);

    // Ricomincia la parte grafica del livello
    m_ScreenElements.clear();

    m_pScene.reset(new ScreenElementScene(g_pApp->GetRenderer()));
    //m_pCamera.reset(new CameraNode(Point(0, 0), 0, 0));
    m_pHUD.reset(new ScreenElementHUD());
    m_pScene->AddChild(INVALID_ACTOR_ID, m_pCamera);
    m_pScene->SetCamera(m_pCamera);
    //m_pCamera->SetSize(g_pApp->GetWindowSize().x, g_pApp->GetWindowSize().y);

    g_pApp->GetGameLogic()->VResetLevel();
}

void HumanView::LoadGameDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Menu_LoadGame> pCastEventData =
        static_pointer_cast<EventData_Menu_LoadGame>(pEventData);
    
    if (pCastEventData)
    {
        bool isNewGame = pCastEventData->GetIsNewGame();
        int levelNumber = pCastEventData->GetLevelNumber();
        int checkpointNumber = pCastEventData->GetCheckpointNumber();

        // Ricomincia la parte grafica del livello
        m_ScreenElements.clear();
        m_pMenu.reset();
        m_pScene.reset(new ScreenElementScene(g_pApp->GetRenderer()));
        m_pHUD.reset(new ScreenElementHUD());
        m_pScene->AddChild(INVALID_ACTOR_ID, m_pCamera);
        m_pScene->SetCamera(m_pCamera);

        // Finito l'ultimo livello si torna al menu
        if (levelNumber > g_pApp->GetDebugOptions()->lastImplementedLevel)
        {
            IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Enter_Menu()));
            // Dopo il livello 14 il gioco e' finito: nessun avviso
            if (levelNumber <= (int)LEVELS_COUNT)
            {
                IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Show_Message("LevelNotImplemented")));
            }
        }
        else
        {
            shared_ptr<LevelData> pLevelData(new LevelData(levelNumber, isNewGame, checkpointNumber, pCastEventData->GetCustomLevel()));
            g_pApp->GetGameLogic()->SetLevelData(pLevelData);

            /* Rimandato a VOnUpdate: qui si stanno elaborando gli eventi, il livello
             * vecchio non si puo' togliere e due insieme riempiono la memoria. */
            g_pApp->GetGameLogic()->RequestLevelLoad();
        }
    }
}

void HumanView::ShowMessageDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Show_Message> pCastEventData =
        static_pointer_cast<EventData_Show_Message>(pEventData);

    // Messaggi nella lingua dei dati del gioco. Quelli polacchi sono senza accenti,
    // che mancano nel carattere della console.
    static const std::map<std::string, std::pair<std::string, std::string>> s_Messages =
    {
        { "NotImplemented", { "This feature is not implemented yet", "Ta funkcja nie jest jeszcze zaimplementowana" } },
        { "LevelNotImplemented", { "Next level is not implemented yet", "Kolejny poziom nie jest jeszcze zaimplementowany" } },
    };

    // Con = davanti e' gia' il testo da mostrare
    const std::string messageId = pCastEventData->GetMessageId();
    const bool bPlainText = !messageId.empty() && messageId[0] == '=';
    auto findIt = s_Messages.find(messageId);
    if (!bPlainText && findIt == s_Messages.end())
    {
        LOG_WARNING("Unknown message: " + pCastEventData->GetMessageId());
        return;
    }

    const std::string text = bPlainText ? Tr(messageId.substr(1)) :
        (g_pApp->GetGameDataLanguage() == "pl" ? findIt->second.second : Tr(findIt->second.first));

    if (m_pMessageTexture)
    {
        SDL_DestroyTexture(m_pMessageTexture);
        m_pMessageTexture = NULL;
    }

    SDL_Surface* pSurface = TTF_RenderUTF8_Blended(g_pApp->GetConsoleFont(), text.c_str(), { 255, 255, 255, 255 });
    if (pSurface == NULL)
    {
        LOG_WARNING("Failed to render message: " + text);
        return;
    }
    m_pMessageTexture = SDL_CreateTextureFromSurface(g_pApp->GetRenderer(), pSurface);
    SDL_FreeSurface(pSurface);

    m_MessageTimeLeftMs = 3000;
}

void HumanView::RenderMessage(SDL_Renderer* pRenderer)
{
    if (m_pMessageTexture == NULL || m_MessageTimeLeftMs <= 0)
    {
        return;
    }

    // Il quadro non e' ingrandito, quindi il testo si ingrandisce come il resto del gioco
    float oldScaleX, oldScaleY;
    SDL_RenderGetScale(pRenderer, &oldScaleX, &oldScaleY);
    SDL_RenderSetScale(pRenderer, 1.0f, 1.0f);

    const GameOptions* pOptions = g_pApp->GetGameConfig();
    // Un po' piu' piccolo del resto, per starci sotto l'ultima voce del menu
    const double scale = (pOptions->scale > 0 ? pOptions->scale : 1.0) * 0.75;

    int textWidth, textHeight;
    SDL_QueryTexture(m_pMessageTexture, NULL, NULL, &textWidth, &textHeight);

    SDL_Rect textRect;
    textRect.w = (int)(textWidth * scale);
    textRect.h = (int)(textHeight * scale);
    textRect.x = (pOptions->windowWidth - textRect.w) / 2;
    const int padding = (int)(8 * scale);

    // In fondo, sotto le voci del menu
    textRect.y = pOptions->windowHeight - textRect.h - 2 * padding;
    SDL_Rect boxRect = { textRect.x - padding, textRect.y - padding, textRect.w + 2 * padding, textRect.h + 2 * padding };

    SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 200);
    SDL_RenderFillRect(pRenderer, &boxRect);
    SDL_SetRenderDrawColor(pRenderer, 200, 170, 60, 255);
    SDL_RenderDrawRect(pRenderer, &boxRect);
    SDL_RenderCopy(pRenderer, m_pMessageTexture, NULL, &textRect);

    SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 255);
    SDL_RenderSetScale(pRenderer, oldScaleX, oldScaleY);
}

void HumanView::EnterMenuDelegate(IEventDataPtr pEventData)
{
    if (g_pApp->GetGameLogic()->GetGameState() == GameState_Menu)
    {
        LOG_WARNING("Already in menu state. Skipping.");
        return;
    }

    m_ScreenElements.clear();
    m_pScene.reset(new ScreenElementScene(g_pApp->GetRenderer()));
    m_pHUD.reset();
    m_pIngameMenu.reset();
    m_pCamera->SetParent(nullptr);

    g_pApp->GetAudio()->StopAllSounds();
    //g_pApp->GetGameLogic()->UnloadLevel();

    g_pApp->GetGameLogic()->VChangeState(GameState_LoadingMenu);
}

void HumanView::PlayCutsceneDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Play_Cutscene> pCastEventData =
        static_pointer_cast<EventData_Play_Cutscene>(pEventData);

    // -1 vuol dire tutti quelli sbloccati
    std::vector<int> movies = pCastEventData->GetMovies();
    if (movies.size() == 1 && movies[0] < 0)
    {
        movies = Cutscenes::GetUnlockedMovies();
    }

    m_ScreenElements.clear();
    m_pScene.reset();
    m_pHUD.reset();
    m_pIngameMenu.reset();

    m_pCamera->SetParent(nullptr);
    m_pCamera->SetTarget(nullptr);

    g_pApp->GetAudio()->StopAllSounds();
    if (g_pApp->GetGameLogic()->GetGameState() != GameState_Cutscene)
    {
        g_pApp->GetGameLogic()->VChangeState(GameState_Cutscene);
    }

    shared_ptr<ScreenElementCutscene> pCutscene(new ScreenElementCutscene(g_pApp->GetRenderer(),
        movies, pCastEventData->GetFinishedEvent()));
    VPushElement(pCutscene);
}

void HumanView::FinishedLevelDelegate(IEventDataPtr pEventData)
{
    
}

void HumanView::ActorEnteredBossAreaDelegate(IEventDataPtr pEventData)
{
    m_pHUD->SetElementVisible("bossbar", true);

    assert(g_pApp->GetGameLogic()->GetCurrentLevelData() != nullptr);
    int currentLevel = g_pApp->GetGameLogic()->GetCurrentLevelData()->GetLevelNumber();

    std::string bossMusicPath = "LEVEL" + ToStr(currentLevel) + "/MUSIC/BOSS.XMI";

    SoundInfo soundInfo(bossMusicPath);
    soundInfo.isMusic = true;
    soundInfo.loops = -1;
    //soundInfo.soundVolume = g_pApp->GetGameConfig()->musicVolume * 3;
    g_pApp->GetAudio()->SetMusicVolume(g_pApp->GetGameConfig()->musicVolume);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));
}

void HumanView::BossFightEndedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Boss_Fight_Ended> pCastEventData =
        static_pointer_cast<EventData_Boss_Fight_Ended>(pEventData);

    if (!pCastEventData->GetIsBossDead())
    {
        SoundInfo soundInfo(m_CurrentLevelMusic);
        soundInfo.isMusic = true;
        soundInfo.loops = -1;
        //soundInfo.soundVolume = g_pApp->GetGameConfig()->musicVolume;
        g_pApp->GetAudio()->SetMusicVolume(g_pApp->GetGameConfig()->musicVolume);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));
    }

    m_pHUD->SetElementVisible("bossbar", false);

    // Battuto il boss, torna la musica del livello?
    /*SoundInfo soundInfo(m_CurrentLevelMusic);
    soundInfo.isMusic = true;
    soundInfo.loops = -1;
    //soundInfo.soundVolume = g_pApp->GetGameConfig()->musicVolume;
    g_pApp->GetAudio()->SetMusicVolume(g_pApp->GetGameConfig()->musicVolume / 3);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));*/
}

void HumanView::SetVolumeDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Set_Volume> pCastEventData =
        static_pointer_cast<EventData_Set_Volume>(pEventData);

    if (pCastEventData)
    {
        bool bChanged = false;
        if (pCastEventData->GetIsMusicVolume())
        {
            if (pCastEventData->GetIsDelta())
            {
                int currentVolume = g_pApp->GetAudio()->GetMusicVolume();
                g_pApp->GetAudio()->SetMusicVolume(currentVolume + pCastEventData->GetVolume());
                bChanged = g_pApp->GetAudio()->GetMusicVolume() != currentVolume;
            }
            else
            {
                g_pApp->GetAudio()->SetMusicVolume(pCastEventData->GetVolume());
            }
        }
        else
        {
            if (pCastEventData->GetIsDelta())
            {
                int currentVolume = g_pApp->GetAudio()->GetSoundVolume();
                g_pApp->GetAudio()->SetSoundVolume(currentVolume + pCastEventData->GetVolume());
                bChanged = g_pApp->GetAudio()->GetSoundVolume() != currentVolume;
            }
            else
            {
                g_pApp->GetAudio()->SetSoundVolume(pCastEventData->GetVolume());
            }
        }

        // Il cursore suona solo se si e' mosso: a fine corsa resta zitto
        if (bChanged)
        {
            SoundInfo soundInfo(pCastEventData->GetIsMusicVolume() ? "/STATES/MENU/MUSIC/CHORD.XMI" : SOUND_MENU_CHANGE_MENU_ITEM);
            soundInfo.isMusic = pCastEventData->GetIsMusicVolume();
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));
        }

        g_pApp->SaveGameOptions();
    }
}

// Dal menu si accendono o spengono suoni e musica
void HumanView::SoundEnabledChangedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Sound_Enabled_Changed> pCastEventData =
        static_pointer_cast<EventData_Sound_Enabled_Changed>(pEventData);

    if (pCastEventData)
    {
        if (pCastEventData->GetIsMusic())
        {
            g_pApp->GetAudio()->SetMusicActive(pCastEventData->GetIsEnabled());
        }
        else
        {
            g_pApp->GetAudio()->SetSoundActive(pCastEventData->GetIsEnabled());
        }

        g_pApp->SaveGameOptions();
    }
}

void HumanView::ChangeMenuOptionDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Change_Menu_Option> pCastEventData =
        static_pointer_cast<EventData_Change_Menu_Option>(pEventData);

    int* pValue = g_pApp->GetMenuOption(pCastEventData->GetOption());
    if (pValue == NULL)
    {
        LOG_ERROR("Unknown menu option: " + pCastEventData->GetOption());
        return;
    }

    const int delta = pCastEventData->GetDelta();
    const bool bLanguage = pCastEventData->GetOption() == "Language";
    const int value = bLanguage ? delta : delta == 0 ? !*pValue : (std::max)(1, (std::min)(10, *pValue + delta));
    if (value == *pValue)
    {
        return;
    }
    *pValue = value;
    if (delta != 0 && !bLanguage)
    {
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(SoundInfo(SOUND_MENU_CHANGE_MENU_ITEM))));
    }
    // Il menu si rifa' al prossimo giro: adesso sta ancora rispondendo al tasto
    m_bRecreateMenu |= bLanguage || pCastEventData->GetOption() == "WideScreen";
    g_pApp->SaveGameOptions();
}

void HumanView::RecreateMenu()
{
    m_bRecreateMenu = false;
    g_pApp->ApplyLanguage();
    g_pApp->ApplyScreenFormat();
    // Quello della pausa se c'e' una partita, altrimenti il principale
    shared_ptr<ScreenElementMenu>& pOldMenu = m_pIngameMenu ? m_pIngameMenu : m_pMenu;
    TiXmlElement* pMenuData = XmlResourceLoader::LoadAndReturnRootXmlElement(m_pIngameMenu ? "INGAME_MENU.XML" : "MENU.XML");
    if (!pOldMenu || pMenuData == NULL)
    {
        return;
    }
    if (shared_ptr<ScreenElementMenu> pMenu = pOldMenu->Recreate(pMenuData))
    {
        for (shared_ptr<IScreenElement>& pElement : m_ScreenElements)
        {
            if (pElement == pOldMenu)
            {
                pElement = pMenu;
            }
        }
        pOldMenu = pMenu;
    }
    if (m_pIngameMenu)
    {
        // Il menu principale si rifara' tornandoci, con la larghezza nuova
        m_pMenu.reset();
    }
}

// Dal menu si passa a schermo intero o a finestra
void HumanView::FullscreenChangedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Fullscreen_Changed> pCastEventData =
        static_pointer_cast<EventData_Fullscreen_Changed>(pEventData);

    if (pCastEventData)
    {
        g_pApp->SetFullscreen(pCastEventData->GetIsFullscreen());
        g_pApp->SaveGameOptions();
    }
}

void HumanView::RestoreDefaultKeyBindingsDelegate(IEventDataPtr pEventData)
{
    g_pApp->GetKeyBindings()->SetDefaults(g_pApp->GetControlOptions()->useAlternateControls);
    g_pApp->SaveGameOptions();
}

void HumanView::ClawDiedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Claw_Died> pCastEventData =
        static_pointer_cast<EventData_Claw_Died>(pEventData);

    // La partita finisce quando Claw muore senza vite di scorta
    if (pCastEventData->GetRemainingLives() < 0)
    {
        TiXmlElement* pXmlGameOverMenuRoot = XmlResourceLoader::LoadAndReturnRootXmlElement("GAME_OVER_MENU.XML");
        assert(pXmlGameOverMenuRoot != NULL);

        shared_ptr<ScreenElementMenu> pGameOverMenu(new ScreenElementMenu(g_pApp->GetRenderer()));
        DO_AND_CHECK(pGameOverMenu->Initialize(pXmlGameOverMenuRoot));

        m_ScreenElements.push_back(pGameOverMenu);
        pGameOverMenu->VSetVisible(true);

        IEventMgr::Get()->VAbortAllEvents();
    }
    else
    {
        StrongProcessPtr pDeathProcess(
            new DeathFadeInOutProcess(pCastEventData->GetDeathPosition(), 1450, 1450, 0, 0));
        m_pProcessMgr->AttachProcess(pDeathProcess);
        // Va chiamata qui
        pDeathProcess->VOnInit();
    }
}

void HumanView::TeleportActorDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_Teleport_Actor> pCastEventData =
        static_pointer_cast<EventData_Teleport_Actor>(pEventData);

    if (pCastEventData->GetHasScreenSfx())
    {
        StrongProcessPtr pTeleportSfxProcess(
            new TeleportFadeInOutProcess(1150, 1150));
        m_pProcessMgr->AttachProcess(pTeleportSfxProcess);
        // Va chiamata qui
        pTeleportSfxProcess->VOnInit();
    }
}

void HumanView::IngameMenuEndGameDelegate(IEventDataPtr pEventData)
{
    Race::Get().Leave();
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Enter_Menu()));
}

//=================================================================================================
//
// SpecialEffectProcess
//
//=================================================================================================

void SpecialEffectProcess::VRestoreStates()
{
    if (g_pApp && g_pApp->GetGameLogic())
    {
        g_pApp->GetGameLogic()->SetRunning(true);
    }
    if (g_pApp && g_pApp->GetHumanView())
    {
        g_pApp->GetHumanView()->SetPostponeRenderPresent(false);
        g_pApp->GetHumanView()->SetRendering(true);
    }
}

//=================================================================================================
//
// LevelUnrollProcess
//
//=================================================================================================

static const int UNROLL_TIME = 1500;
static const int UNROLL_RADIUS = 50;
static const int UNROLL_WIDTH = UNROLL_RADIUS * 2;
// Quanto foglio resta avvolto oltre il raggio: vicino al bordo destro il rotolo si consuma
static const int UNROLL_EDGE = (int)(M_PI * UNROLL_RADIUS) - UNROLL_RADIUS;

bool LevelUnrollProcess::s_bRunning = false;

LevelUnrollProcess::LevelUnrollProcess()
    :
    SpecialEffectProcess(),
    m_pPicture(NULL),
    m_CurrentTime(0)
{

}

LevelUnrollProcess::~LevelUnrollProcess()
{
    if (m_pPicture != NULL)
    {
        SDL_DestroyTexture(m_pPicture);
    }
    // Finito o interrotto a meta', il gioco deve ripartire: ci pensa la classe madre
    s_bRunning = false;
}

void LevelUnrollProcess::VRestoreStates()
{
    s_bRunning = false;
    SpecialEffectProcess::VRestoreStates();
}

// Disegna il gioco su un'immagine invece che sullo schermo
bool LevelUnrollProcess::TakePicture()
{
    SDL_Renderer* pRenderer = g_pApp->GetRenderer();
    const Point size = g_pApp->GetWindowSizeScaled();
    const Point scale = g_pApp->GetScale();
    m_pPicture = SDL_CreateTexture(pRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
        (int)(size.x * scale.x), (int)(size.y * scale.y));
    if (m_pPicture == NULL)
    {
        return false;
    }

    SDL_Texture* pOldTarget = SDL_GetRenderTarget(pRenderer);
    const bool bTaken = SDL_SetRenderTarget(pRenderer, m_pPicture) == 0;
    if (bTaken)
    {
        SDL_RenderSetScale(pRenderer, (float)scale.x, (float)scale.y);
        g_pApp->GetHumanView()->SetPostponeRenderPresent(true);
        g_pApp->GetHumanView()->VOnRender(0);
        SDL_SetRenderTarget(pRenderer, pOldTarget);
    }
    SDL_RenderSetScale(pRenderer, (float)scale.x, (float)scale.y);
    return bTaken;
}

void LevelUnrollProcess::VOnUpdate(uint32 msDiff)
{
    HumanView* pView = g_pApp->GetHumanView();
    if (m_pPicture == NULL)
    {
        // Aspetta che il gioco abbia fatto il primo passo: prima l'inquadratura non e' a posto
        pView->SetRendering(false);
        s_bRunning = true;
        if (g_pApp->GetGameLogic()->GetGameState() != GameState_IngameRunning ||
            g_pApp->GetGameLogic()->GetLevelTime() == 0)
        {
            return;
        }

        pView->SetRendering(true);
        if (!TakePicture())
        {
            LOG_WARNING("Cannot draw into a texture, the level starts at once");
            pView->StartLevelMusic();
            Succeed();
            return;
        }
        pView->SetRendering(false);
        g_pApp->GetGameLogic()->SetRunning(false);
        Util::PlaySimpleSound(SOUND_GAME_FLAG_WAVE);
    }
    else
    {
        // Un'immagine in ritardo non deve far saltare il rotolo
        m_CurrentTime += (std::min)((int)msDiff, 50);
    }

    if (m_CurrentTime >= UNROLL_TIME)
    {
        pView->StartLevelMusic();
        Succeed();
        return;
    }
    VRender(msDiff);
}

void LevelUnrollProcess::VRender(uint32 msDiff)
{
    SDL_Renderer* pRenderer = g_pApp->GetRenderer();
    const Point size = g_pApp->GetWindowSizeScaled();
    const Point scale = g_pApp->GetScale();
    const int height = (int)size.y;
    const int pictureHeight = (int)(size.y * scale.y);
    const int steps = (int)size.x - UNROLL_WIDTH;
    const int step = steps * m_CurrentTime / UNROLL_TIME;
    const int toEdge = steps - step;

    SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 255);
    SDL_RenderClear(pRenderer);

    // La parte gia' srotolata. Vicino al bordo la si vede anche dove il rotolo e' finito
    int first = 0;
    int shown = step;
    if (toEdge <= UNROLL_EDGE)
    {
        first = UNROLL_WIDTH - toEdge * UNROLL_WIDTH / UNROLL_EDGE;
        shown = step + UNROLL_WIDTH;
    }
    SDL_SetTextureColorMod(m_pPicture, 255, 255, 255);
    SDL_SetTextureBlendMode(m_pPicture, SDL_BLENDMODE_NONE);
    SDL_Rect source = { 0, 0, (int)(shown * scale.x), pictureHeight };
    SDL_Rect target = { 0, 0, shown, height };
    SDL_RenderCopy(pRenderer, m_pPicture, &source, &target);

    // Il rotolo: colonna per colonna il retro del foglio, scuro ai lati e chiaro in mezzo
    source.w = (std::max)(1, (int)scale.x);
    target.w = 1;
    for (int i = first; i < UNROLL_WIDTH; i++)
    {
        const int column = step + (int)(acos((double)(i - UNROLL_RADIUS) / UNROLL_RADIUS) * UNROLL_RADIUS);
        source.x = (int)(column * scale.x);
        target.x = step + i;
        if (column >= (int)size.x)
        {
            SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 255);
            SDL_RenderFillRect(pRenderer, &target);
            continue;
        }

        const int light = 16 + (int)(sin((double)i / UNROLL_WIDTH * M_PI) * 32.0);
        SDL_SetTextureBlendMode(m_pPicture, SDL_BLENDMODE_NONE);
        if (light < 32)
        {
            const Uint8 shade = (Uint8)(255 * (32 + light) / 64);
            SDL_SetTextureColorMod(m_pPicture, shade, shade, shade);
            SDL_RenderCopy(pRenderer, m_pPicture, &source, &target);
            continue;
        }

        // Nella parte chiara il colore sale di 16 e poi cresce fino a una volta e mezza
        const int more = light - 32;
        const Uint8 extra = (Uint8)(255 * more / 32);
        const Uint8 base = (Uint8)(16 + 16 * more / 32);
        SDL_SetTextureColorMod(m_pPicture, 255, 255, 255);
        SDL_RenderCopy(pRenderer, m_pPicture, &source, &target);
        SDL_SetTextureBlendMode(m_pPicture, SDL_BLENDMODE_ADD);
        SDL_SetTextureColorMod(m_pPicture, extra, extra, extra);
        SDL_RenderCopy(pRenderer, m_pPicture, &source, &target);
        SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_ADD);
        SDL_SetRenderDrawColor(pRenderer, base, base, base, 255);
        SDL_RenderFillRect(pRenderer, &target);
    }

    Util::RenderForcePresent(pRenderer);
}

//=================================================================================================
//
// DeathFadeInOutProcess
//
//=================================================================================================

DeathFadeInOutProcess::DeathFadeInOutProcess(Point epicenter, int fadeInDuration, int fadeOutDuration, int startDelay, int endDelay)
    :
    SpecialEffectProcess(),
    m_Epicenter(epicenter),
    m_FadeInDuration(fadeInDuration),
    m_FadeOutDuration(fadeOutDuration),
    m_StartDelay(startDelay),
    m_EndDelay(endDelay),
    m_DeathFadeState(DeathFadeState_Started),
    m_CurrentTime(0)
{
    m_Epicenter.Set(epicenter.x, epicenter.y);
}

DeathFadeInOutProcess::~DeathFadeInOutProcess()
{

}

void DeathFadeInOutProcess::VOnInit()
{
    Process::VOnInit();

    assert(g_pApp);
    assert(g_pApp->GetGameLogic());
    assert(g_pApp->GetHumanView());
    assert(g_pApp->GetHumanView()->GetCamera());

    // Porta il centro in coordinate dello schermo
    Point windowSize = g_pApp->GetWindowSizeScaled();
    shared_ptr<CameraNode> pCamera = g_pApp->GetHumanView()->GetCamera();
    Point cameraPos = pCamera->GetPosition();

    m_Epicenter.Set(m_Epicenter.x - cameraPos.x, m_Epicenter.y - cameraPos.y);

    // Applica l'ingrandimento
    Point scale = g_pApp->GetScale();
    m_Epicenter.Set(m_Epicenter.x / scale.x, m_Epicenter.y / scale.y);

    // Durante la dissolvenza il gioco si ferma
    g_pApp->GetGameLogic()->SetRunning(false);

    // E a disegnare ci pensiamo noi
    g_pApp->GetHumanView()->SetRendering(false);
    g_pApp->GetHumanView()->SetPostponeRenderPresent(true);

    // Velocita' della dissolvenza
    m_FadeInSpeed.x = (windowSize.x / (double)m_FadeInDuration) / 2.0;
    m_FadeInSpeed.y = (windowSize.y / (double)m_FadeInDuration) / 2.0;

    m_FadeOutSpeed.x = (windowSize.x / (double)m_FadeOutDuration) / 2.0;
    m_FadeOutSpeed.y = (windowSize.y / (double)m_FadeOutDuration) / 2.0;
}

void DeathFadeInOutProcess::VOnUpdate(uint32 msDiff)
{
    m_CurrentTime += msDiff;

    switch (m_DeathFadeState)
    {
        case DeathFadeState_Started:
        {
            if (m_CurrentTime >= m_StartDelay)
            {
                SoundInfo soundInfo(SOUND_GAME_DEATH_FADE_IN_SOUND);
                IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                    new EventData_Request_Play_Sound(soundInfo)));

                m_CurrentTime = 0;
                m_DeathFadeState = DeathFadeState_FadingIn;
            }
            break;
        }

        case DeathFadeState_FadingIn:
        {
            if (m_CurrentTime >= m_FadeInDuration)
            {
                SoundInfo soundInfo(SOUND_GAME_DEATH_FADE_OUT_SOUND);
                IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                    new EventData_Request_Play_Sound(soundInfo)));

                g_pApp->GetHumanView()->SetRendering(true);
                m_CurrentTime = 0;
                m_DeathFadeState = DeathFadeState_FadingOut;
            }
            break;
        }

        case DeathFadeState_FadingOut:
        {
            if (m_CurrentTime >= m_FadeOutDuration)
            {
                m_CurrentTime = 0;
                m_DeathFadeState = DeathFadeState_Ended;
            }
            break;
        }

        case DeathFadeState_Ended:
        {
            if (m_CurrentTime >= m_EndDelay)
            {
                Succeed();

                // Non dovrebbe stare qui: non sa che Claw e' morto...
                StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
                assert(pClaw != nullptr);

                IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Claw_Respawned(pClaw->GetGUID())));

                // Da qui mostra di nuovo il gioco: mostrare anche noi farebbe aspettare due giri di schermo
                return;
            }
            break;
        }
        default:
            LOG_ERROR("Unknown DeathFadeState: " + ToStr((int)m_DeathFadeState));
            break;
    }

    //LOG("State: " + ToStr((int)m_DeathFadeState));

    VRender(msDiff);
}

void DeathFadeInOutProcess::VRender(uint32 msDiff)
{
    SDL_Renderer* pRenderer = g_pApp->GetRenderer();

    Point windowSize = g_pApp->GetWindowSizeScaled();
    
    /*g_pApp->GetHumanView()->SetRendering(true);
    g_pApp->GetHumanView()->VOnRender(msDiff);
    g_pApp->GetHumanView()->SetRendering(false);*/

    // Disegna la dissolvenza secondo il punto in cui e'
    int referenceTime = 0;
    Point *fadeSpeed = &m_FadeInSpeed;
    if (m_DeathFadeState == DeathFadeState_FadingIn)
    {
        referenceTime = m_CurrentTime;
    }
    else if (m_DeathFadeState == DeathFadeState_FadingOut)
    {
        referenceTime = m_FadeOutDuration - m_CurrentTime;
        fadeSpeed = &m_FadeOutSpeed;
    }

    // Strisce nere: riempirle costa niente, crearne le immagini a ogni fotogramma dimezzava la velocita' sulla Vita
    SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 255);

    // Da sinistra a destra
    int currentWidth = (int)((double)referenceTime * fadeSpeed->x);
    //LOG("Current width: " + ToStr(currentWidth));
    SDL_Rect leftRect = { 0, 0, currentWidth, (int)windowSize.y };
    SDL_RenderFillRect(pRenderer, &leftRect);

    // Da destra a sinistra
    SDL_Rect rightRect = { (int)windowSize.x - currentWidth , 0, currentWidth, (int)windowSize.y };
    SDL_RenderFillRect(pRenderer, &rightRect);

    int currentHeight = (int)((double)referenceTime * fadeSpeed->y);
    // Dall'alto in basso
    SDL_Rect topRect = { 0, 0, (int)windowSize.x, currentHeight };
    SDL_RenderFillRect(pRenderer, &topRect);

    // Dal basso in alto
    SDL_Rect bottomRect = { 0, (int)windowSize.y - currentHeight, (int)windowSize.x, currentHeight };
    SDL_RenderFillRect(pRenderer, &bottomRect);

    Util::RenderForcePresent(pRenderer);
}

//=================================================================================================
//
// FadingLine - una riga dello schermo che appare o sparisce
//
//=================================================================================================

FadingLine::FadingLine(int length, Point fragmentSize, int fadeDelay, int fadeDuration, bool isFadingIn)
    :
    m_Length(length),
    m_FragmentSize(fragmentSize),
    m_FadeDelay(fadeDelay),
    m_FadeDuration(fadeDuration),
    m_bIsFadingIn(isFadingIn),
    m_CurrentTime(0),
    m_SingleFragmentFadeTime(0),
    m_bIsActive(false),
    m_bIsDone(false),
    m_FragmentCount(0)
{
    m_FragmentCount = (length / (int)fragmentSize.x) + 1;
    m_SingleFragmentFadeTime = fadeDuration / m_FragmentCount;
    m_pPrimeSearch.reset(new PrimeSearch(m_FragmentCount));

    for (int fragIdx = 0; fragIdx < m_FragmentCount; fragIdx++)
    {
        m_FadedFragments.push_back(!m_bIsFadingIn);
    }

    LOG("length: " + ToStr(m_Length) + ", fadeDelay: " + ToStr(m_FadeDelay) + 
        ", fadeDuration: " + ToStr(m_FadeDuration) + ", fragmentCount: " + ToStr(m_FragmentCount) + 
        ", isFadingIn: " + ToStr(m_bIsFadingIn));
}

FadingLine::~FadingLine()
{

}

void FadingLine::Update(uint32 msDiff)
{
    if (m_bIsDone)
    {
        return;
    }

    m_CurrentTime += msDiff;
    if (!m_bIsActive)
    {
        if (m_CurrentTime >= m_FadeDelay)
        {
            m_bIsActive = true;
            //m_CurrentTime = m_CurrentTime - m_FadeDelay;
            LOG("Activated");
            m_CurrentTime = 0;
        }
        else
        {
            return;
        }
    }

    if (m_CurrentTime >= m_SingleFragmentFadeTime)
    {
        // TODO: gestire il tempo che avanza
        //m_CurrentTime -= m_SingleFragmentFadeTime;
        m_CurrentTime = 0;
        int fadedElemIdx = m_pPrimeSearch->GetNext();
        if (fadedElemIdx == -1)
        {
            m_bIsDone = true;
            return;
        }

        m_FadedFragments[fadedElemIdx] = m_bIsFadingIn;
    }
}

// Riporta la linea all'inizio, da riempire o da svuotare
void FadingLine::Reset(int fadeDelay, bool isFadingIn)
{
    m_bIsActive = false;
    m_bIsDone = false;
    m_bIsFadingIn = isFadingIn;
    m_FadeDelay = fadeDelay;

    m_FadedFragments.clear();
    for (int fragIdx = 0; fragIdx < m_FragmentCount; fragIdx++)
    {
        m_FadedFragments.push_back(!m_bIsFadingIn);
    }

    m_pPrimeSearch.reset(new PrimeSearch(m_FragmentCount));
}

void FadingLine::Render(SDL_Renderer* pRenderer, SDL_Texture* pFragmentTexture, Point& lineOffset, bool asRow)
{
    assert(pRenderer != NULL);
    assert(pFragmentTexture != NULL);

    int fragIdx = 0;
    for (bool shouldRender : m_FadedFragments)
    {
        if (!shouldRender)
        {
            fragIdx++;
            //LOG("Should NOT render");
            continue;
        }
        else
        {
            //LOG("Should render")
        }

        SDL_Rect renderRect;
        renderRect.w = (int)m_FragmentSize.x;
        renderRect.y = (int)m_FragmentSize.y;
        if (asRow)
        {
            renderRect.x = (int)lineOffset.x + fragIdx * (int)m_FragmentSize.x;
            renderRect.y = (int)lineOffset.y;
        }
        else
        {
            renderRect.x = (int)lineOffset.x;
            renderRect.y = (int)lineOffset.y + fragIdx * (int)m_FragmentSize.y;
        }

        SDL_RenderCopy(pRenderer, pFragmentTexture, NULL, &renderRect);

        fragIdx++;
    }
}

//=================================================================================================
//
// TeleportFadeInOutProcess
//
//=================================================================================================

TeleportFadeInOutProcess::TeleportFadeInOutProcess(int fadeInDuration, int fadeOutDuration)
    :
    SpecialEffectProcess(),
    m_FadeInDuration(fadeInDuration),
    m_FadeOutDuration(fadeOutDuration),
    m_TeleportState(TeleportState_FadingIn),
    m_CurrentTime(0)
{
}

TeleportFadeInOutProcess::~TeleportFadeInOutProcess()
{

}

void TeleportFadeInOutProcess::VOnInit()
{
    SpecialEffectProcess::VOnInit();

    assert(g_pApp);
    assert(g_pApp->GetGameLogic());
    assert(g_pApp->GetHumanView());
    assert(g_pApp->GetHumanView()->GetCamera());

    // Durante la dissolvenza il gioco si ferma
    g_pApp->GetGameLogic()->SetRunning(false);
    g_pApp->GetHumanView()->SetPostponeRenderPresent(true);
    g_pApp->GetHumanView()->SetRendering(false);

    Point windowSize = g_pApp->GetWindowSizeScaled();

    // Velocita' della dissolvenza
    m_FadeInSpeed.x = (windowSize.x / (double)m_FadeInDuration) / 2.0;
    m_FadeInSpeed.y = (windowSize.y / (double)m_FadeInDuration) / 2.0;

    m_FadeOutSpeed.x = (windowSize.x / (double)m_FadeOutDuration) / 2.0;
    m_FadeOutSpeed.y = (windowSize.y / (double)m_FadeOutDuration) / 2.0;

    /*m_FragmentSize.Set(8, 8);

    m_pFadingTexture = Util::CreateSDLTextureRect(
        (int)m_FragmentSize.x, (int)m_FragmentSize.y, COLOR_BLACK, g_pApp->GetRenderer());
    assert(m_pFadingTexture != NULL);
    if (m_pFadingTexture == NULL)
    {
        LOG_ERROR("Could not create fading texture for TeleportFadeInOutProcess");
       Fail();
    }

    int numLines = (int)(windowSize.y / m_FragmentSize.y);
    int msPerLine = (m_FadeInDuration / numLines) + 1;
    for (int lineIdx = 0; lineIdx < numLines; lineIdx++)
    {
        int fadeDelay = (m_FadeInDuration - (lineIdx * msPerLine)) / 2;
        LOG("FadeDelay: " + ToStr(fadeDelay));
        shared_ptr<FadingLine> pLine(new FadingLine((int)windowSize.x, m_FragmentSize, fadeDelay, msPerLine, true));
        m_Lines.push_back(pLine);
    }*/
}

void TeleportFadeInOutProcess::VOnUpdate(uint32 msDiff)
{
    m_CurrentTime += msDiff;

    switch (m_TeleportState)
    {
        case TeleportState_FadingIn:
            /*for (shared_ptr<FadingLine> pLine : m_Lines)
            {
                pLine->Update(msDiff);
            }*/

            if (m_CurrentTime >= m_FadeInDuration)
            {
                m_CurrentTime = 0;
                m_TeleportState = TeleportState_FadingOut;
                g_pApp->GetHumanView()->SetRendering(true);

                /*for (shared_ptr<FadingLine> pLine : m_Lines)
                {
                    pLine->Reset(false);
                }*/

                //Succeed();
            }
            break;

        case TeleportState_FadingOut:
            if (m_CurrentTime >= m_FadeOutDuration)
            {
                Succeed();
                return;     // Come sopra: qui mostra di nuovo il gioco
            }
            break;

        default:
            LOG_ERROR("Unknown TeleportState: " + ToStr((int)m_TeleportState));
            break;
    }

    VRender(msDiff);
}

void TeleportFadeInOutProcess::VRender(uint32 msDiff)
{
    SDL_Renderer* pRenderer = g_pApp->GetRenderer();

    Point windowSize = g_pApp->GetWindowSizeScaled();

    // Disegna la dissolvenza secondo il punto in cui e'
    int referenceTime = 0;
    Point *fadeSpeed = &m_FadeInSpeed;
    if (m_TeleportState == TeleportState_FadingIn)
    {
        referenceTime = m_CurrentTime;
    }
    else if (m_TeleportState == TeleportState_FadingOut)
    {
        referenceTime = m_FadeOutDuration - m_CurrentTime;
        fadeSpeed = &m_FadeOutSpeed;
    }

    referenceTime = max(0, referenceTime);

    // Strisce nere: riempirle costa niente, crearne le immagini a ogni fotogramma dimezzava la velocita' sulla Vita
    SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 255);

    // Da sinistra a destra
    int currentWidth = (int)((double)referenceTime * fadeSpeed->x);
    //LOG("Current width: " + ToStr(currentWidth));
    SDL_Rect leftRect = { 0, 0, currentWidth, (int)windowSize.y };
    SDL_RenderFillRect(pRenderer, &leftRect);

    // Da destra a sinistra
    SDL_Rect rightRect = { (int)windowSize.x - currentWidth, 0, currentWidth, (int)windowSize.y };
    SDL_RenderFillRect(pRenderer, &rightRect);

    Util::RenderForcePresent(pRenderer);
}
