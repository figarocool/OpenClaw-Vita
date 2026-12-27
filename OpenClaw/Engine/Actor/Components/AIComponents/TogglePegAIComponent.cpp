#include "TogglePegAIComponent.h"
#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"

#include "../../../Graphics2D/Image.h"
#include "../RenderComponent.h"
#include "../PositionComponent.h"
#include "../AnimationComponent.h"
#include "../Animation.h"
#include "../../../Physics/ClawPhysics.h"

#include "../../../Events/EventMgr.h"
#include "../../../Events/Events.h"

const char* TogglePegAIComponent::g_Name = "TogglePegAIComponent";

TogglePegAIComponent::TogglePegAIComponent()
    :
    m_State(State_Out),
    m_bSolid(true),
    m_pPhysics(nullptr)
{

}

TogglePegAIComponent::~TogglePegAIComponent()
{

}

// Legge tempi e suoni della piattaforma che appare e scompare
bool TogglePegAIComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!m_pPhysics)
    {
        LOG_WARNING("Attemtping to create physics component without valid physics");
        return false;
    }

    m_Properties.LoadFromXml(pData, true);

    return true;
}

// Prepara immagini e tempi
void TogglePegAIComponent::VPostInit()
{
    m_Frames.Init(m_pOwner.get(), 50);
    m_Cycle.delay = m_Properties.delay;
    m_Cycle.timeOn = m_Properties.timeOn;
    m_Cycle.timeOff = m_Properties.timeOff;
}

TiXmlElement* TogglePegAIComponent::VGenerateXml()
{
    return new TiXmlElement(VGetName());
}

// Quando la piattaforma scompare non regge piu' nessuno
void TogglePegAIComponent::SetSolid(bool bSolid)
{
    if (m_bSolid == bSolid)
    {
        return;
    }
    m_bSolid = bSolid;
    if (bSolid)
    {
        m_pPhysics->VActivate(m_pOwner->GetGUID());
    }
    else
    {
        m_pPhysics->VDeactivate(m_pOwner->GetGUID());
    }
}

// Suono della piattaforma che cambia stato
void TogglePegAIComponent::PlayToggleSound()
{
    if (m_Properties.toggleSound.empty() || m_Properties.toggleSound == "NONE")
    {
        return;
    }
    SoundInfo sound(m_Properties.toggleSound);
    sound.setPositionEffect = true;
    sound.soundSourcePosition = m_pOwner->GetPositionComponent()->GetPosition();
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(sound)));
}

void TogglePegAIComponent::VUpdate(uint32 msDiff)
{
    if (m_Properties.isAlwaysOn)
    {
        return;
    }

    bool bPassedMiddle = false;
    switch (m_State)
    {
        case State_Out:
            if (!m_Cycle.IsOn())
            {
                m_State = State_Hiding;
                m_Frames.Forward();
                // Appena comincia a rientrare non regge piu'. Quando esce regge da meta' strada
                SetSolid(false);
                PlayToggleSound();
            }
            break;

        case State_Hiding:
            if (m_Frames.Update(msDiff, bPassedMiddle))
            {
                m_State = State_Hidden;
            }
            break;

        case State_Hidden:
            if (m_Cycle.IsOn())
            {
                m_State = State_Showing;
                m_Frames.Backward();
                PlayToggleSound();
            }
            break;

        case State_Showing:
            if (m_Frames.Update(msDiff, bPassedMiddle))
            {
                m_State = State_Out;
            }
            if (bPassedMiddle)
            {
                SetSolid(true);
            }
            break;
    }
}
