#pragma once

#include "../EnemyAIStateComponent.h"
#include "../../AnimationComponent.h"

// Re Aquatis (livello 12). Le armi non gli fanno niente: bisogna far esplodere la crepa
// con la dinamite, cosi' cade una stalattite sulla sua testa. Alla quinta muore.
class AquatisAIStateComponent : public BaseBossAIStateComponennt, public AnimationObserver
{
public:
    AquatisAIStateComponent();
    virtual ~AquatisAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    // Il boss del livello in corso, NULL se non c'e'
    static AquatisAIStateComponent* GetInstance() { return s_pInstance; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;

    // Funzioni di EnemyAIStateComponent
    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override;
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_BrainAquatis; }
    virtual void VUpdate(uint32 msDiff) override;
    virtual bool VCanEnter() override { return true; }

    // Funzioni di AnimationObserver
    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    // Funzioni di HealthObserver
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) override { return true; }
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) override;

    // Chiamate dalla crepa e dalle stalattiti
    void StartEarthquake();
    void OnHitByStalactite();
    double GetHeadY();
    Point GetPosition();

    bool IsFighting() const { return m_bBossFightStarted && !m_bDead; }
    bool IsInFrenzy() const { return m_FrenzyLeft > 0; }
    bool IsDead() const { return m_bDead; }

protected:
    virtual void VOnBossFightStarted() override;
    virtual void VOnBossFightEnded(bool isBossDead) override;

private:
    enum Phase { Phase_Idle, Phase_HighPunch, Phase_LowPunch, Phase_Scared, Phase_Hurt, Phase_Flinch };

    void SetPhase(Phase phase, const std::string& animation, int duration);
    void Idle();
    void Punch(bool isHigh);
    void Scare();
    void Speak();

    static AquatisAIStateComponent* s_pInstance;

    Phase m_Phase;
    int m_TimeLeft;
    Uint32 m_VoiceEnd;      // Quando finisce la frase in corso
    int m_FrenzyLeft;
    int m_StalactiteTimer;  // Minore di zero: nessuna stalattite in arrivo
    int m_NextStalactite;
    bool m_bHitDone;
    bool m_bLastPunchHigh;
    bool m_bWaitStalactite; // Spaventato dal terremoto e non dai colpi
    int m_Invulnerable;
    int m_Flinches;         // Al terzo colpo di fila si spaventa
    SDL_Rect m_BodyArea;    // Chi lo tocca si fa male
    bool m_bDead;
    Point m_GemPosition;
};

// Crepa nel muro: un'esplosione vicina fa partire il terremoto
class AquatisCrackComponent : public ActorComponent
{
public:
    AquatisCrackComponent() { }
    virtual ~AquatisCrackComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override { return true; }
    virtual void VPostInit() override { s_pInstance = this; }

    // Avvisa la crepa, se c'e', di ogni esplosione
    static void NotifyExplosion(const Point& position);
    // Vero se in quel punto la dinamite tocca il re o la crepa: deve scoppiare subito
    static bool IsTouching(const Point& position);

private:
    static AquatisCrackComponent* s_pInstance;
};

// Dinamite che ricompare quando Claw non ne ha piu'
class AquatisDynamiteComponent : public ActorComponent
{
public:
    AquatisDynamiteComponent() : m_TimeLeft(0), m_bAvailable(false) { }

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override { return true; }
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

private:
    int m_TimeLeft;
    bool m_bAvailable;
    int m_LastDynamite {-1}; // Quante ne aveva Claw all'ultima comparsa
};

// Tentacolo: sferza Claw o lo afferra, tagliato ricresce dopo un po'
class AquatisTentacleStateComponent : public BaseEnemyAIStateComponent, public AnimationObserver, public HealthObserver
{
public:
    AquatisTentacleStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override { return true; }
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override { m_IsActive = false; }
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_Patrolling; }
    virtual bool VCanEnter() override { return true; }

    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    // Il tentacolo non muore davvero: ogni colpo lo taglia e poi ricresce
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) override { return true; }
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) override;

private:
    enum Phase { Phase_Idle, Phase_Swipe, Phase_Reach, Phase_Hold, Phase_Dying, Phase_Cut, Phase_Growing };

    void SetPhase(Phase phase, const std::string& animation, int duration);

    Phase m_Phase;
    int m_TimeLeft;
    int m_HoldTime;
    int m_HoldDamage;
    int m_KeyPresses;
    bool m_bHitDone;
};
