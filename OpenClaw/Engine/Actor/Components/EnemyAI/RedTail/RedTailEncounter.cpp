#include "RedTailEncounter.h"

#include "../EnemyAIComponent.h"
#include "../../ControllerComponents/HealthComponent.h"
#include "../../ControllableComponent.h"
#include "../../EncounterUtil.h"
#include "../../PhysicsComponent.h"
#include "../../PositionComponent.h"
#include "../../RenderComponent.h"

#include "../../../../Events/EventMgr.h"
#include "../../../../Events/Events.h"
#include "../../../../GameApp/BaseGameApp.h"
#include "../../../../GameApp/BaseGameLogic.h"
#include "../../../../Physics/ClawPhysics.h"

const char* RedTailAIStateComponent::g_Name = "RedTailAIStateComponent";
const char* RedTailWindComponent::g_Name = "RedTailWindComponent";

RedTailWindComponent* RedTailWindComponent::s_pInstance = NULL;

static const std::string RED_TAIL_SOUNDS = "/LEVEL13/SOUNDS/REDTAIL/";

// Misure dell'arena
static const int ARENA_LEFT = 37100;
static const int ARENA_RIGHT = 37900;
static const int ARENA_TOP = 1920;
static const int ARENA_BOTTOM = 2150;
static const double WIND_SPEED = -300;
static const int WIND_DURATION = 5000;
static const double PLATFORM_X = 37500;
// Il centro di Red Tail quando sta per terra
static const double GROUND_Y = ARENA_BOTTOM - 55;
static const double RUN_SPEED = 250;
static const double SLIDE_SPEED = 280;
static const double GRAVITY = 2000;
static const int HIT_DAMAGE = 10;
static const double KNOCKBACK_SPEED = 200;
static const double KNOCKBACK_FRICTION = 25 * 60;

//=====================================================================================================================
// RedTailAIStateComponent
//
// Cosa fa Red Tail, con quali probabilita' e per quanto tempo.
//=====================================================================================================================

RedTailAIStateComponent::RedTailAIStateComponent()
    :
    BaseBossAIStateComponennt("RedTailAIStateComponent"),
    m_Phase(Phase_Home),
    m_Action(Action_None),
    m_pHealth(NULL),
    m_Wait(0),
    m_AttackDelay(0),
    m_Invulnerable(0),
    m_Hits(0),
    m_bDodge(false),
    m_bBlock(false),
    m_bFallToDeath(false),
    m_bReadyToDie(false),
    m_bShotDone(false),
    m_bThroughFloor(false),
    m_bJumpingUp(false),
    m_SlideEndX(0)
{ }

// Un numero da 0 a count - 1
static int Random(int count)
{
    return Util::GetRandomNumber(0, count - 1);
}

bool RedTailAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_GemPosition, pData->FirstChildElement("GemPosition"), "x", "y");
    return BaseBossAIStateComponennt::VDelegateInit(pData);
}

void RedTailAIStateComponent::VPostInit()
{
    BaseBossAIStateComponennt::VPostInit();
    m_pAnimationComponent->AddObserver(this);
    m_pHealth = m_pOwner->GetRawComponent<HealthComponent>(true);
}

void RedTailAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
}

void RedTailAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
}

//---------------------------------------------------------------------------------------------------------------------
// Dove sono lui e Claw
//---------------------------------------------------------------------------------------------------------------------

bool RedTailAIStateComponent::IsOnGround() const
{
    return m_Phase != Phase_Jump && m_Phase != Phase_Fall && m_pPositionComponent->GetY() > ARENA_TOP;
}

bool RedTailAIStateComponent::IsClawDown() const
{
    return EncounterUtil::GetClawPosition().y > ARENA_TOP;
}

bool RedTailAIStateComponent::IsSameHeight() const
{
    return IsClawDown() == IsOnGround();
}

bool RedTailAIStateComponent::IsClawRight() const
{
    return EncounterUtil::GetClawPosition().x > m_pPositionComponent->GetX();
}

bool RedTailAIStateComponent::IsFacingRight() const
{
    return m_pRenderComponent->IsMirrored();
}

void RedTailAIStateComponent::Face(bool bRight)
{
    m_pRenderComponent->SetMirrored(bRight);
}

// Cinque riquadri attorno a lui: 4 e' a contatto, 0 e' lontano, 5 e' fuori da tutto
int RedTailAIStateComponent::GetZone() const
{
    static const int WIDTH[] = { 2000, 600, 300, 200, 100 };
    static const int HEIGHT = 1000;
    if (!EncounterUtil::IsClawAlive())
    {
        return 5;
    }
    const Point claw = EncounterUtil::GetClawPosition();
    const Point position = m_pPositionComponent->GetPosition();
    if (fabs(claw.y - position.y) < HEIGHT &&
        claw.x >= ARENA_LEFT - WIDTH[3] && claw.x < ARENA_RIGHT + WIDTH[3])
    {
        for (int zone = 4; zone >= 0; zone--)
        {
            if (claw.x >= position.x - WIDTH[zone] && claw.x < position.x + WIDTH[zone])
            {
                return zone;
            }
        }
    }
    return 5;
}

double RedTailAIStateComponent::GetSupportY() const
{
    const Point position = m_pPositionComponent->GetPosition();
    if (position.y <= m_DefaultPosition.y + 1)
    {
        // Sopra la piattaforma
        const double feet = EncounterUtil::FindGroundY(m_DefaultPosition, 200) - m_DefaultPosition.y;
        const double support = EncounterUtil::FindGroundY(position, 400) - feet;
        if (support < ARENA_TOP)
        {
            return support;
        }
    }
    return GROUND_Y;
}

// Sposta Red Tail, vero se e' arrivato al bordo della stanza
bool RedTailAIStateComponent::MoveBy(double deltaX)
{
    Point position = m_pPositionComponent->GetPosition();
    position.x = (std::max)((double)ARENA_LEFT, (std::min)((double)ARENA_RIGHT, position.x + deltaX));
    EncounterUtil::MoveActor(m_pOwner.get(), position);
    return (deltaX < 0 && position.x <= ARENA_LEFT) || (deltaX > 0 && position.x >= ARENA_RIGHT);
}

//---------------------------------------------------------------------------------------------------------------------
// Scelte
//---------------------------------------------------------------------------------------------------------------------

void RedTailAIStateComponent::SetPhase(Phase phase, const char* pAnimation)
{
    m_Phase = phase;
    m_bShotDone = false;
    m_Speed = Point(0, 0);
    EncounterUtil::PlayAnimation(m_pAnimationComponent, pAnimation);
}

void RedTailAIStateComponent::Home(int wait)
{
    SetPhase(Phase_Home, "idle");
    m_Wait = wait;
}

void RedTailAIStateComponent::SetAttackDelay()
{
    m_AttackDelay = 1000 + Random(501);
}

// Fa la mossa scelta
void RedTailAIStateComponent::DoAction(Action action)
{
    switch (action)
    {
        case Action_Wind: Wind(); break;
        case Action_Pistol: Pistol(); break;
        case Action_Knives: Knives(); break;
        case Action_Slide: Slide(); break;
        case Action_Kick: Kick(); break;
        case Action_Die:
            m_bReadyToDie = true;
            m_pHealth->AddHealth(-m_pHealth->GetCurrentHealth(), DamageType_MeleeAttack,
                m_pPositionComponent->GetPosition(), EncounterUtil::GetClaw() ? EncounterUtil::GetClaw()->GetGUID() : -1);
            break;
        default: Home(); break;
    }
}

// Decide la prossima mossa secondo la distanza da Claw e l'altezza
void RedTailAIStateComponent::Decide()
{
    const int roll = Random(101);
    switch (GetZone())
    {
        case 1: case 2: case 3:
            if (roll < 90) { ChooseAttack(); }
            else { Jump(Action_None); }
            break;
        case 4:
            if (IsSameHeight())
            {
                if (roll < 33) { Kick(); }
                else if (roll < 66) { Slide(); }
                else { Jump(Action_None); }
            }
            else
            {
                if (roll < 45) { Knives(); }
                else if (roll < 80) { Wind(); }
                else { Jump(Action_None); }
            }
            break;
        default:
            Run(Action_None);
            break;
    }
}

// Sceglie un attacco: da lontano coltelli e pistola, da vicino calci e vento
void RedTailAIStateComponent::ChooseAttack()
{
    if (m_AttackDelay > 0)
    {
        Home();
        return;
    }

    const int roll = Random(101);
    switch (GetZone())
    {
        case 0: case 1:
            if (roll < 40) { Knives(); }
            else if (roll < 80) { Pistol(); }
            else if (roll < 90 && IsClawDown()) { Slide(); }
            else { Wind(); }
            break;
        case 2: case 3:
            if (roll < 20) { Knives(); }
            else if (roll < 40) { Pistol(); }
            else if (roll < 80 && IsClawDown()) { Slide(); }
            else { Wind(); }
            break;
        case 4:
            if (roll < 70) { Kick(); }
            else { Wind(); }
            break;
        default:
            Home();
            break;
    }
}

//---------------------------------------------------------------------------------------------------------------------
// Mosse
//---------------------------------------------------------------------------------------------------------------------

void RedTailAIStateComponent::Run(Action action)
{
    if (m_Phase != Phase_Run)
    {
        SetPhase(Phase_Run, "fastadvance");
    }
    FaceClaw();
    m_Action = action;
}

// Tira i coltelli. Se Claw e' alla stessa altezza usa calci o pistola
void RedTailAIStateComponent::Knives()
{
    FaceClaw();
    if (IsSameHeight())
    {
        if (GetZone() == 4) { Kick(); }
        else { Pistol(); }
        return;
    }
    SetPhase(Phase_Knives, IsClawDown() ? "strike2" : "strike3");
    SetAttackDelay();
    Taunt();
}

void RedTailAIStateComponent::Pistol()
{
    // Prima si mette alla sua altezza
    if (!IsSameHeight())
    {
        Jump(Action_Pistol);
        return;
    }
    SetPhase(Phase_Pistol, "strike4");
    SetAttackDelay();
    FaceClaw();
    Taunt();
}

// Da' un calcio, avvicinandosi se serve
void RedTailAIStateComponent::Kick()
{
    if (!IsSameHeight())
    {
        Jump(Action_Kick);
        return;
    }
    if (GetZone() != 4)
    {
        Run(Action_Kick);
        return;
    }
    SetPhase(Phase_Kick, "strike8");
    SetAttackDelay();
}

// Scivola contro Claw, quando sono tutti e due a terra
void RedTailAIStateComponent::Slide()
{
    if (!IsClawDown())
    {
        ChooseAttack();
        return;
    }
    if (!IsOnGround())
    {
        JumpDown(Action_Slide);
        return;
    }
    if (GetZone() != 4)
    {
        Run(Action_Slide);
        return;
    }
    FaceClaw();
    SetPhase(Phase_Slide, "strike7");
    SetAttackDelay();
    m_Speed.x = IsFacingRight() ? SLIDE_SPEED : -SLIDE_SPEED;
    m_SlideEndX = EncounterUtil::GetClawPosition().x + (IsFacingRight() ? 150 : -150);
    Taunt();
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + "RTSLIDE.WAV");
}

// Il vento parte solo dalla piattaforma, con Claw per terra
void RedTailAIStateComponent::Wind()
{
    if (!IsClawDown() || RedTailWindComponent::IsBlowing())
    {
        ChooseAttack();
        return;
    }
    if (IsOnGround())
    {
        JumpUp(Action_Wind);
        return;
    }
    SetPhase(Phase_Wind, "strike6");
    Face(true);
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + (Random(2) == 0 ? "01040012.WAV" : "01040020.WAV"));
    RedTailWindComponent::Blow();
}

void RedTailAIStateComponent::Jump(Action action)
{
    if (IsOnGround()) { JumpUp(action); }
    else { JumpDown(action); }
}

// Salta sulla piattaforma
void RedTailAIStateComponent::JumpUp(Action action)
{
    m_Action = action;
    SetPhase(Phase_Jump, "jump");
    m_bJumpingUp = true;
    Launch(Point(PLATFORM_X, ARENA_TOP - 150));
    if (fabs(m_Speed.x) > 1)
    {
        Face(m_Speed.x > 0);
    }
}

// Salta giu' dalla piattaforma in un punto a caso
void RedTailAIStateComponent::JumpDown(Action action)
{
    m_Action = action;
    SetPhase(Phase_Jump, "jump");
    m_bJumpingUp = false;
    Launch(Point(37350 + Random(301), ARENA_BOTTOM));
}

// Il salto che arriva al bersaglio con meno slancio possibile
void RedTailAIStateComponent::Launch(const Point& target)
{
    const Point position = m_pPositionComponent->GetPosition();
    const Point delta(target.x - position.x, target.y - position.y);
    const double distance = sqrt(delta.x * delta.x + delta.y * delta.y);
    const double time = (std::max)(0.05, sqrt(2.0 * distance / GRAVITY));
    m_Speed = Point(delta.x / time, delta.y / time - GRAVITY * time / 2.0);
    m_bThroughFloor = true;
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + "RTJUMP.WAV");
}

void RedTailAIStateComponent::Land()
{
    const Action action = m_Action;
    m_bThroughFloor = false;
    m_Action = Action_None;
    m_Phase = Phase_Home;
    m_Speed = Point(0, 0);
    // La scelta seguente arriva dopo mezzo secondo, se l'azione rimasta in sospeso non parte
    DoAction(action);
}

// Ferma l'animazione a un'immagine precisa
void RedTailAIStateComponent::HoldFrame(uint32 imageId)
{
    shared_ptr<Animation> pAnimation = m_pAnimationComponent->GetCurrentAnimation();
    if (!pAnimation->IsPaused() && pAnimation->GetCurrentAnimationFrame()->imageId == (int)imageId)
    {
        pAnimation->Pause();
    }
}

// Una battuta ogni quattro attacchi
void RedTailAIStateComponent::Taunt()
{
    static const std::vector<std::string> s_Taunts = { "01040022.WAV", "01040023.WAV", "01040025.WAV", "01040001.WAV" };
    if (Random(101) < 25)
    {
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + s_Taunts[Random(4)]);
    }
}

// Tre coltelli a ventaglio, quando finisce il gesto
void RedTailAIStateComponent::ThrowKnives()
{
    const bool bRight = IsFacingRight();
    const Point position = m_pPositionComponent->GetPosition() + Point(bRight ? 35 : -35, 4);
    const double speedX = bRight ? 250 : -250;
    const double speedY = IsClawDown() ? 300 : -300;
    const Point speeds[] = { Point(speedX, speedY), Point(speedX - 150, speedY), Point(speedX - 150, speedY - 150) };
    for (const Point& speed : speeds)
    {
        StrongActorPtr pKnife = ActorTemplates::CreateActor_Projectile(
            ActorPrototype_Level13_RedTailKnife, position,
            bRight ? Direction_Right : Direction_Left, m_pOwner->GetGUID());
        if (pKnife)
        {
            g_pApp->GetGameLogic()->VGetGamePhysics()->VSetLinearSpeed(
                pKnife->GetGUID(), Point(speed.x / METERS_TO_PIXELS, speed.y / METERS_TO_PIXELS));
        }
    }
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + "3KNIVES.WAV");
}

// Spara con la pistola
void RedTailAIStateComponent::Shoot()
{
    const bool bRight = IsFacingRight();
    ActorTemplates::CreateActor_Projectile(
        ActorPrototype_Level13_RedTailBullet,
        m_pPositionComponent->GetPosition() + Point(bRight ? 66 : -66, -9),
        bRight ? Direction_Right : Direction_Left,
        m_pOwner->GetGUID());
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + "FLAREGUN3.WAV");
}

//---------------------------------------------------------------------------------------------------------------------
// Aggiornamento
//---------------------------------------------------------------------------------------------------------------------

void RedTailAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive || !m_bBossFightStarted)
    {
        return;
    }

    const double seconds = msDiff / 1000.0;
    m_Wait -= msDiff;
    m_AttackDelay -= msDiff;
    m_Invulnerable -= msDiff;

    // Risposte ai colpi, decise mentre arrivava il colpo
    if (m_bFallToDeath)
    {
        m_bFallToDeath = false;
        JumpDown(Action_Die);
        return;
    }
    if (m_bDodge)
    {
        m_bDodge = false;
        if (IsClawDown() == IsOnGround())
        {
            Jump(Action_None);
        }
        else
        {
            // E' gia' dalla parte giusta
            Home();
        }
        return;
    }
    if (m_bBlock)
    {
        m_bBlock = false;
        FaceClaw();
        SetPhase(Phase_Block, "block");
        m_Wait = 50;
        return;
    }

    const uint32 imageId = m_pAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId;
    const Point position = m_pPositionComponent->GetPosition();
    if (!(m_Phase == Phase_Kick && imageId == 402) && !(m_Phase == Phase_Slide && imageId == 302))
    {
        // Quando non colpisce resta attivo un quadratino al centro: se Claw ci finisce sopra si fa male
        EncounterUtil::HitClaw({ (int)position.x - 1, (int)position.y - 1, 2, 2 }, HIT_DAMAGE, m_pOwner->GetGUID());
    }
    switch (m_Phase)
    {
        case Phase_Home:
            FaceClaw();
            if (m_Wait <= 0)
            {
                Decide();
            }
            break;

        case Phase_Run:
        {
            FaceClaw();
            const Action action = m_Action;
            if (GetZone() == 4 || MoveBy((IsFacingRight() ? RUN_SPEED : -RUN_SPEED) * seconds))
            {
                DoAction(action);
            }
            else if (m_pPositionComponent->GetY() < ARENA_TOP && GetSupportY() > m_pPositionComponent->GetY() + 5)
            {
                // E' finita la piattaforma
                m_Phase = Phase_Fall;
                m_bThroughFloor = false;
                m_Speed = Point(0, 0);
            }
            break;
        }

        case Phase_Kick:
            if (imageId == 402)
            {
                EncounterUtil::HitClaw(EncounterUtil::MakeArea(position, -56, -28, 0, 22, IsFacingRight()),
                    HIT_DAMAGE, m_pOwner->GetGUID());
            }
            break;

        case Phase_Slide:
        {
            // Dopo la spinta resta disteso
            HoldFrame(302);
            const bool bAtBorder = MoveBy(m_Speed.x * seconds);
            if (imageId == 302)
            {
                EncounterUtil::HitClaw(EncounterUtil::MakeArea(
                    m_pPositionComponent->GetPosition(), -52, -17, 51, 41, IsFacingRight()), HIT_DAMAGE, m_pOwner->GetGUID());
            }
            // Appena ha superato Claw si rialza
            const double x = m_pPositionComponent->GetX();
            if (bAtBorder || (IsClawRight() ? x >= m_SlideEndX : x <= m_SlideEndX))
            {
                Home();
            }
            break;
        }

        case Phase_Jump:
        case Phase_Fall:
        {
            m_Speed.y += GRAVITY * seconds;
            Point next(position.x + m_Speed.x * seconds, position.y + m_Speed.y * seconds);
            next.x = (std::max)((double)ARENA_LEFT, (std::min)((double)ARENA_RIGHT, next.x));
            if (m_bThroughFloor && (m_bJumpingUp ? next.y < ARENA_TOP - 75 : next.y > 2000))
            {
                m_bThroughFloor = false;
            }
            const double support = m_bThroughFloor ? GROUND_Y : GetSupportY();
            const bool bLanded = m_Speed.y > 0 && next.y >= support;
            if (bLanded)
            {
                next.y = support;
            }
            EncounterUtil::MoveActor(m_pOwner.get(), next);
            if (bLanded)
            {
                Land();
            }
            break;
        }

        case Phase_Block:
            if (m_Wait <= 0)
            {
                Home();
            }
            break;

        case Phase_Hurt:
        {
            // Scivola indietro e rallenta
            const double slowdown = KNOCKBACK_FRICTION * seconds;
            m_Speed.x = m_Speed.x > 0 ? (std::max)(0.0, m_Speed.x - slowdown) : (std::min)(0.0, m_Speed.x + slowdown);
            MoveBy(m_Speed.x * seconds);
            break;
        }

        case Phase_Knives:
        case Phase_Pistol:
        case Phase_Wind:
            break;
    }
}

// Nel fotogramma giusto parte il colpo di pistola
void RedTailAIStateComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    if (m_IsActive && m_bBossFightStarted && !m_bShotDone && m_Phase == Phase_Pistol && pNewFrame->imageId == 209)
    {
        m_bShotDone = true;
        Shoot();
    }
}

// L'animazione e' finita: passa alla mossa dopo
void RedTailAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_IsActive && m_bBossFightStarted)
    {
        EndAnimation();
    }
}

void RedTailAIStateComponent::EndAnimation()
{
    switch (m_Phase)
    {
        case Phase_Knives:
            ThrowKnives();
            Home();
            break;
        case Phase_Pistol:
        case Phase_Kick:
            Home();
            break;
        case Phase_Wind:
            Home(2000 + Random(501));
            break;
        case Phase_Hurt:
            // Colpito in aria: finisce di cadere
            if (GetSupportY() > m_pPositionComponent->GetY() + 1)
            {
                m_Phase = Phase_Fall;
                m_Speed = Point(0, 0);
            }
            else
            {
                Home();
            }
            break;
        default:
            break;
    }
}

//---------------------------------------------------------------------------------------------------------------------
// Colpi ricevuti
//---------------------------------------------------------------------------------------------------------------------

bool RedTailAIStateComponent::VCanResistDamage(DamageType damageType, Point impactPoint)
{
    if (m_bReadyToDie)
    {
        return false;
    }
    if (!m_IsActive || !m_bBossFightStarted || m_bFallToDeath || m_Action == Action_Die)
    {
        return true;
    }
    if (damageType == DamageType_Bullet || damageType == DamageType_Magic)
    {
        // Colpi di pistola e magie li para sempre
        m_bBlock = m_Phase != Phase_Jump && m_Phase != Phase_Fall && m_Phase != Phase_Hurt;
        return true;
    }
    if (m_Invulnerable > 0)
    {
        return true;
    }
    if (damageType == DamageType_MeleeAttack && ++m_Hits >= 3)
    {
        // Uno su tre va a vuoto e lo fa saltare via
        m_Hits = 0;
        m_bDodge = m_Phase != Phase_Jump && m_Phase != Phase_Fall && m_Phase != Phase_Hurt;
        return true;
    }
    if (m_pHealth->IsIncomingDamageLethal() && !IsOnGround())
    {
        // Muore soltanto per terra: prima salta giu'
        m_bFallToDeath = true;
        return true;
    }
    return false;
}

// Para il colpo e ogni tanto parla
void RedTailAIStateComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    if (!m_bBlock)
    {
        return;
    }
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + "BLOCK2.WAV");
    if (Random(101) < 33)
    {
        static const std::vector<std::string> s_Blocks = { "01040004.WAV", "01040002.WAV", "BLOCK2.WAV" };
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + s_Blocks[Random(3)]);
    }
}

void RedTailAIStateComponent::VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId)
{
    BaseBossAIStateComponennt::VOnHealthChanged(oldHealth, newHealth, damageType, impactPoint, sourceActorId);

    if (!m_IsActive || !m_bBossFightStarted || newHealth <= 0 || newHealth >= oldHealth)
    {
        return;
    }

    m_Invulnerable = 300;
    if (m_Phase == Phase_Hurt)
    {
        // Un secondo colpo mentre sta ancora indietreggiando lo fa riprendere
        EndAnimation();
        return;
    }
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    const bool bHigh = damageType == DamageType_MeleeAttack && pClaw &&
        pClaw->GetRawComponent<ClawControllableComponent>(true)->IsUppercut();
    SetPhase(Phase_Hurt, bHigh ? "hithigh" : "hitlow");
    FaceClaw();
    m_Speed.x = IsFacingRight() ? -KNOCKBACK_SPEED : KNOCKBACK_SPEED;
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + (bHigh ? "01040007.WAV" : "01040006.WAV"));
}

void RedTailAIStateComponent::VOnBossFightStarted()
{
    // Per rinnovare i contatti dopo la morte di Claw
    g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());

    m_Action = Action_None;
    m_AttackDelay = 0;
    m_Invulnerable = 0;
    m_Hits = 0;
    m_bDodge = m_bBlock = m_bFallToDeath = m_bReadyToDie = m_bThroughFloor = false;
    Home();
}

// Se Red Tail e' morto appare la gemma. Il vento si ferma comunque
void RedTailAIStateComponent::VOnBossFightEnded(bool isBossDead)
{
    RedTailWindComponent::Stop();

    if (isBossDead)
    {
        Util::PlaySimpleSound(SOUND_GAME_AMULET_RISE);
        ActorTemplates::CreateActor(ActorPrototype_Level13_BossGem, m_GemPosition);
    }
    else
    {
        m_Phase = Phase_Home;
        g_pApp->GetGameLogic()->VGetGamePhysics()->VDeactivate(m_pOwner->GetGUID());
    }
}

//=====================================================================================================================
// RedTailWindComponent
//=====================================================================================================================

RedTailWindComponent::~RedTailWindComponent()
{
    if (s_pInstance == this)
    {
        s_pInstance = NULL;
    }
}

// Comincia il vento
void RedTailWindComponent::Blow()
{
    if (s_pInstance)
    {
        s_pInstance->m_TimeLeft = WIND_DURATION;
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + "WINDWHISTLING.WAV");
    }
}

// Il vento si ferma
void RedTailWindComponent::Stop()
{
    if (s_pInstance)
    {
        s_pInstance->m_TimeLeft = 0;
    }
}

void RedTailWindComponent::VUpdate(uint32 msDiff)
{
    double seconds = msDiff / 1000.0;

    // Erba, foglie e sabbia portate dal vento
    for (auto iter = m_Debris.begin(); iter != m_Debris.end();)
    {
        StrongActorPtr pDebris = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(iter->actorId));
        if (!pDebris)
        {
            iter = m_Debris.erase(iter);
            continue;
        }

        Point position = pDebris->GetPositionComponent()->GetPosition() + Point(iter->speed.x * seconds, iter->speed.y * seconds);
        if (position.x < ARENA_LEFT - 200)
        {
            EncounterUtil::DestroyActor(iter->actorId);
            iter = m_Debris.erase(iter);
            continue;
        }
        EncounterUtil::MoveActor(pDebris.get(), position);
        ++iter;
    }

    if (m_TimeLeft <= 0)
    {
        return;
    }
    m_TimeLeft -= msDiff;

    m_DebrisTimer -= msDiff;
    if (m_DebrisTimer <= 0)
    {
        m_DebrisTimer = 100;
        static const ActorPrototype DEBRIS[] = {
            ActorPrototype_Level13_WindGrass, ActorPrototype_Level13_WindLeaf, ActorPrototype_Level13_WindSand };
        StrongActorPtr pDebris = ActorTemplates::CreateActor(
            DEBRIS[Util::GetRandomNumber(0, 2)],
            Point(37800 + Util::GetRandomNumber(0, 100), ARENA_TOP + Util::GetRandomNumber(0, 180)));
        if (pDebris)
        {
            Debris debris = { pDebris->GetGUID(), Point(-Util::GetRandomNumber(400, 600), Util::GetRandomNumber(-30, 30)) };
            m_Debris.push_back(debris);
        }
    }

    // Spinge Claw, ma non dentro i muri
    Point claw = EncounterUtil::GetClawPosition();
    SDL_Rect arena = { ARENA_LEFT, ARENA_TOP, ARENA_RIGHT - ARENA_LEFT, ARENA_BOTTOM - ARENA_TOP };
    if (!EncounterUtil::IsClawInArea(arena))
    {
        return;
    }
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    double step = WIND_SPEED * seconds;
    if (!pPhysics->VRayCast(claw, Point(claw.x - 22 + step, claw.y), CollisionFlag_Solid).foundIntersection)
    {
        pPhysics->VSetPosition(EncounterUtil::GetClaw()->GetGUID(), Point(claw.x + step, claw.y));
    }
}
