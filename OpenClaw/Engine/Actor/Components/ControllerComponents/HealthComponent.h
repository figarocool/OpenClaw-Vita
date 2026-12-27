#ifndef ___HEALTHCOMPONENT_H__
#define ___HEALTHCOMPONENT_H__

#include "../../ActorComponent.h"
#include "../../../Util/Subject.h"

class HealthObserver;
// Avvisa chi segue la salute di un attore
class HealthSubject : public Subject<HealthObserver>
{
public:
    void NotifyHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId);
    void NotifyHealthBelowZero(DamageType damageType, int sourceActorId);
    bool AskCanResistDamage(DamageType damageType, Point impactPoint);
    void NotifyResistDamage(DamageType damageType, Point impactPoint);
};

// Chi vuole sapere quando cambia la salute, o puo' parare un colpo
class HealthObserver
{
public:
    virtual void VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId) { }
    virtual void VOnHealthBelowZero(DamageType damageType, int sourceActorId) { }
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) { return false; }
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) { }
};

// Salute di Claw, dei nemici e degli oggetti che si rompono
class HealthComponent : public ActorComponent, public HealthSubject
{
public:
    HealthComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* data) override;
    virtual void VPostInit() override;
    virtual TiXmlElement* VGenerateXml() override;

    int32 GetHealth() { return m_CurrentHealth; }
    int GetMaxHealth() { return m_MaxHealth; }

    void AddHealth(int32 health, DamageType damageType, Point impactPoint, int sourceActorId);
    void SetCurrentHealth(int32 health);
    int32 GetCurrentHealth() { return m_CurrentHealth; }
    // Vero se il colpo che sta arrivando adesso lo ucciderebbe
    bool IsIncomingDamageLethal() const { return m_CurrentHealth + m_IncomingDamage <= 0; }
    bool HasMaxHealth() { return m_CurrentHealth >= m_MaxHealth; }
    // MPCULTIST: cambia vita e massimo insieme
    void ScaleHealth(double factor);
    void SetMaxHealth() { SetCurrentHealth(m_MaxHealth); }

    bool IsInvulnerable() { return m_bInvulnerable || m_bMeleeProtected || m_bHazardProtected; }
    void SetInvulnerable(bool invulnerable) { m_bInvulnerable = invulnerable; }

    // Dopo un colpo Claw e' protetto per un po'. Un colpo ravvicinato protegge solo
    // dagli altri colpi ravvicinati, gli altri proteggono anche da punte ed esplosioni; i proiettili passano sempre
    void ProtectAfterHit(DamageType damageType, int sourceActorId);
    void EndProtection() { m_bMeleeProtected = m_bHazardProtected = false; }

private:
    void BroadcastHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId, bool isInitial = false);

    bool m_IsController;
    bool m_bInvulnerable;
    bool m_bMeleeProtected;
    bool m_bHazardProtected;

    int32 m_MaxHealth;
    int32 m_CurrentHealth;
    int32 m_IncomingDamage = 0;
};

#endif
