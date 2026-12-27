#include "GlitterComponent.h"
#include "../../GameApp/BaseGameApp.h"
#include "PositionComponent.h"
#include "PhysicsComponent.h"
#include "RenderComponent.h"
#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

#include "../ActorTemplates.h"

const char* GlitterComponent::g_Name = "GlitterComponent";

// Soluzione un po' arrangiata:
// questo componente viene creato da PowerupComponent

GlitterComponent::GlitterComponent()
    :
    m_SpawnImmediate(false),
    m_FollowOwner(false),
    m_GlitterType("Glitter_Yellow"),
    m_pGlitter(nullptr),
    m_Active(true)
{ }

GlitterComponent::~GlitterComponent()
{
    if (m_pGlitter)
    {
        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pGlitter->GetGUID()));
        IEventMgr::Get()->VTriggerEvent(pEvent);
    }
}

bool GlitterComponent::VInit(TiXmlElement* pData)
{
    assert(pData);

    if (TiXmlElement* pElem = pData->FirstChildElement("SpawnImmediate"))
    {
        m_SpawnImmediate = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = pData->FirstChildElement("FollowOwner"))
    {
        m_FollowOwner = std::string(pElem->GetText()) == "true";
    }
    // Tre tipi: "Glitter_Yellow", "Glitter_Red", "Glitter_Green"
    if (TiXmlElement* pElem = pData->FirstChildElement("GlitterType"))
    {
        m_GlitterType = pElem->GetText();
    }

    return true;
}

// Crea il luccichio, se nelle opzioni ci sono tutti i dettagli
void GlitterComponent::VPostInit()
{
    m_pPositonComponent = m_pOwner->GetPositionComponent().get();
    assert(m_pPositonComponent);

    if (m_SpawnImmediate && g_pApp->GetGameConfig()->highDetail)
    {
        m_pGlitter = ActorTemplates::CreateGlitter(m_GlitterType, m_pPositonComponent->GetPosition(),
            (zIndexes)(ActorRenderComponent::GetDepthOf(m_pOwner) + 1));
    }
}

// Per ora non si salva niente
TiXmlElement* GlitterComponent::VGenerateXml()
{
    return NULL;

    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    return baseElement;
}

void GlitterComponent::VUpdate(uint32 msDiff)
{
    // Aggiorna la posizione, se serve
    if (m_pGlitter && m_FollowOwner)
    {
        shared_ptr<EventData_Move_Actor> pEvent(new EventData_Move_Actor(m_pGlitter->GetGUID(), m_pPositonComponent->GetPosition()));
        IEventMgr::Get()->VTriggerEvent(pEvent);
    }
    // Crea il luccichio
    else if (!m_pGlitter && m_Active && !m_SpawnImmediate && g_pApp->GetGameConfig()->highDetail)
    {
        shared_ptr<PhysicsComponent> pPhysicsComponent = m_pOwner->GetPhysicsComponent();
        assert(pPhysicsComponent && "Sparkle not spawned in post init and sparkle cannot be spawned in update");

        // Crea una scintilla se l'attore e' fermo
        if (pPhysicsComponent && !pPhysicsComponent->IsAwake())
        {
            m_pGlitter = ActorTemplates::CreateGlitter(m_GlitterType, m_pPositonComponent->GetPosition(),
                (zIndexes)(ActorRenderComponent::GetDepthOf(m_pOwner) + 1));
        }
    }
}

// Toglie il luccichio
void GlitterComponent::Deactivate()
{
    m_Active = false;

    if (m_pGlitter)
    {
        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pGlitter->GetGUID()));
        IEventMgr::Get()->VTriggerEvent(pEvent);

        m_pGlitter.reset();
        m_pGlitter = nullptr;
    }
}