#include "../Util/SpeedLog.h"
#include "ClawPhysics.h"
#include "../Scene/SceneNodes.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"

#include "../Graphics2D/Image.h"

#include "../Actor/Components/PositionComponent.h"
#include "../Actor/Components/CollisionComponent.h"
#include "../Actor/Components/PhysicsComponent.h"
#include "../Actor/Components/KinematicComponent.h"
#include "../Actor/Components/PathElevatorComponent.h"
#include "../Actor/Components/RenderComponent.h"
#include "../Actor/Components/TriggerComponents/TriggerComponent.h"
#include "../Actor/Components/AIComponents/ProjectileAIComponent.h"

#include "PhysicsDebugDrawer.h"
#include "PhysicsContactListener.h"
#include "../UserInterface/HumanView.h"

//=====================================================================================================================
// ClawPhysics
//=====================================================================================================================


// La fisica dell'attore, vuota se non ce l'ha
shared_ptr<PhysicsComponent> GetPhysicsComponentFromB2Body(const b2Body* pBody)
{
    assert(pBody);

    Actor* pActor = static_cast<Actor*>(pBody->GetUserData());
    if (!pActor)
    {
        return nullptr;
    }

    shared_ptr<PhysicsComponent> pPhysicsComponent = pActor->GetPhysicsComponent();
    assert(pPhysicsComponent);

    return pPhysicsComponent;
}

// L'ascensore a cui appartiene il corpo, vuoto se non lo e'
shared_ptr<KinematicComponent> GetKinematicComponentFromB2Body(const b2Body* pBody)
{
    assert(pBody);

    Actor* pActor = static_cast<Actor*>(pBody->GetUserData());
    if (!pActor)
    {
        return nullptr;
    }

    shared_ptr<KinematicComponent> pKinematicComponent =
        MakeStrongPtr(pActor->GetComponent<KinematicComponent>(KinematicComponent::g_Name));

    return pKinematicComponent;
}

// L'ascensore a tappe a cui appartiene il corpo, vuoto se non lo e'
shared_ptr<PathElevatorComponent> GetPathElevatorComponentFromB2Body(const b2Body* pBody)
{
    assert(pBody);

    Actor* pActor = static_cast<Actor*>(pBody->GetUserData());
    if (!pActor)
    {
        return nullptr;
    }

    shared_ptr<PathElevatorComponent> pPathElevatorComponent =
        MakeStrongPtr(pActor->GetComponent<PathElevatorComponent>());

    return pPathElevatorComponent;
}

shared_ptr<TriggerComponent> GetTriggerComponentFromB2Body(const b2Body* pBody)
{
    assert(pBody);

    // L'attore puo' essere gia' sparito
    Actor* pActor = static_cast<Actor*>(pBody->GetUserData());
    if (!pActor)
    {
        return nullptr;
    }

    auto pWeakTrigComp = pActor->GetComponent<TriggerComponent>(TriggerComponent::g_Name);
    if (!pWeakTrigComp.expired())
    {
        shared_ptr<TriggerComponent> pTriggerComponent = MakeStrongPtr(pWeakTrigComp);
        return pTriggerComponent;
    }

    return nullptr;
}

shared_ptr<ProjectileAIComponent> GetProjectileAIComponentFromB2Body(const b2Body* pBody)
{
    assert(pBody);

    Actor* pActor = static_cast<Actor*>(pBody->GetUserData());
    if (!pActor)
    {
        return nullptr;
    }

    // Puo' non essere piu' valido: chi chiama deve controllare
    shared_ptr<ProjectileAIComponent> pComponent =
        MakeStrongPtr(pActor->GetComponent<ProjectileAIComponent>(ProjectileAIComponent::g_Name));

    return pComponent;
}

b2AABB GetBodyAABB(b2Body* pBody, bool discardSensors)
{
    b2AABB aabb;
    aabb.lowerBound = b2Vec2(FLT_MAX, FLT_MAX);
    aabb.upperBound = b2Vec2(-FLT_MAX, -FLT_MAX);
    b2Fixture* fixture = pBody->GetFixtureList();
    while (fixture != NULL)
    {
        if (discardSensors && fixture->IsSensor())
        {
            fixture = fixture->GetNext();
            continue;
        }
        if (pBody->IsActive())
        {
            aabb.Combine(aabb, fixture->GetAABB(0));
        }
        else
        {
            // Un corpo spento non ha il rettangolo gia' pronto: va calcolato dalla forma
            b2AABB shapeBox;
            fixture->GetShape()->ComputeAABB(&shapeBox, pBody->GetTransform(), 0);
            aabb.Combine(aabb, shapeBox);
        }
        fixture = fixture->GetNext();
    }

    return aabb;
}

b2Fixture* GetLowermostFixture(b2Body* pBody, bool discardSensors)
{
    b2Fixture* pLowermostFixture = NULL;
//    b2AABB aabb;
//    aabb.lowerBound = b2Vec2(FLT_MAX, FLT_MAX);
//    aabb.upperBound = b2Vec2(-FLT_MAX, -FLT_MAX);
    b2Fixture* fixture = pBody->GetFixtureList();
    while (fixture != NULL)
    {
        if (fixture->IsSensor())
        {
            fixture = fixture->GetNext();
            continue;
        }

        if (pLowermostFixture == NULL)
        {
            pLowermostFixture = fixture;
        }
        else if (fixture->GetAABB(0).upperBound.y > pLowermostFixture->GetAABB(0).upperBound.y)
        {
            pLowermostFixture = fixture;
        }

        fixture = fixture->GetNext();
    }


    assert(pLowermostFixture != NULL);
    return pLowermostFixture;
}

//-----------------------------------------------------------------------------
// ClawPhysics::ClawPhysics
//
//    Costruttore: mette solo i valori di partenza.
//
ClawPhysics::ClawPhysics()
    :
    m_PhysicsAccumulator(0.0f)
{

}

//-----------------------------------------------------------------------------
// ClawPhysics::~ClawPhysics
//
//    Distruttore: libera tutto.
//
ClawPhysics::~ClawPhysics()
{
    LOG("Destroying current ClawPhysics");
}

//-----------------------------------------------------------------------------
// ClawPhysics::VInitialize
//
//    Avvia la fisica secondo le opzioni lette.
//
bool ClawPhysics::VInitialize()
{
    b2Vec2 gravity(0, WORLD_GRAVITY);
    m_pWorld.reset(new b2World(gravity));
    m_pDebugDrawer.reset(new PhysicsDebugDrawer());

    // Per disegnare i corpi durante le prove
    m_pWorld->SetDebugDraw(m_pDebugDrawer.get());

    m_pPhysicsContactListener.reset(new PhysicsContactListener);
    m_pWorld->SetContactListener(m_pPhysicsContactListener.get());

    b2BodyDef bodyDef;
    bodyDef.type = b2_staticBody;
    m_pTiles = m_pWorld->CreateBody(&bodyDef);

    return true;
}

//-----------------------------------------------------------------------------
// ClawPhysics::VSyncVisibleScene
//
//    Tiene allineate grafica e fisica
//
void ClawPhysics::VSyncVisibleScene()
{
    // Prima Claw segue la piattaforma su cui sta
    if (StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor())
    {
        if (pClaw->GetPhysicsComponent())
        {
            pClaw->GetPhysicsComponent()->FollowSupport();
        }
    }

    // Guarda quali corpi sono cambiati
    // e per ognuno avvisa il resto del gioco.

    // Scorrere un vettore o una lista costa meno
    /*for (ActorIDToBox2DBodyMap::const_iterator it = m_ActorToBodyMap.begin();
        it != m_ActorToBodyMap.end();
        ++it)*/
    for (const std::pair<uint32, b2Body*>& it : m_ActorIdAndBodyList)
    {
        b2Body* pActorBody = it.second;
        assert(pActorBody);

        if (pActorBody->GetType() == b2_staticBody)
        {
            continue;
        }

        uint32 actorId = it.first;

        //StrongActorPtr pGameActor = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(actorId));
        //assert(pGameActor);
        auto pGameActor = static_cast<Actor*>(pActorBody->GetUserData());
        assert(pGameActor && pGameActor->GetGUID() == actorId);

        if (pGameActor && pActorBody)
        {
            /*shared_ptr<PositionComponent> pPositionComponent = MakeStrongPtr(pGameActor->GetComponent<PositionComponent>(PositionComponent::g_Name));*/

            shared_ptr<PositionComponent> pPositionComponent = pGameActor->GetPositionComponent();
            assert(pPositionComponent);

            Point bodyPixelPosition = b2Vec2ToPoint(MetersToPixels(pActorBody->GetPosition()));
            Point actorPixelPosition = pPositionComponent->GetPosition();

            // Claw sta sempre su punti interi
            if (pGameActor->GetPhysicsComponent() && pGameActor->GetPhysicsComponent()->FollowsTiles())
            {
                bodyPixelPosition = Point(floor(bodyPixelPosition.x + 0.5), floor(bodyPixelPosition.y + 0.5));
            }

            // TODO: per ora caduta e salto interessano solo a Claw
            //if (pGameActor->GetName() == "Claw")

            // Costa un po' di processore (1,5%)
            if (pActorBody->GetType() == b2_dynamicBody)
            {
                shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pActorBody);
                bool wasFalling = pPhysicsComponent->IsFalling();
                bool wasJumping = pPhysicsComponent->IsJumping();
                // Segna se salta o cade
                //if ((uint32)bodyPixelPosition.y != (uint32)actorPixelPosition.y)
                if (pPhysicsComponent->IsMovedInAir())
                {
                    // Claw in aria: salto e caduta li decide PhysicsComponent
                    pPhysicsComponent->AddFallHeight((std::max)(0.0, bodyPixelPosition.y - actorPixelPosition.y));
                }
                else if (fabs(bodyPixelPosition.y - actorPixelPosition.y) > DBL_EPSILON)
                {
                    // Puo' essere su una pedana
                    if (pPhysicsComponent->IsOnGround())
                    {
                        pPhysicsComponent->SetFallHeight(0);
                        pPhysicsComponent->SetFalling(false);
                        pPhysicsComponent->SetJumping(false);
                        if (pActorBody->GetLinearVelocity().y < -5)
                        {
                            pPhysicsComponent->AddJumpHeight(fabs(bodyPixelPosition.y - actorPixelPosition.y));
                        }
                    }
                    // In caduta
                    else if ((bodyPixelPosition.y - actorPixelPosition.y) > DBL_EPSILON)
                    {
                        // TODO: qualcosa di non chiaro interrompe il salto
                        /*if (pGameActor->GetName() == "Claw")
                        {
                        if ((bodyPixelPosition.y - actorPixelPosition.y) > 2 || true)
                        {
                        pPhysicsComponent->SetFalling(true);
                        pPhysicsComponent->SetJumping(false);
                        }
                        }
                        else
                        {
                        pPhysicsComponent->SetFalling(true);
                        pPhysicsComponent->SetJumping(false);
                        }*/

                        pPhysicsComponent->AddFallHeight(fabs(bodyPixelPosition.y - actorPixelPosition.y));
                        pPhysicsComponent->SetFalling(true);
                        pPhysicsComponent->SetJumping(false);
                    }
                    else // Nel salto
                    {
                        if (pPhysicsComponent->CanJump() && !pPhysicsComponent->GetIgnoreJump())
                        {
                            pPhysicsComponent->SetFallHeight(0);
                            pPhysicsComponent->SetFalling(false);
                            pPhysicsComponent->SetJumping(true);
                            pPhysicsComponent->AddJumpHeight(fabs(bodyPixelPosition.y - actorPixelPosition.y));

                            float jumpPixelsLeft = pPhysicsComponent->GetMaxJumpHeight() - pPhysicsComponent->GetHeightInAir();

                            //if (pGameActor->GetName() == "Claw")
                            //{
                                //LOG("LEFT: " + ToStr(jumpPixelsLeft));
                            //}

                            // Salto oltre il limite
                            if ((!g_pApp->GetGameCheats()->clawInfiniteJump || pPhysicsComponent->GetIsForcedUp()) && jumpPixelsLeft < 0.0f)
                            {
                                // Rimette il corpo all'altezza massima
                                bodyPixelPosition = Point(bodyPixelPosition.x, bodyPixelPosition.y + fabs(jumpPixelsLeft));
                                VSetPosition(actorId, bodyPixelPosition);
                                pPhysicsComponent->SetForceFall();
                            }
                        }
                    }
                }
                else if (fabs(bodyPixelPosition.y - actorPixelPosition.y) < DBL_EPSILON)
                {
                    // TODO: da controllare, disturba l'animazione sulle pedane attaccate.
                    // Non dovrebbe piu' succedere se le caselle vicine sono unite
                    if (!pPhysicsComponent->IsOnGround() && (bodyPixelPosition.y - actorPixelPosition.y) > DBL_EPSILON)
                    {
                        //LOG("!pPhysicsComponent->IsOnGround()");
                        pPhysicsComponent->SetFalling(true);
                    }
                    else
                    {
                        pPhysicsComponent->SetFalling(false);
                    }
                    pPhysicsComponent->SetJumping(false);
                }

                // Avvisa del cambio di stato
                if (!wasFalling && pPhysicsComponent->IsFalling())
                {
                    /*if (pGameActor->GetName() == "Claw")
                    {
                    LOG("----" + ToStr(bodyPixelPosition.y - actorPixelPosition.y));

                    int count;
                    auto keys = SDL_GetKeyboardState(&count);

                    LOG("space: " + ToStr(keys[SDL_SCANCODE_SPACE]));
                    }*/
                    pPhysicsComponent->OnStartFalling();
                }
                if (!wasJumping && pPhysicsComponent->IsJumping())
                {
                    //LOG(ToStr(bodyPixelPosition.y - actorPixelPosition.y));
                    pPhysicsComponent->OnStartJumping();
                }
            }

            // Il corpo si e' spostato
            if ((fabs(bodyPixelPosition.x - actorPixelPosition.x)) > DBL_EPSILON ||
                (fabs(bodyPixelPosition.y - actorPixelPosition.y)) > DBL_EPSILON)
            {
                // Box2D ha mosso il corpo: aggiorna la posizione dell'attore e avvisa chi deve saperlo
                pPositionComponent->SetPosition(bodyPixelPosition);

                shared_ptr<EventData_Move_Actor> pEvent(new EventData_Move_Actor(actorId, bodyPixelPosition));
                IEventMgr::Get()->VTriggerEvent(pEvent);

                // Se e' una pedana o un ascensore, lo avvisa
                if (pActorBody->GetType() == b2_kinematicBody)
                {
                    // TODO: da riordinare
                    if (shared_ptr<KinematicComponent> pKinematicComponent = GetKinematicComponentFromB2Body(pActorBody))
                    {
                        pKinematicComponent->OnMoved(bodyPixelPosition);
                    }
                    else if (shared_ptr<PathElevatorComponent> pPathElevatorComponent = GetPathElevatorComponentFromB2Body(pActorBody))
                    {
                        pPathElevatorComponent->OnMoved(bodyPixelPosition);
                    }
                }
            }
        }
    }
}

//-----------------------------------------------------------------------------
// ClawPhysics::VOnUpdate
//
//    Fa andare avanti la fisica.
//
void ClawPhysics::VOnUpdate(const uint32 msDiff)
{
    //PROFILE_CPU("ClawPhysics::VOnUpdate");

    // Passi da circa 5 ms (8 sulla Vita, che e' piu' lenta), sempre un numero intero per fotogramma:
    // cosi' lo spostamento deciso per un fotogramma viene fatto tutto in quel fotogramma
#ifdef VITA
    const float wantedStep = 1.0f / 120.0f;
    // Un fotogramma lungo non deve chiedere tanti passi da allungare anche il prossimo
    const int maxSteps = 6;
#else
    const float wantedStep = 1.0f / 200.0f;
    const int maxSteps = 20;
#endif
    const float frameTime = (std::min)(msDiff / 1000.0f, 0.1f);
    const int steps = (std::min)(maxSteps, (std::max)(1, (int)(frameTime / wantedStep + 0.5f)));
    for (int i = 0; i < steps && frameTime > 0; i++)
    {
        m_pWorld->Step(frameTime / steps, 10, 8);

        const b2Profile& profile = m_pWorld->GetProfile();
        SpeedLog& log = SpeedLog::Get();
        log.AddDetail(SpeedLog::Detail_Collide, profile.collide);
        log.AddDetail(SpeedLog::Detail_Solve, profile.solve);
        log.AddDetail(SpeedLog::Detail_Impact, profile.solveTOI);
        log.AddDetail(SpeedLog::Detail_Broad, profile.broadphase);
        log.AddDetail(SpeedLog::Detail_Searches, profile.impacts);
        log.AddDetail(SpeedLog::Detail_Avoided, profile.apart);
        log.AddDetail(SpeedLog::Detail_Impacts, profile.events);
    }

    // Toglie dalla fisica gli attori da distruggere
    for (uint32 actorId : m_ActorsToBeDestroyed)
    {
        if (b2Body* pBody = FindBox2DBody(actorId))
        {
            assert(m_pWorld->IsLocked() == false);

            pBody->SetActive(false);
            pBody->SetUserData(NULL);
            m_pWorld->DestroyBody(pBody);
            m_ActorToBodyMap.erase(actorId);
            m_BodyToActorMap.erase(pBody);
            for (auto iter = m_ActorIdAndBodyList.begin(); iter != m_ActorIdAndBodyList.end(); iter++)
            {
                if (iter->first == actorId)
                {
                    m_ActorIdAndBodyList.erase(iter);
                    break;
                }
            }
        }
    }
    m_ActorsToBeDestroyed.clear();

    // Crea gli attori in attesa
    for (const ActorBodyDef* pActorBodyDef : m_ActorBodiesToBeCreated)
    {
        VAddActorBody(pActorBodyDef);
    }
    m_ActorBodiesToBeCreated.clear();

    // Crea le parti di corpo in attesa
    for (const auto& fixturePair : m_FixturesToBeCreated)
    {
        VAddActorFixtureToBody(fixturePair.first, fixturePair.second);
    }
    m_FixturesToBeCreated.clear();

    // Crea le parti di corpo in attesa
    for (const auto& forcePair : m_DeferredAppliedForce)
    {
        VApplyForce(forcePair.first, forcePair.second);
    }
    m_DeferredAppliedForce.clear();
}

//-----------------------------------------------------------------------------
// ClawPhysics::VAddCircle
//
//    NON SCRITTA
//
void ClawPhysics::VAddCircle(float radius, uint32_t thickness, WeakActorPtr pTargetActor)
{
    assert(false && "Not implemented.");
}

//-----------------------------------------------------------------------------
// ClawPhysics::VAddRect
//
//    NON SCRITTA
//
void ClawPhysics::VAddRect(uint32_t thickness, WeakActorPtr pTargetActor)
{
    assert(false && "Not implemented.");
}

//-----------------------------------------------------------------------------
// ClawPhysics::VAddLine
//
//    NON SCRITTA
//
void ClawPhysics::VAddLine(Point from, Point to, uint32_t thickness)
{
    assert(false && "Not implemented.");
}

//-----------------------------------------------------------------------------
// ClawPhysics::VAddStaticGeometry
//
//    Aggiunge le parti ferme del livello, come scale e muri.
//
void ClawPhysics::VAddStaticGeometry(const Point& position, const Point& size, CollisionType collisionType, FixtureType fixtureType)
{
    if (collisionType == CollisionType_None)
    {
        return;
    }

    // Da punti ai metri di Box2D
    b2Vec2 b2Position = PixelsToMeters(PointToB2Vec2(position));
    b2Vec2 b2Size = PixelsToMeters(PointToB2Vec2(size));

    b2PolygonShape bodyShape;
    bodyShape.SetAsBox(b2Size.x / 2, b2Size.y / 2, 
        b2Vec2(b2Position.x + b2Size.x / 2, b2Position.y + b2Size.y / 2), 0);

    b2FixtureDef fixtureDef;
    fixtureDef.shape = &bodyShape;
    fixtureDef.friction = 0.0f;
    fixtureDef.userData = (void*)fixtureType;

    // Segna di che tipo e' (lo stesso della casella)
    if (collisionType == CollisionType_Solid) 
    { 
        fixtureDef.filter.categoryBits = CollisionFlag_Solid;
        fixtureDef.friction = 0.18f;
    }
    else if (collisionType == CollisionType_Ground) 
    { 
        fixtureDef.filter.categoryBits = CollisionFlag_Ground;
        fixtureDef.friction = 0.18f;
    }
    else if (collisionType == CollisionType_Climb) 
    { 
        fixtureDef.filter.categoryBits = CollisionFlag_Ladder;
        fixtureDef.isSensor = true;
    }
    else if (collisionType == CollisionType_Death) 
    { 
        fixtureDef.filter.categoryBits = CollisionFlag_Death;
    }

    /*if ((int)fixtureDef.userData != FixtureType_Solid &&
        (int)fixtureDef.userData != FixtureType_Death && 
        (int)fixtureDef.userData != FixtureType_Ground)
    { 
        fixtureDef.isSensor = true; 
    }*/

    // Il pavimento deve essere un corpo a parte.
    // TODO: brutto, da rifare meglio
    if (collisionType == CollisionType_Ground)
    {
        b2BodyDef bodyDef;
        bodyDef.type = b2_staticBody;
        bodyDef.position.Set(b2Position.x + b2Size.x / 2, b2Position.y + b2Size.y / 2);
        bodyDef.fixedRotation = true;
        b2Body* pBody = m_pWorld->CreateBody(&bodyDef);

        b2PolygonShape bodyShape;
        bodyShape.SetAsBox(b2Size.x / 2, b2Size.y / 2);

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &bodyShape;
        fixtureDef.friction = 0.18f;
        fixtureDef.filter.categoryBits = CollisionFlag_Ground;
        fixtureDef.userData = (void*)fixtureType;
        fixtureDef.isSensor = false;
        pBody->CreateFixture(&fixtureDef);
    }
    else
    {
        m_pTiles->CreateFixture(&fixtureDef);
    }
}

// TODO: vale solo per Claw... fargli usare ActorBodyDef
void ClawPhysics::VAddDynamicActor(WeakActorPtr pActor)
{
    //LOG("Creating dynamic actor");

    StrongActorPtr pStrongActor = MakeStrongPtr(pActor);
    if (!pStrongActor)
    {
        return;
    }
    
    assert(pStrongActor->GetName() == "Claw");

    shared_ptr<PositionComponent> pPositionComponent = pStrongActor->GetPositionComponent();
    if (!pPositionComponent)
    {
        return;
    }
    Point position = pPositionComponent->GetPosition();

    shared_ptr<PhysicsComponent> pPhysicsComponent = pStrongActor->GetPhysicsComponent();
    if (!pPhysicsComponent)
    {
        return;
    }
    Point bodySize = pPhysicsComponent->GetBodySize();

    // Da punti ai metri di Box2D
    b2Vec2 b2Position = PixelsToMeters(PointToB2Vec2(position));
    b2Vec2 b2BodySize = PixelsToMeters(PointToB2Vec2(bodySize));

    b2BodyDef bodyDef;
    bodyDef.allowSleep = false; // TODO: spostare anche questo in ActorBodyDef
    bodyDef.type = b2_dynamicBody;
    bodyDef.position.Set(b2Position.x, b2Position.y);
    bodyDef.fixedRotation = true;
    b2Body* pBody = m_pWorld->CreateBody(&bodyDef);
    pBody->SetUserData(pStrongActor.get());
    pBody->SetGravityScale(pPhysicsComponent->GetGravityScale());

    b2CircleShape bodyShape;
    bodyShape.m_p.Set(0, (b2BodySize.x / 2 - b2BodySize.y / 2) + PixelsToMeters(5));
    bodyShape.m_radius = b2BodySize.x / 2;

    b2FixtureDef fixtureDef;
    fixtureDef.shape = &bodyShape;
    fixtureDef.density = pPhysicsComponent->GetDensity();
    fixtureDef.friction = pPhysicsComponent->GetFriction();
    fixtureDef.filter.categoryBits = CollisionFlag_Controller;
    pBody->CreateFixture(&fixtureDef);

    bodyShape.m_p.Set(0, (b2BodySize.y / 2 - b2BodySize.x / 2) + PixelsToMeters(10));
    fixtureDef.shape = &bodyShape;
    //fixtureDef.friction = 100.0;
    pBody->CreateFixture(&fixtureDef);

    b2PolygonShape polygonShape;
    polygonShape.SetAsBox((b2BodySize.x / 2) - PixelsToMeters(2), (b2BodySize.y - b2BodySize.x) / 2);
    fixtureDef.shape = &polygonShape;
    pBody->CreateFixture(&fixtureDef);

    // Sensore ai piedi, messo dove Claw tocca davvero: il cerchio in basso arriva
    // 10 punti sotto il fondo del corpo, quindi il terreno e' li' e non a b2BodySize.y / 2.
    //
    // Deve restare piccolo. Se fosse largo come il corpo toccherebbe il fianco del
    // blocco appena lasciato, e Claw risulterebbe a terra mentre gia' cade; se fosse
    // alto, risulterebbe atterrato prima di arrivare. Lo usano la corsa, il salto
    // e le animazioni.
    float sensorHeight = PixelsToMeters(12);
    polygonShape.SetAsBox(PixelsToMeters(6), sensorHeight / 2, b2Vec2(0, (b2BodySize.y / 2) + PixelsToMeters(10)), 0);
    fixtureDef.shape = &polygonShape;
    fixtureDef.isSensor = true;
    fixtureDef.userData = (void*)FixtureType_FootSensor;
    pBody->CreateFixture(&fixtureDef);

    // Sensore per la testa e il soffitto
    float headSensorHeight = PixelsToMeters(20);
    polygonShape.SetAsBox(b2BodySize.x / 2 - PixelsToMeters(4), headSensorHeight / 2, b2Vec2(0, -(b2BodySize.y / 2) + headSensorHeight / 2), 0);
    fixtureDef.shape = &polygonShape;
    fixtureDef.isSensor = true;
    fixtureDef.userData = (void*)FixtureType_HeadSensor;
    pBody->CreateFixture(&fixtureDef);

    m_ActorToBodyMap.insert(std::make_pair(pStrongActor->GetGUID(), pBody));
    m_BodyToActorMap.insert(std::make_pair(pBody, pStrongActor->GetGUID()));
    m_ActorIdAndBodyList.push_back(std::make_pair(pStrongActor->GetGUID(), pBody));
}

//-----------------------------------------------------------------------------
// ClawPhysics::VAddKinematicBody
//
//    Aggiunge un corpo che si muove da solo, come una pedana.
//
void ClawPhysics::VAddKinematicBody(WeakActorPtr pActor)
{
    assert(false && "Deprecated and not used");
}

void ClawPhysics::VAddStaticBody(WeakActorPtr pActor, const Point& bodySize, CollisionType collisionType)
{
    //LOG("Creating static actor");

    StrongActorPtr pStrongActor = MakeStrongPtr(pActor);
    if (!pStrongActor)
    {
        return;
    }

    shared_ptr<PositionComponent> pPositionComponent = pStrongActor->GetPositionComponent();
    if (!pPositionComponent)
    {
        LOG_ERROR("Attempting to create static body without position component");
        return;
    }
    Point position = pPositionComponent->GetPosition();

    // Da punti ai metri di Box2D
    b2Vec2 b2Position = PixelsToMeters(PointToB2Vec2(position));
    b2Vec2 b2BodySize = PixelsToMeters(PointToB2Vec2(bodySize));

    b2BodyDef bodyDef;
    bodyDef.type = b2_staticBody;
    bodyDef.position.Set(b2Position.x, b2Position.y);
    bodyDef.fixedRotation = true;
    b2Body* pBody = m_pWorld->CreateBody(&bodyDef);
    pBody->SetUserData(pStrongActor.get());

    b2PolygonShape bodyShape;
    bodyShape.SetAsBox(b2BodySize.x / 2, b2BodySize.y / 2);

    b2FixtureDef fixtureDef;
    fixtureDef.shape = &bodyShape;
    fixtureDef.friction = 0.0f;
    fixtureDef.userData = (void*)collisionType;
    fixtureDef.isSensor = false;
    pBody->CreateFixture(&fixtureDef);

    m_ActorToBodyMap.insert(std::make_pair(pStrongActor->GetGUID(), pBody));
    m_BodyToActorMap.insert(std::make_pair(pBody, pStrongActor->GetGUID()));
    m_ActorIdAndBodyList.push_back(std::make_pair(pStrongActor->GetGUID(), pBody));
}

void ClawPhysics::VAddActorBody(const ActorBodyDef* actorBodyDef)
{
    //assert(actorBodyDef->collisionMask != 0x0);
    if (actorBodyDef->collisionMask == 0x0)
    {
        //LOG_WARNING("Creating actor body with CollisionMask == 0x0 !");
    }
    assert(actorBodyDef->collisionFlag != 0x0);
    assert(actorBodyDef->fixtureType != FixtureType_None);

    //LOG("Creating actor body..");

    StrongActorPtr pStrongActor = MakeStrongPtr(actorBodyDef->pActor);
    if (!pStrongActor)
    {
        assert(false && "Supplied invalid actor to create physics body from");
        return;
    }

    // Mentre la fisica lavora non si possono aggiungere corpi: si fara' dopo
    if (m_pWorld->IsLocked())
    {
        m_ActorBodiesToBeCreated.push_back(actorBodyDef);
        return;
    }

    // Da punti ai metri di Box2D
    b2Vec2 b2Position = PixelsToMeters(PointToB2Vec2(actorBodyDef->position));
    b2Vec2 b2BodySize = PixelsToMeters(PointToB2Vec2(actorBodyDef->size));

    b2BodyDef bodyDef;
    bodyDef.type = actorBodyDef->bodyType;
    bodyDef.position.Set(b2Position.x, b2Position.y);
    bodyDef.fixedRotation = true;
    b2Body* pBody = m_pWorld->CreateBody(&bodyDef);
    assert(pBody != NULL && "Failed to create Box2D body.  Is the world currently stepping ?");
    pBody->SetUserData(pStrongActor.get());
    pBody->SetBullet(actorBodyDef->makeBullet);
    pBody->SetGravityScale(actorBodyDef->gravityScale);

    if (actorBodyDef->makeCapsule)
    {
        assert((b2BodySize.x < b2BodySize.y) && "Making capsule shape for body with width bigger than height not yet supported.");

        const float offsetY = PixelsToMeters(actorBodyDef->bodyOffsetY);
        b2CircleShape bodyShape;
        bodyShape.m_p.Set(0, offsetY + b2BodySize.x / 2 - b2BodySize.y / 2);
        bodyShape.m_radius = b2BodySize.x / 2;

        b2FixtureDef fixtureDef;
        fixtureDef.shape = &bodyShape;
        fixtureDef.density = actorBodyDef->density;
        fixtureDef.friction = actorBodyDef->friction;
        fixtureDef.restitution = actorBodyDef->restitution;
        fixtureDef.isSensor = actorBodyDef->makeSensor;
        fixtureDef.filter.categoryBits = actorBodyDef->collisionFlag;
        fixtureDef.filter.maskBits = actorBodyDef->collisionMask;
        pBody->CreateFixture(&fixtureDef);

        bodyShape.m_p.Set(0, offsetY + b2BodySize.y / 2 - b2BodySize.x / 2);
        fixtureDef.shape = &bodyShape;
        pBody->CreateFixture(&fixtureDef);

        b2PolygonShape polygonShape;
        polygonShape.SetAsBox((b2BodySize.x / 2) - PixelsToMeters(2), (b2BodySize.y - b2BodySize.x) / 2, b2Vec2(0, offsetY), 0);
        fixtureDef.shape = &polygonShape;
        pBody->CreateFixture(&fixtureDef);
    }
    else
    {
        b2FixtureDef fixtureDef;

        b2PolygonShape rectangleShape;
        b2CircleShape circleShape;

        if (actorBodyDef->collisionShape == "Rectangle")
        {
            b2Vec2 b2Offset = PixelsToMeters(PointToB2Vec2(actorBodyDef->positionOffset));
            b2Offset.y += PixelsToMeters(actorBodyDef->bodyOffsetY);
            rectangleShape.SetAsBox(b2BodySize.x / 2, b2BodySize.y / 2, b2Offset, 0);
            fixtureDef.shape = &rectangleShape;
        }
        else if (actorBodyDef->collisionShape == "Circle")
        {
            circleShape.m_p.Set(0, 0);
            circleShape.m_radius = b2BodySize.x / 2;
            fixtureDef.shape = &circleShape;
        }
        else
        {
            LOG_ERROR("Conflicting shape: " + actorBodyDef->collisionShape);
            assert(false && "Unknown collision shape.");
        }

        fixtureDef.friction = actorBodyDef->friction;
        fixtureDef.density = actorBodyDef->density;
        fixtureDef.restitution = actorBodyDef->restitution;
        fixtureDef.userData = (void*)actorBodyDef->fixtureType;
        fixtureDef.isSensor = actorBodyDef->makeSensor;
        fixtureDef.filter.categoryBits = actorBodyDef->collisionFlag;
        fixtureDef.filter.maskBits = actorBodyDef->collisionMask;
        pBody->CreateFixture(&fixtureDef);
    }

    if (actorBodyDef->addFootSensor)
    {
        // Sensore ai piedi
        b2PolygonShape polygonShape;
        b2FixtureDef fixtureDef;

        float sensorHeight = PixelsToMeters(24);
        polygonShape.SetAsBox(b2BodySize.x / 2 - PixelsToMeters(2), sensorHeight / 2, b2Vec2(0, b2BodySize.y / 2), 0);
        fixtureDef.shape = &polygonShape;
        fixtureDef.isSensor = true;
        fixtureDef.userData = (void*)FixtureType_FootSensor;
        pBody->CreateFixture(&fixtureDef);
    }

    // TODO: togliere il codice ripetuto qui sopra...
    for (ActorFixtureDef actorFixtureDef : actorBodyDef->fixtureList)
    {
        // Se non ha dimensioni, prende quelle del corpo
        if (actorFixtureDef.size.IsZeroXY())
        {
            actorFixtureDef.size = actorBodyDef->size;
        }

        AddActorFixtureToBody(pBody, &actorFixtureDef);
    }

    m_ActorToBodyMap.insert(std::make_pair(pStrongActor->GetGUID(), pBody));
    m_BodyToActorMap.insert(std::make_pair(pBody, pStrongActor->GetGUID()));
    m_ActorIdAndBodyList.push_back(std::make_pair(pStrongActor->GetGUID(), pBody));

    if (actorBodyDef->setInitialSpeed)
    {
        VSetLinearSpeed(pStrongActor->GetGUID(), actorBodyDef->initialSpeed);
    }
    else if (actorBodyDef->setInitialImpulse)
    {
        VApplyLinearImpulse(pStrongActor->GetGUID(), actorBodyDef->initialSpeed);
    }
}

// Aggiunge una parte al corpo: un riquadro o un cerchio
void ClawPhysics::AddActorFixtureToBody(b2Body* pBody, const ActorFixtureDef* pFixtureDef)
{
    assert(pBody);
    assert(pFixtureDef);

    b2Vec2 b2FixtureSize = PixelsToMeters(PointToB2Vec2(pFixtureDef->size));
    b2Vec2 b2Offset = PixelsToMeters(PointToB2Vec2(pFixtureDef->offset));

    b2FixtureDef fixture;

    b2PolygonShape rectangleShape;
    b2CircleShape circleShape;

    if (pFixtureDef->collisionShape == "Rectangle")
    {
        rectangleShape.SetAsBox(b2FixtureSize.x / 2, b2FixtureSize.y / 2, b2Offset, 0);
        fixture.shape = &rectangleShape;
    }
    else if (pFixtureDef->collisionShape == "Circle")
    {
        circleShape.m_p.Set(b2Offset.x, b2Offset.y);
        circleShape.m_radius = b2FixtureSize.x / 2;
        fixture.shape = &circleShape;
    }
    else
    {
        LOG_ERROR("Conflicting shape: " + pFixtureDef->collisionShape);
        assert(false && "Unknown collision shape.");
    }

    fixture.friction = pFixtureDef->friction;
    fixture.density = pFixtureDef->density;
    fixture.restitution = pFixtureDef->restitution;
    fixture.userData = (void*)pFixtureDef->fixtureType;
    fixture.isSensor = pFixtureDef->isSensor;
    fixture.filter.categoryBits = pFixtureDef->collisionFlag;
    fixture.filter.maskBits = pFixtureDef->collisionMask;
    DO_AND_CHECK(pBody->CreateFixture(&fixture));
}

// Aggiunge una parte al corpo di un attore
void ClawPhysics::VAddActorFixtureToBody(uint32_t actorId, const ActorFixtureDef* pFixtureDef)
{
    if (m_pWorld->IsLocked())
    {
        m_FixturesToBeCreated.push_back(std::make_pair(actorId, pFixtureDef));
        return;
    }

    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        AddActorFixtureToBody(pBody, pFixtureDef);
    }
    else
    {
        LOG_WARNING("Failed to add fixture to body. Is Physics world updating: " + ToStr(m_pWorld->IsLocked()));
    }
}

//-----------------------------------------------------------------------------
// ClawPhysics::VRemoveActor
//
//    Toglie un attore dalla fisica.
//
void ClawPhysics::VRemoveActor(uint32_t actorId)
{
    // Toglie i dati collegati
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->SetUserData(NULL);
    }

    ScheduleActorForRemoval(actorId);
}

//-----------------------------------------------------------------------------
// ClawPhysics::VRenderDiagnostics
//
//    Disegna contatti e contorni, per le prove.
//
void ClawPhysics::VRenderDiagnostics(SDL_Renderer* pRenderer, shared_ptr<CameraNode> pCamera)
{
    if (!g_pApp->GetGameCheats()->showPhysicsDebug)
    {
        return;
    }

    //PROFILE_CPU("Render diagnostics");
    m_pDebugDrawer->PrepareForDraw(pRenderer, pCamera);

    // Limiti dell'inquadratura: si disegna solo quello che si vede
    // Nel livello 1 si passa da 15 a 0,3 millesimi per fotogramma
    b2AABB aabb;
    Point cameraPos = pCamera->GetPosition();

    // Da punti a metri
    b2Vec2 b2LowerBound = PixelsToMeters(PointToB2Vec2(cameraPos));
    b2Vec2 b2UpperBound = PixelsToMeters(PointToB2Vec2(Point(cameraPos.x + pCamera->GetWidth(), cameraPos.y + pCamera->GetHeight())));

    aabb.lowerBound = b2LowerBound; //b2Vec2(cameraPos.x, cameraPos.y);
    aabb.upperBound = b2UpperBound; //b2Vec2(cameraPos.x + pCamera->GetWidth(), cameraPos.y + pCamera->GetHeight());
    m_pWorld->DrawDebugDataInAABB(aabb);
}

//-----------------------------------------------------------------------------
// ClawPhysics::VCreateTrigger
//
//    Crea un sensore da un attore.
//
void ClawPhysics::VCreateTrigger(WeakActorPtr pActor, const Point& pos, Point& size, bool isStatic)
{
    StrongActorPtr pStrongActor = MakeStrongPtr(pActor);
    if (!pStrongActor)
    {
        return;
    }

    // Da punti ai metri di Box2D
    b2Vec2 b2Position = PixelsToMeters(PointToB2Vec2(pos));
    b2Vec2 b2BodySize = PixelsToMeters(PointToB2Vec2(size));

    b2BodyDef bodyDef;
    if (isStatic)
    {
        bodyDef.type = b2_staticBody;
    }
    else
    {
        bodyDef.type = b2_dynamicBody;
    }
    bodyDef.position.Set(b2Position.x, b2Position.y);
    bodyDef.fixedRotation = true;
    b2Body* pBody = m_pWorld->CreateBody(&bodyDef);
    pBody->SetUserData(pStrongActor.get());

    b2PolygonShape bodyShape;
    bodyShape.SetAsBox(b2BodySize.x / 2, b2BodySize.y / 2);

    b2FixtureDef fixtureDef;
    fixtureDef.shape = &bodyShape;
    fixtureDef.userData = (void*)FixtureType_Trigger;
    fixtureDef.isSensor = true;
    pBody->CreateFixture(&fixtureDef);

    m_ActorToBodyMap.insert(std::make_pair(pStrongActor->GetGUID(), pBody));
    m_BodyToActorMap.insert(std::make_pair(pBody, pStrongActor->GetGUID()));
    m_ActorIdAndBodyList.push_back(std::make_pair(pStrongActor->GetGUID(), pBody));
}

//-----------------------------------------------------------------------------
// ClawPhysics::VApplyForce
//
//    Applica una forza a un attore.
//
void ClawPhysics::VApplyForce(uint32_t actorId, const Point& force)
{
    if (m_pWorld->IsLocked())
    {
        m_DeferredAppliedForce.push_back(std::make_pair(actorId, force));
        return;
    }

    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->ApplyLinearImpulseToCenter(PointToB2Vec2(force), true);
    }
    else
    {
        LOG_WARNING("Failed to find actor's body");
    }
}

//-----------------------------------------------------------------------------
// ClawPhysics::VApplyLinearImpulse
//
//    Da' una spinta a un attore.
//
void ClawPhysics::VApplyLinearImpulse(uint32_t actorId, const Point& impulse)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->ApplyLinearImpulseToCenter(PointToB2Vec2(impulse), true);
    }
}

//-----------------------------------------------------------------------------
// ClawPhysics::VKinematicMove
//
//    Sposta un attore per forza.
//
bool ClawPhysics::VKinematicMove(const Point& pos, uint32_t actorId)
{
    assert(false && "VKinematicMove: implement me");
    return true;
}

//-----------------------------------------------------------------------------
// ClawPhysics::VStopActor
//
//    Ferma un attore.
//
void ClawPhysics::VStopActor(uint32_t actorId)
{
    assert(false && "VStopActor: implement me");
}

//-----------------------------------------------------------------------------
// ClawPhysics::VGetVelocity
//
//    Velocita' di un attore.
//
Point ClawPhysics::VGetVelocity(uint32_t actorId)
{
    if (b2Body* pActorBody = FindBox2DBody(actorId))
    {
        b2Vec2 velocity = pActorBody->GetLinearVelocity();
        return b2Vec2ToPoint(velocity);
    }

    return Point();
}

//-----------------------------------------------------------------------------
// ClawPhysics::SetVelocity
//
//    Cambia la velocita' di un attore
//
void ClawPhysics::SetVelocity(uint32_t actorId, const Point& velocity)
{
    assert(false && "SetVelocity: implement me");
}

//-----------------------------------------------------------------------------
// ClawPhysics::VTranslate
//
//    Prova a spostare un attore in quella direzione.
//
void ClawPhysics::VTranslate(uint32_t actorId, const Point& dir)
{
    assert(false && "VTranslate: implement me");
}

//-----------------------------------------------------------------------------
// ClawPhysics::VSetLinearSpeed
//
//    Assegna la velocita' a un attore
//
void ClawPhysics::VSetLinearSpeed(uint32_t actorId, const Point& speed)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->SetLinearVelocity(b2Vec2(speed.x, speed.y));
        /*shared_ptr<PhysicsComponent> pPhysicsComponent = GetPhysicsComponentFromB2Body(pBody);
        if (pPhysicsComponent->HasConstantSpeed())
        {
            pBody->SetLinearVelocity(PointToB2Vec2(speed));
        }
        else
        {
            b2Vec2 grav = pBody->GetLinearVelocity();
            double ySpeed = speed.y;
            if (speed.y < 0)
            {
                pBody->SetLinearVelocity(b2Vec2(grav.x, -8.8));
            }
            else if (grav.y < -2 && speed.y >= 0)
            {
                pBody->SetLinearVelocity(b2Vec2(grav.x, -2));
            }
            grav = pBody->GetLinearVelocity();
            //pBody->SetLinearVelocity(b2Vec2(speed.x, speed.y));
            //pBody->SetLinearVelocity(b2Vec2(50, grav.y));
            //pBody->SetGravityScale(0.0f);
            if (fabs(speed.x) > DBL_EPSILON)
            {
                pBody->SetLinearVelocity(b2Vec2(speed.x < 0 ? -5 : 5, grav.y));
            }
            else
            {
                pBody->SetLinearVelocity(b2Vec2(0, grav.y));
            }
            pBody->ApplyForce(m_pWorld->GetGravity(), pBody->GetWorldCenter(), true);

            grav = pBody->GetLinearVelocity();
            if (grav.y < -8.8)
            {
                pBody->SetLinearVelocity(b2Vec2(grav.x, -8.8));
            }
            if (grav.y > 14)
            {
                pBody->SetLinearVelocity(b2Vec2(grav.x, 14));
            }
        }*/
    }
}

// Aggiunge velocita' a quella che ha gia'
void ClawPhysics::VAddLinearSpeed(uint32_t actorId, const Point& speedIncrement)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        b2Vec2 currSpeed = pBody->GetLinearVelocity();
        b2Vec2 modifiedSpeed = currSpeed + PointToB2Vec2(speedIncrement);
        pBody->SetLinearVelocity(modifiedSpeed);
    }
}

//-----------------------------------------------------------------------------
// ClawPhysics::VSetPosition
//
//    Mette un attore in quel punto.
//
void ClawPhysics::VSetPosition(uint32_t actorId, const Point& position)
{
    b2Vec2 b2Position = PixelsToMeters(PointToB2Vec2(position));
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->SetTransform(b2Position, 0);
    }
}

//-----------------------------------------------------------------------------
// ClawPhysics::VGetPosition
//
//    Dove si trova un attore.
//
Point ClawPhysics::VGetPosition(uint32_t actorId)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        return b2Vec2ToPoint(MetersToPixels(pBody->GetPosition()));
    }
    return Point();
}

//-----------------------------------------------------------------------------
// ClawPhysics::VActivate
//
//    Rimette il corpo nella fisica.
//
void ClawPhysics::VActivate(uint32_t actorId)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->SetActive(true);
    }
}

//-----------------------------------------------------------------------------
// ClawPhysics::VDeactivate
//
//    Esclude il corpo dalla fisica.
//
void ClawPhysics::VDeactivate(uint32_t actorId)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->SetActive(false);
    }
}

bool ClawPhysics::VIsActive(uint32_t actorId)
{
    b2Body* pBody = FindBox2DBody(actorId);
    return pBody && pBody->IsActive();
}

// Vero se il corpo si sta muovendo
bool ClawPhysics::VIsAwake(uint32_t actorId)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        return pBody->IsAwake();
    }

    return false;
}

// Cambia tipo alle parti del corpo che erano di un certo tipo
void ClawPhysics::VChangeCollisionFlag(uint32_t actorId, uint32 fromFlag, uint32 toFlag)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        b2Fixture* pFixture = pBody->GetFixtureList();
        while (pFixture != NULL)
        {
            b2Filter filter = pFixture->GetFilterData();
            if (filter.categoryBits & fromFlag)
            {
                filter.categoryBits &= ~fromFlag;
                filter.categoryBits |= toFlag;
                pFixture->SetFilterData(filter);
            }
            pFixture = pFixture->GetNext();
        }
    }
}

// Cambia con chi si scontra l'attore
void ClawPhysics::VSetCollisionMask(uint32_t actorId, uint32 collisionMask)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        for (b2Fixture* pFixture = pBody->GetFixtureList(); pFixture != NULL; pFixture = pFixture->GetNext())
        {
            b2Filter filter = pFixture->GetFilterData();
            filter.maskBits = collisionMask;
            pFixture->SetFilterData(filter);
        }
    }
}

// Con chi si scontra ogni parte del corpo
std::vector<std::pair<uint32_t, uint32_t>> ClawPhysics::VGetCollisionFilters(uint32_t actorId)
{
    std::vector<std::pair<uint32_t, uint32_t>> filters;
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        for (b2Fixture* pFixture = pBody->GetFixtureList(); pFixture != NULL; pFixture = pFixture->GetNext())
        {
            const b2Filter& filter = pFixture->GetFilterData();
            filters.push_back(std::make_pair((uint32_t)filter.categoryBits, (uint32_t)filter.maskBits));
        }
    }

    return filters;
}

// Rimette quello che ha dato VGetCollisionFilters
void ClawPhysics::VSetCollisionFilters(uint32_t actorId, const std::vector<std::pair<uint32_t, uint32_t>>& filters)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        size_t fixtureIdx = 0;
        for (b2Fixture* pFixture = pBody->GetFixtureList(); pFixture != NULL && fixtureIdx < filters.size(); pFixture = pFixture->GetNext(), fixtureIdx++)
        {
            b2Filter filter = pFixture->GetFilterData();
            filter.categoryBits = filters[fixtureIdx].first;
            filter.maskBits = filters[fixtureIdx].second;
            pFixture->SetFilterData(filter);
        }
    }
}

SDL_Rect ClawPhysics::VGetAABB(uint32_t actorId, bool discardSensors)
{
    SDL_Rect aabbRect = { 0, 0, 0, 0 };
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        b2AABB aabb = GetBodyAABB(pBody, discardSensors);
        /*aabb.lowerBound = b2Vec2(FLT_MAX, FLT_MAX);
        aabb.upperBound = b2Vec2(-FLT_MAX, -FLT_MAX);
        b2Fixture* pFixture = pBody->GetFixtureList();
        while (pFixture != NULL)
        {
            aabb.Combine(aabb, pFixture->GetAABB(0));
            pFixture = pFixture->GetNext();
        }*/

        Point pointLowerBound = b2Vec2ToPoint(MetersToPixels(aabb.lowerBound));
        Point pointUpperBound = b2Vec2ToPoint(MetersToPixels(aabb.upperBound));

        aabbRect.x = (int)pointLowerBound.x;
        aabbRect.y = (int)pointLowerBound.y;
        aabbRect.w = (int)(pointUpperBound.x - pointLowerBound.x);
        aabbRect.h = (int)(pointUpperBound.y - pointLowerBound.y);
        
        return aabbRect;
    }

    assert(false && "Could not find actor to retrieve AABB");
    return aabbRect;
}

// Cerca che cosa si sovrappone a un corpo.
struct CheckOverlapCallback : b2QueryCallback
{
    CheckOverlapCallback(const b2Body* body, FixtureType overlapType) :
    m_body(body), m_isOverlap(false), m_TestOverlapType(overlapType) {}

    // riscritta da b2QueryCallback
    bool ReportFixture(b2Fixture* fixture)
    {
        // Salta se stesso.
        if (fixture->GetBody() == m_body)
            return true;

        for (const b2Fixture* bodyFixture = m_body->GetFixtureList(); bodyFixture;
            bodyFixture = bodyFixture->GetNext())
        {
            if (b2TestOverlap(fixture->GetShape(), 0, bodyFixture->GetShape(), 0,
                fixture->GetBody()->GetTransform(), m_body->GetTransform()))
            {
                if (fixture->GetUserData() == (void*)m_TestOverlapType)
                {
                    m_isOverlap = true;
                    return false;
                }
            }
        }

        return true;
    }

    FixtureType m_TestOverlapType;
    const b2Body* m_body;
    bool m_isOverlap;
};

// Vero se l'attore sta toccando qualcosa di quel tipo
bool ClawPhysics::VIsActorOverlap(uint32_t actorId, FixtureType overlapType)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        CheckOverlapCallback callback(pBody, overlapType);
        b2AABB aabb = GetBodyAABB(pBody, true);
        m_pWorld->QueryAABB(&callback, aabb);
        return callback.m_isOverlap;
    }

    return false;
}

// Tiene l'ostacolo piu' vicino tra quelli del tipo cercato
class RayCastCallback_Filtered : public b2RayCastCallback
{
public:
    RayCastCallback_Filtered(const Point& p1, const Point& p2, uint32 filter)
    {
        m_Filter = filter;
        m_Fraction = 1.0f;
        
        float diffX = fabs(p1.x - p2.x);
        float diffY = fabs(p1.y - p2.y);
        m_MaxDistance = sqrt((diffX * diffX) + (diffY * diffY));

        m_RaycastResult.deltaX = p2.x - p1.x;
        m_RaycastResult.deltaY = p2.y - p1.y;
    }

    virtual float32 ReportFixture(b2Fixture* fixture, const b2Vec2& point, const b2Vec2& normal, float32 fraction) override
    {
        if (!(fixture->GetFilterData().categoryBits & m_Filter))
        {
            return 1.0f;
        }

        if (fabs(fraction) < m_Fraction)
        {
            m_Fraction = fraction;
            m_RaycastResult.foundIntersection = true;
        }

        return 1.0f;
    }

    RaycastResult GetRaycastResult()
    {
        m_RaycastResult.closestPixelDistance = m_Fraction * m_MaxDistance;
        m_RaycastResult.deltaX *= m_Fraction;
        m_RaycastResult.deltaY *= m_Fraction;

        return m_RaycastResult;
    }

private:
    uint32 m_Filter;
    float32 m_Fraction;
    float m_MaxDistance;
    RaycastResult m_RaycastResult;
};

// Tira una linea e dice cosa incontra
RaycastResult ClawPhysics::VRayCast(const Point& fromPoint, const Point& toPoint, uint32 filterMask)
{
    RayCastCallback_Filtered callback(fromPoint, toPoint, filterMask);

    b2Vec2 b2fromPoint = PixelsToMeters(PointToB2Vec2(fromPoint));
    b2Vec2 b2toPoint = PixelsToMeters(PointToB2Vec2(toPoint));

    m_pWorld->RayCast(&callback, b2fromPoint, b2toPoint);

    return callback.GetRaycastResult();
}

// Solo terreno che non si muove: chi sta su un ascensore e' gia' portato dal contatto
class RayCastCallback_StaticFloor : public b2RayCastCallback
{
public:
    virtual float32 ReportFixture(b2Fixture* fixture, const b2Vec2& point, const b2Vec2& normal, float32 fraction) override
    {
        // Solo oggetti: per le caselle c'e' VGetTileType
        if (fixture->IsSensor() || fixture->GetBody()->GetType() != b2_staticBody || !fixture->GetBody()->GetUserData() ||
            !(fixture->GetFilterData().categoryBits & (CollisionFlag_Solid | CollisionFlag_Ground)) ||
            static_cast<Actor*>(fixture->GetBody()->GetUserData())->IsIgnoredByClaw())
        {
            return -1.0f;
        }
        m_Fraction = fraction;
        return fraction;
    }

    float32 m_Fraction = -1.0f;
};

// Ricorda com'e' fatto un quadretto del livello
void ClawPhysics::VSetTile(int left, int top, const SDL_Rect& size, const SDL_Rect& inside, int insideType, int outsideType)
{
    m_TileWidth = size.w;
    m_TileHeight = size.h;
    const int tileX = left / size.w;
    const int tileY = top / size.h;
    m_LastTileX = (std::max)(m_LastTileX, tileX);
    m_LastTileY = (std::max)(m_LastTileY, tileY);
    m_Tiles[(uint32_t)tileY << 16 | (uint32_t)tileX] = { inside, insideType, outsideType, false };
}

// Un quadretto nascosto non regge piu', come le assi rotte
void ClawPhysics::VSetTileHidden(int x, int y, bool bHidden)
{
    auto findIt = m_Tiles.find((uint32_t)(y / m_TileHeight) << 16 | (uint32_t)(x / m_TileWidth));
    if (findIt != m_Tiles.end())
    {
        findIt->second.bHidden = bHidden;
    }
}

int ClawPhysics::VGetTileType(int x, int y)
{
    // Fuori dal livello vale la casella piu' vicina
    x = (std::min)((std::max)(x, 0), (m_LastTileX + 1) * m_TileWidth - 1);
    y = (std::min)((std::max)(y, 0), (m_LastTileY + 1) * m_TileHeight - 1);
    auto findIt = m_Tiles.find((uint32_t)(y / m_TileHeight) << 16 | (uint32_t)(x / m_TileWidth));
    if (findIt == m_Tiles.end() || findIt->second.bHidden)
    {
        return 0;
    }
    const SDL_Point point = { x % m_TileWidth, y % m_TileHeight };
    const Tile& tile = findIt->second;
    return SDL_PointInRect(&point, &tile.inside) ? tile.insideType : tile.outsideType;
}

int ClawPhysics::VGetLevelBottom()
{
    return (m_LastTileY + 1) * m_TileHeight;
}

// Cerca il pavimento sotto un punto
bool ClawPhysics::VFindFloor(double x, double fromY, double toY, double& floorY)
{
    RayCastCallback_StaticFloor callback;
    m_pWorld->RayCast(&callback, PixelsToMeters(PointToB2Vec2(Point(x, fromY))), PixelsToMeters(PointToB2Vec2(Point(x, toY))));
    floorY = fromY + callback.m_Fraction * (toY - fromY);
    return callback.m_Fraction >= 0.0f;
}

// TODO: tutta questa funzione e' arrangiata e non fa quello che dice il nome:
// serve solo a Claw quando si abbassa
void ClawPhysics::VScaleActor(uint32_t actorId, double scale)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        if (scale < 1.0)
        {
            b2Fixture* pBodyRectangleFixture = NULL;
            b2Fixture* pHeadCircleFixture = NULL;

            b2Fixture* fixture = pBody->GetFixtureList();
            while (fixture != NULL)
            {
                if (fixture->IsSensor())
                {
                    fixture = fixture->GetNext();
                    continue;
                }
                if (fixture->GetShape()->GetType() == b2Shape::e_circle)
                {
                    if (pHeadCircleFixture == NULL)
                    {
                        pHeadCircleFixture = fixture;
                    }
                    else
                    {
                        if (fixture->GetAABB(0).lowerBound.y < pHeadCircleFixture->GetAABB(0).lowerBound.y)
                        {
                            pHeadCircleFixture = fixture;
                        }
                    }
                }
                else if (fixture->GetShape()->GetType() == b2Shape::e_polygon)
                {
                    if (pBodyRectangleFixture == NULL)
                    {
                        pBodyRectangleFixture = fixture;
                    }
                    else
                    {
                        if (fixture->GetAABB(0).lowerBound.y < pBodyRectangleFixture->GetAABB(0).lowerBound.y)
                        {
                            pBodyRectangleFixture = fixture;
                        }
                    }
                }
                fixture = fixture->GetNext();
            }

            assert(pBodyRectangleFixture && pHeadCircleFixture);
            auto a = pBodyRectangleFixture->GetFilterData();
            auto b = pHeadCircleFixture->GetFilterData();
            a.maskBits = 0x0;
            b.maskBits = 0x0;

            pBodyRectangleFixture->SetFilterData(a);
            pHeadCircleFixture->SetFilterData(b);
        }
        else
        {
            b2Fixture* fixture = pBody->GetFixtureList();
            while (fixture != NULL)
            {
                if (fixture->IsSensor())
                {
                    fixture = fixture->GetNext();
                    continue;
                }
                
                auto a = fixture->GetFilterData();
                a.maskBits = 0xFFFFFFFF;
                fixture->SetFilterData(a);

                fixture = fixture->GetNext();
            }
        }
    }
}

//=====================================================================================================================
// Funzioni interne
//=====================================================================================================================

b2Body* ClawPhysics::FindBox2DBody(uint32 actorId)
{
    ActorIDToBox2DBodyMap::const_iterator found = m_ActorToBodyMap.find(actorId);
    if (found != m_ActorToBodyMap.end())
        return found->second;

    return NULL;
}

// L'attore a cui appartiene il corpo, 0 se non ce l'ha
uint32 ClawPhysics::FindActorId(b2Body* pBody)
{
    Box2DBodyToActorIDMap::const_iterator found = m_BodyToActorMap.find(pBody);
    if (found != m_BodyToActorMap.end())
        return found->second;

    return 0;
}

//=====================================================================================================================

IGamePhysics* CreateClawPhysics()
{
    std::unique_ptr<IGamePhysics> pClawPhysics;
    pClawPhysics.reset(new ClawPhysics);

    if (pClawPhysics.get() && !pClawPhysics->VInitialize())
    {
        pClawPhysics.reset();
    }

    return pClawPhysics.release();
}


// Cambia la velocita', gia' nelle misure della fisica
void ClawPhysics::VSetLinearSpeedEx(uint32_t actorId, const Point& speed)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->SetLinearVelocity(b2Vec2(speed.x, speed.y));
    }
}

// Cambia quanto pesa l'attore. 0 = resta sospeso
void ClawPhysics::VSetGravityScale(uint32_t actorId, const float gravityScale)
{
    if (b2Body* pBody = FindBox2DBody(actorId))
    {
        pBody->SetGravityScale(gravityScale);
    }
}

Point ClawPhysics::GetGravity() const
{
    return b2Vec2ToPoint(m_pWorld->GetGravity());
}
