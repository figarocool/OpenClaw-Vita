#include "PathElevatorComponent.h"
#include "PhysicsComponent.h"
#include "PositionComponent.h"
#include "PlatformMotion.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* PathElevatorComponent::g_Name = "PathElevatorComponent";

PathElevatorComponent::PathElevatorComponent()
    :
    m_pPhysics(nullptr)
{

}

bool PathElevatorComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_Properties.LoadFromXml(pData, true);
    
    assert(m_Properties.speed > DBL_EPSILON);
    assert(m_Properties.elevatorPath.size() >= 1);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    assert(m_pPhysics != nullptr);

    /*LOG("Speed: " + ToStr(m_Properties.speed));
    int i = 0;
    for (auto def : m_Properties.elevatorPath)
    {
        if (!def.isWaiting)
        {
        LOG("[" + ToStr(i++) + "]: " + ToStr((int)def.direction) + " -> " + ToStr(def.stepDeltaDistance));
        }
        else
        {
        LOG("[" + ToStr(i++) + "]: " + ToStr(def.isWaiting) + " -> " + ToStr(def.waitMsTime));
        }
    }*/

    return true;
}

// Ricorda da dove parte
void PathElevatorComponent::VPostInit()
{
    auto pPC = m_pOwner->GetPositionComponent();
    assert(pPC != nullptr);

    m_LastPosition = pPC->GetPosition();
    m_InitialPosition = pPC->GetPosition();
}

Point PathElevatorComponent::GetPathPosition(Point& speedNow)
{
    // Ogni passo dura "distanza diviso velocita'", anche le soste
    const uint32 speed = (uint32)m_Properties.speed;
    uint32 total = 0;
    for (const ElevatorStepDef& step : m_Properties.elevatorPath)
    {
        total += (uint32)((step.isWaiting ? step.waitMsTime : step.stepDeltaDistance) * 1000) / speed;
    }

    speedNow.Set(0, 0);
    Point position = m_InitialPosition;
    if (total == 0)
    {
        return position;
    }

    uint32 time = g_pApp->GetGameLogic()->GetLevelTime() % total;
    for (const ElevatorStepDef& step : m_Properties.elevatorPath)
    {
        const double distance = step.isWaiting ? step.waitMsTime : step.stepDeltaDistance;
        const uint32 duration = (uint32)(distance * 1000) / speed;
        const Direction direction = step.isWaiting ? Direction_None : step.direction;
        const Point unit = CalculateSpeed(1.0, direction);
        if (time < duration)
        {
            const double done = time * speed / 1000.0;
            speedNow.Set(unit.x * speed / METERS_TO_PIXELS, unit.y * speed / METERS_TO_PIXELS);
            return position + Point(unit.x * done, unit.y * done);
        }
        time -= duration;
        position += Point(unit.x * distance, unit.y * distance);
    }
    return position;
}

void PathElevatorComponent::VUpdate(uint32 msDiff)
{
    const Point target = GetPathPosition(m_CurrentSpeed);
    FollowTarget(m_pPhysics.get(), m_pOwner.get(), target, m_CurrentSpeed);
}

// Velocita' nelle due direzioni. In diagonale va veloce in tutte e due
Point PathElevatorComponent::CalculateSpeed(double speed, Direction dir)
{
    Point calculatedSpeed;

    switch (dir)
    {
        case Direction_Up: calculatedSpeed.Set(0, -1.0 * speed); break;
        case Direction_Up_Right: calculatedSpeed.Set(speed, -1.0 * speed); break;
        case Direction_Right: calculatedSpeed.Set(speed, 0); break;
        case Direction_Down_Right: calculatedSpeed.Set(speed, speed); break;
        case Direction_Down: calculatedSpeed.Set(0, speed); break;
        case Direction_Down_Left: calculatedSpeed.Set(-1.0 * speed, speed); break;
        case Direction_Left: calculatedSpeed.Set(-1.0 * speed, 0); break;
        case Direction_Up_Left: calculatedSpeed.Set(-1.0 * speed, -1.0 * speed); break;
        case Direction_None: calculatedSpeed.Set(0.0, 0.0); break;
        default: assert(false);
    }

    if (dir != Direction_None)
    {
        assert(!calculatedSpeed.IsZeroXY());
    }

    return calculatedSpeed;
}

// Toglie dall'elenco chi c'era gia'. Nessuno viene aggiunto, quindi l'elenco resta vuoto
void PathElevatorComponent::AddCarriedBody(b2Body* pBody)
{
    for (auto iter = m_CarriedBodiesList.begin(); iter != m_CarriedBodiesList.end(); ++iter)
    {
        if ((*iter) == pBody)
        {
            m_CarriedBodiesList.erase(iter);
            return;
        }
    }
}

void PathElevatorComponent::RemoveCarriedBody(b2Body* pBody)
{

}

void PathElevatorComponent::OnMoved(Point newPosition)
{
    if (m_CarriedBodiesList.empty())
    {
        m_LastPosition = newPosition;
        return;
    }

    if (fabs(m_CurrentSpeed.x) < DBL_EPSILON)
    {
        return;
    }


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
        }
    }

    m_LastPosition = newPosition;
}
