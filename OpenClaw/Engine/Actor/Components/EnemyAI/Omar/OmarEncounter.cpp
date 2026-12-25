#include "OmarEncounter.h"

#include "../EnemyAIComponent.h"
#include "../../ControllerComponents/HealthComponent.h"
#include "../../ControllerComponents/PowerupComponent.h"
#include "../../EncounterUtil.h"
#include "../../AIComponents/ProjectileAIComponent.h"
#include "../../PhysicsComponent.h"
#include "../../PositionComponent.h"
#include "../../RenderComponent.h"

#include "../../../../Events/EventMgr.h"
#include "../../../../Events/Events.h"
#include "../../../../GameApp/BaseGameApp.h"
#include "../../../../GameApp/BaseGameLogic.h"

const char* OmarAIStateComponent::g_Name = "OmarAIStateComponent";

static const std::string OMAR_SOUNDS = "/LEVEL14/SOUNDS/OMAR/";

// Posizioni del gioco originale
static const Point SHIELD_SPOT_RIGHT(42250, 2475);
static const Point SHIELD_SPOT_LEFT(41400, 2475);
static const Point MAGIC_SPOT_RIGHT(42320, 1067);
static const Point MAGIC_SPOT_LEFT(41325, 1067);
static const Point FIRE_SWORD_SPOT(39969, 2588);
static const Point ICE_SWORD_SPOT(43561, 2739);

static const double SHIELD_RADIUS = 80;
static const double SHIELD_SPEED = 240; // Gradi al secondo
static const int SHIELD_DAMAGE = 50;
static const int TELEPORT_TIME = 2000;
static const int SWORD_WOUND = 25;

OmarAIStateComponent::OmarAIStateComponent()
    :
    BaseBossAIStateComponennt("OmarAIStateComponent"),
    m_bSecondPart(false),
    m_bIceShield(false),
    m_bCastingMagic(false),
    m_bShotDone(false),
    m_bLeftSpot(false),
    m_TeleportLeft(0),
    m_AttackCooldown(0),
    m_SwordTimer(0),
    m_ShieldAngle(0),
    m_ShieldSoundLeft(0),
    m_FireSwordId(INVALID_ACTOR_ID),
    m_IceSwordId(INVALID_ACTOR_ID)
{ }

bool OmarAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_GemPosition, pData->FirstChildElement("GemPosition"), "x", "y");
    return BaseBossAIStateComponennt::VDelegateInit(pData);
}

void OmarAIStateComponent::VPostInit()
{
    BaseBossAIStateComponennt::VPostInit();
    m_pAnimationComponent->AddObserver(this);
}

void OmarAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
}

void OmarAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
}

//=====================================================================================================================
// Scudo
//=====================================================================================================================

void OmarAIStateComponent::RemoveShield()
{
    for (uint32 actorId : m_ShieldActors)
    {
        EncounterUtil::DestroyActor(actorId);
    }
    m_ShieldActors.clear();
    m_ShieldSoundLeft = 0;
}

void OmarAIStateComponent::CreateShield()
{
    RemoveShield();
    for (int shieldIdx = 0; shieldIdx < SHIELD_COUNT; shieldIdx++)
    {
        StrongActorPtr pShield = ActorTemplates::CreateActor(
            m_bIceShield ? ActorPrototype_Level14_IceShield : ActorPrototype_Level14_FireShield,
            m_pPositionComponent->GetPosition());
        if (pShield)
        {
            m_ShieldActors.push_back(pShield->GetGUID());
        }
    }
}

void OmarAIStateComponent::UpdateShield(uint32 msDiff)
{
    if (m_ShieldActors.empty())
    {
        CreateShield();
    }

    // Lo scudo ronza finche' c'e'
    m_ShieldSoundLeft -= msDiff;
    if (m_ShieldSoundLeft <= 0)
    {
        const std::string sound = OMAR_SOUNDS + "ENERGYLOOP.WAV";
        Util::PlaySimpleSound(sound);
        m_ShieldSoundLeft = (std::max)(100, Util::GetSoundDurationMs(sound));
    }

    // Lo scudo di ghiaccio gira al contrario
    m_ShieldAngle += (m_bIceShield ? -1 : 1) * SHIELD_SPEED * msDiff / 1000.0;
    m_ShieldAngle = fmod(m_ShieldAngle, 360.0);

    Point center = m_pPositionComponent->GetPosition();
    for (size_t shieldIdx = 0; shieldIdx < m_ShieldActors.size(); shieldIdx++)
    {
        StrongActorPtr pShield = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(m_ShieldActors[shieldIdx]));
        if (!pShield)
        {
            continue;
        }

        double angle = (m_ShieldAngle + shieldIdx * 360.0 / SHIELD_COUNT) * M_PI / 180.0;
        Point position(center.x + cos(angle) * SHIELD_RADIUS, center.y + sin(angle) * SHIELD_RADIUS);
        EncounterUtil::MoveActor(pShield.get(), position);
        if (EncounterUtil::GetClaw())
        {
            ProjectileAIComponent::DestroyInArea(EncounterUtil::MakeArea(position, -14, -6, 12, 21), EncounterUtil::GetClaw()->GetGUID());
        }
        EncounterUtil::HitClaw(EncounterUtil::MakeArea(position, -14, -6, 12, 21), SHIELD_DAMAGE, m_pOwner->GetGUID());
    }
}

//=====================================================================================================================
// Spade: ricompaiono finche' servono, altrimenti lo scontro non si potrebbe finire
//=====================================================================================================================

void OmarAIStateComponent::UpdateSwords(uint32 msDiff)
{
    m_SwordTimer -= msDiff;
    if (m_SwordTimer > 0 || !EncounterUtil::IsClawAlive())
    {
        return;
    }
    m_SwordTimer = 1000;

    PowerupComponent* pPowerups = EncounterUtil::GetClaw()->GetRawComponent<PowerupComponent>(true);
    BaseGameLogic* pLogic = g_pApp->GetGameLogic();

    if (!MakeStrongPtr(pLogic->VGetActor(m_FireSwordId)) && !pPowerups->HasPowerup(PowerupType_FireSword))
    {
        StrongActorPtr pSword = ActorTemplates::CreateActorPickup(PickupType_Powerup_FireSword, FIRE_SWORD_SPOT, true);
        m_FireSwordId = pSword ? pSword->GetGUID() : INVALID_ACTOR_ID;
    }
    if (!MakeStrongPtr(pLogic->VGetActor(m_IceSwordId)) && !pPowerups->HasPowerup(PowerupType_FrostSword))
    {
        StrongActorPtr pSword = ActorTemplates::CreateActorPickup(PickupType_Powerup_FrostSword, ICE_SWORD_SPOT, true);
        m_IceSwordId = pSword ? pSword->GetGUID() : INVALID_ACTOR_ID;
    }
}

//=====================================================================================================================
// Spostamento
//=====================================================================================================================

void OmarAIStateComponent::StartTeleport(const Point& destination)
{
    m_Destination = destination;
    m_TeleportLeft = TELEPORT_TIME;
    m_bCastingMagic = false;
    m_pAnimationComponent->SetAnimation("home");
    Util::PlaySimpleSound(OMAR_SOUNDS + "SKYTHUNDER.WAV");
}

void OmarAIStateComponent::FinishTeleport()
{
    m_TeleportLeft = 0;
    m_pRenderComponent->SetVisible(true);
    EncounterUtil::MoveActor(m_pOwner.get(), m_Destination);
    m_AttackCooldown = 500;

    if (!m_bSecondPart)
    {
        CreateShield();
    }
}

//=====================================================================================================================
// Aggiornamento
//=====================================================================================================================

void OmarAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive)
    {
        return;
    }

    if (!m_bBossFightStarted)
    {
        if (EncounterUtil::IsNearCamera(m_pPositionComponent->GetPosition(), 2.0f))
        {
            UpdateShield(msDiff);
        }
        return;
    }

    if (m_TeleportLeft > 0)
    {
        // Lampeggia ogni 30 ms
        m_TeleportLeft -= msDiff;
        m_pRenderComponent->SetVisible((m_TeleportLeft / 30) % 2 == 0);
        if (m_TeleportLeft <= 0)
        {
            FinishTeleport();
        }
        return;
    }

    Point position = m_pPositionComponent->GetPosition();
    Point clawOffset = EncounterUtil::GetClawPosition() - position;
    if (!m_bCastingMagic)
    {
        m_pRenderComponent->SetMirrored(clawOffset.x > 0);
    }
    EncounterUtil::HitClaw(EncounterUtil::MakeArea(position, -11, -47, 23, 61), 30, m_pOwner->GetGUID());

    if (!m_bSecondPart)
    {
        UpdateShield(msDiff);
        UpdateSwords(msDiff);
        return;
    }

    m_AttackCooldown -= msDiff;
    if (!m_bCastingMagic && m_AttackCooldown <= 0 && EncounterUtil::IsClawAlive() &&
        fabs(clawOffset.y) < 50 && fabs(clawOffset.x) < 700)
    {
        m_bCastingMagic = true;
        m_bShotDone = false;
        EncounterUtil::PlayAnimation(m_pAnimationComponent, "strike3");
    }
}

void OmarAIStateComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    if (!m_IsActive || !m_bCastingMagic || m_bShotDone || pNewFrame->imageId != 215)
    {
        return;
    }

    m_bShotDone = true;
    bool bRight = m_pRenderComponent->IsMirrored();
    ActorTemplates::CreateActor_Projectile(
        ActorPrototype_Level14_OmarProjectile,
        m_pPositionComponent->GetPosition() + Point(bRight ? 65 : -65, -20),
        bRight ? Direction_Right : Direction_Left,
        m_pOwner->GetGUID());
    Util::PlaySimpleSound(OMAR_SOUNDS + "ENERGYBALL.WAV");
}

void OmarAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_IsActive && m_bCastingMagic)
    {
        m_bCastingMagic = false;
        m_AttackCooldown = 800;
        m_pAnimationComponent->SetAnimation("home");
    }
}

//=====================================================================================================================
// Colpi ricevuti
//=====================================================================================================================

bool OmarAIStateComponent::VCanResistDamage(DamageType damageType, Point impactPoint)
{
    return !m_bBossFightStarted || !m_bSecondPart || m_TeleportLeft > 0;
}

void OmarAIStateComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    if (!m_IsActive || !m_bBossFightStarted || m_bSecondPart || m_TeleportLeft > 0)
    {
        return;
    }

    HealthComponent* pHealth = m_pOwner->GetRawComponent<HealthComponent>(true);
    DamageType effectiveSword = m_bIceShield ? DamageType_FireSword : DamageType_FrostSword;
    if (damageType != effectiveSword)
    {
        // Ogni altro colpo gli ridà forza
        pHealth->SetCurrentHealth(pHealth->GetHealth() + SWORD_WOUND);
        Util::PlaySimpleSound(OMAR_SOUNDS + "00520004.WAV");
        return;
    }

    ActorTemplates::CreateSingleAnimation(impactPoint, AnimationType_RedHitPoint);
    RemoveShield();

    if (pHealth->GetHealth() > SWORD_WOUND)
    {
        pHealth->SetCurrentHealth(pHealth->GetHealth() - SWORD_WOUND);
        m_bIceShield = !m_bIceShield;
        Util::PlaySimpleSound(OMAR_SOUNDS + (Util::RollDice(50) ? "00520014.WAV" : "00520015.WAV"));
        StartTeleport(m_bIceShield ? SHIELD_SPOT_LEFT : SHIELD_SPOT_RIGHT);
    }
    else
    {
        // Perde lo scudo per sempre e sale in cima con la vita piena
        m_bSecondPart = true;
        m_bLeftSpot = false;
        pHealth->SetMaxHealth();
        Util::PlaySimpleSound(OMAR_SOUNDS + "00520008.WAV");
        StartTeleport(MAGIC_SPOT_RIGHT);
    }
}

void OmarAIStateComponent::VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId)
{
    BaseBossAIStateComponennt::VOnHealthChanged(oldHealth, newHealth, damageType, impactPoint, sourceActorId);

    // Le variazioni decise qui dentro hanno DamageType_None
    if (!m_IsActive || !m_bBossFightStarted || !m_bSecondPart ||
        damageType == DamageType_None || newHealth >= oldHealth || newHealth <= 0)
    {
        return;
    }

    // Nella seconda parte ogni colpo vale doppio
    int remaining = newHealth - (oldHealth - newHealth);
    if (remaining > 0)
    {
        m_bLeftSpot = !m_bLeftSpot;
        StartTeleport(m_bLeftSpot ? MAGIC_SPOT_LEFT : MAGIC_SPOT_RIGHT);
        Util::PlaySimpleSound(OMAR_SOUNDS + "00520010.WAV");
    }
    m_pOwner->GetRawComponent<HealthComponent>(true)->SetCurrentHealth(remaining);
}

//=====================================================================================================================
// Inizio e fine dello scontro
//=====================================================================================================================

void OmarAIStateComponent::Reset()
{
    m_bSecondPart = false;
    m_bIceShield = false;
    m_bCastingMagic = false;
    m_TeleportLeft = 0;
    m_pRenderComponent->SetVisible(true);
    RemoveShield();
}

void OmarAIStateComponent::VOnBossFightStarted()
{
    // Per rinnovare i contatti dopo la morte di Claw
    g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());

    Reset();
    EncounterUtil::MoveActor(m_pOwner.get(), SHIELD_SPOT_RIGHT);
    m_pAnimationComponent->SetAnimation("home");
}

void OmarAIStateComponent::VOnBossFightEnded(bool isBossDead)
{
    if (isBossDead)
    {
        m_pRenderComponent->SetVisible(true);
        RemoveShield();
        Util::PlaySimpleSound(OMAR_SOUNDS + "THENFALL.WAV");
        Util::PlaySimpleSound(SOUND_GAME_AMULET_RISE);
        ActorTemplates::CreateActor(ActorPrototype_Level14_BossGem, m_GemPosition);
    }
    else
    {
        Reset();
        g_pApp->GetGameLogic()->VGetGamePhysics()->VDeactivate(m_pOwner->GetGUID());
    }
}
