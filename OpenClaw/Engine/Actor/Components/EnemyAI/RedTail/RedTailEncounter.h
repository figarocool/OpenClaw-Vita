#pragma once

#include "../EnemyAIStateComponent.h"
#include "../../AnimationComponent.h"

// Red Tail (livello 13): coltelli, pistola, scivolata, calcio e vento che spinge
// Claw verso gli spuntoni. Salta tra la piattaforma e il terreno.
class RedTailAIStateComponent : public BaseBossAIStateComponennt, public AnimationObserver
{
public:
    RedTailAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;

    // EnemyAIStateComponent API
    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override;
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_BrainRedTail; }
    virtual void VUpdate(uint32 msDiff) override;
    virtual bool VCanEnter() override { return true; }

    // AnimationObserver API
    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;
    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    // HealthObserver API
    virtual void VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId) override;
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) override;
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) override;

protected:
    virtual void VOnBossFightStarted() override;
    virtual void VOnBossFightEnded(bool isBossDead) override;

private:
    enum Phase { Phase_Idle, Phase_Knives, Phase_Pistol, Phase_Kick, Phase_Slide, Phase_Wind, Phase_Jump, Phase_Hurt };

    void SetPhase(Phase phase, const std::string& animation, int duration);
    void ChooseAttack();
    void ThrowKnives();
    void StartJump(const Point& destination);
    void FaceClaw();
    void Say(const std::string& sound);

    Phase m_Phase;
    int m_TimeLeft;
    int m_HurtCooldown;
    bool m_bHitDone;
    bool m_bShotDone;
    bool m_bOnPlatform;
    double m_GroundY;
    double m_SlideEndX;
    Point m_JumpFrom;
    Point m_JumpTo;
    Point m_GemPosition;
};

// Vento dell'arena, lo accende Red Tail
class RedTailWindComponent : public ActorComponent
{
public:
    RedTailWindComponent() : m_TimeLeft(0), m_DebrisTimer(0) { }
    virtual ~RedTailWindComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override { return true; }
    virtual void VPostInit() override { s_pInstance = this; }
    virtual void VUpdate(uint32 msDiff) override;

    static void Blow();
    static void Stop();

private:
    struct Debris { uint32 actorId; Point speed; };

    static RedTailWindComponent* s_pInstance;

    int m_TimeLeft;
    int m_DebrisTimer;
    std::vector<Debris> m_Debris;
};
