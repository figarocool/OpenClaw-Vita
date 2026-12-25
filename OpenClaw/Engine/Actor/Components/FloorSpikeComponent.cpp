#include "FloorSpikeComponent.h"
#include "AuraComponents/AuraComponent.h"
#include "PositionComponent.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* FloorSpikeComponent::g_Name = "FloorSpikeComponent";

FloorSpikeComponent::FloorSpikeComponent()
    :
    m_State(State_Down),
    m_pDamageAuraComponent(NULL)
{

}

bool FloorSpikeComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    DO_AND_CHECK(ParseValueFromXmlElem(&m_Cycle.delay, pData->FirstChildElement("StartDelay")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_Cycle.timeOn, pData->FirstChildElement("TimeOn")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_Cycle.timeOff, pData->FirstChildElement("TimeOff")));
    ParseValueFromXmlElem(&m_ActivateSound, pData->FirstChildElement("ActivateSound"));
    ParseValueFromXmlElem(&m_DeactivateSound, pData->FirstChildElement("DeactivateSound"));

    return true;
}

void FloorSpikeComponent::VPostInit()
{
    m_pDamageAuraComponent = m_pOwner->GetRawComponent<DamageAuraComponent>(true);
    m_pDamageAuraComponent->SetEnabled(false);
    m_Frames.Init(m_pOwner.get(), 100);
}

void FloorSpikeComponent::VUpdate(uint32 msDiff)
{
    bool bPassedMiddle = false;
    switch (m_State)
    {
        case State_Down:
            if (m_Cycle.IsOn())
            {
                m_State = State_Rising;
                m_Frames.Forward();
                PlayMoveSound(m_ActivateSound);
            }
            break;

        case State_Rising:
            if (m_Frames.Update(msDiff, bPassedMiddle))
            {
                // Fanno male solo quando sono usciti del tutto
                m_State = State_Up;
                m_pDamageAuraComponent->SetEnabled(true);
            }
            break;

        case State_Up:
            if (!m_Cycle.IsOn())
            {
                m_State = State_Lowering;
                m_pDamageAuraComponent->SetEnabled(false);
                m_Frames.Backward();
                PlayMoveSound(m_DeactivateSound);
            }
            break;

        case State_Lowering:
            if (m_Frames.Update(msDiff, bPassedMiddle))
            {
                m_State = State_Down;
            }
            break;
    }
}

void FloorSpikeComponent::PlayMoveSound(const std::string& soundPath)
{
    if (soundPath.empty())
    {
        return;
    }
    SoundInfo sound;
    sound.soundToPlay = soundPath;
    sound.soundVolume = 40;
    sound.setPositionEffect = true;
    sound.setDistanceEffect = true;
    sound.soundSourcePosition = m_pOwner->GetPositionComponent()->GetPosition();
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(sound)));
}
