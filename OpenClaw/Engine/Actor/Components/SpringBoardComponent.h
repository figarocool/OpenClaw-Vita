#ifndef __SPRING_BOARD_COMPONENT_H__
#define __SPRING_BOARD_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "AnimationComponent.h"
#include "TriggerComponents/TriggerComponent.h"

// Pedana che lancia in alto chi ci salta sopra
class SpringBoardComponent : public ActorComponent, public AnimationObserver, public TriggerObserver
{
public:
    SpringBoardComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual TiXmlElement* VGenerateXml() override { assert(false && "Unimplemented"); return NULL; }

    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;
    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    virtual void VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType) override;
    virtual void VOnActorLeftTrigger(Actor* pActorWhoLeft, FixtureType triggerType) override;

    // Dati interni
    void OnActorBeginContact(Actor* pActor);
    void OnActorEndContact(Actor* pActor);

private:
    void Launch();

    // Dati letti dall'XML
    SpringBoardDef m_Properties;

    bool m_bHasIdleAnimation;

    ActorList m_StandingActorsList;

    // Sta scattando, oppure da quanto tempo c'e' sopra qualcuno
    bool m_bSpringing;
    uint32 m_WaitTime;

    shared_ptr<IGamePhysics> m_pPhysics;
    AnimationComponent* m_pAnimationComponent;
};

#endif //__SPRING_BOARD_COMPONENT_H__