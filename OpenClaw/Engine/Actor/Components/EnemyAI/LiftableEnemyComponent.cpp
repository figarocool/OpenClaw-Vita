#include "LiftableEnemyComponent.h"
#include "EnemyAIComponent.h"
#include "EnemyAIStateComponent.h"
#include "EnemyBrain.h"
#include "../AnimationComponent.h"
#include "../PositionComponent.h"
#include "../PhysicsComponent.h"
#include "../RenderComponent.h"
#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"
#include "../../../SoundStrings.h"
#include "../../../Util/Util.h"

const char* LiftableEnemyComponent::g_Name = "LiftableEnemyComponent";

LiftableEnemyComponent::LiftableEnemyComponent()
    :
    m_ThrowSpeed(Point(7.0, -1.5)),
    m_ThrowPower(0),
    m_CarryOffset(Point(5, -78)),
    m_ThrowGravityScale(2000.0f / 75.0f / 9.8f),
    // Chi viene lanciato perde 4, chi viene colpito perde quanto il lanciato toglie con un attacco
    // (quasi sempre 10)
    m_ThrowDamage(10),
    m_ThrowSelfDamage(4),
    m_MaxFlyTime(2000),
    m_MaxBounces(2),
    m_BounceSpeedFactor(1.0f / 3.0f),
    m_PauseTime(500),
    m_RecoveryTime(1500),
    m_State(LiftableEnemyState_Free),
    m_bHasLiftAnimations(false),
    m_CarrierActorId(INVALID_ACTOR_ID),
    m_bCarryPositionSet(false),
    m_ThrowDirection(Direction_Right),
    m_FlyTime(0),
    m_BounceCount(0),
    m_RestTime(0),
    m_PauseTimeLeft(0),
    m_RecoveryTimeLeft(0),
    m_bPendingLift(false),
    m_bPendingThrow(false),
    m_bPendingDrop(false),
    m_bDropped(false),
    m_DropSpeedX(0),
    m_bPendingLanding(false),
    m_bPendingWallHit(false),
    m_pAnimationComponent(NULL),
    m_pHealthComponent(NULL),
    m_pEnemyAIComponent(NULL)
{ }

// Non c'e' niente da liberare
LiftableEnemyComponent::~LiftableEnemyComponent()
{ }

bool LiftableEnemyComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!m_pPhysics)
    {
        LOG_WARNING("Attemtping to create liftable enemy component without valid physics");
        return false;
    }

    ParseValueFromXmlElem(&m_ThrowSpeed, pData->FirstChildElement("ThrowSpeed"), "x", "y");
    ParseValueFromXmlElem(&m_CarryOffset, pData->FirstChildElement("CarryOffset"), "x", "y");
    ParseValueFromXmlElem(&m_ThrowGravityScale, pData->FirstChildElement("ThrowGravityScale"));
    ParseValueFromXmlElem(&m_ThrowDamage, pData->FirstChildElement("ThrowDamage"));
    ParseValueFromXmlElem(&m_ThrowSelfDamage, pData->FirstChildElement("ThrowSelfDamage"));
    ParseValueFromXmlElem(&m_MaxFlyTime, pData->FirstChildElement("MaxFlyTime"));
    ParseValueFromXmlElem(&m_MaxBounces, pData->FirstChildElement("MaxBounces"));
    ParseValueFromXmlElem(&m_BounceSpeedFactor, pData->FirstChildElement("BounceSpeedFactor"));
    ParseValueFromXmlElem(&m_PauseTime, pData->FirstChildElement("PauseTime"));
    ParseValueFromXmlElem(&m_RecoveryTime, pData->FirstChildElement("RecoveryTime"));

    return true;
}

void LiftableEnemyComponent::VPostInit()
{
    LiftableComponent::VPostInit();

    m_pAnimationComponent = MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>()).get();
    m_pHealthComponent = MakeStrongPtr(m_pOwner->GetComponent<HealthComponent>()).get();
    m_pEnemyAIComponent = MakeStrongPtr(m_pOwner->GetComponent<EnemyAIComponent>()).get();
    assert(m_pAnimationComponent != NULL);
    assert(m_pHealthComponent != NULL);
    assert(m_pEnemyAIComponent != NULL);

    m_pHealthComponent->AddObserver(this);

    // Nei primi livelli l'animazione si chiama "lifted", negli altri "lifted1"
    std::string liftedAnim = "lifted";
    std::string liftedAnim1 = "lifted1";
    std::string carriedAnim = "lifted2";
    std::string thrownAnim = "thrown";
    if (m_pAnimationComponent->HasAnimation(liftedAnim))
    {
        m_LiftedAnimation = liftedAnim;
    }
    else if (m_pAnimationComponent->HasAnimation(liftedAnim1))
    {
        m_LiftedAnimation = liftedAnim1;
    }
    if (m_pAnimationComponent->HasAnimation(carriedAnim))
    {
        m_CarriedAnimation = carriedAnim;
    }
    if (m_pAnimationComponent->HasAnimation(thrownAnim))
    {
        m_ThrownAnimation = thrownAnim;
    }

    // Chi non ha tutte le animazioni non si puo' sollevare
    m_bHasLiftAnimations = !m_LiftedAnimation.empty() && !m_CarriedAnimation.empty() && !m_ThrownAnimation.empty();
}

// Riscrive i dati nell'XML
TiXmlElement* LiftableEnemyComponent::VGenerateXml()
{
    TiXmlElement* pBaseElement = new TiXmlElement(VGetName());

    XML_ADD_2_PARAM_ELEMENT("ThrowSpeed", "x", ToStr(m_ThrowSpeed.x).c_str(), "y", ToStr(m_ThrowSpeed.y).c_str(), pBaseElement);
    XML_ADD_2_PARAM_ELEMENT("CarryOffset", "x", ToStr(m_CarryOffset.x).c_str(), "y", ToStr(m_CarryOffset.y).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("ThrowGravityScale", ToStr(m_ThrowGravityScale).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("ThrowDamage", ToStr(m_ThrowDamage).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("ThrowSelfDamage", ToStr(m_ThrowSelfDamage).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("MaxFlyTime", ToStr(m_MaxFlyTime).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("MaxBounces", ToStr(m_MaxBounces).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("BounceSpeedFactor", ToStr(m_BounceSpeedFactor).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("PauseTime", ToStr(m_PauseTime).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("RecoveryTime", ToStr(m_RecoveryTime).c_str(), pBaseElement);

    return pBaseElement;
}

void LiftableEnemyComponent::VUpdate(uint32 msDiff)
{
    if (m_State == LiftableEnemyState_Dead)
    {
        return;
    }

    const uint32 enemyId = m_pOwner->GetGUID();

    if (m_RecoveryTimeLeft > 0)
    {
        m_RecoveryTimeLeft -= msDiff;
    }

    if (m_bPendingLift)
    {
        m_bPendingLift = false;

        // Finche' e' in braccio non partecipa alla fisica: segue Claw
        m_pPhysics->VSetLinearSpeed(enemyId, Point(0, 0));
        m_pPhysics->VDeactivate(enemyId);
    }

    if (m_State == LiftableEnemyState_Carried && m_bCarryPositionSet)
    {
        m_pPhysics->VSetPosition(enemyId, m_CarryPosition);
    }

    if (m_bPendingDrop && !m_bCarryPositionSet)
    {
        // Mollato prima ancora di alzarlo da terra
        m_bPendingDrop = false;
        m_pPhysics->VActivate(enemyId);
        m_pPhysics->VSetLinearSpeed(enemyId, Point(0, 0));
        m_State = LiftableEnemyState_Free;
        m_pEnemyAIComponent->SetLifted(false);
    }

    if (m_bPendingThrow || m_bPendingDrop)
    {
        // Se gli e' scappato di mano cade dritto, ma per il resto e' come un lancio
        m_bDropped = m_bPendingDrop;
        m_bPendingThrow = false;
        m_bPendingDrop = false;

        const Point speed = m_bDropped ? Point(m_DropSpeedX, 0) : GetThrowSpeed(m_ThrowDirection, m_ThrowPower);

        m_pPhysics->VSetPosition(enemyId, m_CarryPosition);
        m_pPhysics->VActivate(enemyId);
        // Da rimettere a posto quando si rialza, perche' puo' sopravvivere al lancio
        m_SavedCollisionFilters = m_pPhysics->VGetCollisionFilters(enemyId);
        std::vector<std::pair<uint32_t, uint32_t>> thrownFilters = m_SavedCollisionFilters;
        for (auto& filter : thrownFilters)
        {
            const uint32_t clawFlags = CollisionFlag_Controller | CollisionFlag_InvisibleController;
            if ((filter.second & ~clawFlags) == 0)
            {
                // Durante il volo i sensori che cercano Claw non devono sentire niente
                filter.second = 0;
            }
            else
            {
                // In volo vale come un proiettile, cosi' colpisce gli altri nemici
                if (filter.first & CollisionFlag_DynamicActor)
                {
                    filter.first = (filter.first & ~CollisionFlag_DynamicActor) | CollisionFlag_Bullet;
                }
                filter.second = CollisionFlag_Solid |
                    CollisionFlag_Ground |
                    CollisionFlag_Death |
                    CollisionFlag_DynamicActor |
                    CollisionFlag_Crate |
                    CollisionFlag_PowderKeg;
            }
        }
        m_pPhysics->VSetCollisionFilters(enemyId, thrownFilters);
        m_pPhysics->VSetGravityScale(enemyId, m_ThrowGravityScale);
        m_pPhysics->VSetLinearSpeed(enemyId, speed);

        m_pAnimationComponent->SetAnimation(m_ThrownAnimation);

        m_FlyTime = 0;
        m_BounceCount = 0;
        m_RestTime = 0;
        m_HitActorIds.clear();
        m_State = LiftableEnemyState_Thrown;
    }

    // Nemici, casse e barili attraversati perdono il danno del suo colpo e lui va avanti
    for (uint32 hitActorId : m_PendingHitActorIds)
    {
        StrongActorPtr pHitActor = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(hitActorId));
        shared_ptr<HealthComponent> pHitHealth = pHitActor ? MakeStrongPtr(pHitActor->GetComponent<HealthComponent>()) : nullptr;
        if (pHitHealth)
        {
            pHitHealth->AddHealth(-1 * m_ThrowDamage, DamageType_MeleeAttack, m_pOwner->GetPositionComponent()->GetPosition(), m_CarrierActorId);
        }
    }
    m_PendingHitActorIds.clear();

    if (m_State == LiftableEnemyState_Thrown)
    {
        if (m_bPendingWallHit)
        {
            m_bPendingWallHit = false;

            // Contro un muro si ferma e cade giu'
            Point velocity = m_pPhysics->VGetVelocity(enemyId);
            m_pPhysics->VSetLinearSpeed(enemyId, Point(0, velocity.y > 0 ? velocity.y : 0));
        }

        // L'ultimo rimbalzo puo' non staccarsi da terra: se e' fermo, e' atterrato
        if (m_BounceCount > 0 && !m_bPendingLanding)
        {
            Point velocity = m_pPhysics->VGetVelocity(enemyId);
            m_RestTime = fabs(velocity.y) < 0.05 ? m_RestTime + msDiff : 0;
            if (m_RestTime > 100)
            {
                m_LandingVelocity = velocity;
                m_bPendingLanding = true;
            }
        }

        if (m_bPendingLanding)
        {
            m_bPendingLanding = false;
            m_RestTime = 0;
            m_BounceCount++;
            if (m_BounceCount == 1)
            {
                Util::PlaySimpleSound(SOUND_GAME_THROWN_LANDING);
            }

            if (m_BounceCount <= m_MaxBounces)
            {
                // Rimbalza con un terzo della velocita'
                Point bounceSpeed(
                    m_LandingVelocity.x * m_BounceSpeedFactor,
                    -1.0 * fabs(m_LandingVelocity.y) * m_BounceSpeedFactor);
                m_pPhysics->VSetLinearSpeed(enemyId, bounceSpeed);
            }
            else
            {
                // Si ferma e resta a terra per un po'
                m_pPhysics->VSetLinearSpeed(enemyId, Point(0, 0));
                m_PauseTimeLeft = m_PauseTime;
                m_State = LiftableEnemyState_Paused;
            }
        }
        else if (m_BounceCount == 0)
        {
            // Ancora in aria molto dopo il lancio: e' caduto chissa' dove
            m_FlyTime += msDiff;
            if (m_FlyTime > m_MaxFlyTime)
            {
                m_pHealthComponent->AddHealth(
                    -1 * (m_pHealthComponent->GetHealth() + 1),
                    DamageType_MeleeAttack,
                    m_pOwner->GetPositionComponent()->GetPosition(),
                    m_CarrierActorId);
                return;
            }
        }
    }

    if (m_State == LiftableEnemyState_Paused)
    {
        m_bPendingLanding = m_bPendingWallHit = false;

        m_PauseTimeLeft -= msDiff;
        if (m_PauseTimeLeft <= 0)
        {
            Recover();
        }
    }
}

void LiftableEnemyComponent::Recover()
{
    const uint32 enemyId = m_pOwner->GetGUID();
    Point position = m_pOwner->GetPositionComponent()->GetPosition();

    // Torna un nemico normale...
    m_pPhysics->VSetCollisionFilters(enemyId, m_SavedCollisionFilters);
    m_pOwner->GetPhysicsComponent()->RestoreGravityScale();

    m_State = LiftableEnemyState_Free;
    m_RecoveryTimeLeft = m_RecoveryTime;
    m_pEnemyAIComponent->SetLifted(false);

    // ... e perde un po' di vita. Il danno lo interrompe come un colpo normale, e puo' anche ucciderlo
    // (chi ha un EnemyBrain non lo puo' parare: non e' una sciabolata)
    EnemyBrain* pBrain = m_pEnemyAIComponent->GetBrain();
    if (!m_bDropped)
    {
        m_pHealthComponent->AddHealth(-1 * m_ThrowSelfDamage,
            pBrain != NULL ? DamageType_None : DamageType_MeleeAttack, position, m_CarrierActorId);
    }
    if (pBrain != NULL)
    {
        pBrain->OnThrownLanded();
    }
}

void LiftableEnemyComponent::VOnHealthBelowZero(DamageType damageType, int sourceActorId)
{
    m_State = LiftableEnemyState_Dead;
    m_bPendingLift = m_bPendingThrow = m_bPendingDrop = m_bPendingLanding = m_bPendingWallHit = false;
}

bool LiftableEnemyComponent::VCanBeLifted()
{
    if (!m_bHasLiftAnimations ||
        m_State != LiftableEnemyState_Free ||
        m_bPendingDrop ||
        m_RecoveryTimeLeft > 0 ||
        m_pEnemyAIComponent->IsDead() ||
        m_pEnemyAIComponent->IsLifted() ||
        m_pHealthComponent->GetHealth() <= 0)
    {
        return false;
    }

    if (m_pEnemyAIComponent->GetBrain() != NULL)
    {
        return m_pEnemyAIComponent->GetBrain()->CanBeGrabbed();
    }

    // Non si afferra un nemico a meta' di un colpo o di un salto
    if (BaseEnemyAIStateComponent* pState = m_pEnemyAIComponent->GetCurrentState())
    {
        EnemyAIState stateType = pState->VGetStateType();
        if (stateType == EnemyAIState_Falling ||
            stateType == EnemyAIState_DiveAttacking)
        {
            return false;
        }

        bool bIsAttacking = stateType == EnemyAIState_MeleeAttacking ||
            stateType == EnemyAIState_DuckMeleeAttacking ||
            stateType == EnemyAIState_RangedAttacking ||
            stateType == EnemyAIState_DuckRangedAttacking;
        // Lo protegge solo la prima meta' dell'animazione, quando la lama gira. Il resto del colpo
        // e la pausa prima del prossimo no, se no non lo si prenderebbe mai
        if (bIsAttacking)
        {
            shared_ptr<Animation> pAnimation = m_pAnimationComponent->GetCurrentAnimation();
            bool bIsSwinging = !pAnimation->IsDelayed() &&
                (pAnimation->GetCurrentAnimationFrame()->idx * 2 < pAnimation->GetAnimFrames().size());
            if (bIsSwinging)
            {
                return false;
            }
        }
    }

    return true;
}

void LiftableEnemyComponent::VOnLifted(int carrierActorId)
{
    assert(VCanBeLifted());

    m_CarrierActorId = carrierActorId;
    m_CarryPosition = m_pOwner->GetPositionComponent()->GetPosition();
    m_bCarryPositionSet = false;
    m_State = LiftableEnemyState_Carried;
    m_bPendingLift = true;

    // Smette subito di pensare: non deve colpire Claw mentre viene preso
    m_pEnemyAIComponent->SetLifted(true);
    if (EnemyBrain* pBrain = m_pEnemyAIComponent->GetBrain())
    {
        pBrain->OnLifted();
    }

    m_pAnimationComponent->SetAnimation(m_LiftedAnimation);
    m_pAnimationComponent->ResumeAnimation();
}

// Claw lo tiene sopra la testa: il nemico si dimena
void LiftableEnemyComponent::VSetCarryPosition(const Point& position, Direction carrierDirection, bool bAboveHead)
{
    if (m_State != LiftableEnemyState_Carried || !bAboveHead)
    {
        return;
    }

    m_CarryPosition = position;
    m_bCarryPositionSet = true;

    m_pAnimationComponent->SetAnimation(m_CarriedAnimation);
    m_pAnimationComponent->ResumeAnimation();
}

// Claw lo tira
void LiftableEnemyComponent::VOnThrown(Direction direction, int power)
{
    if (m_State != LiftableEnemyState_Carried)
    {
        return;
    }

    m_ThrowDirection = direction;
    m_ThrowPower = power;
    m_bPendingThrow = true;
}

// Claw lo lascia cadere
void LiftableEnemyComponent::VOnDropped(double speedX)
{
    if (m_State != LiftableEnemyState_Carried)
    {
        return;
    }

    m_DropSpeedX = speedX;
    m_bPendingDrop = true;
}

bool LiftableEnemyComponent::VIsImpactFixture(FixtureType fixtureType) const
{
    // Solo il corpo, non i sensori che cercano Claw
    return fixtureType == FixtureType_EnemyAI;
}

// Tirato, ha sbattuto contro qualcuno, un muro o il pavimento
void LiftableEnemyComponent::VOnThrownImpact(Actor* pOtherActor, bool bLanded, const Point& impactVelocity)
{
    if (m_State != LiftableEnemyState_Thrown)
    {
        return;
    }

    if (pOtherActor != NULL)
    {
        uint32 hitActorId = pOtherActor->GetGUID();
        if (std::find(m_HitActorIds.begin(), m_HitActorIds.end(), hitActorId) == m_HitActorIds.end())
        {
            m_HitActorIds.push_back(hitActorId);
            m_PendingHitActorIds.push_back(hitActorId);
        }
        return;
    }

    if (bLanded)
    {
        m_LandingVelocity = impactVelocity;
        m_bPendingLanding = true;
    }
    else
    {
        m_bPendingWallHit = true;
    }
}
