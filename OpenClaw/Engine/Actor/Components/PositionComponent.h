#ifndef POSITIONCOMPONENT_H_
#define POSITIONCOMPONENT_H_

#include "../../SharedDefines.h"
#include "../ActorComponent.h"

#include <vector>

// Dove si trova l'attore nel livello
class PositionComponent : public ActorComponent
{
public:
    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* data) override;
    virtual TiXmlElement* VGenerateXml() override;

    // API
    inline Point GetPosition() const { return &m_Position; } 
    inline double GetX() const { return m_Position.x; }
    inline double GetY() const { return m_Position.y; }
    inline void SetPosition(double x, double y) { m_Position.Set(x, y); OnMoved(); }
    inline void SetPosition(const Point &newPos) { m_Position = newPos; OnMoved(); }
    inline void SetX(double x) { m_Position.x = x; OnMoved(); }
    inline void SetY(double y) { m_Position.y = y; OnMoved(); }

    // Chi dorme sta fermo e nessuno lo guarda; se pero' qualcuno lo sposta, il suo numero finisce qui
    void WatchSleeper() { m_bWatched = true; }
    static std::vector<uint32>& GetMovedSleepers();

private:
    void OnMoved() { if (m_bWatched) { ReportMovedSleeper(); } }
    void ReportMovedSleeper();

    bool m_bWatched = false;
    Point m_Position;
};

#endif
