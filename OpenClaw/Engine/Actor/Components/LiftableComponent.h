#ifndef __LIFTABLE_COMPONENT_H__
#define __LIFTABLE_COMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

// Base di tutto quello che Claw puo' alzare, portare sopra la testa e lanciare (barili, nemici).
// Ognuno si registra da solo, cosi' lo si trova dalla posizione o dal numero dell'attore
// senza sapere che tipo di oggetto e'.
// Le modifiche alla fisica vanno fatte in VUpdate: alzare, lanciare, lasciare e urtare
// possono arrivare mentre Box2D sta lavorando e il suo mondo e' bloccato.
class LiftableComponent : public ActorComponent
{
public:
    LiftableComponent();
    virtual ~LiftableComponent();

    virtual void VPostInit() override;

    // L'oggetto sollevabile piu' vicino davanti a quel punto, o NULL
    static LiftableComponent* FindLiftable(const Point& position, Direction facingDirection, const Point& maxDistance);
    // Il componente sollevabile di quell'attore, o NULL
    static LiftableComponent* GetLiftable(uint32 actorId);

    // Velocita' del lancio secondo la forza
    static Point GetThrowSpeed(Direction direction, int power);

    uint32 GetLiftableActorId() const { return m_LiftableActorId; }

    virtual bool VCanBeLifted() = 0;
    virtual void VOnLifted(int carrierActorId) = 0;
    // Dove sta l'oggetto sopra la testa, rispetto a Claw girato a destra
    virtual Point VGetCarryOffset() const = 0;
    // Dove sta nel primo momento, quando Claw l'ha appena afferrato
    virtual Point VGetGrabOffset() const { return VGetCarryOffset(); }
    virtual void VSetCarryPosition(const Point& position, Direction carrierDirection, bool bAboveHead) = 0;
    // power da 0 a 100: quanto a lungo e' stato tenuto premuto il tasto (3 secondi = 100)
    virtual void VOnThrown(Direction direction, int power) = 0;
    // Gli e' scappato di mano: cade da solo. speedX in metri al secondo
    virtual void VOnDropped(double speedX) = 0;

    virtual bool VIsThrown() const = 0;
    // Se l'urto di quella parte del corpo conta come urto dell'oggetto lanciato
    virtual bool VIsImpactFixture(FixtureType fixtureType) const = 0;
    // Chiamata dalla fisica. pOtherActor e' NULL quando ha colpito il livello: allora bLanded
    // dice se e' caduto a terra oppure contro un muro o un soffitto.
    // impactVelocity e' la velocita' subito prima dell'urto
    virtual void VOnThrownImpact(Actor* pOtherActor, bool bLanded, const Point& impactVelocity) = 0;

private:
    uint32 m_LiftableActorId;

    static std::map<uint32, LiftableComponent*> s_Liftables;
};

#endif
