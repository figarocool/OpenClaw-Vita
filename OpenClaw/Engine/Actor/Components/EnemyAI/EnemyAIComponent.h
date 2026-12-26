#ifndef __ENEMY_AI_COMPONENT_H__
#define __ENEMY_AI_COMPONENT_H__

#include "../../../SharedDefines.h"
#include "../../ActorComponent.h"

#include "../ControllerComponents/HealthComponent.h"
#include "EnemyAIStateComponent.h"

class BaseEnemyAIStateComponent;
class PositionComponent;
class ActorRenderComponent;
class EnemyBrain;

typedef std::map<std::string, BaseEnemyAIStateComponent*> EnemyStateMap;

class EnemyAIComponent : public ActorComponent, public HealthObserver
{
public:
    EnemyAIComponent();
    ~EnemyAIComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VPostPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual TiXmlElement* VGenerateXml() override { return NULL; }

    void RegisterState(std::string stateName, BaseEnemyAIStateComponent* pState) { m_StateMap[stateName] = pState; }

    virtual void VOnHealthBelowZero(DamageType damageType, int sourceActorId) override;
    virtual void VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId) override;
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) override;
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) override;

    // bool TryFindClosestHostileActorOffset(Point& outOffset);

    // Si vede, o manca al massimo "margin" punti per vederlo
    bool IsOnScreen(int margin = 0);
    bool TryPlaySpeechSound(int chance, const SoundList& speechSounds);

    //void OnStateCanFinish();
    bool EnterBestState(bool canForceEnter);

    const SoundList& GetTakeDamageSounds() const { return m_TakeDamageSounds; }
    const SoundList& GetMeleeAttackSounds() const { return m_MeleeAttackSounds; }
    const SoundList& GetRangedAttackSounds() const { return m_RangedAttackSounds; }
    const SoundList& GetDeathSounds() const { return m_DeathSounds; }
    const SoundList& GetQuotToHostileUnitSounds() const { return m_QuoteToHostileUnitSounds; }

    BaseEnemyAIStateComponent* GetCurrentState();

    // While lifted by Claw the enemy does not think at all, no state can be entered
    void SetLifted(bool bLifted);
    bool IsLifted() const { return m_bLifted; }
    bool IsDead() const { return m_bDead; }

    // Chi ha il cervello originale decide tutto li', danni compresi
    void SetBrain(EnemyBrain* pBrain) { m_pBrain = pBrain; }
    EnemyBrain* GetBrain() const { return m_pBrain; }

private:
    void LeaveAllStates(BaseEnemyAIStateComponent* pNextState);
    bool HasState(const std::string &stateName);
    bool HasState(EnemyAIState state);
    void EnterState(const std::string &stateName);
    void EnterState(EnemyAIState state);
    void EnterState(BaseEnemyAIStateComponent* pState);
    void AcquireStateLock(BaseEnemyAIStateComponent* pNewState);
    BaseEnemyAIStateComponent* GetState(EnemyAIState state);

    bool m_bInitialized;
    bool m_bDead;
    Point m_DeathSpeed;     // Punti al secondo
    bool m_bHasStateLock;
    bool m_bLifted;
    EnemyStateMap m_StateMap;
    EnemyBrain* m_pBrain;

    int m_TimeSinceLastSpeechSound;
    int m_MinTimeIntervalForSpeechSound;

    std::string m_DeathAnimation;
    // Falso: resta dov'e' a eseguire l'animazione di morte invece di cadere fuori dallo schermo
    bool m_bFallAfterDeath;

    shared_ptr<PositionComponent> m_pPositionComponent;
    shared_ptr<ActorRenderComponent> m_pRenderComponent;

    // Davanti o dietro a Claw, secondo chi ha i piedi piu' in basso
    void UpdateDepth();
    bool m_bDepthFollowsClaw;
    int m_DepthOffset;

    void PlayHitSounds(DamageType damageType);

    SoundList m_TakeDamageSounds;
    SoundList m_MeleeAttackSounds;
    SoundList m_RangedAttackSounds;
    SoundList m_DeathSounds;
    SoundList m_QuoteToHostileUnitSounds;
};

#endif
