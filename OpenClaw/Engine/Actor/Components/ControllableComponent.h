#ifndef CONTROLLABLECOMPONENT_H_
#define CONTROLLABLECOMPONENT_H_

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "AnimationComponent.h"
#include "ControllerComponents/HealthComponent.h"
#include "../../Util/PrimeSearch.h"

// Serve a non legare i comandi al solo Claw:
// chi comanda passa da questa classe e ogni personaggio decide come fare
class ControllableComponent : public ActorComponent
{
public:
    ControllableComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* data) override;
    virtual bool VInitDelegate(TiXmlElement* pData) { return true; }
    virtual TiXmlElement* VGenerateXml() override;
    virtual void VPostInit() override;

    bool IsActive() const { return m_Active; }
    void SetActive(bool active) { m_Active = active; }

    // Funzioni per le classi derivate
    virtual void VOnStartFalling() = 0;
    virtual void VOnLandOnGround(float fromHeight) = 0;
    virtual void VOnStartJumping() = 0;
    virtual bool VOnDirectionChange(Direction direction) = 0;
    virtual void VOnStopMoving() = 0;
    virtual void VOnRun() = 0;
    virtual void VOnClimb(bool bIsClimbingUp, bool bIsOnTopEdge) = 0;
    virtual void VOnStopClimbing() = 0;
    virtual void OnAttack() = 0;
    virtual void OnFire(bool outOfAmmo = false) = 0;
    virtual void OnFireEnded() = 0;
    virtual void OnDuck() = 0;
    virtual void OnStand() = 0;
    virtual void VOnAttachedToRope() = 0;
    virtual void VDetachFromRope() = 0;
    virtual bool VIsAttachedToRope() = 0;

    virtual bool CanMove() = 0;
    // Un tasto nuovo interrompe il colpo, se e' gia' partito
    virtual void InterruptAttack(bool bNewKey, bool bDown) { }
    // Gli e' sparito il terreno sotto i piedi: smette di colpire e cade
    virtual void LoseGround() { }
    virtual bool IsActorFrozen() = 0;
    virtual bool IsDucking() = 0;

    virtual bool IsDying() = 0;
    virtual bool InPhysicsCapableState() = 0;
    // Spinta all'indietro dopo un colpo, in metri al secondo
    virtual double GetKnockbackSpeed() { return 0.0; }

    virtual bool IsClimbing() = 0;

    // Porta in braccio un barile o un nemico: va piano e non puo' saltare, abbassarsi o salire le scale
    virtual bool IsCarrying() { return false; }
    virtual bool IsCarryStepPaused() { return false; }

    virtual void SetFrozen(bool frozen) { m_bFrozen = frozen; }

    void SetMaxJumpHeight(int maxJumpHeight) { m_MaxJumpHeight = maxJumpHeight; }
    int GetMaxJumpHeight() { return m_MaxJumpHeight; }

    void SetLookingUpTime(int32 msTime) { m_LookingUpTime = msTime; }
    void AddLookingUpTime(int32 msTime) { m_LookingUpTime += msTime; }

    void SetFrozenTime(int32 msTime) { m_FrozenTime = msTime; }
    void AddFrozenTime(int32 msTime) { m_FrozenTime += msTime; }

    void SetDuckingTime(int32 msTime) { m_DuckingTime = msTime; }
    void AddDuckingTime(int32 msTime) { m_DuckingTime += msTime; }

protected:
    bool m_Active;
    bool m_bFrozen;

    int m_DuckingTime;
    int m_LookingUpTime;
    int m_FrozenTime;

    int m_MaxJumpHeight;
};

enum ClawState
{
    ClawState_None,
    ClawState_Standing,
    ClawState_Walking,
    ClawState_Jumping,
    ClawState_Falling,
    ClawState_Climbing,
    ClawState_Ducking,
    ClawState_Shooting,
    ClawState_DuckShooting,
    ClawState_JumpShooting,
    ClawState_Attacking,
    ClawState_DuckAttacking,
    ClawState_JumpAttacking,
    ClawState_TakingDamage,
    ClawState_Dying,
    ClawState_HoldingRope,
    ClawState_Frozen,
    ClawState_Idle,
    ClawState_Lifting,
    ClawState_Throwing
};

class PositionComponent;
class PhysicsComponent;
class ActorRenderComponent;
class AnimationComponent;
class AmmoComponent;
class PowerupComponent;
class HealthComponent;
class FollowableComponent;
class LiftableComponent;
// I movimenti di Claw: camminare, saltare, colpire, sparare, arrampicarsi, morire
class ClawControllableComponent : 
    public ControllableComponent, 
    public AnimationObserver, 
    public HealthObserver
{
public:
    ClawControllableComponent();
    virtual ~ClawControllableComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInitDelegate(TiXmlElement* data) override;
    virtual void VPostInit() override; 
    virtual void VPostPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    // Funzioni per le classi derivate
    virtual void VOnStartFalling() override;
    virtual void VOnLandOnGround(float fromHeight) override;
    virtual void VOnStartJumping() override;
    virtual bool VOnDirectionChange(Direction direction) override;
    virtual void VOnStopMoving() override;
    virtual void VOnRun() override;
    virtual void VOnClimb(bool bIsClimbingUp, bool bIsOnTopEdge) override;
    virtual void VOnStopClimbing() override;
    virtual void OnAttack() override;
    virtual void OnFire(bool outOfAmmo = false) override;
    // Prende quest'arma e la usa. Mentre colpisce o spara l'arma non cambia
    void OnFireWith(AmmoType ammoType);
    bool CanStartFiring();
    virtual void OnFireEnded() override;
    virtual void OnDuck() override;

    virtual void VOnAttachedToRope() override;
    virtual void VDetachFromRope() override;
    virtual bool VIsAttachedToRope() override { return m_State == ClawState_HoldingRope; }

    virtual bool CanMove() override;
    virtual void InterruptAttack(bool bNewKey, bool bDown) override;
    virtual void LoseGround() override;
    virtual bool IsActorFrozen() override;
    virtual bool IsDucking() override;
    virtual void OnStand() override;

    virtual bool IsDying() override { return m_State == ClawState_Dying; }
    // Ucciso da un nemico: il corpo resta al suo posto e cade solo il disegno, di tanti punti
    bool IsFallDying() const { return m_bFallDeath; }
    double GetFallDeathOffset() const { return m_bFallDeath ? m_FallDeathOffset : 0; }
    virtual bool InPhysicsCapableState() override { return (m_State != ClawState_Dying && m_State != ClawState_TakingDamage); }
    virtual double GetKnockbackSpeed() override;

    // Un po' arrangiato
    virtual bool IsClimbing() override;

    // Quello che i nemici guardano per decidere cosa fare
    bool IsFacingRight() const { return m_Direction == Direction_Right; }
    bool IsAttackingWithSword() const;
    bool IsAboutToHit() const;
    // Pugno, montante o calcio, cioe' senza spada
    bool IsPunching() const;
    // Il montante: e' l'unico colpo che fa piegare all'indietro la testa dei nemici
    bool IsUppercut() const;
    // In piedi per terra, ne' accucciato ne' in aria
    bool IsOnFeet();

    // Abbraccio dell'orso: Claw resta fermo finche' non lo lasciano. Ogni tasto premuto aiuta a liberarsi
    bool CanBeHugged();
    bool IsHugged() const { return m_bHugged; }
    void SetHugged(bool bHugged);
    void MoveHugged(const Point& position, bool bFacingRight);
    void ShowHugImage(int imageId);
    void OnAnyKeyPressed() { m_HugKeyPresses++; }
    bool TakeHugKeyPress();

    bool IsHoldingRope() { return m_State == ClawState_HoldingRope; }
    bool IsCarryingObject() { return m_CarriedActorId != INVALID_ACTOR_ID; }
    virtual bool IsCarrying() override { return IsCarryingObject(); }
    virtual bool IsCarryStepPaused() override;
    // Tasto per alzare e lanciare: prende il barile o il nemico vicino, o lancia quello che ha
    void OnLift();
    void SetThrowButtonDown(bool bDown) { m_bThrowButtonDown = bDown; }

    // Vero se Claw commenta: allora il nemico non grida
    // Claw dice una frase, con il punto esclamativo sopra la testa
    bool Say(int chance, const std::string& sound);
    bool OnClawKilledEnemy(DamageType killDamageType, Actor* pKilledEnemyActor);

    // Funzioni di AnimationObserver
    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;
    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    // Funzioni di HealthObserver
    virtual void VOnHealthBelowZero(DamageType damageType, int sourceActorId) override;
    virtual void VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId) override;

private:
    void BossFightStartedDelegate(IEventDataPtr pEvent);
    void BossFightEndedDelegate(IEventDataPtr pEvent);

    void SetCurrentPhysicsState();
    bool IsAttackingOrShooting();
    bool IsTeetering();

    // Alzare, portare e lanciare barili e nemici
    bool TryLiftObject();
    // Il nemico, la cassa o il barile piu' vicino nella direzione in cui guarda. Distanza fra i due corpi
    Actor* FindTarget(int& distance, bool& bPerson, int& feet);
    void ChooseAttack();
    void ThrowCarriedObject();
    void ReleaseCarriedObject(int power);
    void UpdateThrowCharge(uint32 msDiff);
    void DropCarriedObject(double speedX = 0.0);
    LiftableComponent* GetCarriedObject();
    void UpdateCarriedObjectPosition();
    // Fa partire l'animazione, o quella con le braccia occupate se Claw porta qualcosa
    void SetMovementAnimation(const std::string& animName);

    bool m_bIsInBossFight;
    bool m_bHugged;
    int m_HugKeyPresses;

    int m_TakeDamageDuration;
    int m_TakeDamageTimeLeftMs;

    // Caduta fuori dallo schermo quando lo uccide un nemico
    void UpdateFallDeath(uint32 msDiff);
    void FinishDeath();
    bool m_bFallDeath = false;
    int m_FallDeathMs = 0;
    double m_FallDeathOffset = 0;
    double m_FallDeathSpeed = 0;
    double m_KnockbackSpeed;

    int m_ThrowingTime;
    // Tasto gia' lasciato: il lancio parte appena il braccio e' alzato
    bool m_bThrowWhenReady = false;

    // Il colpo di questa animazione e' gia' partito
    bool m_bHasShot = false;
    // Fotogrammi passati da quando il colpo e' partito, -1 se deve ancora partire
    int m_FramesSinceAttack = -1;
    void Shoot(const std::string& animName);
    bool m_bThrowButtonDown;
    bool m_bChargingThrow;
    int m_ThrowCharge;
    int m_CarriedActorId;

    Point m_TeeterCheck;    // Dove ha guardato l'ultima volta se e' sull'orlo
    bool m_bTeetersLeft = false;
    bool m_bTeeters;

    ClawState m_State;
    ClawState m_LastState;

    std::vector<std::string> m_TakeDamageSoundList;
    std::vector<std::string> m_IdleQuoteSoundList;
    uint32 m_IdleTime;

    unique_ptr<PrimeSearch> m_pIdleQuotesSequence;

    Direction m_Direction;
    PhysicsComponent* m_pPhysicsComponent;
    AnimationComponent* m_pClawAnimationComponent;
    ActorRenderComponent* m_pRenderComponent;
    PositionComponent* m_pPositionComponent;
    AmmoComponent* m_pAmmoComponent;
    PowerupComponent* m_pPowerupComponent;
    HealthComponent* m_pHealthComponent;
    FollowableComponent* m_pExclamationMark;
};

#endif
