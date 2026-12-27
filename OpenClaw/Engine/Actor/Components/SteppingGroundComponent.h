#ifndef __STEPPING_GROUND_COMPONENT_H__
#define __STEPPING_GROUND_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "TimedFrames.h"

// Pietre che affondano sotto i piedi e poi tornano su
class SteppingGroundComponent : public ActorComponent
{
public:
    SteppingGroundComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;

    virtual TiXmlElement* VGenerateXml() override { assert(false && "Unimplemented"); return NULL; }

    void OnActorContact(Actor* pActor);

    virtual void VUpdate(uint32 msDiff) override;

private:
    // Dati letti dall'XML
    SteppingGroundDef m_Properties;

    enum State { State_Up, State_Waiting, State_Sinking, State_Down, State_Rising };

    State m_State;
    int m_TimeLeft;
    FrameRunner m_Frames;

    shared_ptr<IGamePhysics> m_pPhysics;
};

#endif