#include "ProjectileSpawnerComponent.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "PositionComponent.h"
#include "../../UserInterface/HumanView.h"
#include "RenderComponent.h"
#include "../../Physics/ClawPhysics.h"

const char* ProjectileSpawnerComponent::g_Name = "ProjectileSpawnerComponent";

ProjectileSpawnerComponent::ProjectileSpawnerComponent()
    :
    m_ActorsInTriggerArea(0),
    m_bReady(false),
    m_StartDelayLeft(0),
    m_PauseLeft(0),
    m_FirePeriod(0),
    m_NextFireTime(0)
{

}

ProjectileSpawnerComponent::~ProjectileSpawnerComponent()
{

}

// Legge che colpo tira, ogni quanto e verso dove
bool ProjectileSpawnerComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    m_Properties.LoadFromXml(pData, true);

    m_StartDelayLeft = m_Properties.startSpawnDelay;
    ParseValueFromXmlElem(&m_FirePeriod, pData->FirstChildElement("FirePeriod"));

    return true;
}

TiXmlElement* ProjectileSpawnerComponent::VGenerateXml()
{
    return m_Properties.ToXml();
}

// Alcuni lanciatori non si vedono finche' non tirano
void ProjectileSpawnerComponent::VPostInit()
{
    m_pAnimationComponent = 
        MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>()).get();
    m_pARC = m_pOwner->GetRawComponent<ActorRenderComponent>(true);
    assert(m_pAnimationComponent != NULL);

    if (m_Properties.idleAnim == "INVISIBLE")
    {
        m_pARC->SetVisible(false);
        m_pAnimationComponent->PauseAnimation();
    }
    else
    {
        m_pAnimationComponent->SetAnimation(m_Properties.idleAnim);
    }

    shared_ptr<TriggerComponent> pTriggerComponent = 
        MakeStrongPtr(m_pOwner->GetComponent<TriggerComponent>());
    assert(pTriggerComponent != nullptr);

    m_pAnimationComponent->AddObserver(this);
    pTriggerComponent->AddObserver(this);
}

// Aggiunge la zona in cui deve entrare Claw per far partire i colpi
void ProjectileSpawnerComponent::VPostPostInit()
{
    if (!m_Properties.triggerAreaSize.IsZeroXY() && !m_Properties.isAlwaysOn)
    {
        ActorFixtureDef fixtureDef;
        fixtureDef.collisionShape = "Rectangle";
        fixtureDef.fixtureType = FixtureType_Trigger;
        fixtureDef.size = m_Properties.triggerAreaSize;
        fixtureDef.offset = m_Properties.triggerAreaOffset;
        fixtureDef.collisionMask = m_Properties.triggerCollisionMask;
        fixtureDef.collisionFlag = CollisionFlag_Trigger;
        fixtureDef.isSensor = true;

        g_pApp->GetGameLogic()->VGetGamePhysics()->VAddActorFixtureToBody(m_pOwner->GetGUID(), &fixtureDef);
    }
}

void ProjectileSpawnerComponent::VUpdate(uint32 msDiff)
{
    if (m_Properties.idleAnim == "INVISIBLE")
    {
        if (IsFiring() || m_PauseLeft > 0)
        {
            m_PauseLeft -= msDiff;
            m_bReady = m_PauseLeft <= 0;
            return;
        }
        if (m_ActorsInTriggerArea <= 0)
        {
            // Chi entra di nuovo aspetta un'altra volta il primo colpo
            m_StartDelayLeft = m_Properties.startSpawnDelay;
            m_bReady = false;
            return;
        }
    }

    if (!m_bReady)
    {
        m_StartDelayLeft -= msDiff;
        if (m_StartDelayLeft <= 0)
        {
            m_bReady = true;
        }
    }

    TryToFire();
}

// Claw e' entrato nella zona: comincia a tirare
void ProjectileSpawnerComponent::VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType)
{
    m_ActorsInTriggerArea++;
    if (m_Properties.idleAnim != "INVISIBLE")
    {
        m_pARC->SetVisible(true);
        TryToFire();
    }
    assert(m_ActorsInTriggerArea >= 0);
}

void ProjectileSpawnerComponent::VOnActorLeftTrigger(Actor* pActorWhoLeft, FixtureType triggerType)
{
    m_ActorsInTriggerArea--;
    assert(m_ActorsInTriggerArea >= 0);
}

// Finito un tiro si prepara al prossimo
void ProjectileSpawnerComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (pAnimation->GetName() == m_Properties.fireAnim && m_Properties.projectileSpawnAnimFrameIdx == 0)
    {
        SpawnProjectile();
    }

    if (m_Properties.idleAnim == "INVISIBLE")
    {
        m_pARC->SetVisible(false);
        m_pAnimationComponent->PauseAnimation();
        m_PauseLeft = m_Properties.minSpawnDelay;
        return;
    }
    else
    {
        m_pAnimationComponent->SetAnimation(m_Properties.idleAnim);
    }

    TryToFire();
}

void ProjectileSpawnerComponent::SpawnProjectile()
{
    assert(g_pApp->GetHumanView() && g_pApp->GetHumanView()->GetCamera());

    // Guarda se il proiettile nasce vicino a quello che si vede.
    // Se e' lontano non si sente e non interessa
    Point projectilePos = m_pOwner->GetPositionComponent()->GetPosition();
    if (g_pApp->GetHumanView()->GetCamera()->IntersectsWithPoint(projectilePos, 1.25f))
    {
        // Crea il proiettile
        Point projectilePosition = m_pOwner->GetPositionComponent()->GetPosition() + m_Properties.projectileSpawnOffset;
        StrongActorPtr pProjectile = ActorTemplates::CreateActor_Projectile(
            m_Properties.projectileProto,
            projectilePosition,
            m_Properties.projectileDirection,
            m_pOwner->GetGUID());

        if (pProjectile && m_Properties.projectileSpeed > 0)
        {
            // Il verso lo decide gia' il prototipo
            shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
            double speed = m_Properties.projectileSpeed / METERS_TO_PIXELS;
            Point velocity = pPhysics->VGetVelocity(pProjectile->GetGUID());
            const double length = sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
            if (length > DBL_EPSILON)
            {
                pPhysics->VSetLinearSpeed(pProjectile->GetGUID(), Point(velocity.x / length * speed, velocity.y / length * speed));
            }
        }
    }
}

void ProjectileSpawnerComponent::VOnAnimationFrameChanged(
    Animation* pAnimation, 
    AnimationFrame* pLastFrame, 
    AnimationFrame* pNewFrame)
{
    if (m_Properties.idleAnim == "INVISIBLE" && !m_pARC->IsVisible())
    {
        return;
    }

    if (m_Properties.projectileSpawnAnimFrameIdx == pNewFrame->idx)
    {
        //assert(m_Properties.projectileSpawnAnimFrameIdx != 0);
        if (m_Properties.projectileSpawnAnimFrameIdx == 0)
        {
            return;
        }
        
        SpawnProjectile();
    }
}

// Il lanciatore nascosto appare quando comincia a tirare
void ProjectileSpawnerComponent::VOnAnimationEndedDelay(Animation* pAnimation)
{
    if (m_Properties.idleAnim == "INVISIBLE")
    {
        m_pARC->SetVisible(true);
    }
}

bool ProjectileSpawnerComponent::TryToFire()
{
    if (!m_bReady)
    {
        return false;
    }

    /*if (m_Properties.idleAnim == "INVISIBLE" && (m_Properties.isAlwaysOn || m_ActorsInTriggerArea > 0))
    {
        m_pARC->SetVisible(true);
    }*/

    // Se sta gia' sparando non fa niente
    if (IsFiring())
    {
        return false;
    }

    if (m_FirePeriod > 0)
    {
        const uint32 now = g_pApp->GetGameLogic()->GetLevelTime();
        if (now < m_NextFireTime)
        {
            return false;
        }
        m_NextFireTime = now + m_FirePeriod;
        m_pAnimationComponent->SetAnimation(m_Properties.fireAnim);
        m_pAnimationComponent->ResumeAnimation();
        return true;
    }

    // Se puo' sparare, spara
    if ((m_Properties.isAlwaysOn || m_ActorsInTriggerArea > 0))
    {
        m_pAnimationComponent->SetAnimation(m_Properties.fireAnim);
        if (m_Properties.idleAnim == "INVISIBLE")
        {
            m_pAnimationComponent->ResetAnimation();
            m_pAnimationComponent->ResumeAnimation();
            m_pARC->SetVisible(true);
            return true;
        }
        m_pAnimationComponent->ResumeAnimation();
        int randDelay = Util::GetRandomNumber(m_Properties.minSpawnDelay, m_Properties.maxSpawnDelay);
        m_pAnimationComponent->SetDelay(randDelay);
        return true;
    }
    else
    {
        if (m_Properties.idleAnim == "INVISIBLE")
        {
            m_pARC->SetVisible(false);
            m_pAnimationComponent->PauseAnimation();
        }
        else
        {
            m_pAnimationComponent->SetAnimation(m_Properties.idleAnim);
        }
    }

    return false;
}

bool ProjectileSpawnerComponent::IsFiring()
{ 
    return (m_pAnimationComponent->GetCurrentAnimationName() == m_Properties.fireAnim) &&
        !m_pAnimationComponent->GetCurrentAnimation()->IsPaused();
}