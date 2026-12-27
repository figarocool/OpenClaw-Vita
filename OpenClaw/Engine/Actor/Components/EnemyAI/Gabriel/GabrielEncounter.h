#ifndef __GABRIEL_ENCOUNTER_H__
#define __GABRIEL_ENCOUNTER_H__

#include "../EnemyAIStateComponent.h"
#include "../../TriggerComponents/TriggerComponent.h"

class GabrielCannonComponent;
class FollowableComponent;

// Gabriel (livello 8): a ogni attesa sceglie alla pari tra bombe, pirata e cannone.
// Lo feriscono solo le sue cannonate: ne servono cinque.
class GabrielAIStateComponent : public BaseBossAIStateComponennt, public AnimationObserver
{
public:
    GabrielAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VOnWorldFinishedLoading() override;

    // Funzioni di EnemyAIStateComponent
    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override;
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_BrainGabriel; }
    virtual void VUpdate(uint32 msDiff) override;
    virtual bool VCanEnter() override { return true; }

    // Funzioni di AnimationObserver
    virtual void VOnAnimationAtLastFrame(Animation* pAnimation) override;

    // Funzioni di HealthObserver
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) override { return true; }
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) override;

    // Colpito dal suo cannone
    void OnCannonHit();
    double GetY();
    bool IsInFight() const { return m_IsActive && m_bBossFightStarted && !IsDying(); }

protected:
    virtual void VOnBossFightStarted() override;
    virtual void VOnBossFightEnded(bool isBossDead) override;

private:
    enum Phase
    {
        Phase_Idle, Phase_Bombs, Phase_Pirate, Phase_Cannon, Phase_Blocked, Phase_Hit,
        Phase_DeathTalk, Phase_DeathJump, Phase_DeathLand, Phase_DeathLast, Phase_Gone
    };

    // Bombe in volo e pirati che saltano giu' dalla nave
    struct Flying { uint32 actorId; Point position; Point speed; bool bJumping; };

    bool IsDying() const { return m_Phase >= Phase_DeathTalk; }
    void SetPhase(Phase phase, const std::string& animation, int duration, int delay = 0);
    void StartIdle();
    void StartBombs();
    void StartPirate();
    void StartCannon();
    void EndPhase();
    void ThrowBombs();
    void CallPirate();
    void UpdateBombs(double seconds);
    void UpdateArrivals(double seconds);
    int CountPirates();
    void ClearHelpers();
    int Say(const char* pSound);

    GabrielCannonComponent* m_pGabrielCannonComponent;
    FollowableComponent* m_pQuestionMark;

    Phase m_Phase;
    int m_Time;          // da quando la fase e' iniziata
    int m_Delay;         // attesa prima che parta l'animazione
    int m_Duration;      // attesa piu' animazione
    int m_FlipTime;
    int m_BlockCooldown;
    int m_CannonHits;
    bool m_bEventDone;
    Point m_Home;
    Point m_FallPosition;
    Point m_FallSpeed;

    std::vector<Flying> m_Bombs;
    std::vector<Flying> m_Arrivals;
    std::vector<uint32> m_Pirates;
    std::vector<std::pair<uint32, int> > m_Explosions;   // chi e tempo rimasto
};

// Il bottone che fa sparare il cannone verso Gabriel
class GabrielCannonButtonComponent : public ActorComponent, public TriggerObserver
{
public:
    GabrielCannonButtonComponent();
    virtual ~GabrielCannonButtonComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnWorldFinishedLoading() override;

    void Reset();

    // Funzioni di TriggerObserver
    virtual void VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType);

private:
    std::string m_BlinkingAnim;
    std::string m_PressedImageName;
    std::string m_ButtonPressSound;

    //---------------
    GabrielCannonComponent* m_pGabrielCannonComponent;
    AnimationComponent* m_pAnimationComponent;
    ActorRenderComponent* m_pRenderComponent;
};

// Il cannone nella stanza di Gabriel
class GabrielCannonComponent : public ActorComponent
{
public:
    GabrielCannonComponent();
    virtual ~GabrielCannonComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnWorldFinishedLoading() override;

    // Gabriel tira la leva
    void Fire();
    // Claw preme il pulsante. Falso se era gia' premuto
    bool Press();

private:
    enum State { State_Home, State_Rising, State_Dropping, State_Firing };

    void BossFightStartedDelegate(IEventDataPtr pEvent);
    void BossFightEndedDelegate(IEventDataPtr pEvent);

    void SetState(State state, const std::string& animation, int duration);
    void Reset();
    void Shoot();
    void UpdateSwitch(uint32 msDiff);
    void UpdateBall(uint32 msDiff);

    std::string m_HorizontalFireAnim;
    std::string m_VerticalFireAnim;
    std::string m_ToVerticalAnim;
    std::string m_ToHorizontalAnim;
    std::string m_IdleAnim;

    std::string m_CannonRiseSound;
    std::string m_CannonDropSound;

    //-----------
    GabrielCannonButtonComponent* m_pCannonButton;
    GabrielAIStateComponent* m_pGabriel;
    AnimationComponent* m_pAnimationComponent;

    State m_State;
    int m_TimeLeft;
    bool m_bActive;
    bool m_bPressed;
    bool m_bFireRequested;
    bool m_bFired;
    bool m_bVertical;

    int m_SwitchTime;
    uint32 m_SwitchId;

    // Palla sparata in su
    uint32 m_BallId;
    Point m_BallPosition;
};

#endif