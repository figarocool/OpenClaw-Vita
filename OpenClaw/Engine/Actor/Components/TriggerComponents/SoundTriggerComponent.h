#ifndef __SOUND_TRIGGER_COMPONENT__
#define __SOUND_TRIGGER_COMPONENT__

#include "../../ActorComponent.h"
#include "../../../Events/EventMgr.h"

//=====================================================================================================================
// SoundTriggerComponent
//
// Un suono (o una frase di Claw) che parte quando il centro di Claw entra in una zona.
// Suona una volta sola per ogni vita; con EnterCount -1 suona a ogni ingresso.
//=====================================================================================================================

class SoundTriggerComponent : public ActorComponent
{
public:
    SoundTriggerComponent();
    virtual ~SoundTriggerComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;
    virtual void VUpdate(uint32 msDiff) override;

private:
    enum State
    {
        State_Ready,
        State_WaitForExit,      // Si riattiva quando Claw esce dalla zona
        State_WaitForNewLife    // Si riattiva quando Claw perde una vita
    };

    void ClawDiedDelegate(IEventDataPtr pEvent);
    void Play(Actor* pClaw);

    std::string m_TriggerSound;
    bool m_bActivateDialog;
    int m_EnterCount;
    Point m_HalfSize;
    State m_State;
};

#endif
