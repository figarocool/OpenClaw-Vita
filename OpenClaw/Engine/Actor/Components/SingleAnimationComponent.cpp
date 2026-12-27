#include "SingleAnimationComponent.h"
#include "../Actor.h"
#include "PositionComponent.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* SingleAnimationComponent::g_Name = "SingleAnimationComponent";

bool SingleAnimationComponent::VInit(TiXmlElement* data)
{
    return true;
}

TiXmlElement* SingleAnimationComponent::VGenerateXml()
{
    return NULL;
}

void SingleAnimationComponent::VPostInit()
{

}

// Segue l'animazione per sapere quando finisce
void SingleAnimationComponent::VPostPostInit()
{
    shared_ptr<AnimationComponent> pAnimationComponent =
        MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>(AnimationComponent::g_Name));
    assert(pAnimationComponent != nullptr);
    assert(pAnimationComponent->GetCurrentAnimation() != NULL);
    pAnimationComponent->AddObserver(this);
}

void SingleAnimationComponent::Follow(Actor* pActor)
{
    const Point place = m_pOwner->GetPositionComponent()->GetPosition();
    m_FollowedId = pActor->GetGUID();
    m_Offset = place - pActor->GetPositionComponent()->GetPosition();
}

// L'effetto segue un attore, e sparisce insieme a lui
void SingleAnimationComponent::VUpdate(uint32 msDiff)
{
    if (m_FollowedId < 0)
    {
        return;
    }

    StrongActorPtr pFollowed = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(m_FollowedId));
    if (!pFollowed)
    {
        m_FollowedId = -1;
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pOwner->GetGUID())));
        return;
    }
    m_pOwner->GetPositionComponent()->SetPosition(pFollowed->GetPositionComponent()->GetPosition() + m_Offset);
}

void SingleAnimationComponent::VOnAnimationAtLastFrame(Animation* pAnimation)
{
    shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
    IEventMgr::Get()->VQueueEvent(pEvent);
}