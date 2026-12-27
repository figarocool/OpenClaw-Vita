#ifndef ___KINEMATICCOMPONENT_H__
#define ___KINEMATICCOMPONENT_H__

#include "../../SharedDefines.h"
#include "../ActorComponent.h"
#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"
#include <Box2D/Box2D.h>

class PositionComponent;
// Ascensore che va avanti e indietro, portando chi ci sta sopra
class KinematicComponent : public ActorComponent
{
public:
    KinematicComponent();
    virtual ~KinematicComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }
    virtual void VPostInit() override;

    virtual void VUpdate(uint32 msDiff) override;

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;

    Point GetSpeed() { return m_Properties.speed; }
    Point GetMinPosition() { return m_Properties.minPosition; }
    Point GetMaxPosition() { return m_Properties.maxPosition; }
    const ElevatorDef* GetProperties() const { return &m_Properties; }

    void AddCarriedBody(b2Body* pBody);
    void RemoveCarriedBody(b2Body* pBody);

    void OnMoved(Point newPosition);

    void ClawDiedDelegate(IEventDataPtr pEventData);

private:
    // Dati letti dall'XML
    ElevatorDef m_Properties;

    // Stato interno
    Point m_Speed;

    // Ascensori semplici: vanno e vengono seguendo l'orologio del livello
    double GetClockPosition(double minPos, double maxPos, double speed, double start, bool bBackwards, double& speedNow);
    void MoveByClock();
    bool m_bFollowsClock;

    // Quelli a comando avanzano a punti interi ogni 16 millesimi
    Point m_Place;
    Point m_Step;
    uint32 m_StepTime = 0;
    int m_StartDelay = 0;
    void Advance(bool bMoving, uint32 msDiff);
    void ChooseDirection();
    // Gli altri: vanno verso il massimo o verso il minimo
    bool m_bToMax;
    bool m_bStartsToMax;

    bool m_bIsTriggered;
    bool m_bIsDone;

    Point m_InitialPosition;
    Point m_LastPosition;

    Point m_CurrentSpeed;

    // Per aggirare un'imprecisione di Box2D
    bool m_bCheckCarriedBodies;
    int m_TimeSinceLastCarriedBodiesCheck;

    PositionComponent* m_pPositionComponent;
    shared_ptr<IGamePhysics> m_pPhysics;

    std::vector<b2Body*> m_CarriedBodiesList;
};

#endif
