#include "SawBladeComponent.h"
#include "../Actor.h"

#include "AuraComponents/AuraComponent.h"

const char* SawBladeComponent::g_Name = "SawBladeComponent";

SawBladeComponent::SawBladeComponent() 
    :
    m_pAnimationComponent(NULL),
    m_pDamageAuraComponent(NULL),
    m_State(State_Down)
{

}

bool SawBladeComponent::VInit(TiXmlElement* pData)
{
    DO_AND_CHECK(ParseValueFromXmlElem(&m_UpAnimName, pData->FirstChildElement("UpAnimName")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_DownAnimName, pData->FirstChildElement("DownAnimName")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_SpinAnimName, pData->FirstChildElement("SpinAnimName")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_Cycle.timeOn, pData->FirstChildElement("TimeOn")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_Cycle.timeOff, pData->FirstChildElement("TimeOff")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_Cycle.delay, pData->FirstChildElement("StartDelay")));

    return true;
}

void SawBladeComponent::VPostInit()
{
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    m_pDamageAuraComponent = m_pOwner->GetRawComponent<DamageAuraComponent>(true);
}

void SawBladeComponent::VPostPostInit()
{
    m_pDamageAuraComponent->SetEnabled(false);
    m_pAnimationComponent->SetAnimation(m_UpAnimName);
    m_pAnimationComponent->PauseAnimation();
    m_pAnimationComponent->AddObserver(this);
}

void SawBladeComponent::VUpdate(uint32 msDiff)
{
    if (m_State == State_Down && m_Cycle.IsOn())
    {
        m_State = State_Rising;
        m_pAnimationComponent->SetAnimation(m_UpAnimName);
        m_pAnimationComponent->ResumeAnimation();
    }
    else if (m_State == State_Up && !m_Cycle.IsOn())
    {
        m_State = State_Lowering;
        m_pDamageAuraComponent->SetEnabled(false);
        m_pAnimationComponent->SetAnimation(m_DownAnimName);
    }
}

void SawBladeComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_State == State_Rising)
    {
        // Fanno male solo quando sono fuori del tutto
        m_State = State_Up;
        m_pDamageAuraComponent->SetEnabled(true);
        m_pAnimationComponent->SetAnimation(m_SpinAnimName);
    }
    else if (m_State == State_Lowering)
    {
        m_State = State_Down;
        m_pAnimationComponent->SetAnimation(m_UpAnimName);
        m_pAnimationComponent->PauseAnimation();
    }
}
