#ifndef __CHAMELEON_AI_STATE_COMPONENT_H__
#define __CHAMELEON_AI_STATE_COMPONENT_H__

#include "EnemyAIStateComponent.h"
#include "../AnimationComponent.h"

// Camaleonte (livelli 13 e 14): sparisce, ricompare in un punto a caso della sua zona
// e colpisce Claw con la lingua se gli e' vicino
class ChameleonAIStateComponent : public BaseEnemyAIStateComponent, public AnimationObserver
{
public:
    ChameleonAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override;
    // Vale come pattuglia: toccarlo senza che attacchi non fa male
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_Patrolling; }
    virtual bool VCanEnter() override { return true; }

    virtual void VOnAnimationLooped(Animation* pAnimation) override;

private:
    enum Phase { Phase_Idle, Phase_FadeOut, Phase_Hidden, Phase_FadeIn, Phase_Strike };

    bool CanStrike();
    void StartStrike();
    void FaceClaw();

    int m_LeftBorder;
    int m_RightBorder;
    std::string m_SoundsPath;

    Phase m_Phase;
    int m_TimeLeft;
    bool m_bHitDone;
};

#endif
