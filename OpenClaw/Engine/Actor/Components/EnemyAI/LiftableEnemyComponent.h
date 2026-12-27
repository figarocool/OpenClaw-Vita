#ifndef __LIFTABLE_ENEMY_COMPONENT_H__
#define __LIFTABLE_ENEMY_COMPONENT_H__

#include "../../../SharedDefines.h"
#include "../LiftableComponent.h"
#include "../ControllerComponents/HealthComponent.h"

class AnimationComponent;
class EnemyAIComponent;

// Libero, in braccio a Claw, in volo, a terra dopo il lancio, morto
enum LiftableEnemyState
{
    LiftableEnemyState_Free,
    LiftableEnemyState_Carried,
    LiftableEnemyState_Thrown,
    LiftableEnemyState_Paused,
    LiftableEnemyState_Dead
};

// Permette a Claw di sollevare un nemico sopra la testa e lanciarlo (i boss no).
//  - non si prende mentre colpisce o cade, ne' per 1,5 s dopo essersi rialzato da un lancio
//  - chi si trova sulla sua strada perde quanto lui toglie con un attacco
//  - rimbalza due volte, ogni volta a un terzo della velocita', e alla terza si ferma.
//    Resta a terra mezzo secondo, perde 4 di vita, poi muore o si rialza
//  - se dopo 2 s e' ancora in aria, e' finito in un burrone e muore
// Usa le animazioni lifted / lifted1, lifted2 e thrown.
class LiftableEnemyComponent : public LiftableComponent, public HealthObserver
{
public:
    LiftableEnemyComponent();
    virtual ~LiftableEnemyComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual TiXmlElement* VGenerateXml() override;
    virtual void VUpdate(uint32 msDiff) override;

    // Funzioni di HealthObserver
    virtual void VOnHealthBelowZero(DamageType damageType, int sourceActorId) override;

    // Funzioni di LiftableComponent
    virtual bool VCanBeLifted() override;
    virtual void VOnLifted(int carrierActorId) override;
    virtual Point VGetCarryOffset() const override { return m_CarryOffset; }
    virtual void VSetCarryPosition(const Point& position, Direction carrierDirection, bool bAboveHead) override;
    virtual void VOnThrown(Direction direction, int power) override;
    virtual void VOnDropped(double speedX) override;
    virtual bool VIsThrown() const override { return m_State == LiftableEnemyState_Thrown; }
    virtual bool VIsImpactFixture(FixtureType fixtureType) const override;
    virtual void VOnThrownImpact(Actor* pOtherActor, bool bLanded, const Point& impactVelocity) override;

private:
    void Recover();

    // Dati letti dall'XML
    Point m_ThrowSpeed;
    int m_ThrowPower;
    Point m_CarryOffset;
    float m_ThrowGravityScale;
    int m_ThrowDamage;
    int m_ThrowSelfDamage;
    int m_MaxFlyTime;
    int m_MaxBounces;
    float m_BounceSpeedFactor;
    int m_PauseTime;
    int m_RecoveryTime;

    // Stato interno
    LiftableEnemyState m_State;
    std::string m_LiftedAnimation;
    std::string m_CarriedAnimation;
    std::string m_ThrownAnimation;
    bool m_bHasLiftAnimations;

    int m_CarrierActorId;
    Point m_CarryPosition;
    bool m_bCarryPositionSet;
    Direction m_ThrowDirection;
    int m_FlyTime;
    int m_BounceCount;
    int m_RestTime;
    int m_PauseTimeLeft;
    int m_RecoveryTimeLeft;
    Point m_LandingVelocity;
    std::vector<uint32> m_HitActorIds;
    std::vector<uint32> m_PendingHitActorIds;
    std::vector<std::pair<uint32_t, uint32_t>> m_SavedCollisionFilters;

    bool m_bPendingLift;
    bool m_bPendingThrow;
    bool m_bPendingDrop;
    // Scappato di mano a Claw, non lanciato: si rialza senza farsi male
    bool m_bDropped;
    double m_DropSpeedX;
    bool m_bPendingLanding;
    bool m_bPendingWallHit;

    shared_ptr<IGamePhysics> m_pPhysics;
    AnimationComponent* m_pAnimationComponent;
    HealthComponent* m_pHealthComponent;
    EnemyAIComponent* m_pEnemyAIComponent;
};

#endif
