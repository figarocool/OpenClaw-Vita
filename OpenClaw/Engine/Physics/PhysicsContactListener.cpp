#include <cstdint>
#include "PhysicsContactListener.h"
#include "ClawPhysics.h"
#include "../SharedDefines.h"
#include "../Actor/Actor.h"
#include "../Actor/Components/PhysicsComponent.h"
#include "../Actor/Components/KinematicComponent.h"
#include "../Actor/Components/AIComponents/CrumblingPegAIComponent.h"
#include "../Actor/Components/TriggerComponents/TriggerComponent.h"
#include "../Actor/Components/AIComponents/ProjectileAIComponent.h"
#include "../Actor/Components/ControllerComponents/HealthComponent.h"
#include "../Actor/Components/EnemyAI/EnemyAIStateComponent.h"
#include "../Actor/Components/EnemyAI/EnemyAIComponent.h"
#include "../Actor/Components/EnemyAI/EnemyBrain.h"
#include "../Actor/Components/ControllableComponent.h"
#include "../Actor/Components/PositionComponent.h"
#include "../Actor/Components/PathElevatorComponent.h"
#include "../Actor/Components/SteppingGroundComponent.h"
#include "../Actor/Components/SpringBoardComponent.h"
#include "../Actor/Components/ConveyorBeltComponent.h"
#include "../Actor/Components/AuraComponents/AuraComponent.h"
#include "../Actor/Components/LiftableComponent.h"

int numFootContacts = 0;

#define SWAP_IF_FIXTURE_B_EQUALS(FixtureA, FixtureB, FixtureType) \
    if (FixtureB->GetUserData() == (void*)FixtureType) \
    { \
        std::swap(FixtureA, FixtureB); \
        } \


// Avvisa il nemico quando qualcuno entra o esce dalla sua portata
template<typename T>
void TryCallActorEnteredOrLeftAgroRange(
    b2Fixture* pFixtureA,
    b2Fixture* pFixtureB,
    FixtureType agroFixtureType,
    bool didActorEnter)
{
    SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, agroFixtureType);
    if (pFixtureA->GetUserData() == (void*)agroFixtureType)
    {
        if (pFixtureB->GetBody()->GetUserData() != NULL)
        {
            Actor* pActorwhoEntered = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
            Actor* pActorWithMeleeSensor = static_cast<Actor*>(pFixtureA->GetBody()->GetUserData());

            if (pActorwhoEntered && pActorWithMeleeSensor)
            {
                shared_ptr<T> pStateComponent =
                    MakeStrongPtr(pActorWithMeleeSensor->GetComponent<T>(T::g_Name));
                assert(pStateComponent != nullptr);
                if (pStateComponent)
                {
                    if (didActorEnter)
                    {
                        pStateComponent->OnEnemyEnterAgroRange(pActorwhoEntered);
                    }
                    else
                    {
                        pStateComponent->OnEnemyLeftAgroRange(pActorwhoEntered);
                    }
                }
            }
        }
    }
}

// Come TryCallActorEnteredOrLeftAgroRange, con il verso gia' deciso
template<typename T>
void TryCallActorEnteredAgroRange(
    b2Fixture* pFixtureA,
    b2Fixture* pFixtureB,
    FixtureType agroFixtureType)
{
    TryCallActorEnteredOrLeftAgroRange<T>(
        pFixtureA,
        pFixtureB,
        agroFixtureType,
        true);
}

// Come TryCallActorEnteredOrLeftAgroRange, con il verso gia' deciso
template<typename T>
void TryCallActorLeftAgroRange(
    b2Fixture* pFixtureA,
    b2Fixture* pFixtureB,
    FixtureType agroFixtureType)
{
    TryCallActorEnteredOrLeftAgroRange<T>(
        pFixtureA,
        pFixtureB,
        agroFixtureType,
        false);
}

// Vero per le parti che sentono chi entra ma non fermano nessuno
static bool IsTriggerFixture(FixtureType fixtureType)
{
    return (
        fixtureType == FixtureType_Trigger ||
        fixtureType == FixtureType_Trigger_SpawnArea ||
        fixtureType == FixtureType_Trigger_GabrielButton ||
        fixtureType == FixtureType_Trigger_ChaseEnemyAreaSensor ||
        fixtureType == FixtureType_Trigger_RollAreaSensor);
}

//=====================================================================================================================
//
// PhysicsContactListener::BeginContact
//

// Claw sulle piattaforme non usa i contatti: se ne occupa PhysicsComponent
static bool IsClawOnPlatform(b2Contact* pContact)
{
    Actor* pFirst = static_cast<Actor*>(pContact->GetFixtureA()->GetBody()->GetUserData());
    Actor* pSecond = static_cast<Actor*>(pContact->GetFixtureB()->GetBody()->GetUserData());
    if (!pFirst || !pSecond || pContact->GetFixtureA()->IsSensor() || pContact->GetFixtureB()->IsSensor())
    {
        return false;
    }
    return (pFirst->IsIgnoredByClaw() && pSecond->GetName() == "Claw") || (pSecond->IsIgnoredByClaw() && pFirst->GetName() == "Claw");
}

void PhysicsContactListener::BeginContact(b2Contact* pContact)
{
    if (IsClawOnPlatform(pContact))
    {
        pContact->SetEnabled(false);
        return;
    }
    b2Fixture* pFixtureA = pContact->GetFixtureA();
    b2Fixture* pFixtureB = pContact->GetFixtureB();

    // Urto di un oggetto lanciato (barile, nemico). Va per primo: il pavimento a senso unico, piu' sotto, puo' uscire prima
    {
        b2Fixture* pThrownFixture = pFixtureA;
        b2Fixture* pOtherFixture = pFixtureB;
        for (int i = 0; i < 2; i++, std::swap(pThrownFixture, pOtherFixture))
        {
            if (pThrownFixture->GetBody()->GetUserData() == NULL)
            {
                continue;
            }

            Actor* pThrownActor = static_cast<Actor*>(pThrownFixture->GetBody()->GetUserData());
            LiftableComponent* pLiftable = LiftableComponent::GetLiftable(pThrownActor->GetGUID());
            FixtureType thrownFixtureType = FixtureType(reinterpret_cast<std::intptr_t>(pThrownFixture->GetUserData()));
            if (pLiftable == NULL || !pLiftable->VIsThrown() || !pLiftable->VIsImpactFixture(thrownFixtureType))
            {
                continue;
            }

            FixtureType otherFixtureType = FixtureType(reinterpret_cast<std::intptr_t>(pOtherFixture->GetUserData()));
            b2Vec2 thrownVelocity = pThrownFixture->GetBody()->GetLinearVelocity();
            Point impactVelocity(thrownVelocity.x, thrownVelocity.y);
            if (pOtherFixture->GetBody()->GetUserData() != NULL)
            {
                // Colpisce il corpo dei nemici, casse e barili, ma non i sensori dei nemici
                Actor* pOtherActor = static_cast<Actor*>(pOtherFixture->GetBody()->GetUserData());
                if (pOtherActor != pThrownActor &&
                    (otherFixtureType == FixtureType_EnemyAI ||
                     otherFixtureType == FixtureType_Crate ||
                     otherFixtureType == FixtureType_PowderKeg))
                {
                    pLiftable->VOnThrownImpact(pOtherActor, false, impactVelocity);
                }
            }
            else if (pOtherFixture->GetBody()->GetType() == b2_staticBody)
            {
                // Il pavimento a senso unico si attraversa dal basso
                if (otherFixtureType == FixtureType_Ground && thrownVelocity.y > 0)
                {
                    pLiftable->VOnThrownImpact(NULL, true, impactVelocity);
                }
                else if (otherFixtureType == FixtureType_Solid ||
                         otherFixtureType == FixtureType_Death)
                {
                    // E' atterrato se la casella sta sotto: la direzione dell'urto va dall'oggetto in giu'
                    b2WorldManifold worldManifold;
                    pContact->GetWorldManifold(&worldManifold);
                    b2Vec2 normal = worldManifold.normal;
                    if (pContact->GetFixtureA() != pThrownFixture)
                    {
                        normal = -normal;
                    }
                    bool bLanded = normal.y > 0.5f;
                    pLiftable->VOnThrownImpact(NULL, bLanded, impactVelocity);
                }
            }
        }
    }
    // Contatto dei piedi
    {
        // Li mette sempre nello stesso ordine
        if (pFixtureB->GetUserData() == (void*)FixtureType_FootSensor)
        {
            std::swap(pFixtureA, pFixtureB);
        }

        if (pFixtureA->GetUserData() == (void*)FixtureType_FootSensor)
        {
            if (pFixtureB->GetUserData() == (void*)FixtureType_Solid ||
                pFixtureB->GetUserData() == (void*)FixtureType_Death)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureA->GetBody());
                assert(pPhysicsComponent != nullptr);

                pPhysicsComponent->OnBeginFootContact();
            }
        }
    }
    // La testa tocca il soffitto
    {
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_HeadSensor);
        if (pFixtureA->GetUserData() == (void*)FixtureType_HeadSensor)
        {
            if (pFixtureB->GetUserData() == (void*)FixtureType_Solid ||
                pFixtureB->GetFilterData().categoryBits == CollisionFlag_Solid)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureA->GetBody());
                if (pPhysicsComponent)
                {
                    pPhysicsComponent->OnCeilingHitSolid();
                }
            }
        }
    }
    // Contatto con una scala
    {
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Climb);
        if (pFixtureA->GetUserData() == (void*)FixtureType_Climb)
        {
            if (pFixtureB->GetBody()->GetType() == b2_dynamicBody)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureB->GetBody());
                assert(pPhysicsComponent != nullptr);

                pPhysicsComponent->AddOverlappingLadder(pFixtureA);
            }
        }
    }
    // Contatto con il pavimento a senso unico: soprattutto pedane e ascensori
    {
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Ground);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_TopLadderGround);
        if ((pFixtureA->GetUserData() == (void*)FixtureType_Ground) ||
            (pFixtureA->GetUserData() == (void*)FixtureType_TopLadderGround))
        {
            if (pFixtureB->GetBody()->GetType() == b2_dynamicBody/* && pFixtureB->GetUserData() != (void*)FixtureType_Trigger*/)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureB->GetBody());
                if (pPhysicsComponent == nullptr)
                {
                    LOG_ERROR("Ground fixture: Box2D step with already deleted physics component !");
                    return;
                }
                //LOG("bodyAABB y: " + ToStr(MetersToPixels(bodyAABB.upperBound.y)) + ", Fixture lower: " + ToStr(MetersToPixels(pFixtureA->GetAABB(0).lowerBound.y)));

                int numPoints = pContact->GetManifold()->pointCount;
                b2WorldManifold worldManifold;
                pContact->GetWorldManifold(&worldManifold);

                if (GetLowermostFixture(pFixtureB->GetBody()) != pFixtureB)
                {
                    pContact->SetEnabled(false);
                    return;
                }

                bool checkFurther = false;
                Actor* pActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                Actor* pGroundActor = static_cast<Actor*>(pFixtureA->GetBody()->GetUserData());
                /*if (pActor->GetName() == "Claw" && pGroundActor && pGroundActor->GetName() == "Level7_SpringBoard")
                {
                    LOG("Contact");
                    checkFurther = true;
                }*/

                pContact->SetEnabled(false);
                for (int pointIdx = 0; pointIdx < numPoints; pointIdx++)
                {
                    b2Vec2 pointVelocity = pFixtureB->GetBody()->GetLinearVelocityFromWorldPoint(worldManifold.points[pointIdx]);

                    if (pointVelocity.y > -2)
                    {
                        b2AABB bodyAABB = GetBodyAABB(pFixtureB->GetBody(), true);
                        /*LOG("Actor upper AABB.y: " + ToStr(bodyAABB.upperBound.y));
                        LOG("Fixture lower AABB.y: " + ToStr(pFixtureA->GetAABB(0).lowerBound.y));
                        LOG("Lowermost fixture y: " + ToStr(GetLowermostFixture(pFixtureB->GetBody())->GetAABB(0).upperBound.y));*/
                        /*if ((bodyAABB.upperBound.y - PixelsToMeters(5)) < pFixtureA->GetAABB(0).lowerBound.y)
                        {
                            pContact->SetEnabled(true);
                            pPhysicsComponent->AddOverlappingGround(pFixtureA);
                        }*/
                        //pFixtureA->GetAABB()

                        b2Vec2 relativePointA = pFixtureA->GetBody()->GetLocalPoint(worldManifold.points[pointIdx]);
                        b2Vec2 relativePointB = pFixtureB->GetBody()->GetLocalPoint(worldManifold.points[pointIdx]);
                        //LOG("Relative point Y: " + ToStr(relativePoint.y));
                        float platformFaceY = 0.5f;// davanti alla pedana, purtroppo ricavato dalla sua forma

                        /*if (pActor->GetName() == "Claw" && pGroundActor && pGroundActor->GetName() == "Level7_SpringBoard")
                        {
                            LOG("RelativePointA.y: " + ToStr(relativePointA.y));
                        }*/

                        //platformFaceY *= (width / height);

                        const b2AABB& groundAABB = pFixtureA->GetAABB(0);
                        /*float width = aabb.upperBound.x - aabb.lowerBound.x;
                        float height = aabb.upperBound.y - aabb.lowerBound.y;
                        float ratio = width / height;

                        // Corpi molto larghi e sottili: i primi sono i carrelli del livello 7
                        if (ratio > 3.0)
                        {
                            //relativePointA.y /= 2 * ratio;
                        }*/

                        /*Point bodyPos = b2Vec2ToPoint(MetersToPixels(pFixtureA->GetBody()->GetPosition()));
                        Point fixturePos = b2Vec2ToPoint(MetersToPixels(aabb.GetCenter()));

                        LOG("BodyPos: " + bodyPos.ToString() + ", FixturePos: " + fixturePos.ToString());*/

                        // Se la parte non e' al centro del corpo
                        relativePointA += pFixtureA->GetBody()->GetPosition() - groundAABB.GetCenter();

                        if (relativePointA.y < (platformFaceY - 0.05))
                        {
                            
                            /*if (pActor->GetName() == "Claw" && pFixtureA->GetBody()->GetType() == b2_kinematicBody)
                            {
                                LOG("y: " + ToStr(relativePointA.y));
                                LOG("x: " + ToStr(relativePointA.x));
                                LOG("PointVelocity.y: " + ToStr(pointVelocity.y));
                            }*/
                            
                            // Si atterra solo da SOPRA, non di fianco mentre si e' ancora sotto.
                            // Ancora arrangiato: forse qualche oggetto cade giu' all'inizio (casse del livello 2)
                            if (fabs(relativePointA.y) < 0.1f && fabs(relativePointA.x) > 0.1f && fabs(relativePointB.x) > 0.01)
                            {
                                /*if (pActor->GetName() == "Claw")
                                {
                                    LOG("-------------");
                                    LOG("NOT DE");
                                    LOG("relativePointA.x: " + ToStr(relativePointA.x) + ", relativePointA.y: " + ToStr(relativePointA.y));
                                    LOG("RelativePointB.x: " + ToStr(relativePointB.x) + ", RelativePointB.y: " + ToStr(relativePointB.y));
                                    
                                }
                                return;*/
                            }
                            /*else
                            {
                                if (pActor->GetName() == "Claw")
                                {
                                    LOG("-------------");
                                    LOG("DESTR");
                                    LOG("relativePointA.x: " + ToStr(relativePointA.x) + ", relativePointA.y: " + ToStr(relativePointA.y));
                                    LOG("RelativePointB.x: " + ToStr(relativePointB.x) + ", RelativePointB.y: " + ToStr(relativePointB.y));
                                }
                            }*/

                            // Da sotto la pedana il contatto non vale
                            if (relativePointA.y > 0.1f)
                            {
                                /*if (pActor->GetName() == "Claw" && pGroundActor && pGroundActor->GetName() == "Level7_SpringBoard")
                                {
                                    LOG("Nope 2: RelativePointA.y: " + ToStr(relativePointA.y));
                                }*/
                                return;
                            }

                            /*if (pActor->GetName() == "Claw" && pGroundActor && pGroundActor->GetName() == "Level7_SpringBoard")
                            {
                                LOG("Yep: RelativePointA.y: " + ToStr(relativePointA.y));
                            }*/

                            // TODO: trovare una soluzione e un nome migliori
                            if (pFixtureA->GetUserData() == (void*)FixtureType_TopLadderGround)
                            {
                                pPhysicsComponent->SetTopLadderContact(pContact);
                            }
                            
                            //pFixtureB->GetBody()->SetLinearVelocity(pFixtureA->GetBody()->GetLinearVelocity());

                            /*if (pActor->GetName() == "Claw")
                            {
                                LOG("Enabling");
                            }*/
                            
                            pContact->SetEnabled(true);
                            pPhysicsComponent->AddOverlappingGround(pFixtureA);
                            break;
                        }
                    }
                    else
                    {
                        //LOG("Velocity = " + ToStr(pointVelocity.y));
                    }

                    /*if (pActor->GetName() == "Claw" && pFixtureA->GetBody()->GetType() == b2_kinematicBody)
                    {
                        LOG("TEST 2");
                    }*/
                }

                /*if (checkFurther)
                {
                    LOG("Is enabled in the end: " + ToStr(pContact->IsEnabled()));
                }*/
#if 0
                b2AABB bodyAABB = GetBodyAABB(pFixtureB->GetBody());
                if (/*pFixtureB->GetBody()->GetLinearVelocity().y >= 0 &&*/
                    (bodyAABB.upperBound.y - PixelsToMeters(20)) < pFixtureA->GetAABB(0).lowerBound.y)
                {
                    
                    //pFixtureA->SetSensor(false);
                    pContact->SetEnabled(true);
                    pPhysicsComponent->AddOverlappingGround(pFixtureA);
                }
                else
                {
                    pContact->SetEnabled(false);
                }
#endif
                // Pedana che si muove (ascensore)
                if (pContact->IsEnabled() /*!pFixtureA->IsSensor()*/ && pFixtureA->GetBody()->GetType() == b2_kinematicBody && !pFixtureB->IsSensor())
                {
                    if (shared_ptr<KinematicComponent> pKinematicComponent = GetKinematicComponentFromB2Body(pFixtureA->GetBody()))
                    {
                        pKinematicComponent->AddCarriedBody(pFixtureB->GetBody());
                    }
                    else if (shared_ptr<PathElevatorComponent> pPathElevatorComponent = GetPathElevatorComponentFromB2Body(pFixtureA->GetBody()))
                    {
                        pPathElevatorComponent->AddCarriedBody(pFixtureB->GetBody());
                    }
                    /*shared_ptr<KinematicComponent> pKinematicComponent = GetKinematicComponentFromB2Body(pFixtureA->GetBody());
                    pKinematicComponent->AddCarriedBody(pFixtureB->GetBody());*/
                    pPhysicsComponent->AddOverlappingKinematicBody(pFixtureA->GetBody());
                    pContact->SetFriction(100.0f);
                    pPhysicsComponent->SetMovingPlatformContact(pContact);
                }

                // TODO: piolo che crolla, arrangiato ma va bene cosi'
                if (pContact->IsEnabled() /*!pFixtureA->IsSensor()*/ && !pFixtureB->IsSensor() && 
                    pFixtureA->GetBody()->GetType() == b2_staticBody && pFixtureA->GetBody()->GetUserData())
                {
                    Actor* pActor = static_cast<Actor*>(pFixtureA->GetBody()->GetUserData());
                    assert(pActor);

                    bool bIsClaw = MakeStrongPtr(static_cast<Actor*>(pFixtureB->GetBody()->GetUserData())->GetComponent<ClawControllableComponent>()) != nullptr;

                    shared_ptr<CrumblingPegAIComponent> pCrumblingPegComponent =
                        MakeStrongPtr(pActor->GetComponent<CrumblingPegAIComponent>(CrumblingPegAIComponent::g_Name));
                    if (pCrumblingPegComponent && bIsClaw)
                    {
                        pCrumblingPegComponent->OnContact(pFixtureB->GetBody());
                    }

                    shared_ptr<SteppingGroundComponent> pSteppingGroundComponent =
                        MakeStrongPtr(pActor->GetComponent<SteppingGroundComponent>());
                    if (pSteppingGroundComponent && bIsClaw)
                    {
                        Actor* pOtherActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                        pSteppingGroundComponent->OnActorContact(pOtherActor);
                    }

                    shared_ptr<SpringBoardComponent> pSpringBoardComponent =
                        MakeStrongPtr(pActor->GetComponent<SpringBoardComponent>());
                    if (pSpringBoardComponent && bIsClaw)
                    {
                        Actor* pOtherActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                        pSpringBoardComponent->OnActorBeginContact(pOtherActor);
                    }

                    shared_ptr<ConveyorBeltComponent> pConveyorBeltComponent =
                        MakeStrongPtr(pActor->GetComponent<ConveyorBeltComponent>());
                    if (pConveyorBeltComponent && bIsClaw)
                    {
                        Actor* pOtherActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                        pConveyorBeltComponent->OnActorBeginContact(pOtherActor);
                    }
                }

                /*if (pActor->GetName() == "Claw")
                {
                    //LOG("Contact was enabled: " + ToStr(pContact->IsEnabled()));
                }*/
            }
        }
    }
    // contatto
    {
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_SpawnArea);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_GabrielButton);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_ChaseEnemyAreaSensor);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_RollAreaSensor);
        FixtureType fixtureType = FixtureType(reinterpret_cast<std::intptr_t>(pFixtureA->GetUserData()));
        if (IsTriggerFixture(fixtureType))
        {
            if (pFixtureB->GetBody()->GetUserData() != NULL)
            {
                Actor* pActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                assert(pActor);

                shared_ptr<TriggerComponent> pTriggerComponent = GetTriggerComponentFromB2Body(pFixtureA->GetBody());
                if (pTriggerComponent)
                {
                    pTriggerComponent->OnActorEntered(pActor, fixtureType);
                }
            }
        }
    }
    // Contatto di un proiettile
    {
        if (pFixtureB->GetUserData() == (void*)FixtureType_Projectile)
        {
            std::swap(pFixtureA, pFixtureB);
        }

        if (pFixtureA->GetUserData() == (void*)FixtureType_Projectile)
        {
            // Ha colpito un attore
            if (pFixtureB->GetBody()->GetUserData() != (void*)NULL)
            {
                Actor* pActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                assert(pActor);

                shared_ptr<ProjectileAIComponent> pProjectileComponent = GetProjectileAIComponentFromB2Body(pFixtureA->GetBody());

                if (pProjectileComponent)
                {
                    // TODO: arrangiato
                    /*if (shared_ptr<ClawControllableComponent> pClaw =
                        MakeStrongPtr(pActor->GetComponent<ClawControllableComponent>(ClawControllableComponent::g_Name)))
                    {
                        Actor* pProjectileActor = static_cast<Actor*>(pFixtureA->GetBody()->GetUserData());
                        shared_ptr<PositionComponent> pProjectilePositionComponent =
                            MakeStrongPtr(pProjectileActor->GetComponent<PositionComponent>(PositionComponent::g_Name));

                        shared_ptr<PositionComponent> pClawPositionComponent =
                            MakeStrongPtr(pActor->GetComponent<PositionComponent>(PositionComponent::g_Name));

                        assert(pProjectilePositionComponent);
                        assert(pClawPositionComponent);
                        if (pProjectilePositionComponent->GetX() < pClawPositionComponent->GetX())
                        {
                            pClaw->m_LastHitDirection = Direction_Left;
                        }
                        else
                        {
                            pClaw->m_LastHitDirection = Direction_Right;
                        }
                    }*/

                    pProjectileComponent->OnCollidedWithActor(pActor);
                }
            }
            // Il proiettile ha colpito un muro
            else if (pFixtureB->GetBody()->GetType() == b2_staticBody/* &&
                (pFixtureB->GetUserData() == (void*)FixtureType_Solid ||
                 pFixtureB->GetUserData() == (void*)FixtureType_TopLadderGround ||
                 pFixtureB->GetUserData() == (void*)FixtureType_Ground)*/)
            {
                if (pFixtureB->GetUserData() == (void*)FixtureType_TopLadderGround)
                {
                    pContact->SetEnabled(false);
                    return;
                }

                shared_ptr<ProjectileAIComponent> pProjectileComponent = GetProjectileAIComponentFromB2Body(pFixtureA->GetBody());
                if (pProjectileComponent)
                {
                    pProjectileComponent->OnCollidedWithSolidTile();
                }
            }
        }
    }
    // Contatto mortale
    {
        if (pFixtureB->GetUserData() == (void*)FixtureType_Death)
        {
            std::swap(pFixtureA, pFixtureB);
        }

        if (pFixtureA->GetUserData() == (void*)FixtureType_Death)
        {
            if (pFixtureB->GetBody()->GetUserData() != NULL)
            {
                Actor* pActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                assert(pActor);

                shared_ptr<HealthComponent> pHealthComponent =
                    MakeStrongPtr(pActor->GetComponent<HealthComponent>(HealthComponent::g_Name));
                // Per Claw conta solo il punto sotto i piedi: se ne occupa PhysicsComponent
                if (pHealthComponent && pActor->GetRawComponent<ClawControllableComponent>() == NULL)
                {
                    pHealthComponent->AddHealth(-1 * (pHealthComponent->GetHealth() + 1), DamageType_DeathTile, Point(0, 0), INVALID_ACTOR_ID);
                }
            }
        }
    }
    // Avversario abbastanza vicino per il colpo da vicino
    {
        TryCallActorEnteredAgroRange<MeleeAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIMeleeSensor);
    }
    // Come sopra, con il nemico abbassato
    {
        TryCallActorEnteredAgroRange<DuckMeleeAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIDuckMeleeSensor);
    }
    // Avversario abbastanza vicino per sparare
    {
        TryCallActorEnteredAgroRange<RangedAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIRangedSensor);
    }
    // Come sopra, con il nemico abbassato
    {
        TryCallActorEnteredAgroRange<DuckRangedAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIDuckRangedSensor);
    }
    // Avversario nella zona della picchiata
    {
    }
    // Zona che fa male
    {
        if (pFixtureB->GetUserData() == (void*)FixtureType_DamageAura)
        {
            std::swap(pFixtureA, pFixtureB);
        }

        if (pFixtureA->GetUserData() == (void*)FixtureType_DamageAura)
        {
            if (pFixtureB->GetBody()->GetUserData() != NULL)
            {
                Actor* pActorwhoEntered = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                Actor* pActorWithDamageAura = static_cast<Actor*>(pFixtureA->GetBody()->GetUserData());

                if (pActorwhoEntered && pActorWithDamageAura)
                {
                    shared_ptr<DamageAuraComponent> pDamageAuraComponent =
                        MakeStrongPtr(pActorWithDamageAura->GetComponent<DamageAuraComponent>(DamageAuraComponent::g_Name));
                    if (pDamageAuraComponent)
                    {
                        pDamageAuraComponent->OnActorEntered(pActorwhoEntered);
                    }
                }
            }
        }
    }
}

//=====================================================================================================================
//
// PhysicsContactListener::EndContact
//

void PhysicsContactListener::EndContact(b2Contact* pContact)
{
    if (IsClawOnPlatform(pContact))
    {
        pContact->SetEnabled(false);
        return;
    }
    b2Fixture* pFixtureA = pContact->GetFixtureA();
    b2Fixture* pFixtureB = pContact->GetFixtureB();

    {
        // Li mette sempre nello stesso ordine
        if (pFixtureB->GetUserData() == (void*)FixtureType_FootSensor)
        {
            std::swap(pFixtureA, pFixtureB);
        }

        if (pFixtureA->GetUserData() == (void*)FixtureType_FootSensor)
        {
            if (pFixtureB->GetUserData() == (void*)FixtureType_Solid || 
                pFixtureB->GetUserData() == (void*)FixtureType_Death)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureA->GetBody());
                assert(pPhysicsComponent != nullptr);

                pPhysicsComponent->OnEndFootContact();
            }
        }
    }
    // Contatto con una scala
    {
        if (pFixtureB->GetUserData() == (void*)FixtureType_Climb)
        {
            std::swap(pFixtureA, pFixtureB);
        }

        if (pFixtureA->GetUserData() == (void*)FixtureType_Climb)
        {
            if (pFixtureB->GetBody()->GetType() == b2_dynamicBody)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureB->GetBody());
                assert(pPhysicsComponent != nullptr);

                pPhysicsComponent->RemoveOverlappingLadder(pFixtureA);
            }
        }
    }
    // Contatto con il pavimento a senso unico: soprattutto pedane e ascensori
    {
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Ground);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_TopLadderGround);
        if ((pFixtureA->GetUserData() == (void*)FixtureType_Ground) ||
            (pFixtureA->GetUserData() == (void*)FixtureType_TopLadderGround))
        {
            if (pFixtureB->GetBody()->GetType() == b2_dynamicBody && pFixtureB->GetUserData() != (void*)FixtureType_Trigger)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureB->GetBody());
                if (pPhysicsComponent)
                {
                    // Pedana che si muove (ascensore)
                    if (pContact->IsEnabled()/*!pFixtureA->IsSensor()*/ && pFixtureA->GetBody()->GetType() == b2_kinematicBody && !pFixtureB->IsSensor())
                    {
                        //LOG("REMOVED");
                        if (shared_ptr<KinematicComponent> pKinematicComponent = GetKinematicComponentFromB2Body(pFixtureA->GetBody()))
                        {
                            pKinematicComponent->RemoveCarriedBody(pFixtureB->GetBody());
                        }
                        else if (shared_ptr<PathElevatorComponent> pPathElevatorComponent = GetPathElevatorComponentFromB2Body(pFixtureA->GetBody()))
                        {
                            pPathElevatorComponent->RemoveCarriedBody(pFixtureB->GetBody());
                        }
                        /*shared_ptr<KinematicComponent> pKinematicComponent = GetKinematicComponentFromB2Body(pFixtureA->GetBody());
                        pKinematicComponent->RemoveCarriedBody(pFixtureB->GetBody());*/
                        pPhysicsComponent->RemoveOverlappingKinematicBody(pFixtureA->GetBody());
                        pPhysicsComponent->SetMovingPlatformContact(NULL);
                    }

                    /*if (!pFixtureA->IsSensor())
                    {
                        pPhysicsComponent->RemoveOverlappingGround(pFixtureA);
                    }
                    pFixtureA->SetSensor(true);*/

                    if (pContact->IsEnabled() || pPhysicsComponent->GetTopLadderContact() == pContact)
                    {
                        pPhysicsComponent->RemoveOverlappingGround(pFixtureA);
                    }

                    Actor* pGroundActor = static_cast<Actor*>(pFixtureA->GetBody()->GetUserData());
                    if (pGroundActor)
                    {
                        shared_ptr<SpringBoardComponent> pSpringBoardComponent =
                            MakeStrongPtr(pGroundActor->GetComponent<SpringBoardComponent>());
                        if (pSpringBoardComponent)
                        {
                            Actor* pOtherActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                            pSpringBoardComponent->OnActorEndContact(pOtherActor);
                        }

                        shared_ptr<ConveyorBeltComponent> pConveyorBeltComponent =
                            MakeStrongPtr(pGroundActor->GetComponent<ConveyorBeltComponent>());
                        if (pConveyorBeltComponent)
                        {
                            Actor* pOtherActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                            pConveyorBeltComponent->OnActorEndContact(pOtherActor);
                        }
                    }

                    pContact->SetEnabled(false);

                    /*if (pFixtureB->GetBody()->GetLinearVelocity().y >= 0)
                    {
                    LOG("HERE");
                    pFixtureA->SetSensor(false);
                    shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pFixtureB->GetBody());
                    pPhysicsComponent->OnBeginFootContact();
                    }
                    else
                    {
                    pFixtureA->SetSensor(true);
                    }*/
                }
            }
        }
    }
    // Contatto con un sensore
    {
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_SpawnArea);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_GabrielButton);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_ChaseEnemyAreaSensor);
        SWAP_IF_FIXTURE_B_EQUALS(pFixtureA, pFixtureB, FixtureType_Trigger_RollAreaSensor);
        FixtureType fixtureType = FixtureType(reinterpret_cast<std::intptr_t>(pFixtureA->GetUserData()));
        if (IsTriggerFixture(fixtureType))
        {
            if (pFixtureB->GetBody()->GetUserData() != NULL)
            {
                Actor* pActor = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                assert(pActor);

                shared_ptr<TriggerComponent> pTriggerComponent = GetTriggerComponentFromB2Body(pFixtureA->GetBody());
                if (pTriggerComponent)
                {
                    pTriggerComponent->OnActorLeft(pActor, fixtureType);
                }
            }
        }
    }
    // Avversario abbastanza vicino per il colpo da vicino
    {
        TryCallActorLeftAgroRange<MeleeAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIMeleeSensor);
    }
    // Come sopra, con il nemico abbassato
    {
        TryCallActorLeftAgroRange<DuckMeleeAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIDuckMeleeSensor);
    }
    // Avversario abbastanza vicino per sparare
    {
        TryCallActorLeftAgroRange<RangedAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIRangedSensor);
    }
    // Come sopra, con il nemico abbassato
    {
        TryCallActorLeftAgroRange<DuckRangedAttackAIStateComponent>(pFixtureA, pFixtureB, FixtureType_EnemyAIDuckRangedSensor);
    }
    // Avversario nella zona della picchiata
    {
    }
    // Zona che fa male
    {
        if (pFixtureB->GetUserData() == (void*)FixtureType_DamageAura)
        {
            std::swap(pFixtureA, pFixtureB);
        }

        if (pFixtureA->GetUserData() == (void*)FixtureType_DamageAura)
        {
            if (pFixtureB->GetBody()->GetUserData() != NULL)
            {
                Actor* pActorwhoEntered = static_cast<Actor*>(pFixtureB->GetBody()->GetUserData());
                Actor* pActorWithDamageAura = static_cast<Actor*>(pFixtureA->GetBody()->GetUserData());

                if (pActorwhoEntered && pActorWithDamageAura)
                {
                    shared_ptr<DamageAuraComponent> pDamageAuraComponent =
                        MakeStrongPtr(pActorWithDamageAura->GetComponent<DamageAuraComponent>(DamageAuraComponent::g_Name));
                    if (pDamageAuraComponent)
                    {
                        pDamageAuraComponent->OnActorLeft(pActorwhoEntered);
                    }
                }
            }
        }
    }
}

// Barili e nemici lanciati attraversano casse, barili e nemici: li colpiscono, ma nel volo non rallentano
static bool IsFlyingThrough(b2Fixture* pThrown, b2Fixture* pOther)
{
    const FixtureType otherType = FixtureType(reinterpret_cast<std::intptr_t>(pOther->GetUserData()));
    if ((otherType != FixtureType_Crate && otherType != FixtureType_PowderKeg && otherType != FixtureType_EnemyAI) ||
        pThrown->GetBody()->GetUserData() == NULL || pOther->GetBody()->GetUserData() == NULL)
    {
        return false;
    }
    const Actor* pActor = static_cast<Actor*>(pThrown->GetBody()->GetUserData());
    LiftableComponent* pLiftable = LiftableComponent::GetLiftable(pActor->GetGUID());
    return pLiftable != NULL && pLiftable->VIsThrown();
}

// Contatti gia' decisi altrove: la fisica non deve fermare nessuno
static bool IsDecidedByRules(b2Contact* pContact, bool* pIsClawOnTile = NULL)
{
    // Le caselle mortali non fermano Claw: decide PhysicsComponent quando ci e' arrivato
    {
        b2Fixture* pFirst = pContact->GetFixtureA();
        b2Fixture* pSecond = pContact->GetFixtureB();
        if (pSecond->GetUserData() == (void*)FixtureType_Death) { std::swap(pFirst, pSecond); }
        if (pFirst->GetUserData() == (void*)FixtureType_Death && pSecond->GetBody()->GetUserData() != NULL &&
            static_cast<Actor*>(pSecond->GetBody()->GetUserData())->GetRawComponent<ClawControllableComponent>() != NULL)
        {
            return true;
        }
    }

    if (IsClawOnPlatform(pContact) || IsFlyingThrough(pContact->GetFixtureA(), pContact->GetFixtureB()) ||
        IsFlyingThrough(pContact->GetFixtureB(), pContact->GetFixtureA()))
    {
        return true;
    }
    // I muri e i soffitti di Claw li controlla PhysicsComponent
    b2Fixture* pTile = pContact->GetFixtureA();
    b2Fixture* pOther = pContact->GetFixtureB();
    if (pOther->GetUserData() == (void*)FixtureType_Solid)
    {
        std::swap(pTile, pOther);
    }
    if (pTile->GetUserData() == (void*)FixtureType_Solid && !pTile->GetBody()->GetUserData() &&
        (pOther->GetFilterData().categoryBits & CollisionFlag_Controller) && pOther->GetBody()->GetUserData())
    {
        shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pOther->GetBody());
        if (pPhysicsComponent)
        {
            if (pIsClawOnTile)
            {
                *pIsClawOnTile = true;
            }
            return pPhysicsComponent->FollowsTiles();
        }
    }
    return false;
}

// Prima di un urto decide se conta davvero
void PhysicsContactListener::PreSolve(b2Contact* pContact, const b2Manifold* pOldManifold)
{
    bool bClawOnTile = false;
    const bool bDecided = IsDecidedByRules(pContact, &bClawOnTile);
    if (bDecided || bClawOnTile)
    {
        pContact->SetEnabled(!bDecided);
    }
}

static bool IsFish(b2Fixture* pFixture)
{
    Actor* pActor = static_cast<Actor*>(pFixture->GetBody()->GetUserData());
    EnemyAIComponent* pEnemy = pActor ? pActor->GetRawComponent<EnemyAIComponent>() : NULL;
    return pEnemy != NULL && pEnemy->GetBrain() != NULL && pEnemy->GetBrain()->IsFish();
}

// Cercare il momento esatto dell'urto costa molto: sulla Vita arrivava a 20 millesimi a fotogramma
bool PhysicsContactListener::NeedsImpactTime(b2Contact* pContact)
{
    // Chi si muove di un paio di punti a passo non puo' attraversare niente: basta il controllo normale.
    // Un nemico fermo su una pedana lo faceva rifare di continuo
    const float32 kSlowSpeed = 200.0f / METERS_TO_PIXELS;
    const b2Vec2 speed = pContact->GetFixtureA()->GetBody()->GetLinearVelocity() - pContact->GetFixtureB()->GetBody()->GetLinearVelocity();
    if (speed.LengthSquared() < kSlowSpeed * kSlowSpeed)
    {
        return false;
    }
    // Un pesce che salta sotto una roccia ci striscia contro: rifaceva il calcolo 170 volte a fotogramma.
    // Si sposta di pochi punti a passo, attraverso una casella di 64 non ci passa comunque
    if (IsFish(pContact->GetFixtureA()) || IsFish(pContact->GetFixtureB()))
    {
        return false;
    }
    return !IsDecidedByRules(pContact);
}

void PhysicsContactListener::PostSolve(b2Contact* pContact, const b2ContactImpulse* pImpulse)
{
    
}