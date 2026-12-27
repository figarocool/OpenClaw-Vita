#include "ControllableComponent.h"
#include "../../Events/Events.h"
#include "../../Events/EventMgr.h"
#include "AnimationComponent.h"
#include "PhysicsComponent.h"
#include "../../Physics/ClawPhysics.h"
#include "RenderComponent.h"
#include "../../Graphics2D/Image.h"
#include "PositionComponent.h"
#include "../ActorTemplates.h"
#include "ControllerComponents/AmmoComponent.h"
#include "ControllerComponents/PowerupComponent.h"
#include "ControllerComponents/HealthComponent.h"
#include "ControllerComponents/LifeComponent.h"
#include "FollowableComponent.h"
#include "LiftableComponent.h"
#include "DestroyableComponent.h"
#include "HazardComponents.h"
#include "EnemyAI/EnemyAIComponent.h"
#include "EnemyAI/EnemyBrain.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../Audio/Audio.h"
#include "EncounterUtil.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../UserInterface/HumanView.h"
#include "../../Scene/SceneNodes.h"

#include "../../Util/ClawLevelUtil.h"
#include "../../Network/Race.h"

const char* ControllableComponent::g_Name = "ControllableComponent";
const char* ClawControllableComponent::g_Name = "ClawControllableComponent";

// All'inizio nessuno lo comanda
ControllableComponent::ControllableComponent()
    :
    m_Active(false),
    m_DuckingTime(0),
    m_LookingUpTime(0),
    m_FrozenTime(0),
    m_bFrozen(false),
    m_MaxJumpHeight(0)
{ }

bool ControllableComponent::VInit(TiXmlElement* data)
{
    assert(data != NULL);

    if (TiXmlElement* isActiveElement = data->FirstChildElement("IsActive"))
    {
        m_Active = std::string(isActiveElement->GetText()) == "true";
    }
    else
    {
        m_Active = false;
    }

    return VInitDelegate(data);
}

// Si presenta alla fisica e, se attivo, prende i comandi
void ControllableComponent::VPostInit()
{
    shared_ptr<PhysicsComponent> pPhysicsComponent = m_pOwner->GetPhysicsComponent();
    if (pPhysicsComponent)
    {
        pPhysicsComponent->SetControllableComponent(this);
    }

    if (m_Active)
    {
        shared_ptr<EventData_Attach_Actor> pEvent(new EventData_Attach_Actor(m_pOwner->GetGUID()));
        IEventMgr::Get()->VTriggerEvent(pEvent);
    }
}

TiXmlElement* ControllableComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    //

    return baseElement;
}

//=====================================================================================================================

ClawControllableComponent::ClawControllableComponent()
{
    m_pClawAnimationComponent = NULL;
    m_pRenderComponent = NULL;
    m_State = ClawState_None;
    m_LastState = ClawState_None;
    m_Direction = Direction_Right;
    m_IdleTime = 0;
    // Dopo un colpo Claw non puo' essere ferito per un po'
    m_TakeDamageDuration = 850;
    m_TakeDamageTimeLeftMs = 0;
    m_KnockbackSpeed = 0.0;
    m_bIsInBossFight = false;
    m_bHugged = false;
    m_HugKeyPresses = 0;
    m_ThrowingTime = 0;
    m_bThrowButtonDown = false;
    m_bChargingThrow = false;
    m_ThrowCharge = 0;
    m_bTeeters = false;
    m_CarriedActorId = INVALID_ACTOR_ID;

    IEventMgr::Get()->VAddListener(MakeDelegate(this, &ClawControllableComponent::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &ClawControllableComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

ClawControllableComponent::~ClawControllableComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &ClawControllableComponent::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &ClawControllableComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

bool ClawControllableComponent::VInitDelegate(TiXmlElement* data)
{
    return true;
}

void ClawControllableComponent::VPostInit()
{
    ControllableComponent::VPostInit();

    m_pRenderComponent = MakeStrongPtr(m_pOwner->GetComponent<ActorRenderComponent>(ActorRenderComponent::g_Name)).get();
    m_pClawAnimationComponent = MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>(AnimationComponent::g_Name)).get();
    m_pPositionComponent = m_pOwner->GetPositionComponent().get();
    m_pAmmoComponent = MakeStrongPtr(m_pOwner->GetComponent<AmmoComponent>(AmmoComponent::g_Name)).get();
    m_pPowerupComponent = MakeStrongPtr(m_pOwner->GetComponent<PowerupComponent>(PowerupComponent::g_Name)).get();
    m_pHealthComponent = MakeStrongPtr(m_pOwner->GetComponent<HealthComponent>(HealthComponent::g_Name)).get();
    m_pExclamationMark = MakeStrongPtr(m_pOwner->GetComponent<FollowableComponent>()).get();
    assert(m_pClawAnimationComponent);
    assert(m_pRenderComponent);
    assert(m_pPositionComponent);
    assert(m_pAmmoComponent);
    assert(m_pPowerupComponent);
    assert(m_pHealthComponent);
    assert(m_pExclamationMark);
    m_pClawAnimationComponent->AddObserver(this);

    auto pHealthComponent = MakeStrongPtr(m_pOwner->GetComponent<HealthComponent>(HealthComponent::g_Name));
    pHealthComponent->AddObserver(this);

    m_pPhysicsComponent = m_pOwner->GetPhysicsComponent().get();

    // Suoni di Claw quando viene ferito
    m_TakeDamageSoundList.push_back(SOUND_CLAW_TAKE_DAMAGE1);
    m_TakeDamageSoundList.push_back(SOUND_CLAW_TAKE_DAMAGE2);
    m_TakeDamageSoundList.push_back(SOUND_CLAW_TAKE_DAMAGE3);
    m_TakeDamageSoundList.push_back(SOUND_CLAW_TAKE_DAMAGE4);

    // Suoni di Claw quando sta fermo da un po'
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE1);
    //m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE2);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE3);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE4);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE5);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_NOT_THIS_CAT_JACK);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE6);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE7);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE8);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE9);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE10);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE11);
    m_IdleQuoteSoundList.push_back(SOUND_CLAW_IDLE12);

    m_pIdleQuotesSequence.reset(new PrimeSearch(m_IdleQuoteSoundList.size()));

    // Manca l'animazione per la cima della scala
    {
        std::vector<AnimationFrame> climbAnimFrames;
        climbAnimFrames.reserve(389 - 383 + 1);
        for (int i = 0, climbImageId = 383; climbImageId <= 389; climbImageId++, i++)
        {
            AnimationFrame frame;
            frame.idx = i;
            frame.imageId = climbImageId;
            frame.imageName = "frame" + ToStr(climbImageId);
            frame.duration = 55;
            climbAnimFrames.push_back(frame);
        }
        std::shared_ptr<Animation> pClimbAnim = Animation::CreateAnimation(climbAnimFrames, "topclimb", m_pClawAnimationComponent);
        assert(pClimbAnim);
        DO_AND_CHECK(m_pClawAnimationComponent->AddAnimation("topclimb", pClimbAnim));
    }

    {
        std::vector<AnimationFrame> climbAnimFrames;
        climbAnimFrames.reserve(389 - 383 + 1);
        for (int i = 0, climbImageId = 389; climbImageId >= 383; climbImageId--, i++)
        {
            AnimationFrame frame;
            frame.idx = i;
            frame.imageId = climbImageId;
            frame.imageName = "frame" + ToStr(climbImageId);
            frame.duration = 55;
            climbAnimFrames.push_back(frame);
        }
        std::shared_ptr<Animation> pClimbAnim = Animation::CreateAnimation(climbAnimFrames, "topclimbdown", m_pClawAnimationComponent);
        assert(pClimbAnim);
        DO_AND_CHECK(m_pClawAnimationComponent->AddAnimation("topclimbdown", pClimbAnim));
    }

    {
        AnimationFrame frame;
        frame.idx = 0;
        frame.imageId = 100;
        frame.imageName = "frame100";
        frame.duration = 500;
        std::vector<AnimationFrame> freezeAnimFrames = {frame};

        std::shared_ptr<Animation> pFreezeAnim = Animation::CreateAnimation(freezeAnimFrames, "freeze", m_pClawAnimationComponent);
        assert(pFreezeAnim);
        DO_AND_CHECK(m_pClawAnimationComponent->AddAnimation("freeze", pFreezeAnim));
    }

    {
        AnimationFrame frame;
        frame.idx = 0;
        frame.imageId = 401;
        frame.imageName = "frame401";
        frame.duration = 2000;
        std::vector<AnimationFrame> highFallAnimFrames = {frame};

        std::shared_ptr<Animation> pHighFallAnim = Animation::CreateAnimation(highFallAnimFrames, "highfall", m_pClawAnimationComponent);
        assert(pHighFallAnim);
        DO_AND_CHECK(m_pClawAnimationComponent->AddAnimation("highfall", pHighFallAnim));
    }

    // Claw stretto dall'orso: tre immagini ferme, le sceglie l'orso
    for (int imageId = 450; imageId <= 452; imageId++)
    {
        AnimationFrame frame;
        frame.idx = 0;
        frame.imageId = imageId;
        frame.imageName = "frame" + ToStr(imageId);
        frame.duration = 2000;
        std::vector<AnimationFrame> frames = {frame};

        const std::string name = "hug" + ToStr(imageId);
        std::shared_ptr<Animation> pHugAnim = Animation::CreateAnimation(frames, name.c_str(), m_pClawAnimationComponent);
        assert(pHugAnim);
        DO_AND_CHECK(m_pClawAnimationComponent->AddAnimation(name, pHugAnim));
    }
}

void ClawControllableComponent::VPostPostInit()
{
    // Cosi' Claw puo' attaccarsi alla corda
    ActorFixtureDef fixtureDef;
    fixtureDef.collisionShape = "Rectangle";
    fixtureDef.fixtureType = FixtureType_RopeSensor;
    fixtureDef.size = Point(25, 25);
    fixtureDef.collisionMask = CollisionFlag_Rope;
    fixtureDef.collisionFlag = CollisionFlag_RopeSensor;
    fixtureDef.isSensor = true;

    g_pApp->GetGameLogic()->VGetGamePhysics()->VAddActorFixtureToBody(m_pOwner->GetGUID(), &fixtureDef);
}

// Quando lo uccide un nemico Claw resta un attimo fermo, poi precipita fuori dallo schermo davanti a tutto, e la
// telecamera non lo segue
static const int FALL_DEATH_STILL_MS = 736;
static const int FALL_DEATH_TOTAL_MS = 1670;
static const int FALL_DEATH_DEPTH = (int)zIndexes::DyingActor;

// Morte per caduta: Claw resta un attimo fermo, poi cade fuori dallo schermo
void ClawControllableComponent::UpdateFallDeath(uint32 msDiff)
{
    m_FallDeathMs += msDiff;
    if (m_FallDeathMs >= FALL_DEATH_TOTAL_MS)
    {
        FinishDeath();
    }
    else if (m_FallDeathMs > FALL_DEATH_STILL_MS)
    {
        const double seconds = msDiff / 1000.0;
        m_FallDeathOffset += (m_FallDeathSpeed + 1050.0 * seconds) * seconds;
        m_FallDeathSpeed = (std::min)(1000.0, m_FallDeathSpeed + 2100.0 * seconds);
        m_pRenderComponent->SetDrawOffsetY((int)m_FallDeathOffset);
    }
}

// Fine della morte: toglie una vita e avvisa il gioco.
// Con le vite infinite e nelle gare non se ne perdono
void ClawControllableComponent::FinishDeath()
{
    if (m_bFallDeath)
    {
        m_bFallDeath = false;
        m_pRenderComponent->SetDrawOffsetY(0);
        m_pRenderComponent->SetZCoord((int32)zIndexes::ClawActor);
    }

    shared_ptr<LifeComponent> pClawLifeComponent = MakeStrongPtr(m_pOwner->GetComponent<LifeComponent>());
    assert(pClawLifeComponent != nullptr);

    shared_ptr<EventData_Claw_Died> pEvent(new EventData_Claw_Died(
        m_pOwner->GetGUID(), 
        m_pPositionComponent->GetPosition(), 
        pClawLifeComponent->GetLives() - (g_pApp->GetGameCheats()->clawInfiniteLives || Race::Get().IsRacing() ? 0 : 1)));
    IEventMgr::Get()->VTriggerEvent(pEvent);

    SetCurrentPhysicsState();
    m_pPhysicsComponent->RestoreGravityScale();
    m_pRenderComponent->SetVisible(true);
}

void ClawControllableComponent::VUpdate(uint32 msDiff)
{
    if (m_bFallDeath)
    {
        UpdateFallDeath(msDiff);
    }

    if ((m_State == ClawState_Standing ||
        m_State == ClawState_Idle) &&
        !IsCarryingObject())
    {
        m_IdleTime += msDiff;
        if (m_IdleTime > g_pApp->GetGlobalOptions()->idleSoundQuoteIntervalMs && !g_pApp->GetGameConfig()->voiceOn)
        {
            m_IdleTime = 0;
        }
        else if (m_IdleTime > g_pApp->GetGlobalOptions()->idleSoundQuoteIntervalMs)
        {
            // Per non ripetere lo stesso suono piu' volte di fila
            int idleQuoteSoundIdx = m_pIdleQuotesSequence->GetNext();
            if (idleQuoteSoundIdx == -1)
            {
                idleQuoteSoundIdx = m_pIdleQuotesSequence->GetNext(true);
            }

            SoundInfo soundInfo(m_IdleQuoteSoundList[idleQuoteSoundIdx]);
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Request_Play_Sound(soundInfo)));

            m_pExclamationMark->Activate(Util::GetSoundDurationMs(m_IdleQuoteSoundList[idleQuoteSoundIdx]));

            m_pClawAnimationComponent->SetAnimation("idle");

            m_State = ClawState_Idle;
            m_IdleTime = 0;
        }
    }
    else
    {
        m_IdleTime = 0;
    }

    // Guarda se e' finita l'invulnerabilita' data dall'ultima ferita
    if (m_TakeDamageTimeLeftMs > 0)
    {
        m_TakeDamageTimeLeftMs -= msDiff;
        if (m_TakeDamageTimeLeftMs <= 0)
        {
            m_pHealthComponent->EndProtection();
            m_TakeDamageTimeLeftMs = 0;
        }
    }

    assert(g_pApp->GetHumanView() && g_pApp->GetHumanView()->GetCamera());
    shared_ptr<CameraNode> pCamera = g_pApp->GetHumanView()->GetCamera();

    if (m_DuckingTime > g_pApp->GetGlobalOptions()->startLookUpOrDownTime)
    {
        if (pCamera->GetCameraOffsetY() < g_pApp->GetGlobalOptions()->maxLookUpOrDownDistance)
        {
            // Pixels per milisecond
            double cameraOffsetSpeed = g_pApp->GetGlobalOptions()->lookUpOrDownSpeed / 1000.0;
            pCamera->AddCameraOffsetY(cameraOffsetSpeed * msDiff);
        }
    }
    else if (m_LookingUpTime > g_pApp->GetGlobalOptions()->startLookUpOrDownTime)
    {
        if (pCamera->GetCameraOffsetY() > -1.0 * g_pApp->GetGlobalOptions()->maxLookUpOrDownDistance)
        {
            // Pixels per milisecond
            double cameraOffsetSpeed = -1.0 * (g_pApp->GetGlobalOptions()->lookUpOrDownSpeed / 1000.0);
            pCamera->AddCameraOffsetY(cameraOffsetSpeed * msDiff);
        }
        if (!IsCarryingObject())
        {
            m_pClawAnimationComponent->SetAnimation("lookup");
        }
    }
    else
    {
        if (m_State != ClawState_Ducking)
        {
            m_DuckingTime = 0;
        }
        if (m_State != ClawState_Standing)
        {
            m_LookingUpTime = 0;
        }

        // Da bloccato, nel dialogo con un boss, l'inquadratura la muove qualcun altro
        if (fabs(pCamera->GetCameraOffsetY()) > DBL_EPSILON && !m_bFrozen)
        {
            double cameraOffsetSpeed = ((double)g_pApp->GetGlobalOptions()->lookUpOrDownSpeed * 2.0) / 1000.0;
            if (pCamera->GetCameraOffsetY() > DBL_EPSILON)
            {
                // L'inquadratura torna su
                double cameraMovePx = -1.0 * cameraOffsetSpeed * msDiff;
                pCamera->AddCameraOffsetY(cameraMovePx);
                if (pCamera->GetCameraOffsetY() < DBL_EPSILON)
                {
                    pCamera->SetCameraOffsetY(0.0);
                }
            }
            else if (pCamera->GetCameraOffsetY() < (-1.0 * DBL_EPSILON))
            {
                // L'inquadratura torna giu'
                double cameraMovePx = cameraOffsetSpeed * msDiff;
                pCamera->AddCameraOffsetY(cameraMovePx);
                if (pCamera->GetCameraOffsetY() > DBL_EPSILON)
                {
                    pCamera->SetCameraOffsetY(0.0);
                }
            }
        }
    }

    // Se sta morendo si lascia finire la morte: rimesso in piedi restava li' con la vita a zero, per sempre
    if (m_bFrozen && !IsDying())
    {
        if (!m_bHugged)
        {
            // Chi e' congelato da una maledizione resta fermo nella sua posa
            SetMovementAnimation(Race::Get().IsFrozen() ? "freeze" : "stand");
        }
        m_IdleTime = 0;
        m_LookingUpTime = 0;
        m_DuckingTime = 0;
    }

    if (m_State == ClawState_HoldingRope)
    {
        m_IdleTime = 0;
        m_LookingUpTime = 0;
        m_DuckingTime = 0;
    }
    else if (!IsDying() && m_State != ClawState_Frozen && m_pClawAnimationComponent->GetCurrentAnimationName() == "freeze")
    {
        SetMovementAnimation("stand");
    }

    // Dopo una caduta di 600 punti Claw cambia posa e la tiene fino a terra.
    // Vale anche se stava ancora saltando: un salto interrotto resta "jump" (vedi VOnStartFalling),
    // quindi non basta guardare se l'animazione e' "fall"
    const std::string fallingAnim = m_pClawAnimationComponent->GetCurrentAnimationName();
    if (m_pPhysicsComponent->IsFalling() && 
        (fallingAnim == "fall" || fallingAnim == "jump") &&
        m_pPhysicsComponent->GetFallHeight() > g_pApp->GetGlobalOptions()->clawHighFallPoseHeight)
    {
        m_pClawAnimationComponent->SetAnimation("highfall");
    }

    if (m_pClawAnimationComponent->GetCurrentAnimationName().find("predynamite") != std::string::npos ||
        m_pClawAnimationComponent->GetCurrentAnimationName().find("postdynamite") != std::string::npos)
    {
        if (m_pClawAnimationComponent->GetCurrentAnimationName().find("predynamite") != std::string::npos)
        {
            // In piedi la carica parte solo quando il braccio e' alzato (quarta immagine)
            const bool bReady = IsDucking() ||
                m_pClawAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->idx >= 3;
            if (bReady && !m_bThrowWhenReady)
            {
                m_ThrowingTime += msDiff;
            }
            if (m_ThrowingTime >= 2000 || (bReady && m_bThrowWhenReady))
            {
                if (IsDucking())
                {
                    m_pClawAnimationComponent->SetAnimation("duckpostdynamite");
                    Shoot("duckpostdynamite");
                }
                else
                {
                    m_pClawAnimationComponent->SetAnimation("postdynamite");
                }
            }
        }
    }
    else
    {
        m_ThrowingTime = 0;
    }

    if (m_FramesSinceAttack >= 0)
    {
        m_FramesSinceAttack++;
    }

    UpdateThrowCharge(msDiff);
    UpdateCarriedObjectPosition();

    //LOG("State: " + ToStr((int)m_State));

    m_LastState = m_State;
}

// Funzioni per le classi derivate
void ClawControllableComponent::VOnStartFalling()
{
    if (IsDying())
    {
        return;
    }

    if (m_State == ClawState_JumpShooting ||
        m_State == ClawState_JumpAttacking)
    {
        return;
    }

    // Senza terreno sotto i piedi il peso gli scappa. Se stava camminando, resta indietro
    if (IsCarryingObject())
    {
        const double LEFT_BEHIND_SPEED = 110.0 / METERS_TO_PIXELS;
        const bool bWalking = m_pClawAnimationComponent->GetCurrentAnimationName() == "liftwalk";
        DropCarriedObject(!bWalking ? 0.0 : (m_Direction == Direction_Right ? -LEFT_BEHIND_SPEED : LEFT_BEHIND_SPEED));
    }

    // Chi arriva in cima al salto senza battere la testa tiene l'animazione del salto fino a terra
    if (!m_pPhysicsComponent->HasHitCeiling() &&
        m_pClawAnimationComponent->GetCurrentAnimationName() == "jump")
    {
        m_State = ClawState_Falling;
        return;
    }

    SetMovementAnimation("fall");
    m_State = ClawState_Falling;
}

void ClawControllableComponent::VOnLandOnGround(float fromHeight)
{
    if (IsDying())
    {
        return;
    }

    // A 1000 punti giusti la botta si sente gia'
    if (fromHeight >= g_pApp->GetGlobalOptions()->clawHardLandingHeight && !IsCarryingObject())
    {
        m_pClawAnimationComponent->SetAnimation("land");
    }
    else
    {
        SetMovementAnimation("stand");

        SoundInfo soundInfo(SOUND_CLAW_LAND_SHORT);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));
    }

    m_State = ClawState_Standing;
}

// Il salto comincia. Se aveva qualcosa in mano gli cade
void ClawControllableComponent::VOnStartJumping()
{
    if (IsDying())
    {
        return;
    }

    if (m_State == ClawState_JumpShooting ||
        m_State == ClawState_JumpAttacking ||
        m_bFrozen)
    {
        return;
    }

    DropCarriedObject();
    SetMovementAnimation("jump");
    m_State = ClawState_Jumping;
}

bool ClawControllableComponent::VOnDirectionChange(Direction direction)
{
    if (m_bFrozen/* || (IsAttackingOrShooting() && fabs(m_pPhysicsComponent->GetVelocity().x) < DBL_EPSILON)*/)
    {
        return false;
    }

    m_pRenderComponent->SetMirrored(direction == Direction_Left);
    m_Direction = direction;

    return true;
}

void ClawControllableComponent::VOnStopMoving()
{
    if (IsDying())
    {
        return;
    }

    if (m_State == ClawState_Shooting ||
        m_State == ClawState_Idle ||
        IsDucking())
    {
        return;
    }

    if (m_pClawAnimationComponent->GetCurrentAnimationName() != "land")
    {
        // Sull'orlo barcolla, e quasi una volta su due dice la sua
        if (IsTeetering())
        {
            if (m_pClawAnimationComponent->GetCurrentAnimationName() != "teeter")
            {
                m_pClawAnimationComponent->SetAnimation("teeter");
                Say(45, SOUND_CLAW_WOOHOO);
            }
            m_IdleTime = 0;
        }
        else
        {
            const std::string lastName = m_pClawAnimationComponent->GetCurrentAnimationName();
            SetMovementAnimation("stand");
            if (m_pClawAnimationComponent->GetCurrentAnimationName() != lastName)
            {
                m_pClawAnimationComponent->GetCurrentAnimation()->CountFromNow();
            }
        }
    }
    
    m_State = ClawState_Standing;
}

// Vero se sotto di lui c'e' terreno solo a un'estremita' dei piedi. Lo gira anche verso il vuoto
bool ClawControllableComponent::IsTeetering()
{
    if (IsCarryingObject() || !m_pPhysicsComponent->IsOnGround())
    {
        return false;
    }

    const Point position = m_pPositionComponent->GetPosition();
    // Sul bordo guarda sempre verso il vuoto, da qualunque parte arrivi
    const auto faceTheVoid = [this]()
    {
        const Direction direction = m_bTeetersLeft ? Direction_Left : Direction_Right;
        if (m_bTeeters && m_Direction != direction)
        {
            VOnDirectionChange(direction);
        }
        return m_bTeeters;
    };
    if (fabs(position.x - m_TeeterCheck.x) < 0.5 && fabs(position.y - m_TeeterCheck.y) < 0.5)
    {
        return faceTheVoid();
    }
    m_TeeterCheck = position;
    m_bTeeters = false;

    const int HALF_WIDTH = 16;
    const int EDGE = 12;
    auto hasGround = [&](int offset)
    {
        return g_pApp->GetGameLogic()->VGetGamePhysics()->VRayCast(
            Point(position.x + offset, position.y), Point(position.x + offset, position.y + 64),
            CollisionFlag_Solid | CollisionFlag_Ground).foundIntersection;
    };
    const bool bRight = hasGround(HALF_WIDTH);
    if (bRight == hasGround(-HALF_WIDTH))
    {
        return false;
    }
    for (int offset = EDGE; offset < 2 * HALF_WIDTH; offset += 4)
    {
        if (hasGround(bRight ? HALF_WIDTH - offset : offset - HALF_WIDTH))
        {
            return false;
        }
    }

    m_bTeeters = true;
    m_bTeetersLeft = bRight;
    return faceTheVoid();
}

// Una frase alla volta: se sta gia' parlando lascia perdere
bool ClawControllableComponent::Say(int chance, const std::string& sound)
{
    if (!g_pApp->GetGameConfig()->voiceOn || IsDying() || m_pExclamationMark->IsActive() || !Util::RollDice(chance))
    {
        return false;
    }
    // Le frasi si sentono un po' piu' forti degli altri suoni: 20 punti in piu', fino a 100
    const int volume = (std::max)(1, g_pApp->GetAudio()->GetSoundVolume());
    Util::PlaySimpleSound(sound, 100 * (std::min)(100, volume + 20) / volume);
    m_pExclamationMark->Activate(Util::GetSoundDurationMs(sound));
    return true;
}

// Claw cammina. Mentre spara o atterra resta com'e'
void ClawControllableComponent::VOnRun()
{
    if (m_State == ClawState_Shooting ||
        m_pClawAnimationComponent->GetCurrentAnimationName() == "land")
    {
        return;
    }
    SetMovementAnimation("walk");
    m_LookingUpTime = 0;
    m_DuckingTime = 0;
    m_State = ClawState_Walking;
}

void ClawControllableComponent::VOnClimb(bool bIsClimbingUp, bool bIsOnTopEdge)
{
    // Per arrampicarsi servono tutte e due le mani
    DropCarriedObject();

    // TODO: decidere se tenerlo
    static bool useAlternativeClimbAnim = true;
    if (bIsOnTopEdge && useAlternativeClimbAnim)
    {
        if (!bIsClimbingUp)
        {
            m_pClawAnimationComponent->SetAnimation("topclimbdown");
        }
        else
        {
            m_pClawAnimationComponent->SetAnimation("topclimb");
        }
    }
    else
    {
        if (!bIsClimbingUp)
        {
            m_pClawAnimationComponent->SetAnimation("climbdown");
        }
        else
        {
            m_pClawAnimationComponent->SetAnimation("climb");
        }
    }
    
    m_pClawAnimationComponent->ResumeAnimation();
    m_State = ClawState_Climbing;
}

void ClawControllableComponent::VOnStopClimbing()
{
    m_pClawAnimationComponent->PauseAnimation();
}

Actor* ClawControllableComponent::FindTarget(int& distance, bool& bPerson, int& feet)
{
    Actor* pTarget = NULL;
    distance = 999999;
    bPerson = false;
    feet = 0;
    const Point claw = m_pPositionComponent->GetPosition();
    const bool bRight = m_Direction == Direction_Right;
    // Guardare tutti i 4000 oggetti del livello a ogni colpo di spada durava 4 millesimi sulla Vita
    for (Actor* pActor : g_pApp->GetGameLogic()->GetActorsNear(claw, 400, 100))
    {
        // I granchi che devono ancora uscire dalla tana non si possono colpire
        if (pActor->GetGUID() == m_pOwner->GetGUID() || !pActor->GetPositionComponent() ||
            pActor->IsHeld())
        {
            continue;
        }
        const Point position = pActor->GetPositionComponent()->GetPosition();
        if (fabs(position.y - claw.y) >= 100 || fabs(position.x - claw.x) > 400)
        {
            continue;
        }

        int left = -20, right = 20, bottom = 61;
        bool bIsPerson = false;
        if (EnemyAIComponent* pEnemy = pActor->GetRawComponent<EnemyAIComponent>())
        {
            if (pEnemy->IsDead() || pEnemy->IsLifted())
            {
                continue;
            }
            bIsPerson = pEnemy->GetBrain() != NULL && pEnemy->GetBrain()->GetBody(left, right, bottom);
            if (pActor->GetRawComponent<DiveAttackAIStateComponent>() != NULL)
            {
                // Gabbiano
                left = -30;
                right = 30;
            }
        }
        else if (LiftableComponent::GetLiftable(pActor->GetGUID()) != NULL)
        {
            // Barile. La sua posizione e' il centro del corpo: i piedi si misurano dal corpo vero,
            // altrimenti non lo si potrebbe mai sollevare
            right = 19;
            bottom = 20;
            // Mentre scoppia il corpo non c'e' piu'
            shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
            if (pPhysics->VGetActorBody(pActor->GetGUID()) != NULL)
            {
                const SDL_Rect body = pPhysics->VGetAABB(pActor->GetGUID(), true);
                bottom = body.y + body.h - (int)position.y;
            }
        }
        else if (pActor->GetRawComponent<CrateStackComponent>() != NULL || pActor->GetRawComponent<DestroyableComponent>() != NULL)
        {
            // Le casse impilate contano come un quadrato, le altre e le statue quanto la loro immagine
            const CrateStackComponent* pStack = pActor->GetRawComponent<CrateStackComponent>();
            ActorRenderComponent* pRender = pActor->GetRawComponent<ActorRenderComponent>();
            shared_ptr<Image> pImage = pRender != NULL ? pRender->GetCurrentImage().lock() : nullptr;
            if ((pStack == NULL || !pStack->IsStacked()) && pImage)
            {
                left = pImage->GetOffsetX() - pImage->GetWidth() / 2;
                right = left + pImage->GetWidth() - 1;
            }
        }
        else
        {
            continue;
        }

        // Le cose che non sono persone contano come piu' lontane di 48 punti
        const int margin = bIsPerson ? 0 : 48;
        int d;
        if (bRight)
        {
            const double edge = position.x + left + margin;
            if (claw.x >= edge) { continue; }
            d = (int)(edge - (claw.x + 15));
        }
        else
        {
            const double edge = position.x + right - margin;
            if (edge >= claw.x) { continue; }
            d = (int)(claw.x - 22 - edge);
        }
        if (d < distance)
        {
            distance = d;
            pTarget = pActor;
            bPerson = bIsPerson;
            feet = bottom;
        }
    }
    return pTarget;
}

// Addosso a una persona pugno, montante o calcio, a due passi la spada,
// e quando non c'e' nessuno a caso
void ClawControllableComponent::ChooseAttack()
{
    static const char* s_Attacks[] = { "swipe", "uppercut", "punch", "kick" };
    int distance, feet;
    bool bPerson;
    Actor* pTarget = FindTarget(distance, bPerson, feet);
    int attack = rand() % 4;
    if (attack == 0 || attack == 3)
    {
        attack = rand() % 4;
    }
    if (pTarget != NULL && distance <= 150)
    {
        attack = bPerson && distance < 32 ? 1 + rand() % 3 : 0;
    }
    m_pClawAnimationComponent->SetAnimation(s_Attacks[attack]);
}

void ClawControllableComponent::OnAttack()
{
    // Con qualcosa in braccio Claw non attacca: il tasto lo lancia
    if (IsCarryingObject())
    {
        ThrowCarriedObject();
        return;
    }

    if (IsAttackingOrShooting() ||
        m_State == ClawState_Climbing ||
        m_State == ClawState_TakingDamage ||
        m_State == ClawState_Frozen ||
        m_State == ClawState_Dying ||
        m_State == ClawState_HoldingRope ||
        m_bFrozen)
    {
        return;
    }

    if (m_State == ClawState_Falling ||
        m_State == ClawState_Jumping)
    {
        m_pClawAnimationComponent->SetAnimation("jumpswipe");
        m_State = ClawState_JumpAttacking;
    }
    else if (IsDucking())
    {
        m_pClawAnimationComponent->SetAnimation("duckswipe");
        m_State = ClawState_DuckAttacking;
    }
    else if (m_LookingUpTime > 0)
    {
        // Su e attacco insieme: solleva, e se non c'e' niente da sollevare non fa nulla
        TryLiftObject();
        return;
    }
    else
    {
        // Con le spade di fuoco, ghiaccio e fulmine fa sempre il fendente
        if (m_pPowerupComponent->HasPowerup(PowerupType_FireSword) ||
            m_pPowerupComponent->HasPowerup(PowerupType_FrostSword) ||
            m_pPowerupComponent->HasPowerup(PowerupType_LightningSword))
        {
            m_pClawAnimationComponent->SetAnimation("swipe");
        }
        else
        {
            ChooseAttack();
        }
        
        m_State = ClawState_Attacking;
    }

    m_FramesSinceAttack = -1;

    // Le spade magiche hanno il loro suono

    if (m_pPowerupComponent->HasPowerup(PowerupType_FireSword))
    {
        SoundInfo soundInfo(SOUND_CLAW_FIRE_SWORD);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));
    }
    else if (m_pPowerupComponent->HasPowerup(PowerupType_FrostSword))
    {
        SoundInfo soundInfo(SOUND_CLAW_FROST_SWORD);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));
    }
    else if (m_pPowerupComponent->HasPowerup(PowerupType_LightningSword))
    {
        SoundInfo soundInfo(SOUND_CLAW_LIGHTNING_SWORD);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));
    }
}

// Se ha un oggetto in mano lo tira, altrimenti prova a prenderne uno
void ClawControllableComponent::OnLift()
{
    if (IsCarryingObject())
    {
        ThrowCarriedObject();
        return;
    }

    if (IsAttackingOrShooting() ||
        m_bFrozen)
    {
        return;
    }

    TryLiftObject();
}

// Non si spara con le mani occupate, su scale e corde, mentre si e' colpiti o si muore
bool ClawControllableComponent::CanStartFiring()
{
    return !(IsAttackingOrShooting() ||
        IsCarryingObject() ||
        m_State == ClawState_Climbing ||
        m_State == ClawState_Dying ||
        m_State == ClawState_TakingDamage ||
        m_State == ClawState_Frozen ||
        m_State == ClawState_HoldingRope ||
        m_bFrozen);
}

void ClawControllableComponent::OnFire(bool outOfAmmo)
{
    m_bThrowWhenReady = false;

    // Durante il rinculo della pistola si puo' sparare ancora: riparte dalla terza immagine
    const std::string currentAnim = m_pClawAnimationComponent->GetCurrentAnimationName();
    if ((currentAnim == "pistol" || currentAnim == "duckpistol") && !m_bFrozen &&
        (m_State == ClawState_Shooting || m_State == ClawState_DuckAttacking) &&
        m_pClawAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->signal == 3 &&
        m_pAmmoComponent->CanFire())
    {
        m_bHasShot = false;
        m_pClawAnimationComponent->GetCurrentAnimation()->RestartFrom(2);
        return;
    }

    if (!CanStartFiring())
    {
        return;
    }

    m_bHasShot = false;
    m_FramesSinceAttack = -1;
    AmmoType activeAmmoType = m_pAmmoComponent->GetActiveAmmoType();
    if (m_State == ClawState_Falling ||
        m_State == ClawState_Jumping)
    {
        if (activeAmmoType == AmmoType_Pistol)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("jumppistol");
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("emptyjumppistol");
            }
        }
        else if (activeAmmoType == AmmoType_Magic)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("jumpmagic");
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("emptyjumpmagic");
            }
        }
        else if (activeAmmoType == AmmoType_Dynamite)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("jumpdynamite");
                Shoot("jumpdynamite");
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("emptyjumpdynamite");
            }
        }
        m_State = ClawState_JumpShooting;
    }
    else if (IsDucking())
    {
        if (activeAmmoType == AmmoType_Pistol)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("duckpistol");
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("duckemptypistol");
            }
        }
        else if (activeAmmoType == AmmoType_Magic)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("duckmagic");
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("duckemptymagic");
            }
        }
        else if (activeAmmoType == AmmoType_Dynamite)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("duckpredynamite");
                m_FramesSinceAttack = 0;
                Say(35, SOUND_CLAW_SCREW_ALL_THIS);
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("duckemptydynamite");
            }
        }
        m_State = ClawState_DuckAttacking;
    }
    else
    {
        if (activeAmmoType == AmmoType_Pistol)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("pistol");
                Say(30, SOUND_CLAW_KILL_PISTOL1);
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("emptypistol");
            }
        }
        else if (activeAmmoType == AmmoType_Magic)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("magic");
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("emptymagic");
            }
        }
        else if (activeAmmoType == AmmoType_Dynamite)
        {
            if (m_pAmmoComponent->CanFire())
            {
                m_pClawAnimationComponent->SetAnimation("predynamite");
                m_FramesSinceAttack = 0;
                Say(25, SOUND_CLAW_SCREW_ALL_THIS);
            }
            else
            {
                m_pClawAnimationComponent->SetAnimation("emptydynamite");
            }
        }
        m_State = ClawState_Shooting;
    }
}

// Spara con un'arma precisa, passando prima a quella
void ClawControllableComponent::OnFireWith(AmmoType ammoType)
{
    if (ammoType != m_pAmmoComponent->GetActiveAmmoType())
    {
        if (!CanStartFiring())
        {
            return;
        }
        m_pAmmoComponent->SetActiveAmmo(ammoType);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Updated_Ammo_Type(m_pOwner->GetGUID(), ammoType)));
    }
    OnFire(true);
}

void ClawControllableComponent::OnFireEnded()
{
    m_bThrowWhenReady = m_pClawAnimationComponent->GetCurrentAnimationName().find("predynamite") != std::string::npos;
}

// Partito il colpo, una direzione o il salto premuti adesso lo tagliano, e cosi'
// giu' tenuto premuto. I tasti gia' premuti prima aspettano la fine. Da accovacciato basta lasciare giu'
void ClawControllableComponent::LoseGround()
{
    if (m_State == ClawState_Shooting || m_State == ClawState_Attacking ||
        m_State == ClawState_DuckAttacking || m_State == ClawState_DuckShooting)
    {
        SetCurrentPhysicsState();
    }
}

// Un nuovo comando taglia la fine del colpo, dopo i primi fotogrammi
void ClawControllableComponent::InterruptAttack(bool bNewKey, bool bDown)
{
    const bool bStanding = m_State == ClawState_Shooting || m_State == ClawState_Attacking;
    const bool bDucking = m_State == ClawState_DuckAttacking || m_State == ClawState_DuckShooting;
    if ((bStanding && ((bNewKey && m_FramesSinceAttack >= 2) || (bDown && m_FramesSinceAttack >= 2))) ||
        (bDucking && !bDown && m_FramesSinceAttack >= 1))
    {
        SetCurrentPhysicsState();
    }
}

// Vero se Claw puo' spostarsi. No mentre colpisce, muore, atterra o guarda in alto
bool ClawControllableComponent::CanMove()
{
    if (m_State == ClawState_Shooting ||
        m_State == ClawState_Attacking ||
        m_State == ClawState_Dying ||
        m_State == ClawState_DuckAttacking ||
        m_State == ClawState_DuckShooting ||
        m_State == ClawState_TakingDamage ||
        m_State == ClawState_Frozen ||
        m_State == ClawState_Lifting ||
        m_State == ClawState_Throwing ||
        m_pClawAnimationComponent->GetCurrentAnimationName() == "land" ||
        (m_LookingUpTime > g_pApp->GetGlobalOptions()->startLookUpOrDownTime) ||
        m_bFrozen)
    {
        return false;
    }

    return true;
}

// Vero finche' dura il gelo. Quando finisce Claw torna libero
bool ClawControllableComponent::IsActorFrozen()
{
    if (m_FrozenTime && m_FrozenTime < g_pApp->GetGlobalOptions()->freezeTime)
    {
        return true;
    }

    if (m_State == ClawState_Frozen)
    {
        m_State = ClawState_None;
    }

    return false;
}

void ClawControllableComponent::SetCurrentPhysicsState()
{
    if (m_pPhysicsComponent->IsFalling())
    {
        SetMovementAnimation("fall");
        m_State = ClawState_Falling;
    }
    else if (m_pPhysicsComponent->IsJumping())
    {
        SetMovementAnimation("jump");
        m_State = ClawState_Jumping;
    }
    else if (IsDucking())
    {
        m_pClawAnimationComponent->SetAnimation("duck");
        m_State = ClawState_Ducking;
    }
    else if (m_pPhysicsComponent->IsOnGround())
    {
        SetMovementAnimation("stand");
        m_State = ClawState_Standing;
    }
    else if (m_State == ClawState_HoldingRope)
    {
        m_pClawAnimationComponent->SetAnimation("swing");
        m_pPhysicsComponent->SetGravityScale(0.0f);
        return;
    }
    else
    {
        m_pClawAnimationComponent->SetAnimation("fall");
        m_State = ClawState_Standing;
        //LOG_ERROR("Unknown physics state. Assume falling");
    }

    m_pPhysicsComponent->RestoreGravityScale();
}

// Fa partire il proiettile dell'arma scelta, una volta sola per animazione
void ClawControllableComponent::Shoot(const std::string& animName)
{
    if (m_bHasShot)
    {
        return;
    }
    m_bHasShot = true;
    if (m_FramesSinceAttack < 0)
    {
        m_FramesSinceAttack = 0;
    }

    if (m_pAmmoComponent->CanFire())
    {
        AmmoType projectileType = m_pAmmoComponent->GetActiveAmmoType();
        const bool bInAir = animName.find("jump") != std::string::npos;
        int32 offsetX = 71;
        int32 offsetY = IsDucking() ? 23 : -21;
        if (animName.find("magic") != std::string::npos)
        {
            offsetX = IsDucking() ? 68 : (bInAir ? 75 : 54);
            offsetY = IsDucking() ? 24 : -8;
        }
        if (m_Direction == Direction_Left) { offsetX *= -1; }

        // Dinamite: la velocita' dipende da quanto si e' tenuto premuto
        // (da 50 a 2000 ms, forza da 0 a 200). In salto vale sempre 500 ms.
        Point initialImpulse(0, 0);
        if (animName.find("dynamite") != std::string::npos)
        {
            offsetX = m_Direction == Direction_Left ? -60 : 60;
            offsetY = animName == "jumpdynamite" ? -16 : (IsDucking() ? 12 : -8);

            const int heldTime = animName == "jumpdynamite" ? 500 : m_ThrowingTime;
            const int power = (std::max)(0, (std::min)(200, (heldTime - 50) * 200 / 1950));
            // Lancio a 45 gradi che ricade a "power" punti, con una spinta in piu' verso l'alto
            const double speed = sqrt(2000.0 * power / 2.0);
            initialImpulse.Set(speed / METERS_TO_PIXELS, -(speed + 2 * power) / METERS_TO_PIXELS);
        }

        ActorTemplates::CreateClawProjectile(
            projectileType, 
            m_Direction, 
            Point(m_pPositionComponent->GetX() + offsetX, 
            m_pPositionComponent->GetY() + offsetY),
            m_pOwner->GetGUID(),
            initialImpulse);

        if (!g_pApp->GetGameCheats()->clawInfiniteAmmo)
        {
            // TODO: trovare un nome migliore
            m_pAmmoComponent->OnFired();
        }
    }
}

void ClawControllableComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    const std::string animName = pAnimation->GetName();

    const bool bAttack = animName == "swipe" || animName == "kick" || animName == "uppercut" || animName == "punch" ||
        animName == "jumpswipe" || animName == "duckswipe";
    const bool bShot = animName.find("predynamite") == std::string::npos &&
        (animName.find("pistol") != std::string::npos || animName.find("magic") != std::string::npos ||
         animName.find("dynamite") != std::string::npos);
    // Anche l'ultima immagine si vede per tutta la sua durata
    if ((bAttack || bShot) && pLastFrame->idx + 1 == pAnimation->GetAnimFramesSize())
    {
        SetCurrentPhysicsState();
        return;
    }

    if (animName.find("predynamite") != std::string::npos && pAnimation->IsAtLastAnimFrame())
    {
        pAnimation->Pause();
        return;
    }

    if (bShot && pNewFrame->signal == 2)
    {
        Shoot(animName);
    }

    if (bAttack)
    {
        if (pNewFrame->isStrike)
        {
            if (m_FramesSinceAttack < 0)
            {
                m_FramesSinceAttack = 0;
            }
            Point position = m_pPositionComponent->GetPosition();
            // Da dove parte il colpo delle spade magiche
            Point positionOffset(95, 15);
            if (animName == "jumpswipe")
            {
                positionOffset = Point(75, 10);
            }
            else if (animName == "duckswipe")
            {
                positionOffset = Point(95, 25);
            }
            if (m_Direction == Direction_Left)
            {
                positionOffset = Point(-1.0 * positionOffset.x, positionOffset.y);
            }
            position += positionOffset;

            if (m_pPowerupComponent->HasPowerup(PowerupType_FireSword))
            {
                ActorTemplates::CreateActor_Projectile(
                    ActorPrototype_FireSwordProjectile,
                    position,
                    m_Direction,
                    m_pOwner->GetGUID());
            }
            else if (m_pPowerupComponent->HasPowerup(PowerupType_FrostSword))
            {
                ActorTemplates::CreateActor_Projectile(
                    ActorPrototype_FrostSwordProjectile,
                    position,
                    m_Direction,
                    m_pOwner->GetGUID());
            }
            else if (m_pPowerupComponent->HasPowerup(PowerupType_LightningSword))
            {
                ActorTemplates::CreateActor_Projectile(
                    ActorPrototype_LightningSwordProjectile,
                    position,
                    m_Direction,
                    m_pOwner->GetGUID());
            }
            else
            {
                // Spada, pugno, calcio e montante tolgono 5, il colpo da accucciato 2.
                // Con l'erba gatta il danno raddoppia
                int damage = 5;
                if (IsDucking())
                {
                    damage = 2;
                }
                if (m_pPowerupComponent->HasPowerup(PowerupType_Catnip))
                {
                    damage *= 2;
                }
                if (g_pApp->GetGameCheats()->clawRoidsMode)
                {
                    damage = 100;
                }
                else if (g_pApp->GetGameCheats()->clawWimpMode)
                {
                    damage = 0;
                }

                // Riquadro colpito: spada, spada da accucciato, montante, pugno e calcio
                SDL_Rect hit = { 30, -2, 112, 19 };
                if (animName == "duckswipe") { hit = { 30, 19, 105, 37 }; }
                else if (animName == "uppercut") { hit = { 0, -19, 56, 19 }; }
                else if (animName == "punch" || animName == "kick") { hit = { 0, -2, 56, 19 }; }
                const Point meleeSize(hit.w - hit.x, hit.h - hit.y);
                Point meleePosition = m_pPositionComponent->GetPosition();
                meleePosition.x += (m_Direction == Direction_Left ? -1.0 : 1.0) * (hit.x + hit.w) / 2.0;
                meleePosition.y += (hit.y + hit.h) / 2.0;

                ActorTemplates::CreateAreaDamage(
                    meleePosition,
                    meleeSize,
                    damage,
                    CollisionFlag_ClawAttack,
                    "Rectangle",
                    DamageType_MeleeAttack,
                    m_Direction,
                    m_pOwner->GetGUID());
            }
        }
    }

    if (animName == "lookup" && pAnimation->IsAtLastAnimFrame())
    {
        pAnimation->Pause();
    }
}

void ClawControllableComponent::VOnAnimationLooped(Animation* pAnimation)
{
    std::string animName = pAnimation->GetName();
    if (pAnimation->GetName().find("death") != std::string::npos)
    {
        // La caduta dopo un colpo mortale ha il suo tempo, non quello dell'animazione
        if (!m_bFallDeath)
        {
            FinishDeath();
        }
    }
    else if (animName == "damage1" ||
             animName == "damage2")
    {
        SetCurrentPhysicsState();
    }
    else if (animName == "land")
    {
        m_pClawAnimationComponent->SetAnimation("stand");
    }
    else if (animName == "lift" ||
             animName == "ducklift" ||
             animName == "throw")
    {
        // L'oggetto e' gia' in alto o gia' partito: si puo' riprendere a camminare
        m_State = ClawState_Standing;
        SetCurrentPhysicsState();
    }
}

// Vero anche mentre solleva o tira un oggetto
bool ClawControllableComponent::IsAttackingOrShooting()
{
    if (m_State == ClawState_Shooting ||
        m_State == ClawState_JumpShooting ||
        m_State == ClawState_DuckShooting ||
        m_State == ClawState_Attacking ||
        m_State == ClawState_DuckAttacking ||
        m_State == ClawState_JumpAttacking ||
        m_State == ClawState_Lifting ||
        m_State == ClawState_Throwing)
    {
        return true;
    }

    return false;
}

bool ClawControllableComponent::TryLiftObject()
{
    if ((m_State != ClawState_Standing &&
        m_State != ClawState_Walking &&
        m_State != ClawState_Idle &&
        m_State != ClawState_Ducking) ||
        !m_pPhysicsComponent->IsOnGround())
    {
        return false;
    }

    // Solo la cosa piu' vicina, davanti, a portata di mano e con i piedi alla stessa altezza
    int distance, feet;
    bool bPerson;
    Actor* pTarget = FindTarget(distance, bPerson, feet);
    LiftableComponent* pLiftable = pTarget != NULL && distance < 64 ? LiftableComponent::GetLiftable(pTarget->GetGUID()) : NULL;
    if (pLiftable == NULL || !pLiftable->VCanBeLifted())
    {
        return false;
    }
    const Point claw = m_pPositionComponent->GetPosition();
    const Point target = pTarget->GetPositionComponent()->GetPosition();
    const double inFront = (target.x - claw.x) * (m_Direction == Direction_Left ? -1.0 : 1.0);
    if (inFront < (bPerson ? 0 : -20) || fabs(claw.y + 60 - target.y - feet) >= 21)
    {
        return false;
    }

    pLiftable->VOnLifted(m_pOwner->GetGUID());
    m_CarriedActorId = pLiftable->GetLiftableActorId();

    m_pClawAnimationComponent->SetAnimation(IsDucking() ? "ducklift" : "lift");
    m_State = ClawState_Lifting;

    return true;
}

void ClawControllableComponent::ThrowCarriedObject()
{
    if (m_State == ClawState_Lifting ||
        m_State == ClawState_Throwing ||
        m_State == ClawState_TakingDamage ||
        m_State == ClawState_Dying ||
        m_State == ClawState_Frozen ||
        m_bFrozen)
    {
        return;
    }

    LiftableComponent* pLiftable = GetCarriedObject();
    if (pLiftable == NULL)
    {
        return;
    }

    UpdateCarriedObjectPosition();
    m_pClawAnimationComponent->SetAnimation("throw");
    // Lanciare in aria non ferma il salto o la caduta
    if (m_State == ClawState_Jumping || m_State == ClawState_Falling)
    {
        ReleaseCarriedObject(0);
        return;
    }

    // Piu' si tiene premuto il tasto, piu' lontano va
    m_State = ClawState_Throwing;
    m_bChargingThrow = true;
    m_ThrowCharge = 0;
    m_pClawAnimationComponent->PauseAnimation();
}

// Tira quello che ha in mano, con la forza data
void ClawControllableComponent::ReleaseCarriedObject(int power)
{
    if (LiftableComponent* pLiftable = GetCarriedObject())
    {
        pLiftable->VOnThrown(m_Direction, power);
    }
    m_CarriedActorId = INVALID_ACTOR_ID;
}

void ClawControllableComponent::UpdateThrowCharge(uint32 msDiff)
{
    const int MAX_CHARGE = 3000;

    if (!m_bChargingThrow)
    {
        return;
    }
    if (m_State != ClawState_Throwing || !IsCarryingObject())
    {
        // Colpito, caduto, oppure l'oggetto non c'e' piu'
        m_bChargingThrow = false;
        if (m_State == ClawState_Throwing)
        {
            m_pClawAnimationComponent->ResumeAnimation();
        }
        return;
    }
    if (m_bThrowButtonDown && m_ThrowCharge < MAX_CHARGE)
    {
        m_ThrowCharge += msDiff;
        return;
    }

    m_bChargingThrow = false;
    m_pClawAnimationComponent->ResumeAnimation();
    Util::PlaySimpleSound(SOUND_CLAW_GRUNT_THROW);
    ReleaseCarriedObject((std::min)(m_ThrowCharge, MAX_CHARGE) / 30);
}

// Lascia cadere quello che ha in mano
void ClawControllableComponent::DropCarriedObject(double speedX)
{
    if (!IsCarryingObject())
    {
        return;
    }

    if (LiftableComponent* pLiftable = GetCarriedObject())
    {
        pLiftable->VOnDropped(speedX);
    }
    m_CarriedActorId = INVALID_ACTOR_ID;
}

LiftableComponent* ClawControllableComponent::GetCarriedObject()
{
    if (!IsCarryingObject())
    {
        return NULL;
    }

    // Gli oggetti sollevabili si tolgono da soli quando spariscono
    LiftableComponent* pLiftable = LiftableComponent::GetLiftable(m_CarriedActorId);
    if (pLiftable == NULL)
    {
        m_CarriedActorId = INVALID_ACTOR_ID;
    }

    return pLiftable;
}

void ClawControllableComponent::UpdateCarriedObjectPosition()
{
    LiftableComponent* pLiftable = GetCarriedObject();
    if (pLiftable == NULL)
    {
        return;
    }

    // Nella prima immagine Claw afferra soltanto l'oggetto a terra
    const std::string animName = m_pClawAnimationComponent->GetCurrentAnimationName();
    bool bAboveHead = !((animName == "lift" || animName == "ducklift") &&
        m_pClawAnimationComponent->GetCurrentAnimation()->IsAtFirstAnimFrame());

    // In alto, nelle mani di Claw
    Point carryOffset = bAboveHead ? pLiftable->VGetCarryOffset() : pLiftable->VGetGrabOffset();
    if (m_bChargingThrow)
    {
        // Prende la rincorsa: lo porta un po' indietro
        carryOffset += Point(-4, 5);
    }
    if (m_Direction == Direction_Left)
    {
        carryOffset.x *= -1.0;
    }

    pLiftable->VSetCarryPosition(m_pPositionComponent->GetPosition() + carryOffset, m_Direction, bAboveHead);
}

// Con un peso in braccio avanza solo mentre alza il piede: nell'immagine in cui lo appoggia sta fermo
bool ClawControllableComponent::IsCarryStepPaused()
{
    static const uint32 FOOT_DOWN_IMAGE = 48;

    const shared_ptr<Animation> pAnimation = m_pClawAnimationComponent->GetCurrentAnimation();
    return pAnimation && m_pClawAnimationComponent->GetCurrentAnimationName() == "liftwalk" &&
        pAnimation->GetCurrentAnimationFrame()->imageId == FOOT_DOWN_IMAGE;
}

void ClawControllableComponent::SetMovementAnimation(const std::string& animName)
{
    if (!IsCarryingObject())
    {
        m_pClawAnimationComponent->SetAnimation(animName);
        return;
    }

    // Non ci sono salto e caduta con qualcosa in braccio: Claw lo tiene e basta
    m_pClawAnimationComponent->SetAnimation(animName == "walk" ? "liftwalk" : "lift2");
}

void ClawControllableComponent::VOnHealthBelowZero(DamageType damageType, int sourceActorId)
{
    if (m_State == ClawState_Dying)
    {
        return;
    }

    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Claw_Health_Below_Zero(m_pOwner->GetGUID())));

    DropCarriedObject();

    // Punte, acqua e lava lo lasciano dov'e'; tutto il resto lo fa precipitare fuori dallo schermo
    const std::string deathAnimation = damageType == DamageType_DeathTile ? "spikedeath" : "falldeath";
    if (m_pClawAnimationComponent->GetCurrentAnimationName() != deathAnimation)
    {
        m_pClawAnimationComponent->SetAnimation(deathAnimation);
        m_pPhysicsComponent->SetGravityScale(0.0f);
        m_State = ClawState_Dying;
        // Se muore tra le braccia dell'orso per altro (acqua, un colpo), l'orso lo lascia: continuando a stringerlo
        // gli cambiava l'immagine e la morte non finiva mai
        SetHugged(false);

        std::string deathSound = SOUND_CLAW_DEATH_CONVENTIONAL;

        if (damageType != DamageType_DeathTile)
        {
            m_bFallDeath = true;
            m_FallDeathMs = 0;
            m_FallDeathOffset = 0;
            m_FallDeathSpeed = 60;
            m_pRenderComponent->SetZCoord(FALL_DEATH_DEPTH);
        }
        else
        {
            int currentLevel = g_pApp->GetGameLogic()->GetCurrentLevelData()->GetLevelNumber();

            // Il suono e' sempre questo
            deathSound = "/LEVEL" + ToStr(currentLevel) + "/SOUNDS/DEATHTILE.WAV";

            // Se e' caduto in catrame, acqua o simili il corpo si nasconde,
            // perche' e' finito sotto
            if (ClawLevelUtil::CreateSpecialDeathEffect(m_pPositionComponent->GetPosition(), currentLevel) != nullptr)
            {
                m_pRenderComponent->SetVisible(false);
            }
        }
        
        SoundInfo soundInfo(deathSound);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));
    }

    if (m_bIsInBossFight)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Boss_Fight_Ended(false)));
    }
}

void ClawControllableComponent::VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId)
{
    // Se a Claw resta ancora salute
    if (newHealth <= 0) {
        return;
    } 

    if (damageType == DamageType_SirenProjectile) {
        m_pClawAnimationComponent->SetAnimation("freeze");
        AddFrozenTime(1);
        m_State = ClawState_Frozen;
        // E' un caso particolare: conviene uscire subito
        return;
    }

    // L'orso stringe un po' alla volta, senza che Claw barcolli
    if (m_bHugged && damageType == DamageType_None)
    {
        return;
    }

    // Claw e' ferito ma non muore
    if (oldHealth > newHealth)
    {
        SetHugged(false);

        // Se viene colpito gli cade quello che porta
        DropCarriedObject();

        // Un lamento a caso
        int takeDamageSoundIdx = Util::GetRandomNumber(0, m_TakeDamageSoundList.size() - 1);
        SoundInfo soundInfo(m_TakeDamageSoundList[takeDamageSoundIdx]);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));

        m_pHealthComponent->ProtectAfterHit(damageType, sourceActorId);
        m_TakeDamageTimeLeftMs = m_TakeDamageDuration;
        if (m_State == ClawState_TakingDamage)
        {
            // Sta gia' barcollando: perde vita ma non ricomincia da capo
            Util::PlayRandomHitSound();
            return;
        }

        // La stella nasce sul corpo di Claw, all'altezza del colpo, un po' verso chi lo ha ferito
        const SDL_Rect clawRect = EncounterUtil::GetClawRect();
        Point burstPlace(m_pPositionComponent->GetX(),
            (std::min)((std::max)(impactPoint.y, (double)clawRect.y), (double)(clawRect.y + clawRect.h)));

        // A terra il colpo lo spinge via da chi lo ha ferito
        m_KnockbackSpeed = 0.0;
        if (m_pPhysicsComponent->IsOnGround() && m_State != ClawState_HoldingRope)
        {
            StrongActorPtr pSource = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(sourceActorId));
            // Conta dove sta il colpo, non chi lo ha sparato: la palla puo' arrivare dall'altra parte
            const double sourceX = damageType != DamageType_Bullet && pSource && pSource->GetPositionComponent() ?
                pSource->GetPositionComponent()->GetX() : impactPoint.x;
            const double speed = 200.0 / METERS_TO_PIXELS;
            m_KnockbackSpeed = sourceX < m_pPositionComponent->GetX() ? speed : -speed;
            burstPlace.x += m_KnockbackSpeed > 0.0 ? -4 : 4;
        }

        // Chi e' appeso alla corda la lascia
        if (m_State == ClawState_HoldingRope)
        {
            VDetachFromRope();
        }

        m_pPhysicsComponent->SetGravityScale(0.0f);
        
        m_State = ClawState_TakingDamage;
        m_pClawAnimationComponent->SetAnimation(Util::GetRandomNumber(0, 1) == 0 ? "damage1" : "damage2");

        // Mostra il colpo nel punto giusto
        ActorTemplates::CreateHitBurst(m_pOwner.get(), burstPlace, true);
        Util::PlayRandomHitSound();
    }
}

double ClawControllableComponent::GetKnockbackSpeed()
{
    // Scivola solo durante la prima immagine del colpo
    const std::string animName = m_pClawAnimationComponent->GetCurrentAnimationName();
    if (m_State != ClawState_TakingDamage || (animName != "damage1" && animName != "damage2") ||
        !m_pClawAnimationComponent->GetCurrentAnimation()->IsAtFirstAnimFrame())
    {
        return 0.0;
    }
    return m_KnockbackSpeed;
}

bool ClawControllableComponent::IsDucking()
{
    return (m_State == ClawState_Ducking ||
        m_State == ClawState_DuckAttacking ||
        m_State == ClawState_DuckShooting);
}

// Claw si abbassa
void ClawControllableComponent::OnDuck()
{
    if (IsDying())
    {
        return;
    }

    if (!IsDucking())
    {
        m_pClawAnimationComponent->SetAnimation("duck");
        m_State = ClawState_Ducking;
    }
}

// Claw si rialza
void ClawControllableComponent::OnStand()
{
    if (IsDying())
    {
        return;
    }

    m_State = ClawState_Standing;
    SetCurrentPhysicsState();
}

bool ClawControllableComponent::IsClimbing()
{
    return m_pClawAnimationComponent->GetCurrentAnimationName().find("climb") != std::string::npos &&
        !m_pClawAnimationComponent->GetCurrentAnimation()->IsPaused();
}

// Claw si aggrappa alla corda
void ClawControllableComponent::VOnAttachedToRope()
{
    if (IsDying())
    {
        return;
    }

    DropCarriedObject();

    m_pClawAnimationComponent->SetAnimation("swing");
    m_pPhysicsComponent->SetGravityScale(0.0f);

    m_State = ClawState_HoldingRope;

    m_pPhysicsComponent->OnAttachedToRope();
}

// Claw lascia la corda con un salto
void ClawControllableComponent::VDetachFromRope()
{
    if (IsDying())
    {
        return;
    }

    m_State = ClawState_Jumping;
    m_pPhysicsComponent->RestoreGravityScale();

    SetCurrentPhysicsState();

    m_pPhysicsComponent->OnDetachedFromRope();
}

void ClawControllableComponent::BossFightStartedDelegate(IEventDataPtr pEvent)
{
    m_bIsInBossFight = true;
}

void ClawControllableComponent::BossFightEndedDelegate(IEventDataPtr pEvent)
{
    m_bIsInBossFight = false;
}

bool ClawControllableComponent::OnClawKilledEnemy(DamageType killDamageType, Actor* pKilledEnemyActor)
{
    assert(pKilledEnemyActor != NULL);

    static std::vector<std::string> s_OnEnemyKillSoundList =
    {
        SOUND_CLAW_KILL_MELEE1,
        SOUND_CLAW_KILL_MELEE2,
        SOUND_CLAW_KILL_MELEE3,
        SOUND_CLAW_KILL_MELEE4,
        SOUND_CLAW_KILL_MELEE5,
        SOUND_CLAW_KILL_MELEE6,
        SOUND_CLAW_LAND_LOVER1_SHORT,
        SOUND_CLAW_LAND_LOVER2_LONG,
        "/CLAW/SOUNDS/1110033.WAV",
        "/CLAW/SOUNDS/1110063.WAV"
    };

    if (!Util::RollDice(25))
    {
        return false;
    }
    // Anche se Claw sta gia' parlando, il nemico resta muto
    if (killDamageType == DamageType_MeleeAttack || killDamageType == DamageType_Bullet || killDamageType == DamageType_Magic)
    {
        Say(100, s_OnEnemyKillSoundList[Util::GetRandomNumber(0, (int)s_OnEnemyKillSoundList.size() - 1)]);
    }
    return true;
}

//=====================================================================================================================
// Quello che serve ai nemici
//=====================================================================================================================

// I nemici vedono arrivare il colpo solo finche' non e' partito
bool ClawControllableComponent::IsAttackingWithSword() const
{
    return m_FramesSinceAttack < 0 && (m_State == ClawState_Attacking ||
        m_State == ClawState_JumpAttacking ||
        (m_State == ClawState_DuckAttacking && m_pClawAnimationComponent->GetCurrentAnimationName() == "duckswipe"));
}

// Vale per ogni arma: anche la pistola, la magia e la dinamite fanno scansare i nemici
bool ClawControllableComponent::IsAboutToHit() const
{
    return IsAttackingWithSword() || (m_FramesSinceAttack < 0 && (m_State == ClawState_Shooting ||
        m_State == ClawState_DuckShooting || m_State == ClawState_JumpShooting));
}

bool ClawControllableComponent::IsPunching() const
{
    const std::string name = m_pClawAnimationComponent->GetCurrentAnimationName();
    return m_State == ClawState_Attacking && (name == "punch" || name == "uppercut" || name == "kick");
}

bool ClawControllableComponent::IsUppercut() const
{
    return m_State == ClawState_Attacking && m_pClawAnimationComponent->GetCurrentAnimationName() == "uppercut";
}

bool ClawControllableComponent::IsOnFeet()
{
    return m_pPhysicsComponent->IsOnGround() && !IsDucking() && !IsDying();
}

bool ClawControllableComponent::CanBeHugged()
{
    // L'orso lo abbraccia anche mentre barcolla per un colpo
    return !m_bHugged && !IsDying() && m_State != ClawState_Frozen && (m_State == ClawState_TakingDamage || !m_bFrozen);
}

void ClawControllableComponent::SetHugged(bool bHugged)
{
    // Un orso non puo' afferrarlo mentre muore, se no la morte non finirebbe
    if (bHugged == m_bHugged || (bHugged && IsDying()))
    {
        return;
    }
    m_bHugged = bHugged;
    m_HugKeyPresses = 0;
    SetFrozen(bHugged);
    if (bHugged)
    {
        DropCarriedObject();
        if (m_State == ClawState_HoldingRope)
        {
            VDetachFromRope();
        }
        if (m_State == ClawState_TakingDamage)
        {
            m_State = ClawState_Standing;
            m_pPhysicsComponent->RestoreGravityScale();
        }
        m_pPhysicsComponent->SetVelocity(Point(0, 0));
    }
    else if (!IsDying() && m_State != ClawState_TakingDamage)
    {
        m_State = ClawState_Standing;
        SetCurrentPhysicsState();
    }
}

void ClawControllableComponent::MoveHugged(const Point& position, bool bFacingRight)
{
    m_Direction = bFacingRight ? Direction_Right : Direction_Left;
    m_pRenderComponent->SetMirrored(!bFacingRight);
    g_pApp->GetGameLogic()->VGetGamePhysics()->VSetPosition(m_pOwner->GetGUID(), position);
}

// Immagine di Claw stretto da un nemico
void ClawControllableComponent::ShowHugImage(int imageId)
{
    if (m_bHugged && !IsDying())
    {
        m_pClawAnimationComponent->SetAnimation("hug" + ToStr(imageId));
    }
}

// Usa uno dei tasti premuti per liberarsi, falso se non ce ne sono
bool ClawControllableComponent::TakeHugKeyPress()
{
    if (m_HugKeyPresses <= 0)
    {
        return false;
    }
    m_HugKeyPresses--;
    return true;
}
