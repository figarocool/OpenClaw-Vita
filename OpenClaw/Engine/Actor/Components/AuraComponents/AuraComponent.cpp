#include "AuraComponent.h"
#include "../ControllerComponents/HealthComponent.h"
#include "../../Actor.h"
#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"
#include "../EnemyAI/EnemyAIComponent.h"
#include "../EnemyAI/EnemyBrain.h"

const char* BaseAuraComponent::g_Name = "BaseAuraComponent";
const char* DamageAuraComponent::g_Name = "DamageAuraComponent";

//=====================================================================================================================
//
// BaseAuraComponent
//
//=====================================================================================================================

BaseAuraComponent::BaseAuraComponent()
    :
    m_bIsPulsating(false),
    m_bIsGroupPulse(false),
    m_bApplyAuraOnEnter(true),
    m_bRemoveActorAfterPulse(false),
    m_PulseInterval(0),
    m_TimeSinceLastPulse(0),
    m_bIsEnabled(true)
{

}

// Legge come e ogni quanto agisce
bool BaseAuraComponent::VInit(TiXmlElement* data)
{
    ParseValueFromXmlElem(&m_bIsPulsating, data->FirstChildElement("IsPulsating"));
    ParseValueFromXmlElem(&m_bIsGroupPulse, data->FirstChildElement("IsGroupPulse"));
    ParseValueFromXmlElem(&m_bApplyAuraOnEnter, data->FirstChildElement("ApplyAuraOnEnter"));
    ParseValueFromXmlElem(&m_bRemoveActorAfterPulse, data->FirstChildElement("RemoveAfterPulse"));
    ParseValueFromXmlElem(&m_PulseInterval, data->FirstChildElement("PulseInterval"));

    m_AuraFixtureDef = ActorTemplates::XmlToActorFixtureDef(data->FirstChildElement("ActorFixture"));

    if (!VDelegateInit(data))
    {
        return false;
    }

    return true;
}

void BaseAuraComponent::VPostInit()
{

}

void BaseAuraComponent::VPostPostInit()
{
    assert(g_pApp->GetGameLogic()->VGetGamePhysics() != nullptr);

    g_pApp->GetGameLogic()->VGetGamePhysics()->VAddActorFixtureToBody(m_pOwner->GetGUID(), &m_AuraFixtureDef);
}

TiXmlElement* BaseAuraComponent::VGenerateXml()
{
    // TODO: da scrivere
    return NULL;
}

// Ripete l'effetto su chi e' dentro, tutti insieme o ognuno col suo tempo
void BaseAuraComponent::VUpdate(uint32 msDiff)
{
    if (!m_bIsPulsating || !m_bIsEnabled)
    {
        return;
    }

    if (m_bIsGroupPulse)
    {
        m_TimeSinceLastPulse += msDiff;
        if (m_TimeSinceLastPulse >= m_PulseInterval)
        {
            for (PulseInfo& actorPulse : m_ActivePulseList)
            {
                if (actorPulse.pActor == NULL)
                {
                    continue;
                }

                VOnAuraApply(actorPulse.pActor);
            }

            m_TimeSinceLastPulse = 0;
        }
    }
    else
    {
        for (PulseInfo& actorPulse : m_ActivePulseList)
        {
            actorPulse.timeSinceLastPulseMs += msDiff;
            if (actorPulse.timeSinceLastPulseMs >= m_PulseInterval)
            {
                if (actorPulse.pActor == NULL)
                {
                    continue;
                }
                
                VOnAuraApply(actorPulse.pActor);
                actorPulse.timeSinceLastPulseMs = 0;

                if (m_bRemoveActorAfterPulse)
                {
                    OnActorLeft(actorPulse.pActor);
                }
            }
        }
    }
}

void BaseAuraComponent::OnActorEntered(Actor* pActor)
{
    for (const auto &pulseInfo : m_ActivePulseList)
    {
        if (pulseInfo.pActor == pActor)
        {
            return;
        }
    }

    // Chi e' entrato non era ancora nella zona: lo aggiunge

    PulseInfo newActorPulse;
    newActorPulse.pActor = pActor;
    m_ActivePulseList.push_back(newActorPulse);

    if (m_bApplyAuraOnEnter && m_bIsEnabled)
    {
        VOnAuraApply(pActor);
    }
}

// Chi esce dalla zona non subisce piu' l'effetto
void BaseAuraComponent::OnActorLeft(Actor* pActor)
{
    for (ActivePulseList::iterator iter = m_ActivePulseList.begin();
        iter != m_ActivePulseList.end();
        ++iter)
    {
        if (iter->pActor == pActor)
        {
            m_ActivePulseList.erase(iter);
            return;
        }
    }
}

// Quando si accende agisce subito su chi e' gia' dentro
void BaseAuraComponent::SetEnabled(bool enabled)
{
    if (!m_bIsEnabled && enabled)
    {
        for (PulseInfo& pulse : m_ActivePulseList)
        {
            if (pulse.pActor == NULL)
            {
                continue;
            }
            VOnAuraApply(pulse.pActor);
        }
    }

    m_bIsEnabled = enabled;
}

//=====================================================================================================================
//
// DamageAuraComponent
//
//=====================================================================================================================

DamageAuraComponent::DamageAuraComponent()
    :
    m_Damage(0),
    m_bIsEnemyUnit(false)
{
}

// Legge quanto ferisce
bool DamageAuraComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    SetIntIfDefined(&m_Damage, data->FirstChildElement("Damage"));

    return true;
}

void DamageAuraComponent::VPostInit()
{
    m_bIsEnemyUnit = MakeStrongPtr(m_pOwner->GetComponent<EnemyAIComponent>()) != nullptr;
}

void DamageAuraComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

void DamageAuraComponent::VOnAuraApply(Actor* pActorInAura)
{
    shared_ptr<HealthComponent> pHealthComponent =
        MakeStrongPtr(pActorInAura->GetComponent<HealthComponent>(HealthComponent::g_Name));
    if (pHealthComponent)
    {
        // Se la zona e' di un nemico che non sta combattendo, non fa niente
        if (m_bIsEnemyUnit)
        {
            EnemyAIComponent* pEnemyAIComponent = MakeStrongPtr(m_pOwner->GetComponent<EnemyAIComponent>()).get();
            assert(pEnemyAIComponent != NULL);
            if (pEnemyAIComponent->GetBrain() && pEnemyAIComponent->GetBrain()->HurtsByTouch())
            {
                // Il danno per contatto lo decide il cervello del nemico
                return;
            }
            if (pEnemyAIComponent->GetCurrentState() == NULL ||
                pEnemyAIComponent->GetCurrentState()->VGetStateType() == EnemyAIState_None ||
                pEnemyAIComponent->GetCurrentState()->VGetStateType() == EnemyAIState_Patrolling)
            {
                return;
            }
        }

        const SDL_Rect area = g_pApp->GetGameLogic()->VGetGamePhysics()->VGetAABB(m_pOwner->GetGUID(), false);
        const Point center(area.x + area.w / 2, area.y + area.h / 2);
        pHealthComponent->AddHealth((-1) * m_Damage, DamageType_None, center, m_pOwner->GetGUID());
    }
}