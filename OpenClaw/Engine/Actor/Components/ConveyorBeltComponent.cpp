#include "ConveyorBeltComponent.h"
#include "../Actor.h"
#include "PhysicsComponent.h"
#include "PositionComponent.h"
#include "AnimationComponent.h"
#include "../../Physics/ClawPhysics.h"

const char* ConveyorBeltComponent::g_Name = "ConveyorBeltComponent";

ConveyorBeltComponent::ConveyorBeltComponent()
    :
    m_Speed(0.0),
    m_bIsRightEnd(false)
{

}

// Legge velocita' del nastro e se questo pezzo e' la fine destra
bool ConveyorBeltComponent::VInit(TiXmlElement* pData)
{
    DO_AND_CHECK(ParseValueFromXmlElem(&m_Speed, pData->FirstChildElement("Speed")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_bIsRightEnd, pData->FirstChildElement("IsRightEnd")));

    return true;
}

void ConveyorBeltComponent::VPostPostInit()
{
    // Verso destra le immagini girano al contrario
    AnimationComponent* pAnimation = m_pOwner->GetRawComponent<AnimationComponent>();
    if (m_Speed >= 0.0 && pAnimation && pAnimation->GetCurrentAnimation())
    {
        pAnimation->GetCurrentAnimation()->ReverseFrames();
    }
}

void ConveyorBeltComponent::VUpdate(uint32 msDiff)
{
    for (Actor* pStandingActor : m_StandingActorsList)
    {
        PhysicsComponent* pPhysicsComponent = pStandingActor->GetRawComponent<PhysicsComponent>(true);
        // L'ultimo pezzo a destra spinge solo sulla sua prima meta'
        if (m_bIsRightEnd &&
            pStandingActor->GetPositionComponent()->GetX() - 16 >= m_pOwner->GetPositionComponent()->GetX())
        {
            continue;
        }
        Point extSpeed(m_Speed / METERS_TO_PIXELS, 0);

        pPhysicsComponent->SetExternalConveyorBeltSpeed(extSpeed);
    }
}

void ConveyorBeltComponent::OnActorBeginContact(Actor* pActor)
{
    m_StandingActorsList.push_back(pActor);
}

// Chi scende dal nastro non viene piu' trascinato
void ConveyorBeltComponent::OnActorEndContact(Actor* pActor)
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