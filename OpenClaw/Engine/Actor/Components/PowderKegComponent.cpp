#include <Box2D/Box2D.h>

#include "PowderKegComponent.h"
#include "AnimationComponent.h"
#include "PositionComponent.h"
#include "RenderComponent.h"
#include "../ActorTemplates.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../Physics/ClawPhysics.h"

const char* PowderKegComponent::g_Name = "PowderKegComponent";

static const int KEG_DEPTH = 20;

PowderKegComponent::PowderKegComponent()
    :
    m_ThrowSpeed(Point(7.0, -1.5)),
    m_ThrowPower(0),
    // Danno del barile
    m_ThrowDamage(20),
    m_ThrowGravityScale(2000.0f / 75.0f / 9.8f),
    m_MaxFlyTime(5000),
    m_State(PowderKegState_Idle),
    m_CarrierActorId(INVALID_ACTOR_ID),
    m_ThrowDirection(Direction_Right),
    m_FlyTime(0),
    m_DropSpeedX(0),
    m_bPendingLift(false),
    m_bPendingThrow(false),
    m_bPendingDrop(false),
    m_bPendingExplode(false),
    m_bOnFloor(false),
    m_pAnimationComponent(NULL),
    m_pHealthComponent(NULL)
{ }

// Non c'e' niente da liberare
PowderKegComponent::~PowderKegComponent()
{ }

bool PowderKegComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!m_pPhysics)
    {
        LOG_WARNING("Attemtping to create powder keg component without valid physics");
        return false;
    }

    ParseValueFromXmlElem(&m_ThrowSpeed, pData->FirstChildElement("ThrowSpeed"), "x", "y");
    ParseValueFromXmlElem(&m_ThrowDamage, pData->FirstChildElement("ThrowDamage"));
    ParseValueFromXmlElem(&m_ThrowGravityScale, pData->FirstChildElement("ThrowGravityScale"));
    ParseValueFromXmlElem(&m_MaxFlyTime, pData->FirstChildElement("MaxFlyTime"));

    return true;
}

void PowderKegComponent::VPostInit()
{
    LiftableComponent::VPostInit();

    m_pAnimationComponent = MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>()).get();
    m_pHealthComponent = MakeStrongPtr(m_pOwner->GetComponent<HealthComponent>()).get();
    assert(m_pAnimationComponent != NULL);
    assert(m_pHealthComponent != NULL);

    m_pHealthComponent->AddObserver(this);

    // Il barile fermo e' la prima immagine del suo scoppio
    m_pAnimationComponent->SetAnimation("explode");
    m_pAnimationComponent->PauseAnimation();
}

// Riscrive i dati nell'XML
TiXmlElement* PowderKegComponent::VGenerateXml()
{
    TiXmlElement* pBaseElement = new TiXmlElement(VGetName());

    XML_ADD_2_PARAM_ELEMENT("ThrowSpeed", "x", ToStr(m_ThrowSpeed.x).c_str(), "y", ToStr(m_ThrowSpeed.y).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("ThrowDamage", ToStr(m_ThrowDamage).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("ThrowGravityScale", ToStr(m_ThrowGravityScale).c_str(), pBaseElement);
    XML_ADD_TEXT_ELEMENT("MaxFlyTime", ToStr(m_MaxFlyTime).c_str(), pBaseElement);

    return pBaseElement;
}

void PowderKegComponent::VUpdate(uint32 msDiff)
{
    if (m_State == PowderKegState_Exploded)
    {
        return;
    }

    const uint32 kegId = m_pOwner->GetGUID();

    if (!m_bOnFloor)
    {
        m_bOnFloor = true;
        PutOnFloor();
    }

    // Come i nemici: in braccio a Claw gli sta davanti, altrimenti dipende da chi e' piu' in basso
    if (ActorRenderComponent* pRender = m_pOwner->GetRawComponent<ActorRenderComponent>())
    {
        if (m_State == PowderKegState_Carried)
        {
            pRender->SetZCoord((int32)zIndexes::ClawActor + 1);
        }
        else if (pRender->GetZCoord() >= (int32)zIndexes::ClawActor - 101 + KEG_DEPTH &&
            pRender->GetZCoord() <= (int32)zIndexes::ClawActor + KEG_DEPTH)
        {
            const SDL_Rect body = m_pPhysics->VGetAABB(kegId, true);
            pRender->PlaceAroundClaw(KEG_DEPTH, body.y + body.h);
        }
    }

    if (m_bPendingLift)
    {
        m_bPendingLift = false;

        // Finche' e' in braccio non partecipa alla fisica: segue Claw
        m_pPhysics->VDeactivate(kegId);
    }

    if (m_State == PowderKegState_Carried)
    {
        ApplyCarryPosition();
    }

    if (m_bPendingThrow)
    {
        m_bPendingThrow = false;
        StartFlight(GetThrowSpeed(m_ThrowDirection, m_ThrowPower));
        m_pAnimationComponent->SetAnimation("thrown");
        m_pAnimationComponent->ResumeAnimation();
    }

    if (m_bPendingDrop)
    {
        // Scappato di mano: cade dritto e scoppia quando tocca terra
        m_bPendingDrop = false;
        StartFlight(Point(m_DropSpeedX, 0));
    }

    // Nemici, casse e barili colpiti in volo si feriscono e il barile va avanti
    for (uint32 hitActorId : m_PendingHitActorIds)
    {
        StrongActorPtr pHitActor = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(hitActorId));
        shared_ptr<HealthComponent> pHitHealth = pHitActor ? MakeStrongPtr(pHitActor->GetComponent<HealthComponent>()) : nullptr;
        if (pHitHealth)
        {
            pHitHealth->AddHealth(-1 * m_ThrowDamage, DamageType_MeleeAttack, m_pOwner->GetPositionComponent()->GetPosition(), m_CarrierActorId);
        }
    }
    m_PendingHitActorIds.clear();

    if (m_State == PowderKegState_Thrown)
    {
        m_FlyTime += msDiff;
        if (m_FlyTime > m_MaxFlyTime)
        {
            m_bPendingExplode = true;
        }
    }

    if (m_bPendingExplode)
    {
        m_bPendingExplode = false;

        // Lo distrugge nel solito modo: DestroyableComponent fa animazione e suono,
        // ExplodeableComponent crea il danno intorno
        m_pHealthComponent->AddHealth(
            -1 * (m_pHealthComponent->GetHealth() + 1),
            DamageType_Explosion,
            m_pOwner->GetPositionComponent()->GetPosition(),
            m_CarrierActorId);
    }
}

void PowderKegComponent::VOnHealthBelowZero(DamageType damageType, int sourceActorId)
{
    m_State = PowderKegState_Exploded;
    m_bPendingLift = m_bPendingThrow = m_bPendingDrop = m_bPendingExplode = false;
}

// Vero se il barile e' fermo a terra e non e' ancora esploso
bool PowderKegComponent::VCanBeLifted()
{
    return m_State == PowderKegState_Idle &&
        !m_bPendingDrop &&
        m_pHealthComponent != NULL &&
        m_pHealthComponent->GetHealth() > 0;
}

// Claw ha sollevato il barile
void PowderKegComponent::VOnLifted(int carrierActorId)
{
    assert(VCanBeLifted());

    m_CarrierActorId = carrierActorId;
    m_CarryPosition = m_pOwner->GetPositionComponent()->GetPosition();
    m_State = PowderKegState_Carried;
    m_bPendingLift = true;

    m_pAnimationComponent->SetAnimation("lifted");
    m_pAnimationComponent->PauseAnimation();
}

// Il barile segue le mani di Claw. Sopra la testa cambia immagine
void PowderKegComponent::VSetCarryPosition(const Point& position, Direction carrierDirection, bool bAboveHead)
{
    m_CarryPosition = position;
    if (!bAboveHead)
    {
        return;
    }

    m_pAnimationComponent->SetAnimation("lifted2");
    m_pAnimationComponent->PauseAnimation();
}

// Claw tira il barile
void PowderKegComponent::VOnThrown(Direction direction, int power)
{
    if (m_State != PowderKegState_Carried)
    {
        return;
    }

    m_ThrowDirection = direction;
    m_ThrowPower = power;
    m_bPendingThrow = true;
}

// Claw lascia cadere il barile
void PowderKegComponent::VOnDropped(double speedX)
{
    if (m_State != PowderKegState_Carried)
    {
        return;
    }

    m_DropSpeedX = speedX;
    m_bPendingDrop = true;
}

bool PowderKegComponent::VIsImpactFixture(FixtureType fixtureType) const
{
    return fixtureType == FixtureType_PowderKeg;
}

void PowderKegComponent::VOnThrownImpact(Actor* pOtherActor, bool bLanded, const Point& impactVelocity)
{
    if (m_State != PowderKegState_Thrown)
    {
        return;
    }

    if (pOtherActor != NULL)
    {
        uint32 hitActorId = pOtherActor->GetGUID();
        if (std::find(m_HitActorIds.begin(), m_HitActorIds.end(), hitActorId) == m_HitActorIds.end())
        {
            m_HitActorIds.push_back(hitActorId);
            m_PendingHitActorIds.push_back(hitActorId);
        }
        return;
    }

    // Scoppia quando urta il livello
    m_bPendingExplode = true;
}

void PowderKegComponent::StartFlight(const Point& speed)
{
    const uint32 kegId = m_pOwner->GetGUID();

    ApplyCarryPosition();
    SetFlightBody();
    m_pPhysics->VActivate(kegId);
    // Il barile lanciato vale come un proiettile, cosi' colpisce i nemici
    m_pPhysics->VChangeCollisionFlag(kegId, CollisionFlag_PowderKeg, CollisionFlag_Bullet);
    m_pPhysics->VSetCollisionMask(kegId,
        CollisionFlag_Solid |
        CollisionFlag_Ground |
        CollisionFlag_Death |
        CollisionFlag_DynamicActor |
        CollisionFlag_Crate |
        CollisionFlag_PowderKeg |
        CollisionFlag_Bullet |
        CollisionFlag_Explosion);
    m_pPhysics->VSetGravityScale(kegId, m_ThrowGravityScale);
    m_pPhysics->VSetLinearSpeed(kegId, speed);

    m_FlyTime = 0;
    m_HitActorIds.clear();
    m_State = PowderKegState_Thrown;
}

// In volo il corpo sta un po' piu' in basso: il barile passa di misura sotto gli spigoli
void PowderKegComponent::SetFlightBody()
{
    static const float FLIGHT_TOP = -15.0f;
    static const float FLIGHT_BOTTOM = 24.0f;

    b2Body* pBody = m_pPhysics->VGetActorBody(m_pOwner->GetGUID());
    if (pBody == NULL)
    {
        return;
    }
    for (b2Fixture* pFixture = pBody->GetFixtureList(); pFixture; pFixture = pFixture->GetNext())
    {
        if (pFixture->GetUserData() != (void*)FixtureType_PowderKeg || pFixture->GetShape()->GetType() != b2Shape::e_polygon)
        {
            continue;
        }
        b2PolygonShape* pShape = static_cast<b2PolygonShape*>(pFixture->GetShape());
        float halfWidth = 0.0f;
        for (int i = 0; i < pShape->GetVertexCount(); i++)
        {
            halfWidth = max(halfWidth, pShape->GetVertex(i).x);
        }
        const float top = PixelsToMeters(FLIGHT_TOP);
        const float bottom = PixelsToMeters(FLIGHT_BOTTOM);
        pShape->SetAsBox(halfWidth, (bottom - top) / 2, b2Vec2(0, (bottom + top) / 2), 0);
    }
}

// Nei livelli i barili sono segnati un po' sopra il pavimento. Si appoggiano subito,
// altrimenti li si vedrebbe scendere piano dall'alto
void PowderKegComponent::PutOnFloor()
{
    static const int MAX_DISTANCE = 200;

    const uint32 kegId = m_pOwner->GetGUID();
    const SDL_Rect body = m_pPhysics->VGetAABB(kegId, true);
    const int x = body.x + body.w / 2;
    const int bottom = body.y + body.h;

    // Prima le caselle del livello, poi gli oggetti che stanno piu' in alto
    double floorY = bottom + MAX_DISTANCE;
    for (int y = bottom - 2; y < bottom + MAX_DISTANCE; y++)
    {
        const int type = m_pPhysics->VGetTileType(x, y);
        if (type == CollisionType_Solid || type == CollisionType_Ground)
        {
            floorY = y;
            break;
        }
    }
    double objectY = 0.0;
    if (m_pPhysics->VFindFloor(x, bottom - 2, floorY, objectY))
    {
        floorY = objectY;
    }

    if (floorY < bottom + MAX_DISTANCE)
    {
        const Point position = m_pPhysics->VGetPosition(kegId);
        m_pPhysics->VSetPosition(kegId, Point(position.x, position.y + floorY - bottom - 1));
    }
}

void PowderKegComponent::ApplyCarryPosition()
{
    // Poi la fisica sposta l'attore e la sua immagine nel punto nuovo
    m_pPhysics->VSetPosition(m_pOwner->GetGUID(), m_CarryPosition);
}
