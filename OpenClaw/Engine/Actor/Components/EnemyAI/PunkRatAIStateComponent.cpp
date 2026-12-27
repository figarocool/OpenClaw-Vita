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

// Il ratto col cannone comincia andando verso destra
PunkRatAIStateComponent::PunkRatAIStateComponent()
    :
    BaseEnemyAIStateComponent("PunkRatAI"),
    m_CannonActorProto(ActorPrototype_None),
    m_ProjectileActorPrototype(ActorPrototype_None),
    m_Phase(Phase_WalkRight),
    m_bAnimationEnded(false),
    m_bFiresLeft(false),
    m_ThinkTime(0)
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

// Crea il cannone accanto al ratto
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
    // Non tocca il pavimento ne' il cannone, che altrimenti lo spingerebbe in alto
    const uint32_t SOLID_MASK = 1793;           // la stessa di BASE_ENEMY.XML
    const uint32_t GHOST_MASK = 0x40000000;     // non tocca niente
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    std::vector<std::pair<uint32_t, uint32_t>> filters = pPhysics->VGetCollisionFilters(m_pOwner->GetGUID());
    for (std::pair<uint32_t, uint32_t>& filter : filters)
    {
        if (filter.second == SOLID_MASK)
        {
            filter.second = GHOST_MASK;
        }
    }
    pPhysics->VSetCollisionFilters(m_pOwner->GetGUID(), filters);
    Walk(true);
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

    // Finito il contraccolpo riparte subito
    if (m_Phase == Phase_Recoil && m_bAnimationEnded)
    {
        Walk(!m_bFiresLeft);
    }

    if (m_Phase == Phase_WalkLeft || m_Phase == Phase_WalkRight)
    {
        const bool bGoRight = m_Phase == Phase_WalkRight;
        // Resta sempre alla quota scritta nel livello e si ferma giusto sul bordo
        const double border = m_Start.x + (bGoRight ? 15 : -30);
        const double step = WALK_SPEED * 75.0 * msDiff / 1000.0;
        const double newX = bGoRight ? (std::min)(x + step, border) : (std::max)(x - step, border);
        pPhysics->VSetLinearSpeed(id, Point(0, 0));
        EncounterUtil::MoveActor(m_pOwner.get(), Point(newX, m_Start.y));

        m_ThinkTime += msDiff;
        if (m_ThinkTime < 64)
        {
            return;
        }
        m_ThinkTime %= 64;

        // Una volta su dieci squittisce
        if (Util::GetRandomNumber(1, 10) == 1)
        {
            Util::PlaySimpleSound("/GAME/SOUNDS/EEHH.WAV");
        }
        if (newX != border)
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
        pPhysics->VSetLinearSpeed(id, Point(0, 0));
        EncounterUtil::MoveActor(m_pOwner.get(), Point(x, m_Start.y));
        if (m_bAnimationEnded)
        {
            m_Phase = Phase_Recoil;
            m_bAnimationEnded = false;
            FireCannon();
            EncounterUtil::PlayAnimation(m_pAnimationComponent, "recoil");
        }
        return;
    }

    // Durante il contraccolpo resta fermo dov'e'
    pPhysics->VSetLinearSpeed(id, Point(0, 0));
    EncounterUtil::MoveActor(m_pOwner.get(), Point(x, m_Start.y));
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
        StrongActorPtr pBall = ActorTemplates::CreateActor_Projectile(
            m_ProjectileActorPrototype, position, m_bFiresLeft ? Direction_Left : Direction_Right, m_pOwner->GetGUID());
        if (ActorRenderComponent* pRender = pBall ? pBall->GetRawComponent<ActorRenderComponent>() : NULL)
        {
            // La palla esce dal cannone, che sta gia' un gradino dietro al topo
            pRender->SetZCoord(ActorRenderComponent::GetDepthOf(m_pOwner) - 2);
        }
    }
}

void PunkRatAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    m_bAnimationEnded = true;
}
