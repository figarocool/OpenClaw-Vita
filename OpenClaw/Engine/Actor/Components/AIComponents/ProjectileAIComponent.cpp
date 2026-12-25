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
    m_LastVelocity(Point(0, 0)),
    m_BounceCount(0)
{
    s_Projectiles.push_back(this);
}

std::vector<ProjectileAIComponent*> ProjectileAIComponent::s_Projectiles;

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
    for (const auto &pSparkle : m_PowerupSparkles)
    {
        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(pSparkle->GetGUID()));
        IEventMgr::Get()->VQueueEvent(pEvent);
    }

    m_PowerupSparkles.clear();
}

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

    m_PowerupSparkles.reserve(m_NumSparkles);
    for (int sparkleIdx = 0; sparkleIdx < m_NumSparkles; sparkleIdx++)
    {
        StrongActorPtr pPowerupSparkle = ActorTemplates::CreatePowerupSparkleActor(50);
        assert(pPowerupSparkle);

        shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
        assert(pPositionComponent);

        shared_ptr<PhysicsComponent> pPhysicsComponent = m_pOwner->GetPhysicsComponent();
        assert(pPhysicsComponent);

        shared_ptr<PowerupSparkleAIComponent> pPowerupSparkleAIComponent =
            MakeStrongPtr(pPowerupSparkle->GetComponent<PowerupSparkleAIComponent>(PowerupSparkleAIComponent::g_Name));
        assert(pPowerupSparkleAIComponent);

        pPowerupSparkleAIComponent->SetTargetSize(pPhysicsComponent->GetBodySize());
        pPowerupSparkleAIComponent->SetTargetPositionComponent(pPositionComponent.get());
        
        shared_ptr<ActorRenderComponent> pSparkleRenderComponent = MakeStrongPtr(pPowerupSparkle->GetComponent<ActorRenderComponent>());
        assert(pSparkleRenderComponent != nullptr);

        pSparkleRenderComponent->SetVisible(true);

        m_PowerupSparkles.push_back(pPowerupSparkle);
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

void ProjectileAIComponent::VUpdate(uint32 msDiff)
{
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
    if (!m_ImpactPrototype.empty())
    {
        ActorTemplates::CreateActor(
            StringToEnum_ActorPrototype(m_ImpactPrototype), m_pOwner->GetPositionComponent()->GetPosition());
    }
    if (!m_ImpactSound.empty())
    {
        Util::PlaySimpleSound(m_ImpactSound);
    }

    if (m_DamageType == DamageType_Explosion)
    {
        AquatisCrackComponent::NotifyExplosion(m_pOwner->GetPositionComponent()->GetPosition());
        // Le bombe dei granchi hanno la loro esplosione e non scuotono lo schermo
        if (m_ImpactPrototype.empty())
        {
            ActorTemplates::CreateSingleAnimation(m_pOwner->GetPositionComponent()->GetPosition(), AnimationType_Explosion);
            EncounterUtil::ShakeCamera(500);
            Util::PlaySimpleSound("/GAME/SOUNDS/KEGBOOM.WAV");
        }
        ActorTemplates::CreateAreaDamage(
            m_pOwner->GetPositionComponent()->GetPosition(),
            Point(100, 100),
            m_ExplosionDamage,
            CollisionFlag_Explosion,
            "Rectangle",
            DamageType_Explosion,
            Direction_None,
            m_SourceActorId);
    }
}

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

        Point contactPoint = Point(areaDamageAABB.x + areaDamageAABB.w / 2, areaDamageAABB.y);
        if (dir == Direction_Left)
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
