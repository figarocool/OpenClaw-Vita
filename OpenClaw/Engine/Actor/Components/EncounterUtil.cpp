#include "EncounterUtil.h"

#include "AnimationComponent.h"
#include "ControllableComponent.h"
#include "ControllerComponents/HealthComponent.h"
#include "PhysicsComponent.h"
#include "PositionComponent.h"
#include "RenderComponent.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../Graphics2D/Image.h"
#include "../../Scene/SceneNodes.h"
#include "../../UserInterface/HumanView.h"

namespace EncounterUtil
{
    StrongActorPtr GetClaw()
    {
        return g_pApp->GetGameLogic()->GetClawActor();
    }

    bool IsClawAlive()
    {
        StrongActorPtr pClaw = GetClaw();
        if (!pClaw)
        {
            return false;
        }

        shared_ptr<HealthComponent> pHealth = MakeStrongPtr(pClaw->GetComponent<HealthComponent>());
        shared_ptr<ClawControllableComponent> pControl = MakeStrongPtr(pClaw->GetComponent<ClawControllableComponent>());
        return pHealth && pHealth->GetHealth() > 0 && (!pControl || !pControl->IsDying());
    }

    Point GetClawPosition()
    {
        StrongActorPtr pClaw = GetClaw();
        return pClaw ? pClaw->GetPositionComponent()->GetPosition() : Point(-100000, -100000);
    }

    SDL_Rect GetClawRect()
    {
        // Misure prese dall'originale: 22 punti dietro e 15 davanti, al contrario quando e' abbassato
        const Point position = GetClawPosition();
        bool bWideLeft = true;
        bool bDucking = false;

        StrongActorPtr pClaw = GetClaw();
        if (pClaw)
        {
            shared_ptr<ClawControllableComponent> pControl = MakeStrongPtr(pClaw->GetComponent<ClawControllableComponent>());
            // Quando e' abbassato i colpi alti gli passano sopra
            bDucking = pControl && pControl->IsDucking();
            ActorRenderComponent* pRender = pClaw->GetRawComponent<ActorRenderComponent>();
            bWideLeft = (pRender && pRender->IsMirrored()) == bDucking;
        }

        const int top = bDucking ? 10 : -45;
        SDL_Rect rect = { (int)position.x - (bWideLeft ? 22 : 15), (int)position.y + top, 38, 53 - top };
        return rect;
    }

    SDL_Rect MakeArea(const Point& center, int left, int top, int right, int bottom, bool isMirrored)
    {
        if (isMirrored)
        {
            int oldLeft = left;
            left = -right;
            right = -oldLeft;
        }

        SDL_Rect area = { (int)center.x + left, (int)center.y + top, right - left, bottom - top };
        return area;
    }

    bool IsClawInArea(const SDL_Rect& area)
    {
        if (!IsClawAlive())
        {
            return false;
        }

        SDL_Rect clawRect = GetClawRect();
        // Come nell'originale basta che i bordi si tocchino
        const SDL_Rect touching = { area.x, area.y, area.w + 1, area.h + 1 };
        return SDL_HasIntersection(&clawRect, &touching) == SDL_TRUE;
    }

    bool IsOnScreen(Actor* pActor)
    {
        HumanView* pView = g_pApp->GetHumanView();
        if (!pView || !pView->GetCamera())
        {
            return true;
        }
        const SDL_Rect camera = pView->GetCamera()->GetCameraRect();
        const SDL_Rect image = pActor->GetRawComponent<ActorRenderComponent>(true)->VGetPositionRect();
        return SDL_HasIntersection(&camera, &image) == SDL_TRUE;
    }

    bool GetImageArea(Actor* pActor, int& left, int& top, int& right, int& bottom)
    {
        shared_ptr<Image> pImage = MakeStrongPtr(pActor->GetRawComponent<ActorRenderComponent>(true)->GetCurrentImage());
        if (!pImage)
        {
            return false;
        }
        const int halfWidth = pImage->GetWidth() / 2;
        const int halfHeight = pImage->GetHeight() / 2;
        left = (int)pImage->GetOffsetX() - halfWidth;
        top = (int)pImage->GetOffsetY() - halfHeight;
        right = (int)pImage->GetOffsetX() + halfWidth - 1;
        bottom = (int)pImage->GetOffsetY() + halfHeight - 1;
        return true;
    }

    bool HitClaw(const SDL_Rect& area, int damage, int sourceActorId, DamageType damageType)
    {
        if (!IsClawInArea(area))
        {
            return false;
        }

        shared_ptr<HealthComponent> pHealth = MakeStrongPtr(GetClaw()->GetComponent<HealthComponent>());
        pHealth->AddHealth(-damage, damageType, Point(GetClawPosition().x, area.y + area.h / 2), sourceActorId);
        return true;
    }

    void PlaySoundAt(const std::string& sound, const Point& position)
    {
        SoundInfo soundInfo(sound);
        soundInfo.soundSourcePosition = position;
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));
    }

    static shared_ptr<CameraNode> GetCamera()
    {
        HumanView* pHumanView = g_pApp->GetHumanView();
        return pHumanView ? pHumanView->GetCamera() : nullptr;
    }

    void ShakeCamera(int durationMs)
    {
        if (shared_ptr<CameraNode> pCamera = GetCamera())
        {
            pCamera->Shake(durationMs);
        }
    }

    bool IsNearCamera(const Point& position, float scale)
    {
        shared_ptr<CameraNode> pCamera = GetCamera();
        return pCamera && pCamera->IntersectsWithPoint(position, scale);
    }

    void MoveActor(Actor* pActor, const Point& position)
    {
        if (pActor->GetPhysicsComponent())
        {
            shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
            pPhysics->VSetPosition(pActor->GetGUID(), position);
            pPhysics->VSetLinearSpeed(pActor->GetGUID(), Point(0, 0));
        }

        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(pActor->GetGUID(), position)));
    }

    void DestroyActor(uint32 actorId)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(actorId)));
    }

    void PlayAnimation(AnimationComponent* pAnimationComponent, const std::string& name)
    {
        if (pAnimationComponent->GetCurrentAnimationName() == name)
        {
            pAnimationComponent->ResetAnimation();
        }
        else
        {
            pAnimationComponent->SetAnimation(name);
        }
        pAnimationComponent->ResumeAnimation();
    }

    double FindGroundY(const Point& from, double maxDistance)
    {
        RaycastResult result = g_pApp->GetGameLogic()->VGetGamePhysics()->VRayCast(
            from,
            Point(from.x, from.y + maxDistance),
            CollisionFlag_Solid | CollisionFlag_Ground);
        return from.y + (result.foundIntersection ? fabs(result.deltaY) : maxDistance);
    }
}
