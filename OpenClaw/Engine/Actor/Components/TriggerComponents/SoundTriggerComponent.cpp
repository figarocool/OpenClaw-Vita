#include "SoundTriggerComponent.h"
#include "../ControllableComponent.h"
#include "../PositionComponent.h"

#include "../../../Events/Events.h"
#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"
#include "../../../Util/Util.h"

const char* SoundTriggerComponent::g_Name = "SoundTriggerComponent";

SoundTriggerComponent::SoundTriggerComponent() :
    m_bActivateDialog(false),
    m_EnterCount(1),
    m_State(State_Ready)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &SoundTriggerComponent::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
}

SoundTriggerComponent::~SoundTriggerComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &SoundTriggerComponent::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
}

// Legge la zona, il suono e quante volte si puo' sentire
bool SoundTriggerComponent::VInit(TiXmlElement* pData)
{
    assert(pData);

    Point size;
    ParseValueFromXmlElem(&size, pData->FirstChildElement("Size"), "width", "height");
    ParseValueFromXmlElem(&m_bActivateDialog, pData->FirstChildElement("ActivateDialog"));
    ParseValueFromXmlElem(&m_EnterCount, pData->FirstChildElement("EnterCount"));
    ParseValueFromXmlElem(&m_TriggerSound, pData->FirstChildElement("Sound"));
    m_HalfSize = Point(size.x / 2, size.y / 2);

    return !m_TriggerSound.empty();
}

TiXmlElement* SoundTriggerComponent::VGenerateXml()
{
    // TODO: da scrivere
    return NULL;
}

// Morto Claw, il suono si puo' sentire di nuovo
void SoundTriggerComponent::ClawDiedDelegate(IEventDataPtr pEvent)
{
    if (m_State == State_WaitForNewLife)
    {
        m_State = State_Ready;
    }
}

void SoundTriggerComponent::VUpdate(uint32 msDiff)
{
    if (m_State == State_WaitForNewLife)
    {
        return;
    }

    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    if (!pClaw)
    {
        return;
    }

    // Conta il centro di Claw, non quanto e' largo
    const Point clawPosition = pClaw->GetPositionComponent()->GetPosition();
    const Point position = m_pOwner->GetPositionComponent()->GetPosition();
    const bool bInside = std::abs((int)clawPosition.x - (int)position.x) <= (int)m_HalfSize.x &&
        std::abs((int)clawPosition.y - (int)position.y) <= (int)m_HalfSize.y;

    if (m_State == State_WaitForExit)
    {
        if (!bInside)
        {
            m_State = State_Ready;
        }
    }
    else if (bInside)
    {
        Play(pClaw.get());
    }
}

void SoundTriggerComponent::Play(Actor* pClaw)
{
    if (m_bActivateDialog)
    {
        // Se Claw sta gia' parlando questa frase si perde
        shared_ptr<ClawControllableComponent> pClawComponent =
            MakeStrongPtr(pClaw->GetComponent<ClawControllableComponent>(ClawControllableComponent::g_Name));
        if (pClawComponent)
        {
            pClawComponent->Say(100, m_TriggerSound);
        }
    }
    else
    {
        Util::PlaySimpleSound(m_TriggerSound);
    }

    if (m_EnterCount == 1)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pOwner->GetGUID())));
    }
    else if (m_EnterCount > 1)
    {
        m_EnterCount--;
    }

    m_State = m_EnterCount == -1 && !m_bActivateDialog ? State_WaitForExit : State_WaitForNewLife;
}
