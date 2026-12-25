#include "RedTailEncounter.h"

#include "../EnemyAIComponent.h"
#include "../../ControllerComponents/HealthComponent.h"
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

// Misure dell'arena prese dal gioco originale
static const int ARENA_LEFT = 37100;
static const int ARENA_RIGHT = 37900;
static const int ARENA_TOP = 1920;
static const int ARENA_BOTTOM = 2150;
static const double WIND_SPEED = -300;
static const int WIND_DURATION = 5000;
static const double SLIDE_SPEED = 280;
static const int JUMP_TIME = 600;

//=====================================================================================================================
// RedTailAIStateComponent
//=====================================================================================================================

RedTailAIStateComponent::RedTailAIStateComponent()
    :
    BaseBossAIStateComponennt("RedTailAIStateComponent"),
    m_Phase(Phase_Idle),
    m_TimeLeft(0),
    m_HurtCooldown(0),
    m_bHitDone(false),
    m_bShotDone(false),
    m_bOnPlatform(true),
    m_GroundY(0),
    m_SlideEndX(0)
{ }

bool RedTailAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_GemPosition, pData->FirstChildElement("GemPosition"), "x", "y");
    return BaseBossAIStateComponennt::VDelegateInit(pData);
}

void RedTailAIStateComponent::VPostInit()
{
    BaseBossAIStateComponennt::VPostInit();
    m_pAnimationComponent->AddObserver(this);
}

void RedTailAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
}

void RedTailAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
}

void RedTailAIStateComponent::SetPhase(Phase phase, const std::string& animation, int duration)
{
    m_Phase = phase;
    m_TimeLeft = duration;
    m_bHitDone = false;
    m_bShotDone = false;
    EncounterUtil::PlayAnimation(m_pAnimationComponent, animation);
}

void RedTailAIStateComponent::FaceClaw()
{
    m_pRenderComponent->SetMirrored(EncounterUtil::GetClawPosition().x > m_pPositionComponent->GetX());
}

// Una battuta ogni quattro attacchi
void RedTailAIStateComponent::Taunt()
{
    static const std::vector<std::string> s_Taunts = { "01040022.WAV", "01040023.WAV", "01040025.WAV", "01040001.WAV" };
    if (Util::RollDice(25))
    {
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + s_Taunts[Util::GetRandomNumber(0, 3)]);
    }
}

void RedTailAIStateComponent::StartJump(const Point& destination)
{
    m_JumpFrom = m_pPositionComponent->GetPosition();
    m_JumpTo = destination;
    m_pRenderComponent->SetMirrored(m_JumpTo.x > m_JumpFrom.x);
    SetPhase(Phase_Jump, "jump", JUMP_TIME);
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + "RTJUMP.WAV");
}

void RedTailAIStateComponent::ChooseAttack()
{
    if (!EncounterUtil::IsClawAlive())
    {
        SetPhase(Phase_Idle, "idle", 500);
        return;
    }

    FaceClaw();

    Point position = m_pPositionComponent->GetPosition();
    Point claw = EncounterUtil::GetClawPosition();
    double distance = fabs(claw.x - position.x);
    bool bSameHeight = fabs(claw.y - position.y) < 80;
    int roll = Util::GetRandomNumber(1, 100);

    if (m_bOnPlatform)
    {
        // Dall'alto lancia i coltelli oppure scende
        if (roll <= 50)
        {
            m_bOnPlatform = false;
            StartJump(Point(37350 + Util::GetRandomNumber(0, 300), m_GroundY));
        }
        else
        {
            SetPhase(Phase_Knives, "strike2", 0);
            Taunt();
        }
        return;
    }

    if (roll > 85)
    {
        m_bOnPlatform = true;
        StartJump(m_DefaultPosition);
        return;
    }

    roll = Util::GetRandomNumber(1, 100);
    if (distance < 110 && bSameHeight && roll <= 70)
    {
        SetPhase(Phase_Kick, "strike8", 0);
        return;
    }

    bool bFar = distance > 300;
    int knives = bFar ? 40 : 20;
    int pistol = knives + (bFar ? 40 : 20);
    int slide = pistol + (bFar ? 10 : 40);
    if (roll <= knives)
    {
        SetPhase(Phase_Knives, "strike2", 0);
        Taunt();
    }
    else if (roll <= pistol)
    {
        SetPhase(Phase_Pistol, "strike4", 0);
        Taunt();
    }
    else if (roll <= slide)
    {
        bool bToRight = claw.x > position.x;
        m_SlideEndX = claw.x + (bToRight ? 150 : -150);
        m_SlideEndX = std::max<double>(ARENA_LEFT + 60, std::min<double>(ARENA_RIGHT - 60, m_SlideEndX));
        m_pRenderComponent->SetMirrored(m_SlideEndX > position.x);
        SetPhase(Phase_Slide, "strike7", 4000);
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + "RTSLIDE.WAV");
        Taunt();
    }
    else
    {
        SetPhase(Phase_Wind, "strike6", 1000);
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + (Util::RollDice(50) ? "01040012.WAV" : "01040020.WAV"));
        RedTailWindComponent::Blow();
    }
}

void RedTailAIStateComponent::ThrowKnives()
{
    bool bRight = m_pRenderComponent->IsMirrored();
    Point position = m_pPositionComponent->GetPosition() + Point(bRight ? 35 : -35, 4);

    // Tre coltelli a ventaglio: verso il basso dalla piattaforma, verso l'alto da terra
    double speedY = m_bOnPlatform ? 300 : 0;
    for (int knifeIdx = 0; knifeIdx < 3; knifeIdx++)
    {
        StrongActorPtr pKnife = ActorTemplates::CreateActor_Projectile(
            ActorPrototype_Level13_RedTailKnife, position,
            bRight ? Direction_Right : Direction_Left, m_pOwner->GetGUID());
        if (pKnife)
        {
            Point speed(bRight ? 250 : -250, speedY);
            g_pApp->GetGameLogic()->VGetGamePhysics()->VSetLinearSpeed(
                pKnife->GetGUID(), Point(speed.x / METERS_TO_PIXELS, speed.y / METERS_TO_PIXELS));
        }
        speedY -= 150;
    }
    Util::PlaySimpleSound(RED_TAIL_SOUNDS + "3KNIVES.WAV");
}

void RedTailAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive || !m_bBossFightStarted)
    {
        return;
    }

    m_TimeLeft -= msDiff;
    m_HurtCooldown -= msDiff;

    Point position = m_pPositionComponent->GetPosition();
    switch (m_Phase)
    {
        case Phase_Idle:
        {
            FaceClaw();
            if (m_TimeLeft <= 0)
            {
                ChooseAttack();
            }
            break;
        }
        case Phase_Kick:
        {
            int imageId = m_pAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId;
            if (!m_bHitDone && imageId == 402)
            {
                m_bHitDone = EncounterUtil::HitClaw(
                    EncounterUtil::MakeArea(position, -56, -28, 0, 22, m_pRenderComponent->IsMirrored()),
                    20, m_pOwner->GetGUID());
            }
            break;
        }
        case Phase_Slide:
        {
            double direction = m_SlideEndX > position.x ? 1.0 : -1.0;
            double step = SLIDE_SPEED * msDiff / 1000.0;
            bool bArrived = fabs(m_SlideEndX - position.x) <= step;
            position.x = bArrived ? m_SlideEndX : position.x + direction * step;
            EncounterUtil::MoveActor(m_pOwner.get(), position);

            if (!m_bHitDone)
            {
                m_bHitDone = EncounterUtil::HitClaw(
                    EncounterUtil::MakeArea(position, -52, -17, 51, 41), 10, m_pOwner->GetGUID());
            }
            if (bArrived || m_TimeLeft <= 0)
            {
                SetPhase(Phase_Idle, "idle", 1000);
            }
            break;
        }
        case Phase_Wind:
        {
            if (m_TimeLeft <= 0)
            {
                SetPhase(Phase_Idle, "idle", Util::GetRandomNumber(1000, 1500));
            }
            break;
        }
        case Phase_Jump:
        {
            // Arco tra i due punti
            double progress = (std::min)(1.0, 1.0 - m_TimeLeft / (double)JUMP_TIME);
            Point next = m_JumpFrom + Point((m_JumpTo.x - m_JumpFrom.x) * progress, (m_JumpTo.y - m_JumpFrom.y) * progress);
            next.y -= 90 * 4 * progress * (1 - progress);
            EncounterUtil::MoveActor(m_pOwner.get(), next);
            if (progress >= 1.0)
            {
                SetPhase(Phase_Idle, "idle", 500);
            }
            break;
        }
        case Phase_Knives:
        case Phase_Pistol:
        case Phase_Hurt:
            break;
    }
}

void RedTailAIStateComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    if (!m_IsActive || !m_bBossFightStarted || m_bShotDone)
    {
        return;
    }

    if (m_Phase == Phase_Knives && pNewFrame->imageId == 204)
    {
        m_bShotDone = true;
        ThrowKnives();
    }
    else if (m_Phase == Phase_Pistol && pNewFrame->imageId == 209)
    {
        m_bShotDone = true;
        bool bRight = m_pRenderComponent->IsMirrored();
        ActorTemplates::CreateActor_Projectile(
            ActorPrototype_Level13_RedTailBullet,
            m_pPositionComponent->GetPosition() + Point(bRight ? 66 : -66, -9),
            bRight ? Direction_Right : Direction_Left,
            m_pOwner->GetGUID());
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + "FLAREGUN3.WAV");
    }
}

void RedTailAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (!m_IsActive || !m_bBossFightStarted)
    {
        return;
    }

    if (m_Phase == Phase_Knives || m_Phase == Phase_Pistol || m_Phase == Phase_Kick)
    {
        SetPhase(Phase_Idle, "idle", Util::GetRandomNumber(1000, 1500));
    }
    else if (m_Phase == Phase_Hurt)
    {
        SetPhase(Phase_Idle, "idle", 300);
    }
}

bool RedTailAIStateComponent::VCanResistDamage(DamageType damageType, Point impactPoint)
{
    // Para sempre i colpi di pistola
    return !m_bBossFightStarted || m_HurtCooldown > 0 || damageType == DamageType_Bullet;
}

void RedTailAIStateComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    if (m_IsActive && m_bBossFightStarted && damageType == DamageType_Bullet)
    {
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + "BLOCK2.WAV");
        if (Util::RollDice(33))
        {
            static const std::vector<std::string> s_Blocks = { "01040004.WAV", "01040002.WAV", "BLOCK2.WAV" };
            Util::PlaySimpleSound(RED_TAIL_SOUNDS + s_Blocks[Util::GetRandomNumber(0, 2)]);
        }
        if (m_Phase == Phase_Idle)
        {
            FaceClaw();
            m_pAnimationComponent->SetAnimation("block");
            m_TimeLeft = (std::max)(m_TimeLeft, 300);
        }
    }
}

void RedTailAIStateComponent::VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId)
{
    BaseBossAIStateComponennt::VOnHealthChanged(oldHealth, newHealth, damageType, impactPoint, sourceActorId);

    if (m_IsActive && m_bBossFightStarted && newHealth > 0 && newHealth < oldHealth)
    {
        m_HurtCooldown = 600;
        // Un colpo non lo ferma mentre salta o scivola
        if (m_Phase != Phase_Jump && m_Phase != Phase_Slide)
        {
            SetPhase(Phase_Hurt, Util::RollDice(50) ? "hithigh" : "hitlow", 0);
        }
    }
}

void RedTailAIStateComponent::VOnBossFightStarted()
{
    // Per rinnovare i contatti dopo la morte di Claw
    g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());

    // Da terra il suo centro sta alla stessa distanza dal suolo che ha sulla piattaforma
    double halfHeight = EncounterUtil::FindGroundY(m_DefaultPosition, 200) - m_DefaultPosition.y;
    if (halfHeight < 20 || halfHeight > 100)
    {
        halfHeight = 60;
    }
    m_GroundY = EncounterUtil::FindGroundY(Point(37500, ARENA_BOTTOM - 110), 400) - halfHeight;

    m_bOnPlatform = true;
    m_HurtCooldown = 0;
    SetPhase(Phase_Idle, "idle", 1000);
}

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
        m_Phase = Phase_Idle;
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

void RedTailWindComponent::Blow()
{
    if (s_pInstance)
    {
        s_pInstance->m_TimeLeft = WIND_DURATION;
        Util::PlaySimpleSound(RED_TAIL_SOUNDS + "WINDWHISTLING.WAV");
    }
}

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
