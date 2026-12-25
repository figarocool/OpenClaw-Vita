#include "SteppingGroundComponent.h"
#include "PositionComponent.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

#include "../../Events/Events.h"
#include "../../Events/EventMgr.h"

const char* SteppingGroundComponent::g_Name = "SteppingGroundComponent";

SteppingGroundComponent::SteppingGroundComponent()
    :
    m_State(State_Up),
    m_TimeLeft(0)
{

}

bool SteppingGroundComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    assert(m_pPhysics != nullptr);

    m_Properties.LoadFromXml(pData, true);

    return true;
}

void SteppingGroundComponent::VPostInit()
{
    m_Frames.Init(m_pOwner.get(), 50);
}

void SteppingGroundComponent::VUpdate(uint32 msDiff)
{
    bool bPassedMiddle = false;
    switch (m_State)
    {
        case State_Up:
            break;

        case State_Waiting:
            m_TimeLeft -= msDiff;
            if (m_TimeLeft <= 0)
            {
                m_State = State_Sinking;
                m_Frames.Forward();
            }
            break;

        case State_Sinking:
        {
            const bool bEnded = m_Frames.Update(msDiff, bPassedMiddle);
            if (bPassedMiddle)
            {
                m_pPhysics->VDeactivate(m_pOwner->GetGUID());
            }
            if (bEnded)
            {
                m_State = State_Down;
                m_TimeLeft = m_Properties.timeOff;
            }
            break;
        }

        case State_Down:
            m_TimeLeft -= msDiff;
            if (m_TimeLeft <= 0)
            {
                m_State = State_Rising;
                m_Frames.Backward();
            }
            break;

        case State_Rising:
        {
            const bool bEnded = m_Frames.Update(msDiff, bPassedMiddle);
            if (bEnded)
            {
                m_State = State_Up;
            }
            if (bPassedMiddle)
            {
                m_pPhysics->VActivate(m_pOwner->GetGUID());
            }
            break;
        }
    }
}

void SteppingGroundComponent::OnActorContact(Actor* pActor)
{
    if (m_State == State_Up)
    {
        m_State = State_Waiting;
        m_TimeLeft = m_Properties.timeOn;
    }
}
