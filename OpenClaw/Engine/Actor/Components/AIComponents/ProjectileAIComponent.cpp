#include "ProjectileAIComponent.h"
#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"

#include "../../../Graphics2D/Image.h"
#include "../../../Physics/ClawPhysics.h"

#include "../PositionComponent.h"
#include "../RenderComponent.h"
#include "../PowerupSparkleAIComponent.h"
#include "../PhysicsComponent.h"
#include "../../ActorTemplates.h"
#include "../ControllerComponents/HealthComponent.h"
#include "../EnemyAI/EnemyAIComponent.h"
#include "../EnemyAI/Aquatis/AquatisEncounter.h"
#include "../ExplodeableComponent.h"
#include "../ControllableComponent.h"
#include "../AnimationComponent.h"
#include "../EncounterUtil.h"
#include "../HazardComponents.h"

#include "../../../Events/EventMgr.h"
#include "../../../Events/Events.h"
#include "../../../UserInterface/HumanView.h"

const char* ProjectileAIComponent::g_Name = "ProjectileAIComponent";

ProjectileAIComponent::ProjectileAIComponent()
    :
    m_Damage(0),
    m_ExplosionDamage(50),
    m_DamageType(DamageType_None),
    m_pPhysics(nullptr),
    m_IsActive(true),
    m_SourceActorId(INVALID_ACTOR_ID),
    m_DetonationTime(0),
    m_bHasDetonationTime(false),
    m_NumSparkles(0),
    m_StartDelay(0),
    m_GravityScale(0.0f),
    m_TrailTime(0),
    m_LastVelocity(Point(0, 0)),
    m_BounceCount(0)
{
    s_Projectiles.push_back(this);
}

std::vector<ProjectileAIComponent*> ProjectileAIComponent::s_Projectiles;

// Toglie i colpi di un certo attore che si trovano nel riquadro
void ProjectileAIComponent::DestroyInArea(const SDL_Rect& area, uint32 sourceActorId)
{
    for (ProjectileAIComponent* pProjectile : s_Projectiles)
    {
        if (!pProjectile->m_IsActive || pProjectile->m_SourceActorId != (int)sourceActorId || pProjectile->m_pOwner == NULL)
        {
            continue;
        }
        Point position = pProjectile->m_pOwner->GetPositionComponent()->GetPosition();
        if (position.x >= area.x && position.x <= area.x + area.w && position.y >= area.y && position.y <= area.y + area.h)
        {
            pProjectile->m_IsActive = false;
            IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(pProjectile->m_pOwner->GetGUID())));
        }
    }
}

ProjectileAIComponent::~ProjectileAIComponent()
{
    s_Projectiles.erase(std::remove(s_Projectiles.begin(), s_Projectiles.end(), this), s_Projectiles.end());
    // La scia resta dov'e' e si spegne da sola
    for (const auto &pSparkle : m_PowerupSparkles)
    {
        pSparkle->GetRawComponent<PowerupSparkleAIComponent>(true)->FinishAndDisappear();
    }
    if (m_pGlow)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pGlow->GetGUID())));
    }

    m_PowerupSparkles.clear();
}

// Legge velocita', danno e tipo del colpo
bool ProjectileAIComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!m_pPhysics)
    {
        LOG_WARNING("Attemtping to create projectile component without valid physics");
        return false;
    }

    std::string damageTypeStr;

    ParseValueFromXmlElem(&m_Damage, pData->FirstChildElement("Damage"));
    ParseValueFromXmlElem(&m_ExplosionDamage, pData->FirstChildElement("ExplosionDamage"));
    ParseValueFromXmlElem(&damageTypeStr, pData->FirstChildElement("ProjectileType"));
    ParseValueFromXmlElem(&m_ProjectileSpeed, pData->FirstChildElement("ProjectileSpeed"), "x", "y");
    ParseValueFromXmlElem(&m_SourceActorId, pData->FirstChildElement("SourceActorId"));
    ParseValueFromXmlElem(&m_DetonationTime, pData->FirstChildElement("DetonationTime"));
    ParseValueFromXmlElem(&m_NumSparkles, pData->FirstChildElement("NumSparkles"));
    ParseValueFromXmlElem(&m_GlowImage, pData->FirstChildElement("Glow"));
    ParseValueFromXmlElem(&m_StartDelay, pData->FirstChildElement("StartDelay"));
    ParseValueFromXmlElem(&m_GravityScale, pData->FirstChildElement("GravityScale"));
    ParseValueFromXmlElem(&m_bDestroyAfterAnimLoop, pData->FirstChildElement("DestroyAfterAnimLoop"));
    ParseValueFromXmlElem(&m_ImpactPrototype, pData->FirstChildElement("ImpactPrototype"));
    ParseValueFromXmlElem(&m_ImpactSound, pData->FirstChildElement("ImpactSound"));

    m_bHasDetonationTime = m_DetonationTime > 0;
    m_DamageType = StringToDamageTypeEnum(damageTypeStr);

    assert(m_DamageType != DamageType_None);
    assert(m_Damage >= 0);

    return true;
}

void ProjectileAIComponent::VPostInit()
{
    if (!m_ProjectileSpeed.IsZeroXY())
    {
        m_pPhysics->VSetLinearSpeed(m_pOwner->GetGUID(), m_ProjectileSpeed);
    }

    if (m_StartDelay > 0)
    {
        // La fisica sposta il corpo dello scarto dell'immagine, che viene gia' contato nel disegno
        m_pPhysics->VSetPosition(m_pOwner->GetGUID(), m_pOwner->GetPositionComponent()->GetPosition());
        m_pPhysics->VSetLinearSpeed(m_pOwner->GetGUID(), Point(0, 0));
        m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), 0.0f);
    }

    if (!m_GlowImage.empty())
    {
        ActorRenderComponent* pRender = m_pOwner->GetRawComponent<ActorRenderComponent>(true);
        m_pGlow = ActorTemplates::CreateGlow(m_GlowImage, m_pOwner->GetPositionComponent()->GetPosition(),
            pRender->GetZCoord() - 1, m_ProjectileSpeed.x < 0);
    }

    if (m_bDestroyAfterAnimLoop)
    {
        AnimationComponent* pAC = MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>()).get();
        assert(pAC != nullptr);

        pAC->AddObserver(this);
    }
}

TiXmlElement* ProjectileAIComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    //

    return baseElement;
}

void ProjectileAIComponent::AddSparkle()
{
    StrongActorPtr pSparkle = ActorTemplates::CreatePowerupSparkleActor(50);
    assert(pSparkle);

    // Le scintille stanno appena dietro al colpo che le lascia
    pSparkle->GetRawComponent<ActorRenderComponent>(true)->SetZCoord(ActorRenderComponent::GetDepthOf(m_pOwner) - 1);
    PowerupSparkleAIComponent* pSparkleAI = pSparkle->GetRawComponent<PowerupSparkleAIComponent>(true);
    pSparkleAI->SetTargetSize(m_pOwner->GetPhysicsComponent()->GetBodySize());
    pSparkleAI->SetTargetPositionComponent(m_pOwner->GetPositionComponent().get());
    pSparkle->GetRawComponent<AnimationComponent>(true)->ResetAnimation();
    pSparkle->GetRawComponent<ActorRenderComponent>(true)->SetVisible(true);
    m_PowerupSparkles.push_back(pSparkle);
}

void ProjectileAIComponent::UpdateTrail(uint32 msDiff)
{
    if (m_pGlow)
    {
        // Il colpo prende la profondita' di chi lo tira solo dopo essere nato
        m_pGlow->GetRawComponent<ActorRenderComponent>(true)->SetZCoord(ActorRenderComponent::GetDepthOf(m_pOwner) - 1);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Teleport_Actor(
            m_pGlow->GetGUID(), m_pOwner->GetPositionComponent()->GetPosition())));
    }

    // Ne nasce un po' per volta; finito il suo tempo ognuno ricomincia dove si trova adesso il colpo
    if ((int)m_PowerupSparkles.size() < m_NumSparkles)
    {
        m_TrailTime += msDiff;
        const int wanted = (std::min)(m_NumSparkles, m_TrailTime * m_NumSparkles / 300);
        while ((int)m_PowerupSparkles.size() < wanted)
        {
            AddSparkle();
        }
    }
}

void ProjectileAIComponent::VUpdate(uint32 msDiff)
{
    if (m_StartDelay > 0 && --m_StartDelay == 0)
    {
        m_pPhysics->VSetGravityScale(m_pOwner->GetGUID(), m_GravityScale);
        m_pPhysics->VSetLinearSpeed(m_pOwner->GetGUID(), m_ProjectileSpeed);
    }
    UpdateTrail(msDiff);

    assert(g_pApp->GetHumanView() && g_pApp->GetHumanView()->GetCamera());

    Point projectilePos = m_pOwner->GetPositionComponent()->GetPosition();
    // La dinamite scoppia anche fuori dallo schermo
    if (!m_bHasDetonationTime && !g_pApp->GetHumanView()->GetCamera()->IntersectsWithPoint(projectilePos, 1.25f))
    {
        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
        IEventMgr::Get()->VQueueEvent(pEvent);
    }

    // Dinamite lanciata contro Aquatis: la miccia non serve
    if (m_DamageType == DamageType_Explosion && (m_IsActive || m_bHasDetonationTime) &&
        AquatisCrackComponent::IsTouching(projectilePos))
    {
        Detonate();
        m_bHasDetonationTime = false;
        return;
    }

    // La miccia brucia dal momento del lancio
    if (m_bHasDetonationTime)
    {
        UpdateBounces();
        m_DetonationTime -= msDiff;
        if (m_DetonationTime <= 0)
        {
            Detonate();
            m_bHasDetonationTime = false;
        }
    }
}

void ProjectileAIComponent::UpdateBounces()
{
    const uint32 id = m_pOwner->GetGUID();
    Point velocity = m_pPhysics->VGetVelocity(id);
    if (m_LastVelocity.y > 0.1 && velocity.y <= 0.01)
    {
        // Ha toccato terra: a ogni rimbalzo resta meta' della velocita'
        velocity = Point(0, 0);
        if (m_BounceCount < 2)
        {
            velocity = Point(m_LastVelocity.x * 0.5, m_LastVelocity.y * -0.5);
        }
        m_BounceCount++;
        m_pPhysics->VSetLinearSpeed(id, velocity);
        std::string bounceAnimation("dynamitehorz");
        AnimationComponent* pAnimation = m_pOwner->GetRawComponent<AnimationComponent>();
        if (pAnimation != NULL && pAnimation->HasAnimation(bounceAnimation))
        {
            pAnimation->SetAnimation(bounceAnimation);
        }
    }
    m_LastVelocity = velocity;
}

void ProjectileAIComponent::Detonate()
{
    m_pPhysics->VRemoveActor(m_pOwner->GetGUID());

    shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
    IEventMgr::Get()->VQueueEvent(pEvent);

    m_IsActive = false;

    // Esplosione e suono propri di alcuni proiettili
    const Point position = m_pOwner->GetPositionComponent()->GetPosition();
    StrongActorPtr pExplosion;
    if (!m_ImpactPrototype.empty())
    {
        pExplosion = ActorTemplates::CreateActor(StringToEnum_ActorPrototype(m_ImpactPrototype), position);
    }
    if (!m_ImpactSound.empty())
    {
        Util::PlaySimpleSound(m_ImpactSound);
    }

    if (m_DamageType == DamageType_Trident)
    {
        pExplosion = ActorTemplates::CreateSingleAnimation(position, AnimationType_TridentExplosion);
        pExplosion->GetRawComponent<BombBlastComponent>(true)->Start(m_Damage, INVALID_ACTOR_ID);
    }

    // Lo scoppio resta alla profondita' del colpo
    const auto placeExplosion = [&]()
    {
        ActorRenderComponent* pRender = pExplosion ? pExplosion->GetRawComponent<ActorRenderComponent>() : NULL;
        if (pRender)
        {
            pRender->SetZCoord(ActorRenderComponent::GetDepthOf(m_pOwner));
        }
    };
    placeExplosion();

    if (m_DamageType == DamageType_Explosion)
    {
        // Le bombe di topi e granchi hanno la loro esplosione e non scuotono lo schermo
        if (!pExplosion)
        {
            AquatisCrackComponent::NotifyExplosion(position);
            pExplosion = ActorTemplates::CreateSingleAnimation(position, AnimationType_Explosion);
            EncounterUtil::ShakeCamera(500);
            Util::PlaySimpleSound("/GAME/SOUNDS/KEGBOOM.WAV");
            placeExplosion();
        }
        if (BombBlastComponent* pBlast = pExplosion->GetRawComponent<BombBlastComponent>())
        {
            pBlast->Start(m_ExplosionDamage, m_SourceActorId, m_ProjectileSpeed.x > 0);
        }
    }
}

// Il colpo ha preso un muro. La dinamite invece aspetta il suo tempo
void ProjectileAIComponent::OnCollidedWithSolidTile()
{
    if (m_IsActive && !m_bHasDetonationTime)
    {
        Detonate();
    }

    m_IsActive = false;
}

void ProjectileAIComponent::OnCollidedWithActor(Actor* pActorWhoWasShot)
{
    shared_ptr<HealthComponent> pHealthComponent =
        MakeStrongPtr(pActorWhoWasShot->GetComponent<HealthComponent>(HealthComponent::g_Name));
    if (pHealthComponent && m_Damage > 0)
    {
        SDL_Rect areaDamageAABB = g_pApp->GetGameLogic()->VGetGamePhysics()->VGetAABB(m_pOwner->GetGUID(), false);
        Point projectileSpeed = m_pPhysics->VGetVelocity(m_pOwner->GetGUID());

        Direction dir = Direction_Right;
        if (projectileSpeed.x < 0)
        {
            dir = Direction_Left;
        }

        Point contactPoint = Point(areaDamageAABB.x + areaDamageAABB.w / 2, areaDamageAABB.y + areaDamageAABB.h / 2);
        if (pActorWhoWasShot->GetRawComponent<ClawControllableComponent>() != NULL)
        {
            // Claw viene spinto secondo dove stava il colpo appena prima di toccarlo
            contactPoint.x += dir == Direction_Left ? 10 : -10;
        }
        else if (dir == Direction_Left)
        {
            contactPoint.x = areaDamageAABB.x - areaDamageAABB.w / 2;
        }

        pHealthComponent->AddHealth((-1) * m_Damage, m_DamageType, contactPoint, m_SourceActorId);
    }

    if (m_DamageType == DamageType_Bullet)
    {
        OnCollidedWithSolidTile();
    }
    else if (m_DamageType == DamageType_Explosion &&
             (MakeStrongPtr(pActorWhoWasShot->GetComponent<EnemyAIComponent>()) != nullptr ||
              MakeStrongPtr(pActorWhoWasShot->GetComponent<ExplodeableComponent>()) != nullptr) ||
              MakeStrongPtr(pActorWhoWasShot->GetComponent<ClawControllableComponent>()) != nullptr)
    {
        OnCollidedWithSolidTile();
    }
}

// I colpi che esplodono spariscono quando finisce l'esplosione
void ProjectileAIComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_bDestroyAfterAnimLoop)
    {
        m_pPhysics->VRemoveActor(m_pOwner->GetGUID());

        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
        IEventMgr::Get()->VQueueEvent(pEvent);

        m_IsActive = false;
    }
}
