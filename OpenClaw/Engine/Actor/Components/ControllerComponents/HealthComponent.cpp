#include "HealthComponent.h"
#include "PowerupComponent.h"
#include "../ControllableComponent.h"
#include "../../Actor.h"

#include "../../../Events/EventMgr.h"
#include "../../../Events/Events.h"

#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"
#include "../EnemyAI/EnemyAIComponent.h"

const char* HealthComponent::g_Name = "HealthComponent";

// I valori veri arrivano dal file dell'attore
HealthComponent::HealthComponent()
    :
    m_CurrentHealth(0),
    m_MaxHealth(10),
    m_IsController(false),
    m_bInvulnerable(false),
    m_bMeleeProtected(false),
    m_bHazardProtected(false)
{ }

bool HealthComponent::VInit(TiXmlElement* pData)
{
    if (TiXmlElement* pElem = pData->FirstChildElement("Health"))
    {
        m_CurrentHealth = std::stoi(pElem->GetText());
    }
    if (TiXmlElement* pElem = pData->FirstChildElement("MaxHealth"))
    {
        m_MaxHealth = std::stoi(pElem->GetText());
    }

    return true;
}

// Per Claw avvisa subito la barra in alto
void HealthComponent::VPostInit()
{
    if (MakeStrongPtr(m_pOwner->GetComponent<ClawControllableComponent>(ClawControllableComponent::g_Name)))
    {
        m_IsController = true;
    }

    BroadcastHealthChanged(0, m_CurrentHealth, DamageType_None, Point(0, 0), true);
}

TiXmlElement* HealthComponent::VGenerateXml()
{
    // TODO:
    return NULL;
}

static bool IsProjectileDamage(DamageType damageType)
{
    return damageType == DamageType_Bullet || damageType == DamageType_Magic || damageType == DamageType_Trident ||
        damageType == DamageType_SirenProjectile || damageType == DamageType_GabrielCannonBall;
}

// Vero se il colpo viene da un nemico vicino
static bool IsMeleeDamage(DamageType damageType, int sourceActorId)
{
    if (damageType == DamageType_None)
    {
        StrongActorPtr pSource = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(sourceActorId));
        return pSource && pSource->GetRawComponent<EnemyAIComponent>() != NULL;
    }
    return damageType == DamageType_MeleeAttack || damageType == DamageType_EnemyAura;
}

// Dopo un colpo Claw non puo' essere ferito per un po'
void HealthComponent::ProtectAfterHit(DamageType damageType, int sourceActorId)
{
    m_bMeleeProtected = true;
    if (!IsMeleeDamage(damageType, sourceActorId))
    {
        m_bHazardProtected = true;
    }
}

void HealthComponent::AddHealth(int32 health, DamageType damageType, Point impactPoint, int sourceActorId)
{
    if (health < 0 && (m_bMeleeProtected || m_bHazardProtected) && damageType != DamageType_DeathTile &&
        !IsProjectileDamage(damageType) &&
        (IsMeleeDamage(damageType, sourceActorId) ? m_bMeleeProtected : m_bHazardProtected))
    {
        return;
    }

    if ((m_bInvulnerable && health < 0) && (damageType != DamageType_DeathTile))
    {
        return;
    }

    if (g_pApp->GetGameCheats()->clawInvincible && health < 0)
    {
        if (MakeStrongPtr(m_pOwner->GetComponent<ClawControllableComponent>(ClawControllableComponent::g_Name)))
        {
            return;
        }
    }

    // MPKFA non salva da punte e burroni
    if (g_pApp->GetGameCheats()->clawGodMode && health < 0 && damageType != DamageType_DeathTile &&
        m_pOwner->GetRawComponent<ClawControllableComponent>() != NULL)
    {
        return;
    }

    // MPCULTIST: i nemici fanno cinque volte il danno
    if (g_pApp->GetGameCheats()->strongEnemies && health < 0 && m_pOwner->GetRawComponent<ClawControllableComponent>() != NULL)
    {
        StrongActorPtr pSource = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(sourceActorId));
        if (pSource && pSource->GetRawComponent<EnemyAIComponent>() != NULL)
        {
            health *= 5;
        }
    }

    // Il potere dell'invulnerabilita' ferma tutto, tranne punte mortali e burroni
    if (m_IsController && health < 0 && damageType != DamageType_DeathTile &&
        m_pOwner->GetRawComponent<PowerupComponent>(true)->HasPowerup(PowerupType_Invulnerability))
    {
        return;
    }

    // TODO: va contro lo schema subject-observer? Sembra strano
    m_IncomingDamage = health;
    if (AskCanResistDamage(damageType, impactPoint))
    {
        NotifyResistDamage(damageType, impactPoint);
        return;
    }

    int32 oldHealth = m_CurrentHealth;
    m_CurrentHealth += health;
    if (m_IsController && m_CurrentHealth < 0)
    {
        // La vita di Claw si ferma a zero
        m_CurrentHealth = 0;
    }
    if (m_CurrentHealth > m_MaxHealth)
    {
        m_CurrentHealth = m_MaxHealth;
    }

    if (oldHealth != m_CurrentHealth || 
        damageType == DamageType_SirenProjectile) // TODO: da sistemare meglio: il proiettile della sirena fa danno 0
    {
        BroadcastHealthChanged(oldHealth, m_CurrentHealth, damageType, impactPoint, sourceActorId);
    }
}

// Cambia la salute massima e quella di adesso nella stessa misura
void HealthComponent::ScaleHealth(double factor)
{
    m_MaxHealth = (int32)ceil(m_MaxHealth * factor);
    if (m_CurrentHealth > 0)
    {
        m_CurrentHealth = (int32)ceil(m_CurrentHealth * factor);
    }
}

// Cambia la salute senza che nessuno abbia colpito
void HealthComponent::SetCurrentHealth(int32 health)
{
    int32 oldHealth = m_CurrentHealth;
    m_CurrentHealth = health;
    if (m_CurrentHealth > m_MaxHealth)
    {
        m_CurrentHealth = m_MaxHealth;
    }

    if (oldHealth != m_CurrentHealth)
    {
        BroadcastHealthChanged(oldHealth, m_CurrentHealth, DamageType_None, Point(0, 0), INVALID_ACTOR_ID);
    }
}

void HealthComponent::BroadcastHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId, bool isInitial)
{
    NotifyHealthChanged(oldHealth, newHealth, damageType, impactPoint, sourceActorId);
    if (newHealth <= 0)
    {
        NotifyHealthBelowZero(damageType, sourceActorId);
    }

    // Si avvisa solo per la salute di chi e' comandato dal giocatore
    if (m_IsController)
    {
        shared_ptr<EventData_Updated_Health> pEvent(new EventData_Updated_Health(oldHealth, newHealth, isInitial));
        IEventMgr::Get()->VQueueEvent(pEvent);
    }
}

//=====================================================================================================================
// HealthSubject
//=====================================================================================================================

void HealthSubject::NotifyHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId)
{
    for (HealthObserver* pObserver : m_Observers)
    {
        pObserver->VOnHealthChanged(oldHealth, newHealth, damageType, impactPoint, sourceActorId);
    }
}

// La salute e' finita
void HealthSubject::NotifyHealthBelowZero(DamageType damageType, int sourceActorId)
{
    for (HealthObserver* pObserver : m_Observers)
    {
        pObserver->VOnHealthBelowZero(damageType, sourceActorId);
    }
}

// Il colpo e' stato parato
void HealthSubject::NotifyResistDamage(DamageType damageType, Point impactPoint)
{
    for (HealthObserver* pObserver : m_Observers)
    {
        pObserver->VOnResistDamage(damageType, impactPoint);
    }
}

// Chiede a chi segue la salute se il colpo si puo' parare
bool HealthSubject::AskCanResistDamage(DamageType damageType, Point impactPoint)
{
    for (HealthObserver* pObserver : m_Observers)
    {
        if (pObserver->VCanResistDamage(damageType, impactPoint))
        {
            return true;
        }
    }

    return false;
}