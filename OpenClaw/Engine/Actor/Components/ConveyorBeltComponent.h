#ifndef __CONVEYOR_BELT_COMPONENT_H__
#define __CONVEYOR_BELT_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

// Nastro che trascina chi ci sta sopra
class ConveyorBeltComponent : public ActorComponent
{
public:
    ConveyorBeltComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;

    virtual void VPostPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    // Dati interni
    void OnActorBeginContact(Actor* pActor);
    void OnActorEndContact(Actor* pActor);

private:
    double m_Speed;     // Punti al secondo
    bool m_bIsRightEnd;

    ActorList m_StandingActorsList;
};

#endif //__CONVEYOR_BELT_COMPONENT_H__