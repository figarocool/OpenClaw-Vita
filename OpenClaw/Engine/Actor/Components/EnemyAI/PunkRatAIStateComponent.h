#ifndef __PUNK_RAT_AI_STATE_COMPONENT_H__
#define __PUNK_RAT_AI_STATE_COMPONENT_H__

#include "EnemyAIStateComponent.h"

// Topo cannoniere (livelli 2 e 8): va avanti e indietro dietro al cannone. Ogni volta che arriva
// dalla parte della miccia la accende, il cannone spara e il contraccolpo lo fa saltare
class PunkRatAIStateComponent : public BaseEnemyAIStateComponent, public AnimationObserver
{
public:
    PunkRatAIStateComponent();
    virtual ~PunkRatAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override;
    // Vale come pattuglia: toccarlo non fa male
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_Patrolling; }
    virtual bool VCanEnter() override { return true; }

    virtual void VOnAnimationLooped(Animation* pAnimation) override;

private:
    enum Phase { Phase_WalkLeft, Phase_WalkRight, Phase_Strike, Phase_Recoil };

    void Walk(bool bGoRight);
    void FireCannon();
    bool IsClawInvisible() const;

    ActorPrototype m_CannonActorProto;
    ActorPrototype m_ProjectileActorPrototype;

    Phase m_Phase;
    bool m_bAnimationEnded;
    bool m_bFiresLeft;
    Point m_Start;
    // Decide ogni quattro fotogrammi dell'originale (64 ms)
    uint32 m_ThinkTime;

    WeakActorPtr m_pCannon;
};

#endif
