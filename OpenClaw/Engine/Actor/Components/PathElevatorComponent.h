#ifndef __PATH_ELEVATOR_COMPONENT__
#define __PATH_ELEVATOR_COMPONENT__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

// Ascensore che segue un percorso a tappe
class PathElevatorComponent : public ActorComponent
{
public:
    PathElevatorComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;

    virtual void VUpdate(uint32 msDiff) override;

    void AddCarriedBody(b2Body* pBody);
    void RemoveCarriedBody(b2Body* pBody);

    void OnMoved(Point newPosition);

private:
    Point CalculateSpeed(double speed, Direction dir);
    // Dove deve stare adesso, contando dall'inizio del livello
    Point GetPathPosition(Point& speedNow);

    // Dati letti dall'XML
    PathElevatorDef m_Properties;

    // Dati interni
    Point m_LastPosition;
    Point m_CurrentSpeed;
    Point m_InitialPosition;

    shared_ptr<IGamePhysics> m_pPhysics;

    std::vector<b2Body*> m_CarriedBodiesList;
};

#endif //__PATH_ELEVATOR_COMPONENT__
