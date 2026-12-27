#include "PhysicsComponent.h"
#include "../../Physics/ClawPhysics.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../GameApp/BaseGameApp.h"
#include "RenderComponent.h"
#include "../../Graphics2D/Image.h"

#include "PositionComponent.h"
#include "KinematicComponent.h"
#include "PathElevatorComponent.h"
#include "SpringBoardComponent.h"
#include "SteppingGroundComponent.h"
#include "AIComponents/CrumblingPegAIComponent.h"
#include "ControllableComponent.h"
#include "ControllerComponents/PowerupComponent.h"
#include "ControllerComponents/HealthComponent.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* PhysicsComponent::g_Name = "PhysicsComponent";

// Dopo un colpo puo' restare un tremolio in verticale: se Claw e' a terra non conta, altrimenti camminerebbe sul posto
static const double STANDING_MAX_SPEED_Y = 0.5;

PhysicsComponent::PhysicsComponent() :
    m_CanClimb(false),
    m_CanBounce(false),
    m_CanJump(false),
    m_MaxJumpHeight(0),
    m_GravityScale(0),
    m_Friction(0),
    m_Density(0),
    m_BodySize(Point(0, 0)),
    m_CurrentSpeed(Point(0, 0)),
    m_ConstantSpeed(Point(0, 0)),
    m_ClimbingSpeed(Point(0, 0)),
    m_HasConstantSpeed(false),
    m_NumFootContacts(0),
    m_bOnEdge(false),
    m_LastFeetY(0.0),
    m_IsClimbing(false),
    m_IsStopped(false),
    m_IsRunning(false),
    m_Direction(Direction_Right),
    m_RunningSpeedTimerMs(0),
    m_RunSpeedDirection(Direction_Right),
    m_IsFalling(false),
    m_IsJumping(false),
    m_IgnoreJump(false),
    m_HeightInAir(20),
    m_JumpStartY(0.0),
    m_pControllableComponent(nullptr),
    m_pPhysics(nullptr),
    m_pTopLadderContact(NULL),
    m_pMovingPlatformContact(NULL),
    m_bClampToGround(false),
    m_DoNothingTimeout(0),
    m_bIsForcedUp(false),
    m_ForcedUpHeight(0),
    m_FallHeight(0.0f)
{ }

PhysicsComponent::~PhysicsComponent()
{
    m_pPhysics->VRemoveActor(m_pOwner->GetGUID());
}

bool PhysicsComponent::VInit(TiXmlElement* data)
{
    assert(data != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!m_pPhysics)
    {
        LOG_WARNING("Attemtping to create physics component without valid physics");
        return false;
    }

    if (TiXmlElement* pElem = data->FirstChildElement("CanClimb"))
    {
        m_CanClimb = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("CanBounce"))
    {
        m_CanBounce = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("CanJump"))
    {
        m_CanJump = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("JumpHeight"))
    {
        m_MaxJumpHeight = std::stoi(pElem->GetText());
    }
    if (TiXmlElement* pElem = data->FirstChildElement("GravityScale"))
    {
        m_ActorBodyDef.gravityScale = std::stof(pElem->GetText());

        // Per i file vecchi, un giorno si potra' togliere
        m_GravityScale = std::stof(pElem->GetText());
    }
    

    TiXmlElement* pBodySizeElem = data->FirstChildElement("CollisionSize");
    if (pBodySizeElem)
    {
        pBodySizeElem->Attribute("width", &m_ActorBodyDef.size.x);
        pBodySizeElem->Attribute("height", &m_ActorBodyDef.size.y);

        // Per i file vecchi, un giorno si potra' togliere
        pBodySizeElem->Attribute("width", &m_BodySize.x);
        pBodySizeElem->Attribute("height", &m_BodySize.y);
    }

    // Aggiunta a ActorBodyDef

    // Tipi possibili: "Static", "Kinematic" e "Dynamic"
    if (TiXmlElement* pElem = data->FirstChildElement("BodyType"))
    {
        m_ActorBodyDef.bodyType = BodyTypeStringToEnum(pElem->GetText());
    }
    if (TiXmlElement* pElem = data->FirstChildElement("HasFootSensor"))
    {
        m_ActorBodyDef.addFootSensor = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("HasCapsuleShape"))
    {
        m_ActorBodyDef.makeCapsule = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("HasBulletBehaviour"))
    {
        m_ActorBodyDef.makeBullet = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("HasSensorBehaviour"))
    {
        m_ActorBodyDef.makeSensor = std::string(pElem->GetText()) == "true";
    }
    // Tipi possibili: "Solid", "Ground", "Climb", "Death", "Trigger", "Projectile"
    if (TiXmlElement* pElem = data->FirstChildElement("FixtureType"))
    {
        m_ActorBodyDef.fixtureType = FixtureTypeStringToEnum(pElem->GetText());
    }
    ParseValueFromXmlElem(&m_ActorBodyDef.bodyOffsetY, data->FirstChildElement("BodyOffsetY"));
    if (TiXmlElement* pElem = data->FirstChildElement("PositionOffset"))
    {
        pElem->Attribute("x", &m_ActorBodyDef.positionOffset.x);
        pElem->Attribute("y", &m_ActorBodyDef.positionOffset.y);
    }
    if (TiXmlElement* pElem = data->FirstChildElement("CollisionShape"))
    {
        m_ActorBodyDef.collisionShape = pElem->GetText();
    }
    if (TiXmlElement* pElem = data->FirstChildElement("HasInitialSpeed"))
    {
        m_ActorBodyDef.setInitialSpeed = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("HasInitialImpulse"))
    {
        m_ActorBodyDef.setInitialImpulse = std::string(pElem->GetText()) == "true";
    }
    if (TiXmlElement* pElem = data->FirstChildElement("InitialSpeed"))
    {
        pElem->Attribute("x", &m_ActorBodyDef.initialSpeed.x);
        pElem->Attribute("y", &m_ActorBodyDef.initialSpeed.y);
    }
    if (TiXmlElement* pElem = data->FirstChildElement("CollisionFlag"))
    {
        m_ActorBodyDef.collisionFlag = CollisionFlag(std::stoi(pElem->GetText()));
    }
    if (TiXmlElement* pElem = data->FirstChildElement("CollisionMask"))
    {
        m_ActorBodyDef.collisionMask = std::stoul(pElem->GetText());
    }
    if (TiXmlElement* pElem = data->FirstChildElement("Friction"))
    {
        m_ActorBodyDef.friction = std::stof(pElem->GetText());
    }
    if (TiXmlElement* pElem = data->FirstChildElement("Density"))
    {
        m_ActorBodyDef.density = std::stof(pElem->GetText());
    }
    if (TiXmlElement* pElem = data->FirstChildElement("Restitution"))
    {
        m_ActorBodyDef.restitution = std::stof(pElem->GetText());
    }
    if (TiXmlElement* pElem = data->FirstChildElement("PrefabType"))
    {
        //m_ActorBodyDef.prefabType = pElem->GetText();
    }

    for (TiXmlElement* pFixtureElem = data->FirstChildElement("ActorFixture");
        pFixtureElem != NULL; pFixtureElem = pFixtureElem->NextSiblingElement("ActorFixture"))
    {
        ActorFixtureDef fixtureDef = ActorTemplates::XmlToActorFixtureDef(pFixtureElem);

        m_ActorBodyDef.fixtureList.push_back(fixtureDef);
    }

    ParseValueFromXmlElem(&m_bClampToGround, data->FirstChildElement("ClampToGround"));

    return true;
}

void PhysicsComponent::VPostInit()
{
    shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
    assert(pPositionComponent);

    if (m_ActorBodyDef.collisionFlag != CollisionFlag_None)
    {
        m_ActorBodyDef.position = pPositionComponent->GetPosition();

        if (fabs(m_ActorBodyDef.size.x) < DBL_EPSILON || fabs(m_ActorBodyDef.size.y) < DBL_EPSILON)
        {
            shared_ptr<ActorRenderComponent> pRenderComponent =
                MakeStrongPtr(m_pOwner->GetComponent<ActorRenderComponent>(ActorRenderComponent::g_Name));
            assert(pRenderComponent);

            shared_ptr<Image> pImage = MakeStrongPtr(pRenderComponent->GetCurrentImage());
            assert(pImage != nullptr);

            // Sposta anche la posizione
            m_ActorBodyDef.position = Point(m_ActorBodyDef.position.x + pImage->GetOffsetX(), m_ActorBodyDef.position.y + pImage->GetOffsetY());

            m_ActorBodyDef.size.x = pImage->GetWidth();
            m_ActorBodyDef.size.y = pImage->GetHeight();

            //LOG("-------- X: " + ToStr(pImage->GetOffsetX()) + " Y: " + ToStr(pImage->GetOffsetY()));

            for (ActorFixtureDef fixture : m_ActorBodyDef.fixtureList)
            {
                if (fixture.size.IsZero())
                {
                    fixture.size = Point(pImage->GetWidth(), pImage->GetHeight());
                }
            }

            // TODO: arrangiato
//            if (m_pOwner->GetName() == "/LEVEL1/IMAGES/RATBOMB/*")
//            {
//                pImage->SetOffset(0, 0);
//            }
        }

        m_ActorBodyDef.position += m_ActorBodyDef.positionOffset;
        m_ActorBodyDef.pActor = m_pOwner;

        m_pPhysics->VAddActorBody(&m_ActorBodyDef);
    }
    else
    {
        m_pPhysics->VAddDynamicActor(m_pOwner);
    }
}

void PhysicsComponent::VPostPostInit()
{
    if (m_bClampToGround)
    {
        auto pPositionComponent = m_pOwner->GetPositionComponent();
        // Appoggia il nemico al pavimento
        Point fromPoint = pPositionComponent->GetPosition();
        Point toPoint = pPositionComponent->GetPosition() + Point(0, 100);
        RaycastResult raycastDown = m_pPhysics->VRayCast(fromPoint, toPoint, (CollisionFlag_Solid | CollisionFlag_Ground | CollisionFlag_All));
        if (!raycastDown.foundIntersection)
        {
            LOG_ERROR("Failed to get raycast result down from position: " + pPositionComponent->GetPosition().ToString());
            return;
            //assert(raycastDown.foundIntersection && "Did not find intersection. Enemy is too far in the air with no ground below him");
        }

        double deltaY = raycastDown.deltaY - m_pPhysics->VGetAABB(m_pOwner->GetGUID(), true).h / 2 - m_ActorBodyDef.bodyOffsetY;

        pPositionComponent->SetY(pPositionComponent->GetY() + deltaY - 1);
        const Point newPos = pPositionComponent->GetPosition();
        m_pPhysics->VSetPosition(m_pOwner->GetGUID(), newPos);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Move_Actor(m_pOwner->GetGUID(), newPos)));
    }
}

TiXmlElement* PhysicsComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    //

    return baseElement;
};

//-----------------------------------------------------------------------------
// PhysicsComponent::VUpdate
//
// Muove l'attore comandato dal giocatore, cioe' Claw.
//
// TODO: gli stati di Claw sono intrecciati e andrebbero separati meglio.
//
// Claw si muove sempre di punti interi. Le misure sono in punti, i tempi in secondi.

static const double CLAW_GRAVITY = 2250.0;
static const double CLAW_AIR_SPEED = 225.0;
static const double CLAW_WALK_SPEED = 225.0;
static const double CLAW_RUN_SPEED = 285.0;
static const double CLAW_CATNIP_SPEED = 300.0;
static const double CLAW_CARRY_SPEED = 30.0;
// Per quanto il tasto premuto allunga il salto, e il salto piu' basso possibile
static const int CLAW_JUMP_HOLD_MS = 250;
static const int CLAW_MIN_JUMP = 45;

// La parte decimale si somma due volte: 3,6 punti a fotogramma ne fanno percorrere 4,2.
// Sembra un errore, ma e' la velocita' giusta del gioco: non va corretto
static int RoundToWholePixels(double distance, double& rest)
{
    rest += distance - (int)distance;
    const int pixels = (int)(distance + rest);
    rest -= (int)rest;
    return pixels;
}

// Fa partire il salto con la spinta giusta per arrivare all'altezza data
void PhysicsComponent::StartJump(int height, int holdMs)
{
    const double y = m_pPhysics->VGetPosition(m_pOwner->GetGUID()).y;
    m_AirState = AirState_Jump;
    m_AirY = y;
    m_AirSpeed = -sqrt(2.0 * CLAW_GRAVITY * height);
    m_ExpectedY = y;
    m_JumpStartY = y;
    m_JumpTargetY = y - height;
    m_JumpHoldMs = holdMs;
    m_bHitCeiling = false;
    m_IsClimbing = false;
    m_IsJumping = true;
    m_IsFalling = false;
    m_HeightInAir = 20;
    m_FallHeight = 0;
    m_pControllableComponent->VOnStartJumping();
}

// Claw comincia a cadere
void PhysicsComponent::StartFall()
{
    m_AirState = AirState_Fall;
    m_AirSpeed = 0;
    m_IsJumping = false;
    m_IsFalling = true;
    m_HeightInAir = 20;
    m_FallHeight = 0;
    m_pControllableComponent->VOnStartFalling();
}

// Claw tocca terra
void PhysicsComponent::Land()
{
    LeaveAir();
    m_IsFalling = false;
    m_IsJumping = false;
    m_RestX = 0;
    m_RestY = 0;
    if (m_HeightInAir > 2)
    {
        m_HeightInAir = 0;
        m_pControllableComponent->VOnLandOnGround(m_FallHeight);
    }
}

// Smette di saltare o cadere
void PhysicsComponent::LeaveAir()
{
    if (m_AirState != AirState_None)
    {
        m_AirState = AirState_None;
        RestoreGravityScale();
    }
}

static const int CLAW_SIDE = 16;
static const int CLAW_TOP = -52;
static const int CLAW_BOTTOM = 60;
static const int CLAW_PROBE_STEP = 10;
// Oltre questa distanza il movimento si fa a pezzi
static const int CLAW_MAX_STEP = 14;

static bool IsFloorType(int type)
{
    return type == CollisionType_Solid || type == CollisionType_Ground;
}

// C'e' un muro nella colonna x, all'altezza che Claw avrebbe stando in y?
bool PhysicsComponent::IsWallAt(int x, int y)
{
    for (int offset = CLAW_TOP; offset < CLAW_BOTTOM; offset += CLAW_PROBE_STEP)
    {
        if (m_pPhysics->VGetTileType(x, y + offset) == CollisionType_Solid)
        {
            return true;
        }
    }
    return m_pPhysics->VGetTileType(x, y + CLAW_BOTTOM) == CollisionType_Solid;
}

// Vero se sotto Claw c'e' un pavimento o la cima di una scala
bool PhysicsComponent::HasTileFloor(int x, int y)
{
    const int row = y + CLAW_BOTTOM + 1;
    for (int offset = -CLAW_SIDE; offset <= CLAW_SIDE; offset = offset == CLAW_SIDE ? offset + 1 : (std::min)(offset + CLAW_PROBE_STEP, CLAW_SIDE))
    {
        const int type = m_pPhysics->VGetTileType(x + offset, row);
        const int above = m_pPhysics->VGetTileType(x + offset, row - 1);
        if ((IsFloorType(type) && !IsFloorType(above)) || (type == CollisionType_Climb && above != CollisionType_Climb))
        {
            return true;
        }
    }
    return false;
}

// Spuntoni, melma e lava uccidono quando ci arriva il punto al centro, appena sotto i piedi
bool PhysicsComponent::DieOnDeathTile(int x, int y)
{
    // Chi esce da sotto il livello muore comunque, altrimenti cadrebbe per sempre
    const bool bOutOfLevel = y - CLAW_BOTTOM > m_pPhysics->VGetLevelBottom();
    if (m_AirState == AirState_Jump || m_pControllableComponent->IsDying() ||
        (!bOutOfLevel && m_pPhysics->VGetTileType(x, y + CLAW_BOTTOM + 1) != CollisionType_Death))
    {
        return false;
    }
    m_pPhysics->VSetPosition(m_pOwner->GetGUID(), Point(x, y));
    SetVelocity(Point(0, 0));
    m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), 0.0f);
    m_bDiedOnTile = true;
    HealthComponent* pHealth = m_pOwner->GetRawComponent<HealthComponent>(true);
    pHealth->AddHealth(-1 * (pHealth->GetHealth() + 1), DamageType_DeathTile, Point(0, 0), INVALID_ACTOR_ID);
    return true;
}

void PhysicsComponent::StepThroughTiles(int& x, int& y, int targetX, int targetY)
{
    // Un passo che finirebbe in un muro non si fa per niente. In caduta anche il pavimento conta come muro,
    // quindi nel fotogramma in cui atterra Claw non avanza
    if (targetX != x && !IsWallAt(targetX + (targetX > x ? CLAW_SIDE : -CLAW_SIDE), targetY))
    {
        x = targetX;
    }

    if (m_AirState == AirState_Jump)
    {
        const int row = targetY + CLAW_TOP - 1;
        for (int offset = -CLAW_SIDE; offset <= CLAW_SIDE; offset = offset == CLAW_SIDE ? offset + 1 : (std::min)(offset + CLAW_PROBE_STEP, CLAW_SIDE))
        {
            if (m_pPhysics->VGetTileType(x + offset, row) != CollisionType_Solid)
            {
                continue;
            }
            for (int free = row; free <= y + CLAW_TOP - 1; free++)
            {
                // Il posto libero si cerca sempre dal lato sinistro
                if (m_pPhysics->VGetTileType(x - CLAW_SIDE, free) != CollisionType_Solid)
                {
                    y = free - CLAW_TOP;
                    m_bHeadBlocked = true;
                    return;
                }
            }
        }
    }
    else if (m_AirState == AirState_Fall)
    {
        const int row = targetY + CLAW_BOTTOM + 1;
        for (int offset = -CLAW_SIDE; offset <= CLAW_SIDE; offset = offset == CLAW_SIDE ? offset + 1 : (std::min)(offset + CLAW_PROBE_STEP, CLAW_SIDE))
        {
            const int type = m_pPhysics->VGetTileType(x + offset, row);
            const bool bLadder = type == CollisionType_Climb;
            if (!IsFloorType(type) && !bLadder)
            {
                continue;
            }
            for (int free = bLadder ? row - 1 : row; free >= y + CLAW_BOTTOM; free--)
            {
                const int freeType = m_pPhysics->VGetTileType(x + offset, free);
                if (bLadder ? freeType != CollisionType_Climb : !IsFloorType(freeType))
                {
                    y = free - CLAW_BOTTOM;
                    m_bLanded = true;
                    return;
                }
            }
        }
    }
    y = targetY;
}

// Sposta Claw a piccoli passi, cosi' non attraversa muri e pavimenti
void PhysicsComponent::MoveThroughTiles(int& x, int& y, int targetX, int targetY)
{
    m_bLanded = false;
    m_bHeadBlocked = false;
    while (x != targetX || y != targetY)
    {
        const int oldX = x;
        const int oldY = y;
        StepThroughTiles(x, y,
            x + (std::min)((std::max)(targetX - x, -CLAW_MAX_STEP), CLAW_MAX_STEP),
            y + (std::min)((std::max)(targetY - y, -CLAW_MAX_STEP), CLAW_MAX_STEP));
        if (m_bLanded || m_bHeadBlocked || (x == oldX && y == oldY))
        {
            break;
        }
    }
}

static Point RoundPoint(const Point& point)
{
    return Point(floor(point.x + 0.5), floor(point.y + 0.5));
}

// I corpi fermi possono avere il centro spostato: per loro vale il punto dell'oggetto
static Point GetPlatformPosition(IGamePhysics* pPhysics, Actor* pPlatform)
{
    const bool bMoves = pPlatform->GetRawComponent<KinematicComponent>() || pPlatform->GetRawComponent<PathElevatorComponent>();
    return RoundPoint(bMoves ? pPhysics->VGetPosition(pPlatform->GetGUID()) : pPlatform->GetPositionComponent()->GetPosition());
}

// La piattaforma con quel numero, NULL se non c'e' piu'
static Actor* FindPlatform(uint32 actorId)
{
    for (Actor* pPlatform : Actor::GetPlatforms())
    {
        if (pPlatform->GetGUID() == actorId)
        {
            return pPlatform;
        }
    }
    return NULL;
}

// Claw tocca la piattaforma se i suoi 33 punti di larghezza passano sopra la riga
bool PhysicsComponent::IsOverPlatform(Actor* pPlatform, int x, int& standY)
{
    const uint32 id = pPlatform->GetGUID();
    if (pPlatform->IsSleeping() || !m_pPhysics->VIsActive(id))
    {
        return false;
    }
    const Point position = GetPlatformPosition(m_pPhysics.get(), pPlatform);
    standY = (int)position.y + pPlatform->GetPlatformTop() - 1 - CLAW_BOTTOM;
    return x + CLAW_SIDE >= position.x + pPlatform->GetPlatformLeft() && x - CLAW_SIDE <= position.x + pPlatform->GetPlatformRight();
}

// Avvisa la piattaforma quando Claw sale e quando scende
void PhysicsComponent::SetSupport(Actor* pPlatform)
{
    const uint32 newId = pPlatform ? pPlatform->GetGUID() : 0;
    if (newId == m_SupportId)
    {
        return;
    }
    b2Body* pBody = m_pPhysics->VGetActorBody(m_pOwner->GetGUID());
    if (Actor* pOld = FindPlatform(m_SupportId))
    {
        if (auto pElevator = pOld->GetRawComponent<KinematicComponent>()) { pElevator->RemoveCarriedBody(pBody); }
        if (auto pSpring = pOld->GetRawComponent<SpringBoardComponent>()) { pSpring->OnActorEndContact(m_pOwner.get()); }
    }
    m_SupportId = newId;
    if (pPlatform)
    {
        m_SupportPosition = GetPlatformPosition(m_pPhysics.get(), pPlatform);
        if (auto pElevator = pPlatform->GetRawComponent<KinematicComponent>()) { pElevator->AddCarriedBody(pBody); }
        if (auto pSpring = pPlatform->GetRawComponent<SpringBoardComponent>()) { pSpring->OnActorBeginContact(m_pOwner.get()); }
        if (auto pPeg = pPlatform->GetRawComponent<CrumblingPegAIComponent>()) { pPeg->OnContact(pBody); }
        if (auto pStone = pPlatform->GetRawComponent<SteppingGroundComponent>()) { pStone->OnActorContact(m_pOwner.get()); }
    }
}

// Controlla che Claw stia ancora sulla sua piattaforma, o se ne tocca un'altra alla stessa altezza
void PhysicsComponent::UpdateSupport()
{
    if (m_AirState == AirState_Jump || m_IsClimbing || m_pControllableComponent->VIsAttachedToRope() || m_pControllableComponent->IsDying())
    {
        SetSupport(NULL);
        return;
    }
    const Point position = RoundPoint(m_pPhysics->VGetPosition(m_pOwner->GetGUID()));
    int standY = 0;
    Actor* pCurrent = FindPlatform(m_SupportId);
    if (pCurrent && IsOverPlatform(pCurrent, (int)position.x, standY) && abs(standY - (int)position.y) <= 1)
    {
        return;
    }
    Actor* pFound = NULL;
    for (Actor* pPlatform : Actor::GetPlatforms())
    {
        if (m_AirState == AirState_None && IsOverPlatform(pPlatform, (int)position.x, standY) && standY == (int)position.y)
        {
            pFound = pPlatform;
            break;
        }
    }
    SetSupport(pFound);
}

// In caduta si ferma sulla prima riga che i piedi attraversano
void PhysicsComponent::LandOnPlatform(int x, int oldY, int& newY, uint32 msDiff)
{
    Actor* pFound = NULL;
    for (Actor* pPlatform : Actor::GetPlatforms())
    {
        int standY = 0;
        if (!IsOverPlatform(pPlatform, x, standY) || standY > newY)
        {
            continue;
        }
        // Una piattaforma che sale puo' avere gia' passato i piedi
        const double rise = -m_pPhysics->VGetVelocity(pPlatform->GetGUID()).y * METERS_TO_PIXELS * msDiff / 1000.0;
        if (oldY <= standY + (int)ceil((std::max)(0.0, rise)))
        {
            newY = standY;
            pFound = pPlatform;
        }
    }
    if (pFound)
    {
        m_bLanded = true;
        SetSupport(pFound);
    }
}

// Dopo il passo della fisica la piattaforma si e' mossa: Claw si sposta degli stessi punti
void PhysicsComponent::FollowSupport()
{
    Actor* pPlatform = FindPlatform(m_SupportId);
    if (!pPlatform)
    {
        return;
    }
    const uint32 actorId = m_pOwner->GetGUID();
    const Point platform = GetPlatformPosition(m_pPhysics.get(), pPlatform);
    const int moveX = (int)(platform.x - m_SupportPosition.x);
    const int moveY = (int)(platform.y - m_SupportPosition.y);
    m_SupportPosition = platform;
    if ((moveX == 0 && moveY == 0) || abs(moveX) > 32 || abs(moveY) > 32)
    {
        return;
    }
    const Point position = RoundPoint(m_pPhysics->VGetPosition(actorId));
    int x = (int)position.x;
    int y = (int)position.y;
    if (moveX != 0 && !IsWallAt(x + moveX + (moveX > 0 ? CLAW_SIDE : -CLAW_SIDE), y))
    {
        x += moveX;
    }
    if (moveY < 0)
    {
        y += moveY;
    }
    for (int i = 0; i < moveY && !HasTileFloor(x, y); i++)
    {
        y++;
    }
    m_pPhysics->VSetPosition(actorId, Point(x, y));
}

// Fermo a terra mentre attacca, si abbassa o viene colpito
void PhysicsComponent::HoldOnTiles(uint32 msDiff)
{
    const uint32 actorId = m_pOwner->GetGUID();
    const Point position = m_pPhysics->VGetPosition(actorId);
    const int x = (int)floor(position.x + 0.5);
    const int y = (int)floor(position.y + 0.5);
    m_bOnTileFloor = HasTileFloor(x, y);
    if ((!m_bOnTileFloor && m_SupportId == 0) || msDiff == 0 || m_pMovingPlatformContact)
    {
        return;
    }
    const double toSpeed = 1000.0 / msDiff / METERS_TO_PIXELS;
    Point velocity = GetVelocity();
    int newX = x;
    int newY = y;
    MoveThroughTiles(newX, newY, (int)floor(position.x + velocity.x / toSpeed + 0.5), y);
    m_bFollowsTiles = true;
    m_pPhysics->VSetGravityScale(actorId, 0.0f);
    SetVelocity(Point(fabs(velocity.x) > DBL_EPSILON ? (newX - position.x) * toSpeed : 0.0, (y - position.y) * toSpeed));
}

void PhysicsComponent::MoveClaw(uint32 msDiff)
{
    const uint32 actorId = m_pOwner->GetGUID();
    const double seconds = msDiff / 1000.0;
    if (msDiff == 0)
    {
        return;
    }
    if (m_pControllableComponent->VIsAttachedToRope())
    {
        m_AirState = AirState_None;
        m_pPhysics->VSetGravityScale(actorId, 0.0f);
        return;
    }

    const Point position = m_pPhysics->VGetPosition(actorId);
    const double y = position.y;
    int tileX = (int)floor(position.x + 0.5);
    int tileY = (int)floor(position.y + 0.5);
    m_bFollowsTiles = true;
    m_bOnTileFloor = m_AirState != AirState_Jump && HasTileFloor(tileX, tileY);
    // Oggetti su cui si puo' stare: in caduta contano solo se lo hanno davvero fermato
    const bool bOnActor = m_SupportId != 0 || m_bOnEdge || m_bOnActorFloor || !m_OverlappingKinematicBodiesList.empty();
    const bool bGround = m_AirState == AirState_Fall
        ? m_bLanded || (bOnActor && (m_bOnEdge || y < m_ExpectedY - 1.0) && m_SupportId == 0)
        : m_AirState == AirState_None && (m_bOnTileFloor || bOnActor);

    // In che stato si trova
    if (m_AirState == AirState_Jump)
    {
        // Ha battuto la testa, oppure e' arrivato in cima: solo nel primo caso cambia animazione
        m_bHitCeiling = m_bHeadBlocked || y > m_ExpectedY + 1.0;
        if (m_bHitCeiling || y <= m_JumpTargetY + 0.5)
        {
            StartFall();
        }
    }
    else if (m_AirState == AirState_Fall && bGround)
    {
        Land();
    }
    if (m_BounceHeight > 0)
    {
        StartJump(m_BounceHeight, 0);
        m_BounceHeight = 0;
    }
    else if (m_AirState == AirState_None)
    {
        if (m_bLeaveLadder || (m_bJumpPressed && bGround) || (m_bJumpPressed && g_pApp->GetGameCheats()->clawInfiniteJump))
        {
            StartJump(CLAW_MIN_JUMP, CLAW_JUMP_HOLD_MS);
        }
        else if (!bGround)
        {
            m_bHitCeiling = true;
            StartFall();
        }
    }
    m_bLeaveLadder = false;

    bool bCatnip = false;
    if (auto pPowerupComp = MakeStrongPtr(m_pOwner->GetComponent<PowerupComponent>()))
    {
        bCatnip = pPowerupComp->HasPowerup(PowerupType_Catnip);
    }

    // Destra e sinistra. La corsa arriva dopo un secondo e mezzo di passo nella stessa direzione,
    // contando solo il tempo a terra; in aria si va sempre al passo
    double speedX = 0;
    const bool bMoving = fabs(m_CurrentSpeed.x) > DBL_EPSILON;
    if (bMoving)
    {
        const Direction direction = m_CurrentSpeed.x < 0 ? Direction_Left : Direction_Right;
        if (direction != m_RunSpeedDirection)
        {
            m_RunSpeedDirection = direction;
            m_RunningSpeedTimerMs = 0;
        }
        else if (m_AirState == AirState_None)
        {
            m_RunningSpeedTimerMs += msDiff;
        }
        speedX = CLAW_AIR_SPEED;
        if (m_AirState == AirState_None)
        {
            speedX = bCatnip ? CLAW_CATNIP_SPEED : (IsRunSpeed() ? CLAW_RUN_SPEED : CLAW_WALK_SPEED);
        }
        if (m_pControllableComponent->IsCarrying())
        {
            // Con un peso in braccio va molto piu' piano, e a ogni passo si ferma un momento
            speedX = m_pControllableComponent->IsCarryStepPaused() ? 0.0 : CLAW_CARRY_SPEED;
            m_RunningSpeedTimerMs = 0;
        }
        if (direction == Direction_Left)
        {
            speedX = -speedX;
        }
    }
    else if (m_AirState == AirState_None)
    {
        m_RunningSpeedTimerMs = 0;
        m_RestX = 0;
    }
    // Nastri trasportatori
    speedX += m_ExternalConveyorBeltSpeed.x * METERS_TO_PIXELS;
    m_ExternalConveyorBeltSpeed.Set(0.0, 0.0);

    Point velocity = GetVelocity();
    velocity.x = RoundToWholePixels(speedX * seconds, m_RestX) / seconds / METERS_TO_PIXELS;

    if (m_AirState == AirState_None)
    {
        if (m_pMovingPlatformContact)
        {
            // Da fermo lo porta l'attrito, in movimento si somma la velocita' della pedana
            m_pMovingPlatformContact->SetFriction(bMoving ? 0.0f : 100.0f);
            if (bMoving)
            {
                velocity.x += m_ExternalSourceSpeed.x;
            }
        }
        // Fermo con un piede sull'orlo: lo regge UpdateEdgeSupport
        const bool bHeld = m_bOnEdge && velocity.y >= 0;
        m_pPhysics->VSetGravityScale(actorId, bHeld ? 0.0f : m_GravityScale);

        const bool bOnTiles = (m_bOnTileFloor || m_SupportId != 0) && !m_pMovingPlatformContact;
        const int startX = tileX;
        const int groundY = tileY;
        const int wantedX = (int)floor(position.x + velocity.x * METERS_TO_PIXELS * seconds + 0.5);
        MoveThroughTiles(tileX, tileY, wantedX, groundY);
        if (bOnTiles)
        {
            m_pPhysics->VSetGravityScale(actorId, 0.0f);
            velocity.x = (tileX - position.x) / seconds / METERS_TO_PIXELS;
            // Scarti minuscoli non sono movimento: Claw deve risultare fermo
            velocity.y = fabs(groundY - position.y) < 0.05 ? 0.0 : (groundY - position.y) / seconds / METERS_TO_PIXELS;
            if (!bMoving && tileX == startX)
            {
                velocity.x = 0;
            }
        }
        else if (tileX != wantedX)
        {
            velocity.x = 0;
        }
        SetVelocity(velocity);
        return;
    }

    if (m_AirState == AirState_Jump)
    {
        if (m_bJumpHeld && m_JumpHoldMs > 0)
        {
            // Finche' il tasto e' premuto la cima si allontana
            m_JumpHoldMs = (std::max)(0, m_JumpHoldMs - (int)msDiff);
            const double perMs = bCatnip || g_pApp->GetGameCheats()->clawSuperJump ? 0.78 : (IsRunSpeed() ? 0.68 : 0.58);
            const double target = m_JumpStartY - (int)((CLAW_JUMP_HOLD_MS - m_JumpHoldMs) * perMs + 0.999);
            m_JumpTargetY = (std::min)(m_JumpTargetY, target);
            m_AirSpeed = -sqrt(2.0 * CLAW_GRAVITY * (std::max)(0.0, m_AirY - m_JumpTargetY));
        }
        else
        {
            m_JumpHoldMs = 0;
        }
    }

    const double distance = (std::min)(32.0, (std::max)(-32.0, (m_AirSpeed + CLAW_GRAVITY * seconds / 2.0) * seconds));
    m_AirY += distance;
    m_AirSpeed = (std::min)(1000.0, m_AirSpeed + CLAW_GRAVITY * seconds);
    double newY = y + RoundToWholePixels(distance, m_RestY);
    const int oldTileY = tileY;
    if (m_AirState == AirState_Jump && (m_AirSpeed >= 0 || newY < m_JumpTargetY))
    {
        newY = m_JumpTargetY;
    }
    MoveThroughTiles(tileX, tileY, (int)floor(position.x + velocity.x * METERS_TO_PIXELS * seconds + 0.5), (int)floor(newY + 0.5));
    if (m_AirState == AirState_Fall)
    {
        LandOnPlatform(tileX, oldTileY, tileY, msDiff);
        if (!m_bLanded && DieOnDeathTile(tileX, (int)floor(newY + 0.5)))
        {
            return;
        }
    }
    velocity.x = (tileX - position.x) / seconds / METERS_TO_PIXELS;
    newY = tileY;
    m_ExpectedY = newY;
    velocity.y = (newY - y) / seconds / METERS_TO_PIXELS;
    m_pPhysics->VSetGravityScale(actorId, 0.0f);
    SetVelocity(velocity);
    if (m_AirState == AirState_Jump && !m_bHeadBlocked && newY <= m_JumpTargetY)
    {
        StartFall();
    }
    else if (m_AirState == AirState_Fall && m_bLanded && !bMoving)
    {
        // Da fermo si vede in piedi subito; se cammina, il passo comincia dal prossimo fotogramma
        m_FallHeight += newY - y;
        Land();
        m_pPhysics->VSetGravityScale(actorId, 0.0f);
    }
}

// Claw resta in piedi finche' un punto qualunque entro 16 dal centro tocca terra.
// Il suo corpo ha il fondo tondo: appena il centro passa l'orlo scivolerebbe giu',
// quindi lo si tiene fermo all'altezza del terreno.
void PhysicsComponent::UpdateEdgeSupport()
{
    const int HALF_WIDTH = 16;

    const bool bWasOnEdge = m_bOnEdge;
    const Point position = m_pPhysics->VGetPosition(m_pOwner->GetGUID());
    const double feetOffset = GetBodySize().y / 2 + 10;
    const double feetY = position.y + feetOffset;
    const double lastFeetY = m_LastFeetY;
    m_LastFeetY = feetY;
    m_bOnEdge = false;
    m_bOnActorFloor = false;

    if (GetVelocity().y > -1.0 && !m_IsClimbing && !m_bIsForcedUp && !m_pMovingPlatformContact &&
        m_OverlappingKinematicBodiesList.empty() && m_SupportId == 0 && !m_pControllableComponent->VIsAttachedToRope() &&
        m_pControllableComponent->InPhysicsCapableState())
    {
        // Solo un piano che i piedi hanno appena attraversato dall'alto
        const double fromY = std::min(lastFeetY, feetY) - 1.5;
        const double toY = feetY + 1.5;
        double floorY = 0.0;
        if (!m_pPhysics->VFindFloor(position.x, fromY, toY, floorY))
        {
            for (int offset = HALF_WIDTH; offset > 0 && !m_bOnEdge; offset -= 4)
            {
                m_bOnEdge = m_pPhysics->VFindFloor(position.x - offset, fromY, toY, floorY) ||
                            m_pPhysics->VFindFloor(position.x + offset, fromY, toY, floorY);
            }
        }
        else
        {
            m_bOnActorFloor = true;
        }
        if (m_bOnEdge)
        {
            if (floorY < feetY)
            {
                m_pPhysics->VSetPosition(m_pOwner->GetGUID(), Point(position.x, floorY - feetOffset));
                m_LastFeetY = floorY;
            }
            SetVelocity(Point(GetVelocity().x, 0));
            m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), 0.0f);
            if (!bWasOnEdge && m_NumFootContacts == 0)
            {
                if (m_HeightInAir > 2)
                {
                    m_pControllableComponent->VOnLandOnGround(m_FallHeight);
                }
                m_HeightInAir = 0;
                m_FallHeight = 0;
                m_IsFalling = false;
                m_IsJumping = false;
            }
        }
    }

    if (bWasOnEdge && !m_bOnEdge)
    {
        m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), m_GravityScale);
    }
}

void PhysicsComponent::VUpdate(uint32 msDiff)
{
    // TODO: andrebbe spostato nell'aggiornamento di ClawControllerComponent
    if (!m_pControllableComponent)
    {
        return;
    }

    assert(m_NumFootContacts >= 0);
    m_bFollowsTiles = false;
    m_bOnTileFloor = false;
    UpdateSupport();
    if (m_AirState != AirState_Jump)
    {
        UpdateEdgeSupport();
    }
    //assert(m_IsJumping && m_IsFalling && "Cannot be jumping and falling at the same time");

    if (m_bDiedOnTile && m_pControllableComponent->IsDying())
    {
        // Resta fermo dov'e' morto
        SetVelocity(Point(0, 0));
        m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), 0.0f);
        m_CurrentSpeed.Set(0, 0);
        m_ClimbingSpeed.Set(0, 0);
        LeaveAir();
        return;
    }
    m_bDiedOnTile = false;
    if (!m_IsClimbing)
    {
        const Point place = m_pPhysics->VGetPosition(m_pOwner->GetGUID());
        if (DieOnDeathTile((int)floor(place.x + 0.5), (int)floor(place.y + 0.5)))
        {
            return;
        }
    }

    const bool bCarrying = m_pControllableComponent->IsCarrying();
    if (bCarrying)
    {
        // Con un peso in braccio salto, su e giu' non fanno niente
        m_CurrentSpeed.y = 0;
        m_ClimbingSpeed.Set(0, 0);
    }

    const bool bJumpHeld = m_CurrentSpeed.y < 0;
    m_bJumpPressed = bJumpHeld && !m_bJumpHeld;
    m_bJumpHeld = bJumpHeld;

    // Direzione o salto premuti proprio adesso
    const int wantedSide = m_CurrentSpeed.x > DBL_EPSILON ? 1 : (m_CurrentSpeed.x < -DBL_EPSILON ? -1 : 0);
    const bool bNewSide = wantedSide != 0 && wantedSide != m_LastWantedSide;
    m_LastWantedSide = wantedSide;
    // Giu' vale dal fotogramma dopo, lasciarlo vale subito
    m_bDownHeldBefore = m_bDownHeld;
    m_bDownHeld = m_ClimbingSpeed.y > DBL_EPSILON;
    m_pControllableComponent->InterruptAttack(bNewSide || m_bJumpPressed, m_bDownHeld && m_bDownHeldBefore);

    /*LOG("Jumping: " + ToStr((m_IsJumping)) + ", Falling: " + ToStr(m_IsFalling) + ", JumpHeight: " + ToStr(m_HeightInAir) + ", NumFootContacts: " + ToStr(m_NumFootContacts));
    LOG("Movement: " + m_CurrentSpeed.ToString());
    LOG(ToStr(m_OverlappingLaddersList.size()));
    LOG("Vel X: " + ToStr(GetVelocity().x) + ", Vel Y: " + ToStr(GetVelocity().y));
    LOG(ToStr(m_OverlappingKinematicBodiesList.size()));
    
    LOG("CLIMBING Y: " + ToStr(m_ClimbingSpeed.y));*/
    
    //LOG("ROPE_1: " + ToStr(m_pControllableComponent->VIsAttachedToRope()));


    if (!m_pControllableComponent->CanMove() && m_pControllableComponent->IsActorFrozen())
    {
        m_pControllableComponent->AddFrozenTime(msDiff);
    }
    else
    {
        m_pControllableComponent->SetFrozenTime(0);
    }

    m_DoNothingTimeout -= msDiff;
    if (m_DoNothingTimeout > 0)
    {
        LeaveAir();
        SetVelocity(Point(0, 0));
        m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), 0.0f);
        m_CurrentSpeed.Set(0, 0);
        m_bFollowsTiles = true;
        return;
    }

    if (m_pControllableComponent->VIsAttachedToRope())
    {
        m_CurrentSpeed.SetX(0);
        if (m_ClimbingSpeed.y > 0)
        {
            m_ClimbingSpeed.y = 0;
        }
    }

    if (!m_IsJumping)
    {
        m_MaxJumpHeight = m_pControllableComponent->GetMaxJumpHeight();
        if (g_pApp->GetGameCheats()->clawSuperJump)
        {
            m_MaxJumpHeight = (int)g_pApp->GetGlobalOptions()->powerupMaxJumpHeight;
        }
    }

    if (m_bIsForcedUp)
    {
        if (m_IsFalling || m_pControllableComponent->VIsAttachedToRope() || m_pControllableComponent->IsClimbing())
        {
            m_bIsForcedUp = false;
            m_ForcedUpHeight = 0;
            m_MaxJumpHeight = (int)g_pApp->GetGlobalOptions()->maxJumpHeight;
        }
        else
        {
            m_MaxJumpHeight = m_ForcedUpHeight;
            m_CurrentSpeed.y = -10;
        }
    }


    if (m_OverlappingKinematicBodiesList.empty())
    {
        m_ExternalSourceSpeed.Set(0, 0);
    }

    if (m_pControllableComponent && !m_pControllableComponent->InPhysicsCapableState())
    {
        LeaveAir();
        SetVelocity(Point(m_pControllableComponent->GetKnockbackSpeed(), 0));
        HoldOnTiles(msDiff);
        m_CurrentSpeed = Point(0, 0);
        m_ClimbingSpeed = Point(0, 0);
        m_IsClimbing = false;
        // Se viene ferito mentre e' abbassato, Claw si rialza. TODO: trovare un modo migliore
        m_pPhysics->VScaleActor(m_pOwner->GetGUID(), 2.0);

        m_pControllableComponent->SetDuckingTime(0);
        m_pControllableComponent->SetLookingUpTime(0);

        return;
    }

    if (m_IsClimbing)
    {
        m_AirState = AirState_None;
        m_HeightInAir = 0;
    }

    if (m_pControllableComponent && m_pControllableComponent->CanMove() 
        && (m_pControllableComponent->IsDucking() && fabs(m_ClimbingSpeed.y) < DBL_EPSILON)
        && IsOnGround())
    {
        m_pControllableComponent->OnStand();
        // TODO: qui il codice e' molto arrangiato
        m_pPhysics->VScaleActor(m_pOwner->GetGUID(), 2.0);
    }

    if (m_SupportId == 0 && !m_bOnEdge && !m_bOnActorFloor && !m_pMovingPlatformContact && m_OverlappingKinematicBodiesList.empty())
    {
        const Point position = m_pPhysics->VGetPosition(m_pOwner->GetGUID());
        if (!HasTileFloor((int)floor(position.x + 0.5), (int)floor(position.y + 0.5)))
        {
            m_pControllableComponent->LoseGround();
        }
    }

    if (m_pControllableComponent && 
        (!m_pControllableComponent->CanMove() || 
        (m_pControllableComponent->IsDucking() && m_ClimbingSpeed.y > DBL_EPSILON)))
    {
        if (fabs(m_CurrentSpeed.x) > DBL_EPSILON)
        {
            Direction direction = m_CurrentSpeed.x < 0 ? Direction_Left : Direction_Right;
            //m_pControllableComponent->VOnDirectionChange(m_Direction);

            SetDirection(direction);
        }

        LeaveAir();
        //LOG("RETURN 1");
        Point currSpeed = GetVelocity();
        SetVelocity(Point(0, currSpeed.y));
        HoldOnTiles(msDiff);
        if (m_pMovingPlatformContact)
        {
            m_pMovingPlatformContact->SetFriction(100.0f);
        }

        if (m_ClimbingSpeed.y > DBL_EPSILON)
        {
            m_pControllableComponent->AddDuckingTime(msDiff);
            m_pControllableComponent->SetLookingUpTime(0);
        }
        else if (m_ClimbingSpeed.y < (-1.0 * DBL_EPSILON))
        {
            m_pControllableComponent->AddLookingUpTime(msDiff);
            m_pControllableComponent->SetDuckingTime(0);
        }
        else
        {
            m_pControllableComponent->SetLookingUpTime(0);
            m_pControllableComponent->SetDuckingTime(0);
        }

        m_CurrentSpeed = Point(0, 0);
        m_ClimbingSpeed = Point(0, 0);

        return;
    }

    // Chi riesce a riscrivere questa funzione in modo chiaro, senza questo groviglio di stati,
    // si merita 100 dollari (parola dell'autore di OpenClaw)

    //LOG("Climbing: " + ToStr(m_IsClimbing));
    if (m_IsClimbing)
    {
        // TODO: dalla cima della scala non si dovrebbe poter salire ancora
        /*if (m_ClimbingSpeed.y < (-1.0 * DBL_EPSILON) && m_pTopLadderContact && m_OverlappingLaddersList.size() > 0)
        {
            LOG(".");
            m_ClimbingSpeed.Set(0, 0);
            m_CurrentSpeed.Set(0, 0);
            m_IgnoreJump = false;
            m_IsClimbing = false;
            m_IsJumping = false;
            m_IsFalling = false;
            m_HeightInAir = 0;
            m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), m_GravityScale);
            //m_pControllableComponent->VOnStopMoving();
            m_pPhysics->VSetLinearSpeedEx(m_pOwner->GetGUID(), Point(0,0));
            return;
        }*/

        if (fabs(m_ClimbingSpeed.y) > DBL_EPSILON)
        {
            m_CurrentSpeed = Point(0, 0);
            m_IgnoreJump = true;
        }
        else
        {
            m_IgnoreJump = false;
        }

        //LOG("IgnoreJump: " + ToStr(m_IgnoreJump));
        //if (m_IgnoreJump && m_CanJump)
        if (!m_IgnoreJump && (fabs(m_CurrentSpeed.y) > DBL_EPSILON) &&
            fabs(m_ClimbingSpeed.y) < DBL_EPSILON)
        {
            //LOG("GOTO");
            //LOG("1");
            m_pControllableComponent->VOnStartJumping();
            m_IgnoreJump = false;
            m_bLeaveLadder = true;
            m_IsClimbing = false;
            m_IsJumping = true;
            m_IsFalling = false;
            m_HeightInAir = 0;
            m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), m_GravityScale);
            goto set_velocity;
        }
        else if (!m_IgnoreJump && (fabs(m_CurrentSpeed.y) > DBL_EPSILON))
        {
            //LOG(".");
            //LOG("2");
            m_bLeaveLadder = true;
            m_IsClimbing = false;
            m_IsJumping = true;
            m_IsFalling = false;
            m_HeightInAir = 0;
            m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), m_GravityScale);
        }
        if (m_OverlappingLaddersList.empty())
        {
            m_IsClimbing = false;
            m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), m_GravityScale);
        }
        else
        {
            //LOG("ClimbingSpeed: " + ToStr(m_ClimbingSpeed.y));
            m_pPhysics->VSetLinearSpeedEx(m_pOwner->GetGUID(), Point(0, m_ClimbingSpeed.y));
            if (m_pControllableComponent && fabs(m_ClimbingSpeed.y) < DBL_EPSILON)
            {
                m_pControllableComponent->VOnStopClimbing();
            }
            else
            {
                // In cima alla scala si passa attraverso il pezzetto di pavimento finto
                if (m_pTopLadderContact != NULL)
                {
                    m_pTopLadderContact->SetEnabled(false);
                }

                bool bIsOnTopLadder = CheckOverlap(FixtureType_TopLadderGround);
                bool bIsClimbingUp = m_ClimbingSpeed.y < (-1.0 * DBL_EPSILON);
                m_pControllableComponent->VOnClimb(bIsClimbingUp, bIsOnTopLadder);
            }
            m_ClimbingSpeed = Point(0, 0);

            m_pControllableComponent->SetDuckingTime(0);
            m_pControllableComponent->SetLookingUpTime(0);

            return;
        }
    }
    
    if (m_pControllableComponent)
    {
        if (!m_IsClimbing && !IsInAir() && m_ClimbingSpeed.y > DBL_EPSILON && m_bDownHeldBefore &&
            (GetVelocity().y < 0.1 || IsOnGround()))
        {
            m_pControllableComponent->OnDuck();
            // TODO: qui il codice e' molto arrangiato
            m_pPhysics->VScaleActor(m_pOwner->GetGUID(), 0.5);

            if (fabs(m_CurrentSpeed.x) > DBL_EPSILON)
            {
                Direction direction = m_CurrentSpeed.x < 0 ? Direction_Left : Direction_Right;
                //m_pControllableComponent->VOnDirectionChange(m_Direction);

                SetDirection(direction);
            }

            SetVelocity(Point(0, 0));
            m_CurrentSpeed = Point(0, 0);
            m_ClimbingSpeed = Point(0, 0);
            return;
        }
        else if (m_pControllableComponent->IsDucking())
        {
            m_pControllableComponent->OnStand();
        }

        if (!m_pControllableComponent->IsDucking())
        {
            // TODO: qui il codice e' molto arrangiato
            m_pPhysics->VScaleActor(m_pOwner->GetGUID(), 2.0);
        }
    }

    if (!m_IsClimbing && !IsInAir() && m_ClimbingSpeed.y > 0)
    {
        
    }

    /*if (m_OverlappingLaddersList.size() > 1)
        LOG(ToStr(m_OverlappingLaddersList.size()));*/
    // Solo per chi e' comandato dal giocatore
    if (m_CanJump)
    {
        //LOG("Pre CurrentSpeed: " + m_CurrentSpeed.ToString());

        //LOG(ToStr(GetVelocity().y));
        // Un solo salto per ogni volta che si preme spazio
        if (m_IsClimbing)
        {
        
        }
        // "20" ignora il terreno irregolare, senza saltellare di continuo tra caduta e salto
        else if (m_HeightInAir > 20 && fabs(GetVelocity().y) < FLT_EPSILON && !m_pControllableComponent->VIsAttachedToRope())
        {
            m_IgnoreJump = true;
            m_CurrentSpeed.y = 0;
        }
        else if (fabs(m_CurrentSpeed.y) < DBL_EPSILON && (GetVelocity().y < FLT_EPSILON) && IsInAir())
        {
            m_IgnoreJump = true;
            m_CurrentSpeed.y = 0;
        }
        else if (m_IgnoreJump && 
                (fabs(m_CurrentSpeed.y) < DBL_EPSILON) && 
                (IsOnGround() || m_pControllableComponent->VIsAttachedToRope()))
        {
            m_IgnoreJump = false;
        }
        else if (m_IgnoreJump)
        {
            m_CurrentSpeed.y = 0;
        }
        else if (m_IsFalling && !IsOnGround())
        {
            m_IgnoreJump = true;
            m_CurrentSpeed.y = 0;
        }
        if (!g_pApp->GetGameCheats()->clawInfiniteJump && (m_HeightInAir > m_MaxJumpHeight))
        {
            m_IgnoreJump = true;
            m_CurrentSpeed.y = 0;
        }

        //LOG("Post CurrentSpeed: " + m_CurrentSpeed.ToString());

set_velocity:

        //=====================================================================
        // Qui si decide la velocita'
        //=====================================================================
        MoveClaw(msDiff);
        Point velocity = GetVelocity();

        /*if (true && applyForce)
        {
            if (m_CurrentSpeed.y > -2)
            {
                ApplyForce(m_pPhysics->GetGravity());
            }
            //ApplyForce(m_pPhysics->GetGravity());
        }*/
        /*else
        {
            static uint32 timeSinceLastUpdate = 0;
            const uint32 updateInterval = 1000 / 120;

            timeSinceLastUpdate += msDiff;
            if (timeSinceLastUpdate >= updateInterval)
            {
                ApplyForce(m_pPhysics->GetGravity());

                timeSinceLastUpdate = 0;
            }
        }*/

        //=====================================================================

        if (m_IsJumping || m_IsFalling)
        {
            m_IsRunning = false;
            m_IsStopped = false;
        }
        
        bool wasRunning = m_IsRunning;
        bool wasStopped = m_IsStopped;
        Direction prevDirection = m_Direction;
        Direction currDirection = m_Direction;

        velocity = GetVelocity();
        // Contro un muro non avanza ma continua a camminare
        const double wantedSpeed = fabs(m_CurrentSpeed.x) > DBL_EPSILON && m_bFollowsTiles ? m_CurrentSpeed.x : velocity.x;
        if (fabs(wantedSpeed) > DBL_EPSILON)
        {
            // Lo girano solo i tasti: una spinta presa da un colpo no
            if (fabs(m_CurrentSpeed.x) > DBL_EPSILON)
            {
                currDirection = m_CurrentSpeed.x < 0 ? Direction_Left : Direction_Right;
            }
            if (!IsInAir() && IsOnGround())
            {
                m_IsRunning = true;
                m_IsStopped = false;
            }
        }
        else
        {
            if (!IsInAir() && IsOnGround())
            {
                m_IsStopped = true;
                m_IsRunning = false;
            }
        }
         
        //LOG("Running: " + ToStr(m_IsRunning) + ", Stopped: " + ToStr(m_IsStopped));
        if (m_pControllableComponent)
        {
            if (prevDirection != currDirection)
            {
                SetDirection(currDirection);
            }
            if (m_IsRunning && IsOnGround()) // TODO: non controllarlo ogni volta. Con il cambio di stato pero' non funzionava
            {
                m_pControllableComponent->VOnRun();
            }
            else if (m_IsStopped && (((fabs(GetVelocity().y) < STANDING_MAX_SPEED_Y) && (fabs(GetVelocity().x) < DBL_EPSILON)) || !m_OverlappingKinematicBodiesList.empty()) && IsOnGround())
            {
                m_pControllableComponent->VOnStopMoving();
            }

            //LOG(ToStr(m_pPhysics->VGetVelocity(m_pOwner->GetGUID()).x) + " - " + ToStr(m_pPhysics->VGetVelocity(m_pOwner->GetGUID()).y));
        }
        
    }

    /*if (m_HasConstantSpeed)
    {
        m_pPhysics->VSetLinearSpeed(m_pOwner->GetGUID(), m_ConstantSpeed);
    }*/

    if (m_ClimbingSpeed.y < (-1.0 * DBL_EPSILON))
    {
        m_pControllableComponent->AddLookingUpTime(msDiff);
    }
    else
    {
        m_pControllableComponent->SetLookingUpTime(0);
        m_pControllableComponent->SetDuckingTime(0);
    }

    if (m_pControllableComponent->VIsAttachedToRope())
    {
        if (!m_IgnoreJump && m_CurrentSpeed.y <= (-1.0 * DBL_EPSILON))
        {
            m_pControllableComponent->VDetachFromRope();
            StartJump(CLAW_MIN_JUMP, CLAW_JUMP_HOLD_MS);
        }

        if (m_CurrentSpeed.y >= (-1.0 * DBL_EPSILON))
        {
            SetVelocity(Point(0, 0));
            m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), 0.0f);
        }

        //LOG("CurrentSpeed: " + m_CurrentSpeed.ToString());
    }

    //LOG("ROPE_2: " + ToStr(m_pControllableComponent->VIsAttachedToRope()));

    m_CurrentSpeed.Set(0, 0);
    m_ClimbingSpeed = Point(0, 0);
}

// Eventi
void PhysicsComponent::OnBeginFootContact()
{
    if (m_AirState != AirState_None)
    {
        // In aria l'atterraggio lo decide MoveClaw
        m_NumFootContacts++;
        return;
    }
    if (m_NumFootContacts == 0)
    {
        if (m_pControllableComponent && (m_HeightInAir > 2 /*|| !m_OverlappingKinematicBodiesList.empty()*/))
        {
            m_pControllableComponent->VOnLandOnGround(m_FallHeight);
        }
    }

    m_NumFootContacts++; 
    //LOG(ToStr(m_HeightInAir));
    if (!m_bIsForcedUp)
    {
        m_HeightInAir = 0;
    }
}

void PhysicsComponent::OnEndFootContact()
{ 
    m_NumFootContacts--; 
}

// Testata contro il soffitto: smette di salire
void PhysicsComponent::OnCeilingHitSolid()
{
    if (m_AirState != AirState_None)
    {
        return;
    }
    m_IgnoreJump = true;
    m_CurrentSpeed.y = 0;
    Point vel = GetVelocity();
    if (vel.y < 0)
    {
        SetVelocity(Point(vel.x, 0));
    }
}

void PhysicsComponent::OnStartFalling()
{ 
    if (m_DoNothingTimeout > 0 || (m_pControllableComponent && m_pControllableComponent->VIsAttachedToRope()))
    {
        return;
    }

    if (m_IsClimbing)
    {
        return;
    }

    if (m_pControllableComponent && !m_pControllableComponent->InPhysicsCapableState())
    {
        return;
    }

    //LOG("FALL");
    m_IsFalling = true;
    if (m_pControllableComponent)
    {
        m_pControllableComponent->VOnStartFalling();
    }
}

void PhysicsComponent::OnStartJumping()
{  
    if (m_DoNothingTimeout > 0)
    {
        return;
    }

    if (m_IsClimbing)
    {
        return;
    }

    if (m_pControllableComponent && !m_pControllableComponent->InPhysicsCapableState())
    {
        return;
    }

    //LOG("JUMP");
    m_IsJumping = true;
    if (m_pControllableComponent)
    {
        m_pControllableComponent->VOnStartJumping();
    }
}

// TODO: gli eventi di caduta e salto partono solo quando succede davvero.
// Ignora anche i dislivelli invisibili tra le caselle (2 punti, forse troppi)
void PhysicsComponent::SetFalling(bool falling)
{
    if (m_DoNothingTimeout > 0 || (m_pControllableComponent && m_pControllableComponent->VIsAttachedToRope()))
    {
        return;
    }

    if (falling)
    {
        if (m_HeightInAir < 5 && (GetVelocity().y < 5))
        {
            return;
        }
        else
        {
            //LOG(ToStr(m_HeightInAir) + " - " + ToStr(GetVelocity().y));
            m_IsFalling = true;
        }
    }
    else
    {
        m_IsFalling = false;
    }
}

void PhysicsComponent::SetJumping(bool jumping)
{
    if (m_DoNothingTimeout > 0 || (m_pControllableComponent && m_pControllableComponent->VIsAttachedToRope() && !m_IgnoreJump))
    {
        return;
    }

    if (jumping)
    {
        if (m_HeightInAir < 2)
        {
            //LOG(ToStr(m_HeightInAir));
            //LOG("RETURNING");
            return;
        }
        else
        {
            m_IsJumping = true;
        }
    }
    else
    {
        m_IsJumping = false;
    }
}

bool PhysicsComponent::AttachToLadder()
{
    if (!m_CanClimb)
    {
        return false;
    }

    if (!m_pControllableComponent->InPhysicsCapableState())
    {
        return false;
    }

    // Puo' attaccarsi alla scala, ma bisogna vedere se e' a terra e se quel terreno
    // non e' il pezzetto finto in cima alla scala
    if (m_ClimbingSpeed.y > DBL_EPSILON)
    {
        if (m_pTopLadderContact == NULL && m_NumFootContacts > 0)
        {
            return false;
        }
    }

    shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
    assert(pPositionComponent);

    Point actorPosition = pPositionComponent->GetPosition();
    for (const b2Fixture* pLadderFixture : m_OverlappingLaddersList)
    {
        // La scala e' un rettangolo, quindi basta il suo riquadro per la posizione esatta
        b2AABB aabb = pLadderFixture->GetAABB(0);

        b2Vec2 b2bottomRight = MetersToPixels(aabb.upperBound);
        Point bottomright = b2Vec2ToPoint(b2bottomRight);

        b2Vec2 b2topLeft = MetersToPixels(aabb.lowerBound);
        Point topleft = b2Vec2ToPoint(b2topLeft);

        b2Vec2 b2center = MetersToPixels(aabb.GetCenter());
        Point center = b2Vec2ToPoint(b2center);

        if (actorPosition.x > topleft.x && actorPosition.x < bottomright.x)
        {
            m_pPhysics->VSetPosition(m_pOwner->GetGUID(), Point(center.x, actorPosition.y));
            //LOG("CAN CLIMB");
            return true;
        }
    }

    return false;
}

// Si attacca alla scala, se ce n'e' una e ha le mani libere
void PhysicsComponent::RequestClimb(Point climbMovement)
{
    m_ClimbingSpeed = climbMovement;

    if (!m_IsClimbing && !(m_pControllableComponent && m_pControllableComponent->IsCarrying()))
    {
        if (AttachToLadder())
        {
            bool bIsOnTopLadder = CheckOverlap(FixtureType_TopLadderGround);
            bool bIsClimbingUp = m_ClimbingSpeed.y < (-1.0 * DBL_EPSILON);
            m_pControllableComponent->VOnClimb(bIsClimbingUp, bIsOnTopLadder);

            m_IsClimbing = true;
            m_IgnoreJump = true;
            m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), 0);
        }
    }
}

bool PhysicsComponent::CheckOverlap(FixtureType withWhatFixture)
{
    return m_pPhysics->VIsActorOverlap(m_pOwner->GetGUID(), withWhatFixture);
}

// Non tocca piu' quella scala
void PhysicsComponent::RemoveOverlappingLadder(const b2Fixture* ladder)
{
    for (auto iter = m_OverlappingLaddersList.begin(); iter != m_OverlappingLaddersList.end(); ++iter)
    {
        if ((*iter) == ladder)
        {
            m_OverlappingLaddersList.erase(iter);
            return;
        }
    }
}

void PhysicsComponent::AddOverlappingGround(const b2Fixture* pGround)
{
    //LOG_ERROR("owner: " + m_pOwner->GetName());
    if (std::find(m_OverlappingGroundsList.begin(), m_OverlappingGroundsList.end(), pGround) == m_OverlappingGroundsList.end())
    {
        m_OverlappingGroundsList.push_back(pGround); 
        OnBeginFootContact();
    }
}

// Non tocca piu' quel pavimento
void PhysicsComponent::RemoveOverlappingGround(const b2Fixture* pGround)
{
    for (auto iter = m_OverlappingGroundsList.begin(); iter != m_OverlappingGroundsList.end(); ++iter)
    {
        if ((*iter) == pGround)
        {
            m_OverlappingGroundsList.erase(iter);
            OnEndFootContact();
            return;
        }
    }
    LOG_WARNING("Could not remove overlapping ground - no such fixture found")
}

// Sta toccando una piattaforma che si muove
void PhysicsComponent::AddOverlappingKinematicBody(const b2Body* pBody)
{
    if (std::find(m_OverlappingKinematicBodiesList.begin(), m_OverlappingKinematicBodiesList.end(), pBody) == m_OverlappingKinematicBodiesList.end())
    {
        m_OverlappingKinematicBodiesList.push_back(pBody);
    }
}

// Non tocca piu' quella piattaforma che si muove
void PhysicsComponent::RemoveOverlappingKinematicBody(const b2Body* pBody)
{
    for (auto iter = m_OverlappingKinematicBodiesList.begin(); iter != m_OverlappingKinematicBodiesList.end(); ++iter)
    {
        if ((*iter) == pBody)
        {
            m_OverlappingKinematicBodiesList.erase(iter);
            return;
        }
    }
    LOG_WARNING("Could not remove overlapping kinematic body - no such body found")
}

// Lo fa cadere anche se stava saltando
void PhysicsComponent::SetForceFall()
{
    m_IsRunning = false;
    m_bIsForcedUp = false;
    m_IsStopped = false;
    m_IsFalling = true;
    m_IsJumping = false;
    m_HeightInAir = 0;
    m_IgnoreJump = true;
    SetVelocity(Point(GetVelocity().x, 0));
    if (m_pControllableComponent)
    {
        m_pControllableComponent->VOnStartFalling();
    }
}

// Aggrappato alla corda non salta e non cade
void PhysicsComponent::OnAttachedToRope()
{
    m_IgnoreJump = true;
    m_HeightInAir = 0;
    m_IsJumping = false;
    m_IsFalling = false;
    m_DoNothingTimeout = 250;
}

void PhysicsComponent::OnDetachedFromRope()
{
    m_HeightInAir = 0;
}

void PhysicsComponent::SetIsForcedUp(bool isForcedUp, int forcedUpHeight)
{
    // Claw rimbalza con il suo movimento
    if (isForcedUp && m_pControllableComponent)
    {
        m_BounceHeight = forcedUpHeight;
        return;
    }
    m_bIsForcedUp = isForcedUp;
    if (isForcedUp)
    {
        m_IsJumping = true;
        m_IsFalling = false;
        m_ForcedUpHeight = forcedUpHeight;
        m_MaxJumpHeight = m_ForcedUpHeight;
    }
    else
    {
        m_ForcedUpHeight = 0;
    }
}

void PhysicsComponent::SetMaxJumpHeight(int32 maxJumpHeight)
{
    //m_MaxJumpHeight = maxJumpHeight; 
    // TODO: arrangiato
    if (m_pControllableComponent)
    {
        m_pControllableComponent->SetMaxJumpHeight(maxJumpHeight);
    }
}

void PhysicsComponent::SetControllableComponent(ControllableComponent* pComp)
{
    m_pControllableComponent = pComp;
    // TODO: arrangiato
    if (m_pControllableComponent)
    {
        m_pControllableComponent->SetMaxJumpHeight(m_MaxJumpHeight);
    }
}

// Gira l'attore, se in questo momento puo'
void PhysicsComponent::SetDirection(Direction newDirection)
{
    if (m_Direction == newDirection)
    {
        return;
    }

    if (m_pControllableComponent && m_pControllableComponent->VOnDirectionChange(newDirection))
    {
        m_Direction = newDirection;
    }
}