#ifndef __SAW_BLADE_COMPONENT_H__
#define __SAW_BLADE_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

#include "TimedFrames.h"

class DamageAuraComponent;
// Lame che escono, girano e rientrano a tempo
class SawBladeComponent : public ActorComponent, public AnimationObserver
{
public:
    SawBladeComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VPostPostInit() override;

    virtual void VOnAnimationLooped(Animation* pAnimation) override;
    virtual void VUpdate(uint32 msDiff) override;

private:
    // XML Data
    std::string m_UpAnimName;
    std::string m_DownAnimName;
    std::string m_SpinAnimName;
    TimedCycle m_Cycle;

    enum State { State_Down, State_Rising, State_Up, State_Lowering };

    // State
    AnimationComponent* m_pAnimationComponent;
    DamageAuraComponent* m_pDamageAuraComponent;
    State m_State;
};

#endif