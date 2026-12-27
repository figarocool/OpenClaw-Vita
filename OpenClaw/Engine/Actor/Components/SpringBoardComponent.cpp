#include "SpringBoardComponent.h"
#include "PositionComponent.h"
#include "PhysicsComponent.h"
#include "TriggerComponents/TriggerComponent.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

#include "../../Events/Events.h"
#include "../../Events/EventMgr.h"

const char* SpringBoardComponent::g_Name = "SpringBoardComponent";

SpringBoardComponent::SpringBoardComponent()
    :
    m_bSpringing(false),
    m_WaitTime(0),
    m_pAnimationComponent(NULL)
{

}

// Legge spinta e animazioni della pedana
bool SpringBoardComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    assert(m_pPhysics != nullptr);

    m_Properties.LoadFromXml(pData, true);

    return true;
}

// Prepara l'animazione da ferma e la zona che sente Claw
void SpringBoardComponent::VPostInit()
{
    m_pAnimationComponent = MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>()).get();
    assert(m_pAnimationComponent != nullptr);

    if (m_Properties.idleAnimName == "NONE")
    {
        std::shared_ptr<Animation> pIdleAnim = Animation::CreateAnimation(1, 0, "NONE", m_pAnimationComponent);
        assert(pIdleAnim);
        DO_AND_CHECK(m_pAnimationComponent->AddAnimation("NONE", pIdleAnim));
    }

    m_pAnimationComponent->AddObserver(this);
    m_pAnimationComponent->SetAnimation(m_Properties.idleAnimName);

    if (auto pTriggerComp = MakeStrongPtr(m_pOwner->GetComponent<TriggerComponent>()))
    {
        pTriggerComp->AddObserver(this);
    }
}

void SpringBoardComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    // Il soffione soffia sempre, a giri regolari: spinge chi trova quando l'animazione ricomincia
    const bool bAlwaysMoving = m_Properties.idleAnimName == m_Properties.springAnimName;
    if (pNewFrame->idx > pLastFrame->idx || (bAlwaysMoving && pNewFrame->idx != pLastFrame->idx))
    {
        if ((pAnimation->GetName() == m_Properties.springAnimName) && 
            (pNewFrame->idx == m_Properties.springFrameIdx))
        {
            Launch();
        }
    }
}

void SpringBoardComponent::Launch()
{
    // Il soffione spinge per due fotogrammi: Claw arriva un po' piu' in alto
    const bool bAlwaysMoving = m_Properties.idleAnimName == m_Properties.springAnimName;
    const int height = (int)m_Properties.springHeight + (bAlwaysMoving ? 22 : 0);
    for (Actor* pStandingActor : m_StandingActorsList)
    {
        auto pPC = pStandingActor->GetPhysicsComponent();
        if (pPC)
        {
            pPC->SetIsForcedUp(true, height);
        }
    }
}

void SpringBoardComponent::VUpdate(uint32 msDiff)
{
    if (m_bSpringing || m_Properties.idleAnimName == m_Properties.springAnimName)
    {
        return;
    }
    if (m_StandingActorsList.empty())
    {
        m_WaitTime = 0;
        return;
    }

    // La molla scatta poco dopo che Claw ci e' salito, e lo lancia all'immagine giusta
    m_WaitTime += msDiff;
    if (m_WaitTime >= (uint32)m_Properties.springDelay)
    {
        m_WaitTime = 0;
        m_bSpringing = true;
        m_pAnimationComponent->SetAnimation(m_Properties.springAnimName);
        if (m_Properties.springFrameIdx == 0)
        {
            Launch();
        }
    }
}

void SpringBoardComponent::VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType)
{
    OnActorBeginContact(pActorWhoEntered);
}

void SpringBoardComponent::VOnActorLeftTrigger(Actor* pActorWhoLeft, FixtureType triggerType)
{
    OnActorEndContact(pActorWhoLeft);
}

// Dopo il lancio la pedana torna ferma
void SpringBoardComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_bSpringing && pAnimation->GetName() == m_Properties.springAnimName)
    {
        m_bSpringing = false;
        m_pAnimationComponent->SetAnimation(m_Properties.idleAnimName);
    }
}

void SpringBoardComponent::OnActorBeginContact(Actor* pActor)
{
    m_StandingActorsList.push_back(pActor);
}

// Chi e' sceso dalla pedana non viene piu' lanciato
void SpringBoardComponent::OnActorEndContact(Actor* pActor)
{
    for (auto actorIter = m_StandingActorsList.begin(); actorIter != m_StandingActorsList.end(); ++actorIter)
    {
        if (pActor == (*actorIter))
        {
            m_StandingActorsList.erase(actorIter);
            return;
        }
    }
}