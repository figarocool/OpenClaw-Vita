#ifndef __TOGGLEPEGAICOMPONENT_H__
#define __TOGGLEPEGAICOMPONENT_H__

#include "../../../SharedDefines.h"
#include "../../ActorComponent.h"

#include "../TimedFrames.h"

// Pioli che rientrano ed escono a tempo
class TogglePegAIComponent : public ActorComponent
{
public:
    TogglePegAIComponent();
    virtual ~TogglePegAIComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;

private:
    // Dati letti dall'XML
    TogglePegDef m_Properties;

    enum State { State_Out, State_Hiding, State_Hidden, State_Showing };

    void SetSolid(bool bSolid);
    void PlayToggleSound();

    State m_State;
    bool m_bSolid;
    TimedCycle m_Cycle;
    FrameRunner m_Frames;

    shared_ptr<IGamePhysics> m_pPhysics;
};

#endif
