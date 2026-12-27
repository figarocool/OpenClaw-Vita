#include "BossStagerTriggerComponent.h"
#include "../ControllableComponent.h"
#include "../FollowableComponent.h"
#include "../PositionComponent.h"
#include "../PhysicsComponent.h"
#include "../EnemyAI/EnemyAIStateComponent.h"

#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"
#include "../../../UserInterface/HumanView.h"
#include "../../../Audio/Audio.h"

#include "../../../Events/EventMgr.h"
#include "../../../Events/Events.h"

//=====================================================================================================================
//
// BossStagerTriggerComponent
//
//=====================================================================================================================

const char* BossStagerTriggerComponent::g_Name = "BossStagerTriggerComponent";

// Tempi in millesimi e velocita' al secondo
static const int CAMERA_TO_BOSS_TIME = 950;
static const int CAMERA_TO_CLAW_TIME = 850;
static const int DIALOG_EXTRA_TIME = 100;
static const int POPUP_WAIT_TIME = 200;
static const int POPUP_STILL_TIME = 1500;
// Gli spostamenti sono sempre di punti interi
static const uint32 CAMERA_SPEED = 500;
static const uint32 POPUP_DOWN_SPEED = 200;
static const uint32 POPUP_RIGHT_SPEED = 600;

// I valori veri arrivano dal file dell'attore
BossStagerTriggerComponent::BossStagerTriggerComponent() 
:
    m_pPopupTitleActor(NULL),
    m_bActivated(false),
    m_bBossAlreadyMet(false),
    m_Delay(0),
    m_CurrentDelay(0),
    m_State(BossStagerState_None),
    m_ActorWhoEnteredId(INVALID_ACTOR_ID),
    m_pOverlappingActor(NULL)
{ 
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BossStagerTriggerComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &BossStagerTriggerComponent::ClawRespawnedDelegate), EventData_Claw_Respawned::sk_EventType);

    if (g_pApp->GetDebugOptions()->bSkipBossFightIntro)
    {
        m_State = BossStagerState_Done;
    }
}

BossStagerTriggerComponent::~BossStagerTriggerComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BossStagerTriggerComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &BossStagerTriggerComponent::ClawRespawnedDelegate), EventData_Claw_Respawned::sk_EventType);
}

// Legge dialoghi, titolo e suoni dell'incontro col capo
bool BossStagerTriggerComponent::VInit(TiXmlElement* pData)
{
    assert(pData);

    DO_AND_CHECK(ParseValueFromXmlElem(&m_ClawDialogSound, pData->FirstChildElement("ClawDialogSound")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_BossDialogSound, pData->FirstChildElement("BossDialogSound")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_PopupTitleImageSet, pData->FirstChildElement("PopupTitleImageSet")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_PopupTitleSound, pData->FirstChildElement("PopupTitleSound")));

    m_pCamera = g_pApp->GetHumanView()->GetCamera();
    assert(m_pCamera != nullptr);

    return true;
}

// Si mette in ascolto della zona
void BossStagerTriggerComponent::VPostInit()
{
    shared_ptr<TriggerComponent> pTriggerComponent =
        MakeStrongPtr(m_pOwner->GetComponent<TriggerComponent>(TriggerComponent::g_Name));
    assert(pTriggerComponent);

    pTriggerComponent->AddObserver(this);
}

TiXmlElement* BossStagerTriggerComponent::VGenerateXml()
{
    // TODO: da scrivere
    return NULL;
}

// L'inquadratura va sul boss e torna su Claw. Se e' troppo lontana ci salta subito
void BossStagerTriggerComponent::MoveCamera(uint32 msDiff)
{
    Point target(0, 0);
    Actor* pBoss = BaseBossAIStateComponennt::GetCurrentBoss();
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    if (m_bLookAtBoss && pBoss && pClaw)
    {
        target = pBoss->GetPositionComponent()->GetPosition() - pClaw->GetPositionComponent()->GetPosition();
    }

    Point offset(m_pCamera->GetCameraOffsetX(), m_pCamera->GetCameraOffsetY());
    const double distanceX = target.x - offset.x;
    const double distanceY = target.y - offset.y;
    if (fabs(distanceX) > 500 || fabs(distanceY) > 500)
    {
        offset = target;
    }
    else
    {
        const double step = CAMERA_SPEED * msDiff / 1000;
        offset.x += (std::max)(-step, (std::min)(step, distanceX));
        offset.y += (std::max)(-step, (std::min)(step, distanceY));
    }
    m_pCamera->SetCameraOffset(offset.x, offset.y);
}

// Durante il dialogo Claw resta dov'e', anche a mezz'aria
void BossStagerTriggerComponent::HoldClaw(bool bHold)
{
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    PhysicsComponent* pPhysics = pClaw ? pClaw->GetRawComponent<PhysicsComponent>() : NULL;
    if (!pPhysics)
    {
        return;
    }
    if (bHold)
    {
        pPhysics->SetGravityScale(0);
        pPhysics->SetVelocity(Point(0, 0));
    }
    else
    {
        pPhysics->RestoreGravityScale();
    }
}

// Una frase del dialogo, col fumetto sopra chi parla
void BossStagerTriggerComponent::PlayDialog(Actor* pSpeaker, const std::string& sound, bool bEnemy)
{
    const int duration = Util::GetSoundDurationMs(sound);
    m_CurrentDelay = duration + DIALOG_EXTRA_TIME;
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(SoundInfo(sound))));

    FollowableComponent* pBubble = pSpeaker ? pSpeaker->GetRawComponent<FollowableComponent>() : NULL;
    if (pBubble && duration > 0)
    {
        pBubble->Activate(duration);
        if (bEnemy)
        {
            pBubble->SetSpeakingEnemy();
        }
    }
}

void BossStagerTriggerComponent::VUpdate(uint32 msDiff)
{
    if (m_bStartFight)
    {
        m_bStartFight = false;
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Boss_Fight_Started(m_ActorWhoEnteredId, INVALID_ACTOR_ID)));
    }

    if (!m_bActivated || (m_State == BossStagerState_Done))
    {
        return;
    }

    MoveCamera(msDiff);
    HoldClaw(true);
    m_CurrentDelay -= msDiff;

    if (m_State == BossStagerState_None)
    {
        m_bLookAtBoss = true;
        m_CurrentDelay = CAMERA_TO_BOSS_TIME;
        m_State = BossStagerState_MovingToBoss;
    }
    else if (m_State == BossStagerState_MovingToBoss && m_CurrentDelay <= 0)
    {
        PlayDialog(BaseBossAIStateComponennt::GetCurrentBoss(), m_BossDialogSound, true);
        m_State = BossStagerState_PlayingBossDialogSound;
    }
    else if (m_State == BossStagerState_PlayingBossDialogSound && m_CurrentDelay <= 0)
    {
        m_bLookAtBoss = false;
        m_CurrentDelay = CAMERA_TO_CLAW_TIME;
        m_State = BossStagerState_MovingToClaw;
    }
    else if (m_State == BossStagerState_MovingToClaw && m_CurrentDelay <= 0)
    {
        PlayDialog(g_pApp->GetGameLogic()->GetClawActor().get(), m_ClawDialogSound, false);
        m_State = BossStagerState_PlayingClawDialogSound;
    }
    else if (m_State == BossStagerState_PlayingClawDialogSound && m_CurrentDelay <= 0)
    {
        m_CurrentDelay = POPUP_WAIT_TIME;
        m_State = BossStagerState_WaitingPopup;
    }
    else if (m_State == BossStagerState_WaitingPopup && m_CurrentDelay <= 0)
    {
        m_PopupPosition.Set(g_pApp->GetWindowSizeScaled().x / 2, -220);
        AnimationDef dummy;
        StrongActorPtr pPopup = ActorTemplates::CreateActor_StaticImage(
            ActorPrototype_StaticImage,
            m_pCamera->GetPosition() + m_PopupPosition,
            m_PopupTitleImageSet,
            dummy);
        assert(pPopup != nullptr);
        m_pPopupTitleActor = pPopup.get();

        SoundInfo sound("/GAME/SOUNDS/SDPT1.WAV");
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(sound)));
        m_State = BossStagerState_MovingPopupDown;
    }
    else if (m_State == BossStagerState_MovingPopupDown)
    {
        // Scende fino a un terzo dello schermo e lo fa tremare
        const double destination = g_pApp->GetWindowSizeScaled().y / 3;
        m_PopupPosition.y += POPUP_DOWN_SPEED * msDiff / 1000;
        if (m_PopupPosition.y >= destination)
        {
            m_PopupPosition.y = destination;
            m_pCamera->Shake(750);
            SoundInfo thud("/GAME/SOUNDS/SDPT2.WAV");
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(thud)));
            SoundInfo defeat(m_PopupTitleSound);
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(defeat)));
            m_CurrentDelay = POPUP_STILL_TIME;
            m_State = BossStagerState_PopupStill;
        }
    }
    else if (m_State == BossStagerState_PopupStill && m_CurrentDelay <= 0)
    {
        m_State = BossStagerState_MovingPopupRight;
    }
    else if (m_State == BossStagerState_MovingPopupRight)
    {
        m_PopupPosition.x += POPUP_RIGHT_SPEED * msDiff / 1000;
        if (m_PopupPosition.x >= g_pApp->GetWindowSizeScaled().x * 1.5)
        {
            IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pPopupTitleActor->GetGUID())));
            m_pPopupTitleActor = NULL;
            m_pCamera->SetCameraOffset(0, 0);
            HoldClaw(false);
            m_State = BossStagerState_Done;
        }
    }

    if (m_pPopupTitleActor)
    {
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(
            m_pPopupTitleActor->GetGUID(), m_pCamera->GetPosition() + m_PopupPosition)));
    }

    if (m_State == BossStagerState_Done)
    {
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Boss_Fight_Started(m_ActorWhoEnteredId, INVALID_ACTOR_ID)));
    }
}

void BossStagerTriggerComponent::VOnActorEnteredTrigger(Actor* pActorWhoPickedThis, FixtureType triggerType)
{
    // L'entrata del boss e' gia' cominciata
    if (m_bActivated)
    {
        return;
    }
    
    g_pApp->GetAudio()->StopAllSounds();

    shared_ptr<ClawControllableComponent> pClaw =
        MakeStrongPtr(pActorWhoPickedThis->GetComponent<ClawControllableComponent>(ClawControllableComponent::g_Name));
    assert(pClaw != nullptr);

    m_ActorWhoEnteredId = pActorWhoPickedThis->GetGUID();

    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Entered_Boss_Area(m_ActorWhoEnteredId, INVALID_ACTOR_ID)));

    // Contro questo boss si e' gia' perso almeno una volta
    if (m_State == BossStagerState_Done)
    {
        m_bStartFight = true;
    }

    m_bActivated = true;
    m_bBossAlreadyMet = true;

    m_pOverlappingActor = pActorWhoPickedThis;
}

// Claw si e' allontanato
void BossStagerTriggerComponent::VOnActorLeftTrigger(Actor* pActorWhoLeft, FixtureType triggerType)
{
    shared_ptr<ClawControllableComponent> pClaw =
        MakeStrongPtr(pActorWhoLeft->GetComponent<ClawControllableComponent>(ClawControllableComponent::g_Name));
    if (pClaw != nullptr)
    {
        m_pOverlappingActor = NULL;
    }
}

// Se ha vinto Claw non serve piu'. Altrimenti si prepara a ricominciare
void BossStagerTriggerComponent::BossFightEndedDelegate(IEventDataPtr pEvent)
{
    shared_ptr<EventData_Boss_Fight_Ended> pCastEventData =
        static_pointer_cast<EventData_Boss_Fight_Ended>(pEvent);

    if (!pCastEventData->GetIsBossDead())
    {
        m_bActivated = false;
        m_State = BossStagerState_Done;
    }
    else
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pOwner->GetGUID())));
    }
}

// I contatti non si possono azzerare facilmente: si fa ripartire tutto il controllo
void BossStagerTriggerComponent::ClawRespawnedDelegate(IEventDataPtr pEvent)
{
    shared_ptr<EventData_Claw_Respawned> pCastEventData =
        static_pointer_cast<EventData_Claw_Respawned>(pEvent);

    if (m_State == BossStagerState_Done && m_bBossAlreadyMet)
    {
        // Controlla che sia Claw
        StrongActorPtr pClawActor = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(pCastEventData->GetActorId()));
        assert(pClawActor != nullptr);

        shared_ptr<ClawControllableComponent> pClaw =
            MakeStrongPtr(pClawActor->GetComponent<ClawControllableComponent>(ClawControllableComponent::g_Name));
        assert(pClaw != nullptr && "Not Claw ?!");

        VOnActorEnteredTrigger(pClawActor.get(), FixtureType_Trigger);
    }
}
