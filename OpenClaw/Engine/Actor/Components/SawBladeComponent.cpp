#include "SawBladeComponent.h"
#include "../Actor.h"

#include "AuraComponents/AuraComponent.h"
#include "EncounterUtil.h"
#include "PositionComponent.h"
#include "RenderComponent.h"

const char* SawBladeComponent::g_Name = "SawBladeComponent";

SawBladeComponent::SawBladeComponent() 
    :
    m_pAnimationComponent(NULL),
    m_Left(0), m_Top(0), m_Right(0), m_Bottom(0),
    m_State(State_Down)
{

}

// Legge tempi e animazioni della sega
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
}

void SawBladeComponent::VPostPostInit()
{
    m_pOwner->GetRawComponent<DamageAuraComponent>(true)->SetEnabled(false);
    m_pAnimationComponent->SetAnimation(m_UpAnimName);
    m_pAnimationComponent->ResetAnimation();
    m_pAnimationComponent->PauseAnimation();
    m_pAnimationComponent->AddObserver(this);
    // Il riquadro che taglia e' quello della prima immagine, piu' stretto ai lati e piu' alto
    EncounterUtil::GetImageArea(m_pOwner.get(), m_Left, m_Top, m_Right, m_Bottom);
    m_Left += 20;
    m_Top -= 20;
    m_Right -= 20;
}

// La sega sale, gira e scende. Ferisce solo quando e' tutta fuori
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
        m_pAnimationComponent->SetAnimation(m_DownAnimName);
    }
    else if (m_State == State_Up)
    {
        EncounterUtil::HitClaw(EncounterUtil::MakeArea(m_pOwner->GetPositionComponent()->GetPosition(),
            m_Left, m_Top, m_Right, m_Bottom), 10, m_pOwner->GetGUID(), DamageType_Explosion);
    }
}

void SawBladeComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_State == State_Rising)
    {
        // Fanno male solo quando sono fuori del tutto
        m_State = State_Up;
        m_pAnimationComponent->SetAnimation(m_SpinAnimName);
    }
    else if (m_State == State_Lowering)
    {
        // Resta ferma sull'ultima immagine
        m_State = State_Down;
        const std::vector<AnimationFrame>& frames = pAnimation->GetAnimFrames();
        pAnimation->SetAnimationFrame((int)frames.size() - 1);
        m_pAnimationComponent->PauseAnimation();
        m_pOwner->GetRawComponent<ActorRenderComponent>(true)->SetImage(frames.back().imageName);
    }
}
