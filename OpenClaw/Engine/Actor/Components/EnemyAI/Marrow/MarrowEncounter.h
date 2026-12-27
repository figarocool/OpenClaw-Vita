#ifndef __MARROW_ENCOUNTER_H__
#define __MARROW_ENCOUNTER_H__

#include "../EnemyAIStateComponent.h"
#include "../../TriggerComponents/TriggerComponent.h"

class EnemyBrain;

enum MarrowActionType
{
    MarrowActionType_None,
};

typedef BossAction<MarrowActionType> MarrowAction;

typedef std::vector<MarrowAction> MarrowActionList;

class MarrowParrotAIStateComponent;
class FollowableComponent;
// Il capitano Marrow. Combatte insieme al suo pappagallo
class MarrowAIStateComponent : public  BaseBossAIStateComponennt, public AnimationObserver
{
public:
    MarrowAIStateComponent();
    virtual ~MarrowAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;

    // Funzioni di EnemyAIStateComponent
    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override;
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override;
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_BrainMarrow; }

    virtual void VUpdate(uint32 msDiff) override;

    // Il nemico puo' entrare in questo stato?
    virtual bool VCanEnter() override;

    //virtual int VGetPriority() override;

    // Funzioni di AnimationObserver
    virtual void VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame) override;
    virtual void VOnAnimationLooped(Animation* pAnimation) override;

    // Funzioni di HealthObserver
    virtual void VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId) override;

    // E' Marrow a dirigere lo scontro
    void OnCanActivateFloor();

protected:
    virtual void VOnBossFightStarted() override;
    virtual void VOnBossFightEnded(bool isBossDead) override;

private:

    int m_ReqDamageToTransition;

    

    //------------------------------------
    void OnQuarterHealthGone();

    AnimationComponent* m_pAnimationComponent;
    FollowableComponent* m_pQuestionMark;

    MarrowActionList m_GabrielActionList;
};

// Il pappagallo porta Marrow da una parte all'altra, poi vola in giro e scende in picchiata su Claw.
// Dopo tre colpi torna sul trespolo, e il pavimento si richiude
class MarrowParrotAIStateComponent : public BaseEnemyAIStateComponent, public HealthObserver
{
    enum ParrotState
    {
        ParrotState_Idle,
        ParrotState_FlyToMarrow,
        ParrotState_CarryMarrow,
        ParrotState_FlyAbout,
        ParrotState_Dive,
        ParrotState_Strike,
        ParrotState_Hit,
        ParrotState_FlyToIdle,
    };

public:
    MarrowParrotAIStateComponent();
    virtual ~MarrowParrotAIStateComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VDelegateInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

    // Funzioni di EnemyAIStateComponent
    virtual void VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState) override { m_IsActive = true; }
    virtual void VOnStateLeave(BaseEnemyAIStateComponent* pNextState) override { m_IsActive = false; }
    virtual EnemyAIState VGetStateType() const override { return EnemyAIState_BrainMarrowParrot; }
    virtual bool VCanEnter() override { return true; }

    // HealthObserver API: non muore mai, i colpi si contano e basta
    virtual bool VCanResistDamage(DamageType damageType, Point impactPoint) override { return true; }
    virtual void VOnResistDamage(DamageType damageType, Point impactPoint) override;

    // Vero da quando solleva Marrow a quando torna sul trespolo
    bool IsFloorOpen() const { return m_bFloorOpen; }

private:
    void BossFightStartedDelegate(IEventDataPtr pEvent);
    void BossFightEndedDelegate(IEventDataPtr pEvent);

    void SetState(ParrotState state, const char* pAnimation);
    void SitOnPerch();
    void FlyToMarrow();
    void CarryMarrow();
    void FlyAbout();
    void Dive();
    void Strike();
    void FlyToIdle();
    void MoveAt(const Point& target, double speed);
    void Throw(const Point& target, double gravity);
    bool HasPassed(double x) const;
    void Look(bool bRight);
    void Sound(const char* pName);

    // Dai dati del livello
    Point m_Min;
    Point m_Max;

    Point m_Perch;
    Point m_Position;
    Point m_Speed;
    Point m_Target;
    Point m_MarrowDelta;
    double m_Gravity;
    ParrotState m_State;
    int m_StateTime;
    int m_VoiceTime;
    int m_Hits;
    bool m_bFighting;
    bool m_bFloorOpen;
    bool m_bHasHitClaw;

    EnemyBrain* m_pMarrow;
    ActorRenderComponent* m_pRender;
};

// Una delle due meta' del pavimento
class MarrowFloorComponent : public ActorComponent
{
public:
    MarrowFloorComponent();
    virtual ~MarrowFloorComponent();

    static const char* g_Name;
    virtual const char* VGetName() const override { return g_Name; }

    virtual bool VInit(TiXmlElement* pData) override;
    virtual void VPostInit() override;
    virtual void VUpdate(uint32 msDiff) override;

private:
    void BossFightEndedDelegate(IEventDataPtr pEvent);

    int m_MinX;
    int m_MaxX;
    int m_Speed;
    bool m_bOpensRight;
    Point m_Start;
    bool m_bOpen;
    bool m_bMoving;
};

#endif
