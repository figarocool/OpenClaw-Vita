#pragma once

#include "../EnemyAIStateComponent.h"
#include "../../AnimationComponent.h"

class HealthComponent;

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
    enum Phase
    {
        Phase_Home, Phase_Run, Phase_Knives, Phase_Pistol, Phase_Kick, Phase_Slide, Phase_Wind,
        Phase_Jump, Phase_Fall, Phase_Block, Phase_Hurt,
    };
    // Cosa fare quando finisce la corsa o il salto. I numeri sono quelli dell'originale
    enum Action
    {
        Action_None = 0, Action_Wind = 1, Action_Pistol = 2, Action_Knives = 3,
        Action_Slide = 4, Action_Kick = 5, Action_Die = 6,
    };

    void SetPhase(Phase phase, const char* pAnimation);
    void Home(int wait = 500);
    void DoAction(Action action);
    void Decide();
    void ChooseAttack();
    void Run(Action action);
    void Knives();
    void Pistol();
    void Kick();
    void Slide();
    void Wind();
    void Jump(Action action);
    void JumpUp(Action action);
    void JumpDown(Action action);
    void Launch(const Point& target);
    void Land();
    void EndAnimation();
    void ThrowKnives();
    void Shoot();

    int GetZone() const;
    bool IsOnGround() const;
    bool IsClawDown() const;
    bool IsSameHeight() const;
    bool IsClawRight() const;
    bool IsFacingRight() const;
    // Da che altezza in giu' il terreno lo ferma
    double GetSupportY() const;
    // Si sposta senza uscire dall'arena. Vero se e' arrivato al bordo verso cui andava
    bool MoveBy(double deltaX);
    void Face(bool bRight);
    void FaceClaw() { Face(IsClawRight()); }
    void HoldFrame(uint32 imageId);
    void Taunt();
    void SetAttackDelay();

    Phase m_Phase;
    Action m_Action;
    HealthComponent* m_pHealth;
    // Attesa prima della prossima scelta e prima del prossimo attacco
    int m_Wait;
    int m_AttackDelay;
    int m_Invulnerable;
    // Il terzo colpo di fila lo schiva con un salto
    int m_Hits;
    bool m_bDodge;
    bool m_bBlock;
    bool m_bFallToDeath;
    bool m_bReadyToDie;
    bool m_bShotDone;
    // Mentre sale o scende attraversa la piattaforma
    bool m_bThroughFloor;
    bool m_bJumpingUp;
    double m_SlideEndX;
    Point m_Speed;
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
    static bool IsBlowing() { return s_pInstance != NULL && s_pInstance->m_TimeLeft > 0; }

private:
    struct Debris { uint32 actorId; Point speed; };

    static RedTailWindComponent* s_pInstance;

    int m_TimeLeft;
    int m_DebrisTimer;
    std::vector<Debris> m_Debris;
};
