#include "ExplodeableComponent.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "PositionComponent.h"
#include "AreaDamageComponent.h"
#include "EncounterUtil.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

#include "../ActorTemplates.h"

const char* ExplodeableComponent::g_Name = "ExplodeableComponent";

ExplodeableComponent::ExplodeableComponent()
    :
    m_ExplosionSize(Point(0, 0)),
    m_ExplodingTime(50),
    m_Damage(50),
    m_ClawDamage(-1),
    m_Delay(0),
    m_Offset(Point(0, 40)),
    m_bRectangle(false),
    m_bPending(false)
{ }

ExplodeableComponent::~ExplodeableComponent()
{

}

// Legge grandezza, danno e ritardo dell'esplosione
bool ExplodeableComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    if (TiXmlElement* pElem = pData->FirstChildElement("ExplosionSize"))
    {
        pElem->Attribute("width", &m_ExplosionSize.x);
        pElem->Attribute("height", &m_ExplosionSize.y);
    }
    if (TiXmlElement* pElem = pData->FirstChildElement("ExplodingTime"))
    {
        m_ExplodingTime = std::stoi(pElem->GetText());
    }
    if (TiXmlElement* pElem = pData->FirstChildElement("Damage"))
    {
        m_Damage = std::stoi(pElem->GetText());
    }
    ParseValueFromXmlElem(&m_ClawDamage, pData->FirstChildElement("ClawDamage"));
    ParseValueFromXmlElem(&m_Delay, pData->FirstChildElement("Delay"));
    ParseValueFromXmlElem(&m_bRectangle, pData->FirstChildElement("IsRectangle"));
    ParseValueFromXmlElem(&m_Offset, pData->FirstChildElement("Offset"), "x", "y");

    assert(m_ExplodingTime > 0);
    assert(!m_ExplosionSize.IsZero());

    return true;
}

void ExplodeableComponent::VPostInit()
{
    shared_ptr<HealthComponent> pHealthComponent =
        MakeStrongPtr(m_pOwner->GetComponent<HealthComponent>(HealthComponent::g_Name));
    // Senza salute l'oggetto non puo' scoppiare
    assert(pHealthComponent);
    if (pHealthComponent)
    {
        pHealthComponent->AddObserver(this);
    }
}

TiXmlElement* ExplodeableComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    return baseElement;
}

// Distrutto, esplode subito o dopo un attimo
void ExplodeableComponent::VOnHealthBelowZero(DamageType damageType, int sourceActorId)
{
    if (m_Delay > 0)
    {
        m_bPending = true;
        return;
    }
    Explode();
}

// Aspetta il ritardo, poi esplode
void ExplodeableComponent::VUpdate(uint32 msDiff)
{
    if (!m_bPending)
    {
        return;
    }
    m_Delay -= msDiff;
    if (m_Delay <= 0)
    {
        m_bPending = false;
        EncounterUtil::ShakeCamera(500);
        Explode();
    }
}

// Ferisce chi e' vicino. Claw puo' avere un danno diverso dai nemici
void ExplodeableComponent::Explode()
{
    shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
    assert(pPositionComponent);

    StrongActorPtr pExplosion = ActorTemplates::CreateAreaDamage(
        pPositionComponent->GetPosition(), 
        m_ExplosionSize, 
        m_Damage, 
        CollisionFlag_Explosion, 
        m_bRectangle ? "Rectangle" : "Circle",
        DamageType_Explosion, 
        Direction_None, 
        m_pOwner->GetGUID(),
        m_Offset);

    if (m_ClawDamage >= 0 && pExplosion)
    {
        if (shared_ptr<AreaDamageComponent> pAreaDamage = MakeStrongPtr(pExplosion->GetComponent<AreaDamageComponent>()))
        {
            pAreaDamage->SetClawDamage(m_ClawDamage);
        }
    }
}