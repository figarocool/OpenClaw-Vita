#include "MarrowEncounter.h"
#include "../EnemyAIComponent.h"
#include "../EnemyBrain.h"
#include "../../ControllerComponents/HealthComponent.h"
#include "../../../Actor.h"
#include "../../AnimationComponent.h"
#include "../../PhysicsComponent.h"
#include "../../PositionComponent.h"
#include "../../RenderComponent.h"

#include "../../../../GameApp/BaseGameLogic.h"
#include "../../../../GameApp/BaseGameApp.h"
#include "../../../../Physics/ClawPhysics.h"
#include "../../ControllableComponent.h"
#include "../../RenderComponent.h"
#include "../../FollowableComponent.h"
#include "../../EncounterUtil.h"

#include "../../../../Events/EventMgr.h"
#include "../../../../Events/Events.h"

const char* MarrowAIStateComponent::g_Name = "MarrowAIStateComponent";
const char* MarrowParrotAIStateComponent::g_Name = "MarrowParrotAIStateComponent";
const char* MarrowFloorComponent::g_Name = "MarrowFloorComponent";

//=====================================================================================================================
// MarrowAIStateComponent
//=====================================================================================================================

MarrowAIStateComponent::MarrowAIStateComponent()
    :
    BaseBossAIStateComponennt("MarrowAIStateComponent")
{

}

MarrowAIStateComponent::~MarrowAIStateComponent()
{

}

// Legge i dati di Marrow
bool MarrowAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    if (!BaseBossAIStateComponennt::VDelegateInit(pData))
    {
        return false;
    }

    return true;
}

// Segue la sua animazione
void MarrowAIStateComponent::VPostInit()
{
    BaseBossAIStateComponennt::VPostInit();

    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    m_pAnimationComponent->AddObserver(this);
}

void MarrowAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
}

void MarrowAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
}

// Per ora non fa niente: Marrow lo muove EnemyBrain
void MarrowAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive)
    {
        return;
    }
}

bool MarrowAIStateComponent::VCanEnter()
{
    return m_bBossFightStarted == false;
}

// Per ora non fa niente
void MarrowAIStateComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    if (!m_IsActive)
    {
        return;
    }
}

// Per ora non fa niente
void MarrowAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (!m_IsActive)
    {
        return;
    }
}

void MarrowAIStateComponent::VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId)
{
    BaseBossAIStateComponennt::VOnHealthChanged(oldHealth, newHealth, damageType, impactPoint, sourceActorId);
}

void MarrowAIStateComponent::OnCanActivateFloor()
{

}

void MarrowAIStateComponent::VOnBossFightStarted()
{
    BaseBossAIStateComponennt::VOnBossFightStarted();

    // Per aggiornare i contatti dopo la morte di Claw
    g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());

    m_pOwner->GetRawComponent<EnemyAIComponent>(true)->EnterBestState(true);
}

void MarrowAIStateComponent::VOnBossFightEnded(bool isBossDead)
{
    BaseBossAIStateComponennt::VOnBossFightEnded(isBossDead);

    if (isBossDead)
    {
        SoundInfo soundInfo(SOUND_GAME_AMULET_RISE);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));

        StrongActorPtr pGem = ActorTemplates::CreateActor(
            ActorPrototype_Level10_BossGem,
            m_pOwner->GetPositionComponent()->GetPosition());

        Point gemForce(3.5, -7);
        g_pApp->GetGameLogic()->VGetGamePhysics()->VApplyLinearImpulse(pGem->GetGUID(), gemForce);
    }
    else
    {
        // Per aggiornare i contatti dopo la morte di Claw
        g_pApp->GetGameLogic()->VGetGamePhysics()->VDeactivate(m_pOwner->GetGUID());
    }
}

void MarrowAIStateComponent::OnQuarterHealthGone()
{

}

//=====================================================================================================================
// MarrowParrotAIStateComponent
//=====================================================================================================================

static const double PARROT_SPEED = 300.0;
static const double PARROT_DIVE_SPEED = 800.0;
static const int ARENA_CENTER = 40808;

MarrowParrotAIStateComponent::MarrowParrotAIStateComponent()
    :
    BaseEnemyAIStateComponent("MarrowParrotAIStateComponent"),
    m_Gravity(0.0), m_State(ParrotState_Idle), m_StateTime(0), m_VoiceTime(0), m_Hits(0),
    m_bFighting(false), m_bFloorOpen(false), m_bHasHitClaw(false), m_pMarrow(NULL), m_pRender(NULL)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &MarrowParrotAIStateComponent::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &MarrowParrotAIStateComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

MarrowParrotAIStateComponent::~MarrowParrotAIStateComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &MarrowParrotAIStateComponent::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &MarrowParrotAIStateComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

bool MarrowParrotAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    DO_AND_CHECK(SetPointIfDefined(&m_Min, pData->FirstChildElement("MinPosition"), "x", "y"));
    DO_AND_CHECK(SetPointIfDefined(&m_Max, pData->FirstChildElement("MaxPosition"), "x", "y"));
    return true;
}

void MarrowParrotAIStateComponent::VPostInit()
{
    BaseEnemyAIStateComponent::VPostInit();

    m_pRender = m_pOwner->GetRawComponent<ActorRenderComponent>(true);
    m_pOwner->GetRawComponent<HealthComponent>(true)->AddObserver(this);
    m_Perch = m_Position = m_pPositionComponent->GetPosition();
    SitOnPerch();
    // E' in volo fin dall'inizio, col pavimento aperto: si posa e lo chiude solo dopo tre colpi
    FlyAbout();
    m_bFloorOpen = true;
}

void MarrowParrotAIStateComponent::BossFightStartedDelegate(IEventDataPtr pEvent)
{
    m_bFighting = true;
}

void MarrowParrotAIStateComponent::BossFightEndedDelegate(IEventDataPtr pEvent)
{
    m_bFighting = false;
    if (!static_pointer_cast<EventData_Boss_Fight_Ended>(pEvent)->GetIsBossDead())
    {
        // Claw e' morto: si ricomincia, ma stavolta il pappagallo e' gia' in volo
        SitOnPerch();
        FlyAbout();
        m_bFloorOpen = true;
    }
    m_pMarrow = NULL;
}

void MarrowParrotAIStateComponent::Sound(const char* pName)
{
    Util::PlaySimpleSound(std::string("/LEVEL10/SOUNDS/PARROT/") + pName + ".WAV");
}

void MarrowParrotAIStateComponent::Look(bool bRight)
{
    m_pRender->SetMirrored(bRight);
}

// Cambia quello che sta facendo, con la sua animazione
void MarrowParrotAIStateComponent::SetState(ParrotState state, const char* pAnimation)
{
    m_State = state;
    m_StateTime = 0;
    m_Gravity = 0;
    m_pAnimationComponent->SetAnimation(pAnimation);
    m_pAnimationComponent->ResetAnimation();
}

// Vola verso un punto alla velocita' data
void MarrowParrotAIStateComponent::MoveAt(const Point& target, double speed)
{
    double dx = target.x - m_Position.x;
    double dy = target.y - m_Position.y;
    double distance = max(1.0, sqrt(dx * dx + dy * dy));
    m_Speed = Point(dx / distance * speed, dy / distance * speed);
    m_Target = target;
}

// Vola ad arco fino al punto dato
void MarrowParrotAIStateComponent::Throw(const Point& target, double gravity)
{
    double dx = target.x - m_Position.x;
    double dy = target.y - m_Position.y;
    double time = max(0.05, sqrt(2.0 * sqrt(dx * dx + dy * dy) / gravity));
    m_Speed = Point(dx / time, dy / time - gravity * time / 2.0);
    m_Gravity = gravity;
    m_Target = target;
}

bool MarrowParrotAIStateComponent::HasPassed(double x) const
{
    return m_Speed.x > 0 ? m_Position.x >= x : m_Position.x <= x;
}

// Torna sul trespolo, in attesa
void MarrowParrotAIStateComponent::SitOnPerch()
{
    m_Hits = 0;
    m_bFloorOpen = false;
    m_Position = m_Perch;
    m_Speed = Point(0, 0);
    Look(false);
    SetState(ParrotState_Idle, "idle");
}

// Vola da Marrow che l'ha chiamato
void MarrowParrotAIStateComponent::FlyToMarrow()
{
    StrongActorPtr pMarrow = g_pApp->GetGameLogic()->FindActorByName("Level10_Marrow", true);
    Point position = pMarrow->GetPositionComponent()->GetPosition();
    SetState(ParrotState_FlyToMarrow, "fly");
    MoveAt(Point(position.x + m_pMarrow->GetCallOffset(), position.y - 97), PARROT_SPEED);
    Look(m_Speed.x > 0);
}

// Lo porta dalla parte dove Claw non c'e'
void MarrowParrotAIStateComponent::CarryMarrow()
{
    Point marrow = g_pApp->GetGameLogic()->FindActorByName("Level10_Marrow", true)->GetPositionComponent()->GetPosition();
    double clawX = g_pApp->GetGameLogic()->GetClawActor()->GetPositionComponent()->GetX();
    m_MarrowDelta = Point(marrow.x - m_Position.x, marrow.y - m_Position.y);
    SetState(ParrotState_CarryMarrow, "fly");
    Throw(Point(clawX < ARENA_CENTER ? 41063 : 40553, marrow.y - 110), 200);
    Look(m_Speed.x > 0);
    m_bFloorOpen = true;
    m_pMarrow->PickUp();
}

// Prima sale in alto, poi va avanti e indietro
void MarrowParrotAIStateComponent::FlyAbout()
{
    SetState(ParrotState_FlyAbout, "fly");
    if (m_Position.y > m_Min.y)
    {
        m_Speed = Point(0, -PARROT_SPEED);
    }
    else
    {
        m_Speed = Point(m_Position.x <= ARENA_CENTER ? PARROT_SPEED : -PARROT_SPEED, 0);
        Look(m_Speed.x > 0);
    }
}

// Il pappagallo scende in picchiata verso Claw
void MarrowParrotAIStateComponent::Dive()
{
    if (!m_bFighting)
    {
        return;
    }
    Point claw = g_pApp->GetGameLogic()->GetClawActor()->GetPositionComponent()->GetPosition();
    SetState(ParrotState_Dive, "fly");
    MoveAt(Point(claw.x <= ARENA_CENTER ? m_Max.x - 200 : m_Min.x + 200, claw.y - Util::GetRandomNumber(0, 30)), PARROT_DIVE_SPEED);
}

// Colpisce Claw passandogli addosso
void MarrowParrotAIStateComponent::Strike()
{
    Point claw = g_pApp->GetGameLogic()->GetClawActor()->GetPositionComponent()->GetPosition();
    SetState(ParrotState_Strike, "strike1");
    MoveAt(Point(claw.x, m_Target.y), PARROT_DIVE_SPEED);
    Look(m_Speed.x > 0);
    m_bHasHitClaw = false;
    Sound("PARROTSWOOP");
}

void MarrowParrotAIStateComponent::FlyToIdle()
{
    SetState(ParrotState_FlyToIdle, "fly");
    Throw(m_Perch, 1000);
    Look(m_Speed.x > 0);
}

void MarrowParrotAIStateComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    // Mentre porta Marrow, o e' gia' stato colpito, non sente niente
    if (m_State == ParrotState_FlyToMarrow || m_State == ParrotState_CarryMarrow || m_State == ParrotState_Hit ||
        m_State == ParrotState_FlyToIdle)
    {
        return;
    }
    ActorTemplates::CreateEnemyHitBurst(m_pOwner.get(), impactPoint.y);
    m_Hits++;
    m_Speed = Point(0, 0);
    SetState(ParrotState_Hit, "hit");
    Sound("PARROTHIT");
}

void MarrowParrotAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive)
    {
        return;
    }
    msDiff = std::min(msDiff, (uint32)100);
    m_StateTime += msDiff;
    m_VoiceTime += msDiff;

    double seconds = msDiff / 1000.0;
    m_Position.x += m_Speed.x * seconds;
    m_Position.y += m_Speed.y * seconds + m_Gravity * seconds * seconds / 2.0;
    m_Speed.y += m_Gravity * seconds;
    if (m_State != ParrotState_CarryMarrow && m_State != ParrotState_FlyToMarrow)
    {
        m_Position.x = max(m_Min.x, std::min(m_Max.x, m_Position.x));
        m_Position.y = max(m_Min.y, std::min(m_Max.y, m_Position.y));
    }
    const bool bAtSide = m_Position.x <= m_Min.x || m_Position.x >= m_Max.x;
    const double clawX = g_pApp->GetGameLogic()->GetClawActor() ?
        g_pApp->GetGameLogic()->GetClawActor()->GetPositionComponent()->GetX() : 0.0;

    if (m_pMarrow == NULL && m_bFighting)
    {
        StrongActorPtr pMarrow = g_pApp->GetGameLogic()->FindActorByName("Level10_Marrow", false);
        m_pMarrow = pMarrow ? pMarrow->GetRawComponent<EnemyAIComponent>(true)->GetBrain() : NULL;
    }

    switch (m_State)
    {
        case ParrotState_Idle:
            if (m_pMarrow != NULL && m_bFighting && m_pMarrow->IsCallingParrot())
            {
                FlyToMarrow();
            }
            break;

        case ParrotState_FlyToMarrow:
            if (m_pMarrow == NULL || !m_bFighting || !m_pMarrow->IsCallingParrot()) { FlyAbout(); }
            else if (HasPassed(m_Target.x)) { CarryMarrow(); }
            break;

        case ParrotState_CarryMarrow:
            if (m_pMarrow != NULL && m_bFighting)
            {
                m_pMarrow->CarryTo(Point(m_Position.x + m_MarrowDelta.x, m_Position.y + m_MarrowDelta.y));
            }
            if (HasPassed(m_Target.x))
            {
                if (m_pMarrow != NULL && m_bFighting) { m_pMarrow->PutDown(); }
                FlyAbout();
            }
            break;

        case ParrotState_FlyAbout:
            if (m_bFighting && m_VoiceTime >= 15000 && Util::GetRandomNumber(0, 99) < 1)
            {
                m_VoiceTime = 0;
                Sound(Util::GetRandomNumber(0, 1) == 0 ? "POLLY2" : "POLLY3");
            }
            if (m_Speed.y < 0)
            {
                if (m_Position.y <= m_Min.y) { FlyAbout(); }
            }
            else if (bAtSide)
            {
                const bool bLeft = m_Position.x <= m_Min.x;
                m_Speed = Point(bLeft ? PARROT_SPEED : -PARROT_SPEED, 0);
                m_Position.x += bLeft ? 0.5 : -0.5;
                Look(bLeft);
                // Scende solo se Claw sta dall'altra parte
                if ((bLeft ? clawX >= ARENA_CENTER : clawX <= ARENA_CENTER) && Util::GetRandomNumber(0, 99) < 75)
                {
                    Dive();
                }
            }
            break;

        case ParrotState_Dive:
            if (m_Position.y >= m_Target.y || m_Position.y >= m_Max.y || (bAtSide && m_StateTime > 100)) { Strike(); }
            break;

        case ParrotState_Strike:
        {
            Point claw = g_pApp->GetGameLogic()->GetClawActor()->GetPositionComponent()->GetPosition();
            if (!m_bHasHitClaw && fabs(claw.x - m_Position.x) < 40 && fabs(claw.y - m_Position.y) < 60)
            {
                m_bHasHitClaw = true;
                ActorTemplates::CreateAreaDamage(m_Position, Point(40, 40), 10, CollisionFlag_EnemyAIAttack, "Rectangle",
                    DamageType_MeleeAttack, m_Speed.x > 0 ? Direction_Right : Direction_Left, m_pOwner->GetGUID());
            }
            if (bAtSide) { FlyAbout(); }
            break;
        }

        case ParrotState_Hit:
            if (m_StateTime >= 300)
            {
                if (m_Hits >= 3) { FlyToIdle(); }
                else { FlyAbout(); }
            }
            break;

        case ParrotState_FlyToIdle:
            if (HasPassed(m_Target.x) || m_StateTime > 3000) { SitOnPerch(); }
            break;
    }

    m_pPositionComponent->SetPosition(m_Position);
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    pPhysics->VSetLinearSpeed(m_pOwner->GetGUID(), Point(0, 0));
    pPhysics->VSetPosition(m_pOwner->GetGUID(), m_Position);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(m_pOwner->GetGUID(), m_Position)));
}

//=====================================================================================================================
// MarrowFloorComponent
//=====================================================================================================================

MarrowFloorComponent::MarrowFloorComponent()
    :
    m_MinX(0), m_MaxX(0), m_Speed(300), m_bOpensRight(false), m_bOpen(false), m_bMoving(false)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &MarrowFloorComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

MarrowFloorComponent::~MarrowFloorComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &MarrowFloorComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

// Legge fin dove si apre il pavimento, la velocita' e il lato
bool MarrowFloorComponent::VInit(TiXmlElement* pData)
{
    DO_AND_CHECK(ParseValueFromXmlElem(&m_MinX, pData->FirstChildElement("MinX")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_MaxX, pData->FirstChildElement("MaxX")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_Speed, pData->FirstChildElement("Speed")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_bOpensRight, pData->FirstChildElement("OpensRight")));
    return true;
}

void MarrowFloorComponent::VPostInit()
{
    m_Start = m_pOwner->GetPositionComponent()->GetPosition();
}

// Claw e' morto: il pavimento torna subito chiuso
void MarrowFloorComponent::BossFightEndedDelegate(IEventDataPtr pEvent)
{
    if (!static_pointer_cast<EventData_Boss_Fight_Ended>(pEvent)->GetIsBossDead())
    {
        m_bOpen = m_bMoving = false;
        m_pOwner->GetPositionComponent()->SetPosition(m_Start);
        g_pApp->GetGameLogic()->VGetGamePhysics()->VSetPosition(m_pOwner->GetGUID(), m_Start);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(m_pOwner->GetGUID(), m_Start)));
    }
}

void MarrowFloorComponent::VUpdate(uint32 msDiff)
{
    StrongActorPtr pParrot = g_pApp->GetGameLogic()->FindActorByName("Level10_MarrowParrot", false);
    if (!pParrot)
    {
        return;
    }
    if (!m_bMoving)
    {
        if (!EncounterUtil::IsNearCamera(m_pOwner->GetPositionComponent()->GetPosition(), 2.0f) ||
            pParrot->GetRawComponent<MarrowParrotAIStateComponent>(true)->IsFloorOpen() == m_bOpen)
        {
            return;
        }
        m_bMoving = true;
        Util::PlaySimpleSound("/LEVEL10/SOUNDS/PEGSLIDE.WAV");
    }

    // Se e' chiuso si sta aprendo, e viceversa
    const bool bRight = m_bOpensRight != m_bOpen;
    Point position = m_pOwner->GetPositionComponent()->GetPosition();
    double step = std::min(m_Speed * msDiff / 1000.0, 16.0);
    position.x = bRight ? std::min(position.x + step, (double)m_MaxX) : max(position.x - step, (double)m_MinX);
    if (bRight ? position.x >= m_MaxX : position.x <= m_MinX)
    {
        m_bMoving = false;
        m_bOpen = !m_bOpen;
        if (!m_bOpen)
        {
            StrongActorPtr pMarrow = g_pApp->GetGameLogic()->FindActorByName("Level10_Marrow", false);
            EnemyBrain* pBrain = pMarrow ? pMarrow->GetRawComponent<EnemyAIComponent>(true)->GetBrain() : NULL;
            if (pBrain) { pBrain->RememberHealth(); }
        }
    }
    m_pOwner->GetPositionComponent()->SetPosition(position);
    g_pApp->GetGameLogic()->VGetGamePhysics()->VSetPosition(m_pOwner->GetGUID(), position);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(m_pOwner->GetGUID(), position)));
}
