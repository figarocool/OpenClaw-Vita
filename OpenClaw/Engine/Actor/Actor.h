#ifndef ACTOR_H_
#define ACTOR_H_

#include <string>
#include <stdint.h>
#include <memory>
#include <map>
#include <vector>

#include "../SharedDefines.h"

#include "ActorComponent.h"

typedef std::map<uint32, StrongActorComponentPtr> ActorComponentsMap;

class PositionComponent;
class PhysicsComponent;
class TiXmlElement;
// Tutto cio' che sta nel livello: Claw, nemici, oggetti, ascensori.
// E' un insieme di componenti, uno per ogni cosa che sa fare
class Actor
{
public:
    Actor(uint32_t actorGuid);
    ~Actor();

    bool Init(TiXmlElement* data);
    void PostInit();
    void PostPostInit();
    void Destroy();
    void Update(uint32_t msDiff);

    std::string ToXML();

    inline uint32_t GetGUID() const { return _GUID; }
    inline const std::string& GetName() const { return _name; }

    // Trova un componente dal numero, NULL se non c'e'
    template <class ComponentType>
    weak_ptr<ComponentType> GetComponent(uint32 id)
    {
        ActorComponentsMap::iterator findIter = _components.find(id);
        if (findIter != _components.end())
        {
            StrongActorComponentPtr base(findIter->second);
            shared_ptr<ComponentType> sub(std::static_pointer_cast<ComponentType>(base));  // passa al tipo giusto
            weak_ptr<ComponentType> weakSub(sub);  // da puntatore forte a debole
            return weakSub;  // return the weak pointer
        }

        return weak_ptr<ComponentType>();
    }

    // Trova un componente dal nome, NULL se non c'e'
    template <class ComponentType>
    weak_ptr<ComponentType> GetComponent(const char *name)
    {
        uint32 id = ActorComponent::GetIdFromName(name);
        ActorComponentsMap::iterator findIter = _components.find(id);
        if (findIter != _components.end())
        {
            StrongActorComponentPtr base(findIter->second);
            shared_ptr<ComponentType> sub(static_pointer_cast<ComponentType>(base));  // passa al tipo giusto
            weak_ptr<ComponentType> weakSub(sub);  // da puntatore forte a debole
            return weakSub;  // return the weak pointer
        }
        else
        {
            return weak_ptr<ComponentType>();
        }
    }

    template <class ComponentType>
    weak_ptr<ComponentType> GetComponent()
    {
        return GetComponent<ComponentType>(ComponentType::g_Name);
    }

    template <class ComponentType>
    ComponentType* GetRawComponent(bool bAssertNotNull = false)
    {
        uint32 id = ActorComponent::GetIdFromName(ComponentType::g_Name);
        ActorComponentsMap::iterator findIter = _components.find(id);
        if (findIter != _components.end())
        {
            StrongActorComponentPtr base(findIter->second);
            shared_ptr<ComponentType> sub(static_pointer_cast<ComponentType>(base));  // passa al tipo giusto
            return sub.get();
        }
        
        if (bAssertNotNull)
        {
            LOG_ASSERT("Failed to get component from actor: " + GetName());
        }

        return NULL;
    }

    const ActorComponentsMap* GetComponents() { return &_components; }

    void AddComponent(StrongActorComponentPtr pComponent);

    void OnWorldFinishedLoading();

    // Lontano dalla telecamera l'oggetto dorme: resta com'e' e riprende da li'
    bool HasZone() const { return m_ZoneWidth > 0; }
    int GetZoneWidth() const { return m_ZoneWidth; }
    int GetZoneHeight() const { return m_ZoneHeight; }
    bool IsInZone(double cameraX, double cameraY);
    bool IsSleeping() const { return m_bSleeping; }
    void SetSleeping(bool bSleeping);
    // Nato in anticipo e ancora nascosto (vedi BaseGameLogic::HoldActor)
    bool IsHeld() const { return m_bHeld; }
    void SetHeld(bool bHeld) { m_bHeld = bHeld; }

    // Piattaforma su cui Claw puo' stare: bordo sinistro, riga di sopra e bordo destro attorno al suo punto
    bool HasPlatform() const { return m_bHasPlatform; }
    int GetPlatformLeft() const { return m_PlatformLeft; }
    int GetPlatformTop() const { return m_PlatformTop; }
    int GetPlatformRight() const { return m_PlatformRight; }
    // Claw non lo tocca con la fisica: ci poggia con la regola delle piattaforme o con le caselle
    bool IsIgnoredByClaw() const { return m_bHasPlatform || m_bIsPlank; }
    static const std::vector<Actor*>& GetPlatforms() { return s_Platforms; }

    //=========================================================================
    // Alcuni componenti si usano di continuo: tenerli qui pronti
    // e' piu' veloce che cercarli ogni volta con GetComponent
    //=========================================================================

    inline shared_ptr<PositionComponent> GetPositionComponent() { return m_pPositionComponent; }
    inline shared_ptr<PhysicsComponent> GetPhysicsComponent() { return m_pPhysicsComponent; }

private:
    static std::vector<Actor*> s_Platforms;
    bool m_bHeld = false;
    bool m_bHasPlatform = false;
    bool m_bIsPlank = false;
    int m_PlatformLeft = 0;
    int m_PlatformTop = 0;
    int m_PlatformRight = 0;
    int m_ZoneWidth = 0;
    int m_ZoneHeight = 0;
    bool m_bSleeping = false;
    bool m_bHadActiveBody = false;

    friend class ActorFactory;

    uint32_t _GUID;
    std::string _name;

    ActorComponentsMap _components;
    std::vector<ActorComponent*> m_UpdatedComponents;   // Solo quelli che hanno qualcosa da fare a ogni fotogramma

    // File da cui e' stato caricato questo attore
    std::string _resource;

    shared_ptr<PositionComponent> m_pPositionComponent;
    shared_ptr<PhysicsComponent> m_pPhysicsComponent; // Tenuto pronto, perche' la fisica lo aggiorna a ogni fotogramma
};

#endif