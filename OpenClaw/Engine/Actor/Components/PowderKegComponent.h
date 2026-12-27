#ifndef __POWDER_KEG_COMPONENT_H__
#define __POWDER_KEG_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "ControllerComponents/HealthComponent.h"
#include "LiftableComponent.h"

class AnimationComponent;

// Fermo, in braccio a Claw, in volo, scoppiato
enum PowderKegState
{
    PowderKegState_Idle,
    PowderKegState_Carried,
    PowderKegState_Thrown,
    PowderKegState_Exploded
};

// Permette a Claw di sollevare e lanciare un barile. Quando vola ferisce i nemici che incontra,
// e scoppia appena tocca il livello.
class PowderKegComponent : public LiftableComponent, public HealthObserver
{
public:
    PowderKegComponent();
    virtual ~PowderKegComponent();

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
    virtual Point VGetCarryOffset() const override { return Point(-10, -65); }
    virtual Point VGetGrabOffset() const override { return Point(30, -30); }
    virtual void VSetCarryPosition(const Point& position, Direction carrierDirection, bool bAboveHead) override;
    virtual void VOnThrown(Direction direction, int power) override;
    virtual void VOnDropped(double speedX) override;
    virtual bool VIsThrown() const override { return m_State == PowderKegState_Thrown; }
    virtual bool VIsImpactFixture(FixtureType fixtureType) const override;
    virtual void VOnThrownImpact(Actor* pOtherActor, bool bLanded, const Point& impactVelocity) override;

private:
    void ApplyCarryPosition();
    void PutOnFloor();
    void SetFlightBody();
    void StartFlight(const Point& speed);

    // Dati letti dall'XML
    Point m_ThrowSpeed;
    int m_ThrowPower;
    int m_ThrowDamage;
    float m_ThrowGravityScale;
    int m_MaxFlyTime;

    // Stato interno
    PowderKegState m_State;
    int m_CarrierActorId;
    Point m_CarryPosition;
    Direction m_ThrowDirection;
    int m_FlyTime;
    double m_DropSpeedX;

    bool m_bPendingLift;
    bool m_bPendingThrow;
    bool m_bPendingDrop;
    bool m_bPendingExplode;
    bool m_bOnFloor;
    std::vector<uint32> m_HitActorIds;
    std::vector<uint32> m_PendingHitActorIds;

    shared_ptr<IGamePhysics> m_pPhysics;
    AnimationComponent* m_pAnimationComponent;
    HealthComponent* m_pHealthComponent;
};

#endif
