#include "KinematicComponent.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

#include "../../Graphics2D/Image.h"
#include "RenderComponent.h"
#include "PositionComponent.h"
#include "PhysicsComponent.h"
#include "PlatformMotion.h"
#include "../../Physics/ClawPhysics.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* KinematicComponent::g_Name = "KinematicComponent";

KinematicComponent::KinematicComponent()
    :
    m_bFollowsClock(false),
    m_bToMax(false),
    m_bStartsToMax(false),
    m_bIsTriggered(false),
    m_bIsDone(false),
    m_bCheckCarriedBodies(false),
    m_TimeSinceLastCarriedBodiesCheck(0)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &KinematicComponent::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
}

KinematicComponent::~KinematicComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &KinematicComponent::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
}

static const uint32 STEP_TIME = 16;

bool KinematicComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!m_pPhysics)
    {
        LOG_WARNING("Attemtping to create physics component without valid physics");
        return false;
    }

    DO_AND_CHECK(SetPointIfDefined(&m_Properties.speed, pData->FirstChildElement("Speed"), "x", "y"));
    DO_AND_CHECK(SetPointIfDefined(&m_Properties.minPosition, pData->FirstChildElement("MinPosition"), "x", "y"));
    DO_AND_CHECK(SetPointIfDefined(&m_Properties.maxPosition, pData->FirstChildElement("MaxPosition"), "x", "y"));
    ParseValueFromXmlElem(&m_Properties.hasTriggerBehaviour, pData->FirstChildElement("HasTriggerBehaviour"));
    ParseValueFromXmlElem(&m_Properties.hasStartBehaviour, pData->FirstChildElement("HasStartBehaviour"));
    ParseValueFromXmlElem(&m_Properties.hasStopBehaviour, pData->FirstChildElement("HasStopBehaviour"));
    ParseValueFromXmlElem(&m_Properties.hasOneWayBehaviour, pData->FirstChildElement("HasOneWayBehaviour"));

    ParseValueFromXmlElem(&m_Properties.direction, pData->FirstChildElement("Direction"));

    // Da punti al secondo a metri al secondo
    m_Speed = Point(m_Properties.speed.x / METERS_TO_PIXELS, m_Properties.speed.y / METERS_TO_PIXELS);

    // La parte dopo la virgola si perde a ogni passo: 200 punti al secondo diventano 3 punti a passo, cioe' 187
    m_Step = Point(floor(m_Properties.speed.x * STEP_TIME / 1000.0), floor(m_Properties.speed.y * STEP_TIME / 1000.0));

    return true;
}

// Ricorda da dove parte
void KinematicComponent::VPostInit()
{
    shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
    assert(pPositionComponent);

    m_pPositionComponent = pPositionComponent.get();

    m_InitialPosition = m_pPositionComponent->GetPosition();
    m_LastPosition = m_pPositionComponent->GetPosition();
    m_CurrentSpeed = Point(0, 0);
    m_Place = m_InitialPosition;

    m_bFollowsClock = !m_Properties.hasTriggerBehaviour && !m_Properties.hasStartBehaviour &&
        !m_Properties.hasStopBehaviour && !m_Properties.hasOneWayBehaviour;

    const int direction = m_Properties.direction;
    m_bStartsToMax = direction == 6 || direction == 2 || direction == 3;
    m_bToMax = m_bStartsToMax;
}

TiXmlElement* KinematicComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    //

    return baseElement;
}

// Dove si trova l'ascensore a questo punto del livello.
// Va avanti e indietro sempre con lo stesso ritmo, anche quando non si vede
double KinematicComponent::GetClockPosition(double minPos, double maxPos, double speed, double start, bool bBackwards, double& speedNow)
{
    const double range = maxPos - minPos + 1.0;
    speedNow = 0.0;
    if (range < 2.0 || speed <= 0.0)
    {
        return start;
    }

    double offset = (std::min)((std::max)(start - minPos, 0.0), range);
    if (bBackwards)
    {
        offset += range;
    }
    const double now = g_pApp->GetGameLogic()->GetLevelTime() / 1000.0;
    const double travelled = fmod(offset + now * speed, range * 2.0);
    if (travelled > range)
    {
        speedNow = -speed / METERS_TO_PIXELS;
        return maxPos - travelled + range;
    }
    speedNow = speed / METERS_TO_PIXELS;
    return minPos + travelled;
}

// Porta l'ascensore dove deve essere adesso
void KinematicComponent::MoveByClock()
{
    const int direction = m_Properties.direction;
    const bool bLeft = direction == 7 || direction == 4 || direction == 1;
    const bool bUp = direction == 7 || direction == 8 || direction == 9;

    Point speed;
    Point target;
    target.x = GetClockPosition(m_Properties.minPosition.x, m_Properties.maxPosition.x, m_Properties.speed.x, m_InitialPosition.x, bLeft, speed.x);
    target.y = GetClockPosition(m_Properties.minPosition.y, m_Properties.maxPosition.y, m_Properties.speed.y, m_InitialPosition.y, bUp, speed.y);
    m_CurrentSpeed = speed;
    FollowTarget(m_pPhysics.get(), m_pOwner.get(), target, speed);
}

void KinematicComponent::VUpdate(uint32 msDiff)
{
    if (m_bFollowsClock)
    {
        MoveByClock();
        return;
    }

    if (m_bIsDone)
    {
        Advance(false, msDiff);
        return;
    }

    // Per aggirare un'imprecisione di Box2D: quando l'ascensore scende,
    // Claw risulta salito e sceso di continuo
    if (m_bCheckCarriedBodies)
    {
        m_TimeSinceLastCarriedBodiesCheck += msDiff;
        if (m_TimeSinceLastCarriedBodiesCheck > 100)
        {
            m_bCheckCarriedBodies = false;
            m_TimeSinceLastCarriedBodiesCheck = 0;
        }
    }

    const bool bCarrying = !m_CarriedBodiesList.empty() || m_bCheckCarriedBodies;
    if ((m_Properties.hasTriggerBehaviour && !m_bIsTriggered) ||
        (m_Properties.hasStartBehaviour && !bCarrying) ||
        (m_Properties.hasStopBehaviour && bCarrying))
    {
        Advance(false, msDiff);
        return;
    }

    Advance(true, msDiff);
}

void KinematicComponent::Advance(bool bMoving, uint32 msDiff)
{
    if (!bMoving)
    {
        m_StartDelay = 2 * STEP_TIME;
        const Point position = m_pPositionComponent->GetPosition();
        if (m_CarriedBodiesList.empty() && (fabs(position.x - m_Place.x) > 0.01 || fabs(position.y - m_Place.y) > 0.01))
        {
            m_pPhysics->VSetPosition(m_pOwner->GetGUID(), m_Place);
            m_pPositionComponent->SetPosition(m_Place);
        }
    }
    else if (m_StartDelay > 0)
    {
        // Parte due fotogrammi dopo che Claw ci e' salito
        m_StartDelay -= msDiff;
        bMoving = false;
    }

    m_StepTime = bMoving ? m_StepTime + msDiff : 0;
    for (; m_StepTime >= STEP_TIME; m_StepTime -= STEP_TIME)
    {
        ChooseDirection();
        m_Place.x += m_CurrentSpeed.x;
        m_Place.y += m_CurrentSpeed.y;
    }
    if (bMoving)
    {
        ChooseDirection();
    }
    else
    {
        m_CurrentSpeed = Point(0, 0);
    }

    // Da qui in poi la velocita' torna in metri al secondo
    const Point step = m_CurrentSpeed;
    const double toSpeed = 1000.0 / STEP_TIME / METERS_TO_PIXELS;
    const double part = m_StepTime / (double)STEP_TIME;
    m_CurrentSpeed = Point(step.x * toSpeed, step.y * toSpeed);
    FollowTarget(m_pPhysics.get(), m_pOwner.get(), Point(m_Place.x + step.x * part, m_Place.y + step.y * part), m_CurrentSpeed);
}

// Mette in m_CurrentSpeed il prossimo passo, in punti
void KinematicComponent::ChooseDirection()
{
    m_CurrentSpeed = Point(0, 0);
    if (m_bIsDone)
    {
        return;
    }

    // Cambia verso solo quando e' arrivato sia in orizzontale sia in verticale
    const Point position = m_Place;
    for (int i = 0; i < 2; i++)
    {
        const Point& end = m_bToMax ? m_Properties.maxPosition : m_Properties.minPosition;
        const double sign = m_bToMax ? 1.0 : -1.0;
        m_CurrentSpeed.x = (end.x - position.x) * sign > 0.0 ? m_Step.x * sign : 0.0;
        m_CurrentSpeed.y = (end.y - position.y) * sign > 0.0 ? m_Step.y * sign : 0.0;
        if (!m_CurrentSpeed.IsZeroXY())
        {
            break;
        }

        if (m_Properties.hasOneWayBehaviour)
        {
            m_bIsDone = true;
            break;
        }
        m_bToMax = !m_bToMax;
    }
}

void KinematicComponent::RemoveCarriedBody(b2Body* pBody)
{
    for (auto iter = m_CarriedBodiesList.begin(); iter != m_CarriedBodiesList.end(); ++iter)
    {
        if ((*iter) == pBody)
        {
            if (m_Properties.hasStartBehaviour)
            {
                //LOG("REMOVING");
                // TODO: correggere l'ascensore di partenza quando si muove nella stessa direzione
                //m_Speed = m_CurrentSpeed;
                //m_CurrentSpeed = Point(0, 0);
                m_bCheckCarriedBodies = true;
                m_TimeSinceLastCarriedBodiesCheck = 0;
            }

            m_CarriedBodiesList.erase(iter);
            return;
        }
    }
}

// Qualcuno e' salito. Alcuni ascensori partono solo ora
void KinematicComponent::AddCarriedBody(b2Body* pBody)
{
    if (!m_bIsDone && 
        ((m_Properties.hasTriggerBehaviour && !m_bIsTriggered) 
        || m_Properties.hasStartBehaviour))
    {
        m_bIsTriggered = true;
        m_bCheckCarriedBodies = true;
        m_TimeSinceLastCarriedBodiesCheck = 0;
    }
    m_CarriedBodiesList.push_back(pBody);
}

void KinematicComponent::OnMoved(Point newPosition)
{
    /*if (m_IsStartElevator && m_CarriedBodiesList.empty())
    {
        return;
    }
    if (m_IsTriggerElevator && !m_IsTriggered)
    {
        return;
    }*/

    // Serve solo se si muove in orizzontale e porta qualcuno
    if (/*fabs(m_CurrentSpeed.x) < DBL_EPSILON ||*/ m_CarriedBodiesList.empty())
    {
        m_LastPosition = newPosition;
        return;
    }

    if (fabs(m_Speed.x) < DBL_EPSILON)
    {
        return;
    }

    Point positionDelta = Point(newPosition.x - m_LastPosition.x, newPosition.y - m_LastPosition.y);
    //LOG(ToStr(positionDelta.x) + " " + ToStr(positionDelta.y));

    std::vector<b2Body*> uniqueCarriedBodies = m_CarriedBodiesList;
    std::sort(uniqueCarriedBodies.begin(), uniqueCarriedBodies.end());
    uniqueCarriedBodies.erase(std::unique(uniqueCarriedBodies.begin(), uniqueCarriedBodies.end()), uniqueCarriedBodies.end());
    for (b2Body* pCarriedBody : uniqueCarriedBodies)
    {
        if (pCarriedBody->GetType() == b2_dynamicBody)
        {
            Actor* pActor = (Actor*)pCarriedBody->GetUserData();
            assert(pActor);
            
            shared_ptr<PhysicsComponent> pPhysicsComponent = pActor->GetPhysicsComponent();

            // Controllo di sicurezza
            if (pPhysicsComponent && pPhysicsComponent->GetNumFootContacts() == 0 && !pPhysicsComponent->IsSupportedBy(m_pOwner->GetGUID()))
            {
                RemoveCarriedBody(pCarriedBody);
                continue;
            }

            if (pPhysicsComponent)
            {
                pPhysicsComponent->SetExternalSourceSpeed(m_CurrentSpeed);
            }

            /*if (pPhysicsComponent && pPhysicsComponent->GetVelocity().y < -4)
            {
                continue;
            }
            if (pPhysicsComponent && fabs(pPhysicsComponent->GetVelocity().x) > DBL_EPSILON)
            {
                continue;
            }

            shared_ptr<PositionComponent> pPositionComponent =
                MakeStrongPtr(pActor->GetComponent<PositionComponent>(PositionComponent::g_Name));
            Point currentPos = pPositionComponent->GetPosition();*/
            //pPositionComponent->SetPosition(currentPos.x + positionDelta.x, currentPos.y + positionDelta.y);
            
            //m_pPhysics->VSetPosition(pActor->GetGUID(), Point(currentPos.x + positionDelta.x, currentPos.y + positionDelta.y));
        }
    }

    m_LastPosition = newPosition;
}

// Quando Claw muore gli ascensori tornano al punto di partenza
void KinematicComponent::ClawDiedDelegate(IEventDataPtr pEventData)
{
    if (m_bFollowsClock)
    {
        m_CarriedBodiesList.clear();
        return;
    }

    m_bIsTriggered = false;
    m_Place = m_InitialPosition;
    m_StepTime = 0;
    m_bToMax = m_bStartsToMax;
    m_CurrentSpeed = Point(0.0, 0.0);

    m_CarriedBodiesList.clear();
    m_bCheckCarriedBodies = false;

    m_bIsDone = false;
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Teleport_Actor(m_pOwner->GetGUID(), m_InitialPosition)));
    /*m_pPositionComponent->SetPosition(m_InitialPosition);
    m_pPhysics->VSetPosition(m_pOwner->GetGUID(), m_InitialPosition);*/
}