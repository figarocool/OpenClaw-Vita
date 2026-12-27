#include "../Util/SpeedLog.h"
#include <algorithm>
#include <tinyxml.h>

#include "../SharedDefines.h"
#include "Actor.h"

#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"

#include "Components/PositionComponent.h"
#include "Components/PhysicsComponent.h"

std::vector<Actor*> Actor::s_Platforms;

Actor::Actor(uint32 actorGUID)
{
    _GUID = actorGUID;
    _name = "Unknown";
    _resource = "Unknown";
}

Actor::~Actor()
{
    //LOG_TAG("Actor", "Destructor: Destroying actor: " + _name + ", GUID: " + std::to_string(_GUID));
    assert(_components.empty() && "Actors components are not empty !");
}

bool Actor::Init(TiXmlElement* data)
{
    if (data->Attribute("Type") != NULL)
    {
        _name = data->Attribute("Type");
    }
    else
    {
        _name = "UNSET";
    }
    data->Attribute("ZoneWidth", &m_ZoneWidth);
    data->Attribute("ZoneHeight", &m_ZoneHeight);
    if (data->Attribute("PlatformTop", &m_PlatformTop) != NULL)
    {
        data->Attribute("PlatformLeft", &m_PlatformLeft);
        data->Attribute("PlatformRight", &m_PlatformRight);
        m_bHasPlatform = true;
        s_Platforms.push_back(this);
    }
    m_bIsPlank = data->Attribute("Plank") != NULL;
    //_resource = data->Attribute("resource");

    /*LOG_TAG("Actor", "Constructor: Initializing actor: " + _name + ", GUID: " + std::to_string(_GUID) +
        " from resource: " + _resource);*/

    return true;
}

// Chiamata quando tutti i componenti sono stati aggiunti
void Actor::PostInit()
{
    m_pPositionComponent = MakeStrongPtr(GetComponent<PositionComponent>(PositionComponent::g_Name));
    m_pPhysicsComponent = MakeStrongPtr(GetComponent<PhysicsComponent>());

    for (auto &component : _components)
    {
        component.second->VPostInit();
    }
}

// Chiamata dopo PostInit, quando gli altri componenti sono gia' pronti
void Actor::PostPostInit()
{
    for (auto &component : _components)
    {
        component.second->VPostPostInit();
    }
}

void Actor::Destroy()
{
    // Scioglie i legami: l'attore tiene i componenti e ogni componente tiene il suo attore,
    // quindi senza questo non verrebbero mai liberati
    s_Platforms.erase(std::remove(s_Platforms.begin(), s_Platforms.end(), this), s_Platforms.end());
    m_pPositionComponent.reset();
    m_pPhysicsComponent.reset();
    m_UpdatedComponents.clear();
    _components.clear();
}

// Fa andare avanti i componenti. Quelli che non ne hanno piu' bisogno escono dalla lista
void Actor::Update(uint32 msDiff)
{
    bool bIdle = false;
    for (size_t i = 0; i < m_UpdatedComponents.size(); i++)
    {
        ActorComponent* pComponent = m_UpdatedComponents[i];
        {
            SpeedLog::SlowTimer timer(pComponent->VGetName());
            pComponent->VUpdate(msDiff);
        }
        bIdle |= i < m_UpdatedComponents.size() && !pComponent->NeedsUpdate();
    }
    if (bIdle)
    {
        m_UpdatedComponents.erase(std::remove_if(m_UpdatedComponents.begin(), m_UpdatedComponents.end(),
            [](const ActorComponent* pComponent) { return !pComponent->NeedsUpdate(); }), m_UpdatedComponents.end());
    }
}

// Vero se l'attore e' abbastanza vicino all'inquadratura da essere aggiornato
bool Actor::IsInZone(double cameraX, double cameraY)
{
    if (!m_pPositionComponent)
    {
        return true;
    }
    const Point position = m_pPositionComponent->GetPosition();
    return fabs(position.x - cameraX) <= m_ZoneWidth && fabs(position.y - cameraY) <= m_ZoneHeight;
}

// Addormenta gli attori lontani togliendoli anche dalla fisica, e li risveglia
void Actor::SetSleeping(bool bSleeping)
{
    if (m_bSleeping == bSleeping)
    {
        return;
    }
    m_bSleeping = bSleeping;

    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!pPhysics)
    {
        return;
    }
    if (bSleeping)
    {
        m_bHadActiveBody = pPhysics->VIsActive(_GUID);
        if (m_bHadActiveBody)
        {
            pPhysics->VDeactivate(_GUID);
        }
    }
    else if (m_bHadActiveBody)
    {
        pPhysics->VActivate(_GUID);
    }
}

std::string Actor::ToXML()
{
    TiXmlDocument outXml;

    return "";
}

void Actor::AddComponent(StrongActorComponentPtr component)
{
    std::pair<ActorComponentsMap::iterator, bool> success =
        _components.insert(std::make_pair(component->VGetId(), component));

    assert(success.second);

    // Stesso ordine della mappa
    m_UpdatedComponents.clear();
    for (auto &entry : _components)
    {
        m_UpdatedComponents.push_back(entry.second.get());
    }
}

// Il livello e' tutto caricato: adesso i componenti possono cercare gli altri attori
void Actor::OnWorldFinishedLoading()
{
    for (const auto& componentPair : _components)
    {
        componentPair.second->VOnWorldFinishedLoading();
    }
}
