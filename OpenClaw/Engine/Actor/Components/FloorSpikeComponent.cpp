#include "FloorSpikeComponent.h"
#include "AuraComponents/AuraComponent.h"
#include "PositionComponent.h"
#include "EncounterUtil.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* FloorSpikeComponent::g_Name = "FloorSpikeComponent";

FloorSpikeComponent::FloorSpikeComponent()
    :
    m_State(State_Down),
    m_Left(0), m_Top(0), m_Right(0), m_Bottom(0)
{

}

// Legge i tempi della punta che esce dal pavimento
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

// All'inizio la punta non ferisce
void FloorSpikeComponent::VPostInit()
{
    m_pOwner->GetRawComponent<DamageAuraComponent>(true)->SetEnabled(false);
    m_Frames.Init(m_pOwner.get(), 100);
    EncounterUtil::GetImageArea(m_pOwner.get(), m_Left, m_Top, m_Right, m_Bottom);
    m_Top -= 10;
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
            }
            break;

        case State_Up:
            if (!m_Cycle.IsOn())
            {
                m_State = State_Lowering;
                m_Frames.Backward();
                PlayMoveSound(m_DeactivateSound);
            }
            else
            {
                EncounterUtil::HitClaw(EncounterUtil::MakeArea(m_pOwner->GetPositionComponent()->GetPosition(),
                    m_Left, m_Top, m_Right, m_Bottom), 10, m_pOwner->GetGUID(), DamageType_Explosion);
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
    // Si sentono solo quelli che si vedono
    if (soundPath.empty() || !EncounterUtil::IsOnScreen(m_pOwner.get()))
    {
        return;
    }
    SoundInfo sound;
    sound.soundToPlay = soundPath;
    sound.setPositionEffect = true;
    sound.soundSourcePosition = m_pOwner->GetPositionComponent()->GetPosition();
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(sound)));
}
