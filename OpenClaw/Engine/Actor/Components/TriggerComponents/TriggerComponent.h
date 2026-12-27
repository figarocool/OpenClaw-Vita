#ifndef __BASETRIGGERCOMPONENT_H__
#define __BASETRIGGERCOMPONENT_H__

#include "../../../SharedDefines.h"
#include "../../ActorComponent.h"
#include "../../../Util/Subject.h"
#include "../../Actor.h"

class TriggerObserver;
// Avvisa chi segue una zona
class TriggerSubject : public Subject<TriggerObserver>
{
public:
    void NotifyEnterTrigger(Actor* pActorWhoEntered, FixtureType triggerType);
    void NotifyLeaveTrigger(Actor* pActorWhoLeft, FixtureType triggerType);
};

// Chi vuole sapere quando un attore entra o esce da una zona
class TriggerObserver
{
public:
    virtual void VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType) { }
    virtual void VOnActorLeftTrigger(Actor* pActorWhoLeft, FixtureType triggerType) { }
};

typedef std::map<FixtureType, std::string> TriggerToSoundMap;
// Zona invisibile che si accorge di chi entra e di chi esce
class TriggerComponent : public ActorComponent, public TriggerSubject
{
public:
    TriggerComponent();
    virtual ~TriggerComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;
    virtual void VPostInit() override;

    virtual SDL_Rect GetTriggerArea();

    // TODO: componenti diversi possono volere zone diverse. OnActorEntered dovrebbe avere anche
    // il rettangolo della zona, cosi' avviserebbe solo chi la usa:
    // void AddTriggerArea(SDL_Rect triggerArea, TriggerObserver* pObserver)

    void Deactivate() { m_pPhysics->VDeactivate(m_pOwner->GetGUID()); }
    void Activate() { m_pPhysics->VActivate(m_pOwner->GetGUID()); }
    void Destroy() { m_pPhysics->VRemoveActor(m_pOwner->GetGUID()); }

    // Al contrario, perche' nella mappa un valore che manca vale falso
    void Deactivate(FixtureType triggerType) { m_DeactivatedTriggerTypesMap[triggerType] = true; }
    void Activate(FixtureType triggerType) { m_DeactivatedTriggerTypesMap[triggerType] = false; }

    void OnActorEntered(Actor* pActor, FixtureType triggerType);
    void OnActorLeft(Actor* pActor, FixtureType triggerType);

private:
    bool HasOverlappingActor(Actor* pActor);
    void AddOverlappingActor(Actor* pActor);
    void RemoveOverlappingActor(Actor* pActor);

    bool m_IsTriggerUnlimited;
    bool m_IsTriggerOnce;
    int m_TriggerRemaining;
    Point m_Size;
    bool m_IsStatic;
    
    TriggerToSoundMap m_TriggerEnterSoundMap;
    TriggerToSoundMap m_TriggerLeaveSoundMap;

    std::map<FixtureType, bool> m_DeactivatedTriggerTypesMap;

    std::vector<Actor*> m_ActorsInsideList;

    shared_ptr<IGamePhysics> m_pPhysics;
};

#endif
