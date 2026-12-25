#include "PunkRatAIStateComponent.h"
#include "../../Actor.h"
#include "../ControllerComponents/PowerupComponent.h"
#include "../EncounterUtil.h"
#include "../PositionComponent.h"
#include "../RenderComponent.h"

#include "../../../GameApp/BaseGameLogic.h"
#include "../../../GameApp/BaseGameApp.h"

const char* PunkRatAIStateComponent::g_Name = "PunkRatAIStateComponent";

static const double WALK_SPEED = 60.0 / 75.0;

PunkRatAIStateComponent::PunkRatAIStateComponent()
    :
    BaseEnemyAIStateComponent("PunkRatAI"),
    m_CannonActorProto(ActorPrototype_None),
    m_ProjectileActorPrototype(ActorPrototype_None),
    m_Phase(Phase_WalkRight),
    m_bAnimationEnded(false),
    m_bFiresLeft(false)
{ }

PunkRatAIStateComponent::~PunkRatAIStateComponent()
{ }

bool PunkRatAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    std::string proto;
    DO_AND_CHECK(ParseValueFromXmlElem(&proto, pData->FirstChildElement("CannonActorPrototype")));
    m_CannonActorProto = StringToEnum_ActorPrototype(proto);
    DO_AND_CHECK(ParseValueFromXmlElem(&proto, pData->FirstChildElement("ProjectileActorPrototype")));
    m_ProjectileActorPrototype = StringToEnum_ActorPrototype(proto);
    return true;
}

void PunkRatAIStateComponent::VPostInit()
{
    BaseEnemyAIStateComponent::VPostInit();

    m_bFiresLeft = m_pRenderComponent->IsMirrored();
    m_Start = m_pPositionComponent->GetPosition();

    StrongActorPtr pCannon = ActorTemplates::CreateActor(m_CannonActorProto, m_Start + Point(m_bFiresLeft ? -20 : 0, 15));
    pCannon->GetRawComponent<ActorRenderComponent>(true)->SetMirrored(m_bFiresLeft);
    pCannon->GetRawComponent<AnimationComponent>(true)->SetAnimation("home");
    m_pCannon = pCannon;

    m_pAnimationComponent->AddObserver(this);
}

void PunkRatAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
    m_Start.y = m_pPositionComponent->GetY();
    Walk(!m_bFiresLeft);
}

void PunkRatAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
}

void PunkRatAIStateComponent::Walk(bool bGoRight)
{
    m_Phase = bGoRight ? Phase_WalkRight : Phase_WalkLeft;
    m_pAnimationComponent->SetAnimation("walk");
}

bool PunkRatAIStateComponent::IsClawInvisible() const
{
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    return pClaw && pClaw->GetRawComponent<PowerupComponent>(true)->HasPowerup(PowerupType_Invisibility);
}

void PunkRatAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive)
    {
        return;
    }

    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    const uint32 id = m_pOwner->GetGUID();
    const double x = m_pPositionComponent->GetX();

    if (m_Phase == Phase_WalkLeft || m_Phase == Phase_WalkRight)
    {
        const bool bGoRight = m_Phase == Phase_WalkRight;
        pPhysics->VSetLinearSpeed(id, Point(bGoRight ? WALK_SPEED : -WALK_SPEED, pPhysics->VGetVelocity(id).y));

        if (bGoRight ? x < m_Start.x + 15 : x > m_Start.x - 30)
        {
            return;
        }
        // Con Claw invisibile continua a camminare senza sparare
        if (bGoRight == m_bFiresLeft && !IsClawInvisible())
        {
            m_Phase = Phase_Strike;
            m_bAnimationEnded = false;
            EncounterUtil::PlayAnimation(m_pAnimationComponent, "strike");
        }
        else
        {
            Walk(!bGoRight);
        }
        return;
    }

    if (m_Phase == Phase_Strike)
    {
        pPhysics->VSetLinearSpeed(id, Point(0, pPhysics->VGetVelocity(id).y));
        if (m_bAnimationEnded)
        {
            m_Start.y = m_pPositionComponent->GetY();
            m_Phase = Phase_Recoil;
            m_bAnimationEnded = false;
            FireCannon();
            EncounterUtil::PlayAnimation(m_pAnimationComponent, "recoil");
        }
        return;
    }

    // Il contraccolpo: su di 40 punti, poi di 20, poi di nuovo a terra
    static const int s_Hop[3] = { -40, -20, 0 };
    const uint32 frame = m_pAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->idx;
    pPhysics->VSetLinearSpeed(id, Point(0, 0));
    EncounterUtil::MoveActor(m_pOwner.get(), Point(x, m_Start.y + (m_bAnimationEnded ? 0 : s_Hop[(std::min)(frame, 2u)])));
    if (m_bAnimationEnded)
    {
        Walk(!m_bFiresLeft);
    }
}

void PunkRatAIStateComponent::FireCannon()
{
    if (StrongActorPtr pCannon = m_pCannon.lock())
    {
        AnimationComponent* pAnimation = pCannon->GetRawComponent<AnimationComponent>(true);
        EncounterUtil::PlayAnimation(pAnimation, "firing");
        pAnimation->ResumeAnimation();
    }

    const Point position(m_Start.x + (m_bFiresLeft ? -70 : 50), m_Start.y + 25);
    if (EncounterUtil::IsNearCamera(position))
    {
        ActorTemplates::CreateActor_Projectile(
            m_ProjectileActorPrototype, position, m_bFiresLeft ? Direction_Left : Direction_Right, m_pOwner->GetGUID());
    }
}

void PunkRatAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    m_bAnimationEnded = true;
}
