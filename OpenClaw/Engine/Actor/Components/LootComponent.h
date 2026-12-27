#ifndef __LOOT_COMPONENT_H__
#define __LOOT_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "ControllerComponents/HealthComponent.h"

// Gli oggetti che cadono da un nemico morto o da una cassa rotta
class LootComponent : public ActorComponent, public HealthObserver
{
public:
    LootComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual void VPostInit() override;

    virtual bool VInit(TiXmlElement* pData) override;
    virtual TiXmlElement* VGenerateXml() override;

    virtual void VOnHealthBelowZero(DamageType damageType, int sourceActorId) override;

    const std::vector<PickupType>* const GetLoot() { return &m_Loot; }

private:
    std::vector<PickupType> m_Loot;
    int m_LootSoundChance;
};

// Il bottino appena uscito: rimbalza quattro volte e poi resta fermo
class BouncingPickupComponent : public ActorComponent
{
public:
    BouncingPickupComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override { return true; }
    virtual TiXmlElement* VGenerateXml() override { return NULL; }
    virtual void VUpdate(uint32 msDiff) override;
    void SetLaunchSpeed(const Point& speed) { m_LaunchSpeed = speed; m_bHasLaunch = true; }

private:
    bool m_bFalling;
    // La spinta con cui esce, data al primo giro: prima il corpo non c'e' ancora
    bool m_bHasLaunch = false;
    Point m_LaunchSpeed;
    int m_BouncesLeft;
};

#endif