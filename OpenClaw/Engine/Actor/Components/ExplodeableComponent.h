#ifndef __EXPLODEABLE_COMPONENT_H__
#define __EXPLODEABLE_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "ControllerComponents/HealthComponent.h"

// Oggetto che esplode, come i barili di polvere
class ExplodeableComponent : public ActorComponent, public HealthObserver
{
public:
    ExplodeableComponent();
    virtual ~ExplodeableComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;

    // Segue la salute
    virtual void VOnHealthBelowZero(DamageType damageType, int sourceActorId) override;

private:
    Point m_ExplosionSize;
    int32 m_ExplodingTime;
    int32 m_Damage;
    int32 m_ClawDamage;
    // Il barile ferisce poco dopo, quando la fiammata e' cresciuta, e scuote lo schermo
    int32 m_Delay;
    Point m_Offset;
    bool m_bRectangle;
    bool m_bPending;

    void Explode();
};

#endif