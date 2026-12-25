#ifndef __PLATFORM_MOTION_H__
#define __PLATFORM_MOTION_H__

#include "../Actor.h"
#include "PositionComponent.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../Physics/ClawPhysics.h"

// Le piattaforme seguono l'orologio del livello: la posizione dipende solo dall'ora.
// Qui la piattaforma viene spinta verso il punto giusto senza scatti.
// target in punti, speed in metri al secondo.
inline void FollowTarget(IGamePhysics* pPhysics, Actor* pActor, const Point& target, const Point& speed)
{
    const Point position = pActor->GetPositionComponent()->GetPosition();
    const Point error(target.x - position.x, target.y - position.y);
    if (fabs(error.x) > 99.0 || fabs(error.y) > 99.0)
    {
        pPhysics->VSetPosition(pActor->GetGUID(), target);
        pActor->GetPositionComponent()->SetPosition(target);
        pPhysics->VSetLinearSpeedEx(pActor->GetGUID(), speed);
        return;
    }

    const double correction = 12.0 / METERS_TO_PIXELS;
    pPhysics->VSetLinearSpeedEx(pActor->GetGUID(), Point(speed.x + error.x * correction, speed.y + error.y * correction));
}

#endif
