#ifndef __FLOOR_SPIKE_COMPONENT_H__
#define __FLOOR_SPIKE_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "TimedFrames.h"

// Chiodi che escono dal pavimento a tempo
class FloorSpikeComponent : public ActorComponent
{
public:
    FloorSpikeComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;

    virtual TiXmlElement* VGenerateXml() override { assert(false && "Unimplemented"); return NULL; }

    virtual void VUpdate(uint32 msDiff) override;

private:
    // Dati letti dall'XML
    TimedCycle m_Cycle;
    std::string m_ActivateSound;
    std::string m_DeactivateSound;

    enum State { State_Down, State_Rising, State_Up, State_Lowering };

    void PlayMoveSound(const std::string& soundPath);

    // Stato interno
    State m_State;
    FrameRunner m_Frames;
    // Dove punge, attorno alla sua posizione
    int m_Left, m_Top, m_Right, m_Bottom;
};

#endif