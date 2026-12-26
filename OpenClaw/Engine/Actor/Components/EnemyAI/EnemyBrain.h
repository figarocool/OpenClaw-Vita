#ifndef __ENEMY_BRAIN_H__
#define __ENEMY_BRAIN_H__

#include "../../../SharedDefines.h"

class Actor;
class PhysicsComponent;
class PositionComponent;
class AnimationComponent;
class ActorRenderComponent;
class EnemyAIComponent;
class ClawControllableComponent;
struct AnimationFrame;

// I nemici umani del gioco originale. Ognuno ha le sue abitudini
enum EnemyKind
{
    EnemyKind_Officer,
    EnemyKind_Soldier,
    EnemyKind_CutThroat,
    EnemyKind_RobberThief,
    EnemyKind_TownGuard1,
    EnemyKind_TownGuard2,
    EnemyKind_BearSailor,
    EnemyKind_RedTailPirate,
    EnemyKind_CrazyHook,
    EnemyKind_PegLeg,
    EnemyKind_Mercat,
    EnemyKind_Siren,
    EnemyKind_Tiger,
    EnemyKind_HermitCrab,
    EnemyKind_Chameleon,
    EnemyKind_Rat,
    EnemyKind_Fish,
    // Da qui in poi i capi
    EnemyKind_LaRaux,
    EnemyKind_Katherine,
    EnemyKind_Wolvington,
    EnemyKind_Marrow,
};

struct EnemyKindData;

// Decide cosa fa un nemico, un sessantesimo di secondo alla volta, come nel gioco originale.
//
// Attorno al nemico ci sono cinque riquadri, uno dentro l'altro. Il numero del riquadro piu'
// piccolo in cui si trova Claw e' la "zona": 4 e' a contatto, 0 e' lontano, 5 e' fuori da tutto
// e 6 e' fuori dallo schermo. Quasi ogni scelta dipende dalla zona e dalla sorte.
class EnemyBrain
{
public:
    bool HurtsByTouch() const;
    // Se quando viene colpito compare la stella
    bool ShowsHitBurst() const;
    EnemyBrain();

    bool Init(TiXmlElement* pData);
    void PostInit(Actor* pOwner);
    void SetBorders(int left, int right, bool bCannotWalk);
    void SetLevelBorders(int left, int right);
    bool UsesLevelBorders() const;
    void SetHasLevelBorders(bool bHas) { m_bHasLevelBorders = bHas; }
    bool m_bHasLevelBorders = false;

    void Enter();
    void PutOnGround();
    void Leave();
    void Update(uint32 msDiff);
    void OnAnimationLooped();

    // Danni: vero se il colpo non fa niente (parato, schivato o troppo presto)
    bool ResistsDamage(DamageType damageType);
    void OnResisted();
    void OnDamaged(DamageType damageType);
    void OnDeath();
    void PlayHitSounds(bool bHigh);
    void OnLifted();

    // Lanciato da Claw e appena caduto per terra
    void OnThrownLanded() { m_bAngry = true; }
    // Falso mentre colpisce, salta o abbraccia: Claw non riesce a sollevarlo
    bool CanBeGrabbed() const;
    bool IsFish() const;
    // Corpo dell'originale attorno al centro: lati e piedi. Restituisce vero per le persone, falso per le bestie
    bool GetBody(int& left, int& right, int& feet) const;
    // Vero una volta sola, quando atterra da un salto su un altro piano: vanno rifatti i limiti del cammino
    bool TakeNeedsBorders();
    // Il granchio saltato fuori dal nido, in punti al secondo
    void ThrowFromNest(const Point& speed);

    // Punti del livello che fanno saltare i nemici da un piano all'altro
    static void ClearJumpSwitches();
    static void AddJumpSwitch(const Point& position, const Point& target);

    // Marrow: fischia al pappagallo, che lo solleva e lo porta dall'altra parte
    bool IsCallingParrot() const { return m_bActive && m_State == State_WaitParrot && m_bCalling; }
    double GetCallOffset() const { return m_CallOffset; }
    void PickUp();
    void CarryTo(const Point& position);
    void PutDown();
    // Da qui in poi deve perdere altri 25 punti prima di richiamarlo
    void RememberHealth();

private:
    enum State
    {
        State_Home, State_Idle, State_Pace, State_Run, State_Walk, State_Strike, State_Fire,
        State_Pause, State_JumpBack, State_Jump, State_Block, State_Hit, State_HoldHook,
        State_RollForward, State_RollBackward, State_Lunge, State_Stab, State_StartHug, State_Hug,
        State_StepTo, State_Flip, State_Land, State_RunUppercut, State_WaitParrot, State_Carried,
        // Il granchio
        State_Hide, State_Peek, State_CrabAttack, State_CrabRun, State_CrabBack, State_CrabThrow, State_CrabFall,
        // Il camaleonte
        State_PhaseOut, State_PhaseIn,
        // Il pesce
        State_Swim, State_Bite, State_Leap, State_Flounder,
    };
    enum Reaction { Reaction_None, Reaction_Block, Reaction_Roll, Reaction_Home, Reaction_Shell };

    void Tick();
    void CheckJumpSwitches();
    void JumpTo(const Point& target);
    void HoldLastFrame();
    void UpdateZone();
    bool SeesClaw();
    bool IsClawAttackingMe();
    void TryDodge();

    void Decide();
    void DecideIdle();
    void DecideShooter();
    void DecideTownGuard();
    void DecideCrazyHook();
    void DecidePegLeg();
    void DecideRedTailPirate();
    void DecideMercat();
    void DecideSiren();
    void DecideTiger();
    void DecideCommon();
    void TickCrab();
    void CrabHide();
    void DecideChameleon();
    void PhaseOut();
    void TickPhase();
    void DecideRat();
    void ThrowRatBomb();
    void Swim();
    void TickFish();
    void SetFishSolid(bool bSolid);
    void FishBite();
    void FishSound(const char* pName);
    void CrabAttack();
    void CrabMove(State state, double targetX, int speed);
    void CrabThrow();

    // I capi
    bool IsBoss() const;
    void ReactToSword();
    void DecideLaRaux();
    void DecideKatherine();
    void DecideWolvington();
    void DecideMarrow();
    bool FireMarrow();
    void StrikeWith(const char* pAnimation, const SDL_Rect& rect, int damage);
    void StepBack();
    void StepAhead();
    void Hop();
    void JumpOver();
    void Flip();
    void Magic();
    void Uppercut();
    void RunUppercut();
    void EndHit();
    void CallParrot();

    void SetState(State state);
    void Home();
    int GetFeet() const;
    void Idle();
    void Pace();
    void Run();
    void Walk();
    void Strike();
    bool Fire();
    void Pause(int ms);
    void JumpBack();
    void Block();
    void Hit(bool bMelee);
    bool SlidesWhenBlocking() const;
    void SlowDown();
    void Roll(bool bForward);
    void Lunge();
    void Stab(int times);
    void StartHug();
    void TickHug();
    void EndHug();

    void StrikeFrame();
    void ShootFrame();
    void AreaDamage(const SDL_Rect& rect, int damage);
    void HurtByTouch();

    void Play(const char* pAnimation, bool bRestart = true);
    void Speak(int chance, const std::vector<std::string>& sounds);
    void Sound(const std::vector<std::string>& sounds);
    void Face();
    void Move(double pixelsPerSecond);
    void LaunchTo(const Point& delta);
    bool IsBlocked(double speed);
    bool HasGroundAt(double x);
    double X() const;
    double Y() const;

    const EnemyKindData* m_pKind;
    std::string m_LevelPath;
    int m_Level;
    bool m_bAlwaysChase;
    bool m_bBomber;         // Granchio che tira bombe

    Actor* m_pOwner;
    PhysicsComponent* m_pPhysics;
    PositionComponent* m_pPosition;
    AnimationComponent* m_pAnimation;
    ActorRenderComponent* m_pRender;
    EnemyAIComponent* m_pEnemyAI;
    ClawControllableComponent* m_pClaw;
    Point m_ClawPosition;

    State m_State;
    bool m_bActive;
    bool m_bSpoke;
    bool m_bAngry;
    bool m_bShot;
    bool m_bBitten;
    bool HasFloorTile(int x) const;
    bool IsOnNarrowFloor() const;
    void TightenBorders();
    void DecideTownGuardIdle();
    bool m_bSecondIdle;
    double m_LastX;

    bool m_bCannotWalk;
    bool m_bDucking;
    bool m_bHighShot;
    bool m_bAnimationEnded;
    bool m_bFacingRight;
    bool m_bWasOffGround;
    double m_TickRest;
    double m_ExactNow;
    int m_StillTicks;
    int m_LastSwitch;
    bool m_bNeedsBorders;

    int m_Left;
    int m_Right;
    int m_Zone;
    int m_ZoneExitTime;
    bool m_bFirstTick = true;
    int m_Now;          // Millisecondi dalla nascita
    int m_StateStart;
    int m_Wait;         // Quanto dura lo stato, dove serve
    int m_NextAttack;
    int m_NextPhase;
    int m_Alpha;
    bool m_bHidden;
    int m_NextShot;
    int m_NextDodge;
    int m_NextIdleAnimation;
    int m_DodgeChance;
    int m_InvulnerableUntil;
    int m_RageUntil;
    int m_ShotsLeft;
    int m_StabsLeft;
    int m_HugKeys;
    int m_NextHugDamage;
    int m_Dice;             // Da 0 a 1000. Fra un tiro e l'altro vale NO_DICE, che non fa scattare niente
    int m_DiceTimer;        // Millesimi che mancano al prossimo tiro
    SDL_Rect m_BossRect;
    int m_BossDamage;
    int m_HealthMark;
    double m_StartY;
    double m_CallOffset;
    bool m_bCalling;
    int m_SettleTicks;      // Quando si ferma a terra ricontrolla fin dove puo' camminare
    double m_TargetX;
    double m_CrabLastX;
    double m_Speed;
    bool m_bJustBorn;
    bool m_bCounter;
    Reaction m_Reaction;
};

#endif
