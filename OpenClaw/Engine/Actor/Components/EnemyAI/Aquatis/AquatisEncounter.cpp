#include "AquatisEncounter.h"

#include "../EnemyAIComponent.h"
#include "../../ControllerComponents/AmmoComponent.h"
#include "../../ControllerComponents/HealthComponent.h"
#include "../../EncounterUtil.h"
#include "../../HazardComponents.h"
#include "../../ControllableComponent.h"
#include "../../PhysicsComponent.h"
#include "../../PositionComponent.h"
#include "../../RenderComponent.h"

#include "../../../../Events/EventMgr.h"
#include "../../../../Events/Events.h"
#include "../../../../GameApp/BaseGameApp.h"
#include "../../../../GameApp/BaseGameLogic.h"

const char* AquatisAIStateComponent::g_Name = "AquatisAIStateComponent";
const char* AquatisCrackComponent::g_Name = "AquatisCrackComponent";
const char* AquatisDynamiteComponent::g_Name = "AquatisDynamiteComponent";
const char* AquatisTentacleStateComponent::g_Name = "AquatisTentacleStateComponent";

AquatisAIStateComponent* AquatisAIStateComponent::s_pInstance = NULL;
AquatisCrackComponent* AquatisCrackComponent::s_pInstance = NULL;

static const std::string AQUATIS_SOUNDS = "/LEVEL12/SOUNDS/AQUATIS/";
static const std::string TENTACLE_SOUNDS = "/LEVEL12/SOUNDS/AQUATISTENTACLE/";
static const int STALACTITE_COUNT = 5;

static int GetCurrentImageId(AnimationComponent* pAnimationComponent)
{
    return pAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId;
}

//=====================================================================================================================
// AquatisAIStateComponent
//=====================================================================================================================

AquatisAIStateComponent::AquatisAIStateComponent()
    :
    BaseBossAIStateComponennt("AquatisAIStateComponent"),
    m_Phase(Phase_Idle),
    m_TimeLeft(0),
    m_VoiceEnd(0),
    m_FrenzyLeft(0),
    m_StalactiteTimer(-1),
    m_NextStalactite(1),
    m_bHitDone(false),
    m_bLastPunchHigh(false),
    m_bWaitStalactite(false),
    m_Invulnerable(0),
    m_Flinches(0),
    m_BodyArea({ 0, 0, 0, 0 }),
    m_bDead(false)
{ }

// Aquatis non c'e' piu'
AquatisAIStateComponent::~AquatisAIStateComponent()
{
    if (s_pInstance == this)
    {
        s_pInstance = NULL;
    }
}

bool AquatisAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_GemPosition, pData->FirstChildElement("GemPosition"), "x", "y");
    return BaseBossAIStateComponennt::VDelegateInit(pData);
}

void AquatisAIStateComponent::VPostInit()
{
    BaseBossAIStateComponennt::VPostInit();
    m_pAnimationComponent->AddObserver(this);
    s_pInstance = this;
}

void AquatisAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
}

void AquatisAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
}

Point AquatisAIStateComponent::GetPosition()
{
    return m_pPositionComponent->GetPosition();
}

double AquatisAIStateComponent::GetHeadY()
{
    return m_pPositionComponent->GetY() - 50;
}

// Cambia quello che sta facendo, con la sua animazione e la durata
void AquatisAIStateComponent::SetPhase(Phase phase, const std::string& animation, int duration)
{
    m_Phase = phase;
    m_TimeLeft = duration;
    m_bHitDone = false;
    EncounterUtil::PlayAnimation(m_pAnimationComponent, animation);
}

// Tra un pugno e l'altro brontola, una frase alla volta
void AquatisAIStateComponent::Speak()
{
    static const std::vector<std::string> s_Voices = { "00480011.WAV", "00480012.WAV", "00480013.WAV" };
    const Uint32 now = SDL_GetTicks();
    if (now < m_VoiceEnd)
    {
        return;
    }
    const std::string sound = AQUATIS_SOUNDS + s_Voices[Util::GetRandomNumber(0, 2)];
    Util::PlaySimpleSound(sound);
    m_VoiceEnd = now + (std::max)(0, Util::GetSoundDurationMs(sound));
}

void AquatisAIStateComponent::Idle()
{
    SetPhase(Phase_Idle, Util::GetRandomNumber(0, 100) < 50 ? "idle1" : "idle2", 1000);
    Speak();
}

void AquatisAIStateComponent::Scare()
{
    SetPhase(Phase_Scared, "idle3", 4000);
    Util::PlaySimpleSound(AQUATIS_SOUNDS + "00480005.WAV");
}

void AquatisAIStateComponent::Punch(bool isHigh)
{
    m_bLastPunchHigh = isHigh;
    SetPhase(isHigh ? Phase_HighPunch : Phase_LowPunch, isHigh ? "strike1" : "strike2", 0);
    Util::PlaySimpleSound(AQUATIS_SOUNDS + (isHigh ? "00480000.WAV" : "00480001.WAV"));
}

// Aquatis fa tremare la grotta e poco dopo cade la prossima stalattite
void AquatisAIStateComponent::StartEarthquake()
{
    if (!IsFighting() || IsInFrenzy() || m_StalactiteTimer >= 0)
    {
        return;
    }

    StalactiteComponent* pNext = StalactiteComponent::FindBossStalactite(m_NextStalactite);
    if (pNext == NULL || !pNext->IsHanging())
    {
        return;
    }

    EarthquakeComponent::PlayRandomSound();
    EncounterUtil::ShakeCamera(4000);
    Scare();
    m_bWaitStalactite = true;
    m_StalactiteTimer = 4000;
}

// Una stalattite l'ha colpito: perde una parte della vita, e con l'ultima muore
void AquatisAIStateComponent::OnHitByStalactite()
{
    if (!IsFighting())
    {
        return;
    }

    ActorTemplates::CreateHitBurst(m_pOwner.get(), Point(m_pPositionComponent->GetX(), GetHeadY()), false);

    HealthComponent* pHealth = m_pOwner->GetRawComponent<HealthComponent>(true);
    int newHealth = pHealth->GetHealth() - pHealth->GetMaxHealth() / STALACTITE_COUNT;
    if (newHealth <= 0)
    {
        m_bDead = true;
        m_pAnimationComponent->SetAnimation("killfall");
    }
    else
    {
        Util::PlaySimpleSound(AQUATIS_SOUNDS + "00480015.WAV");
        SetPhase(Phase_Hurt, "idle2", 0);
    }
    pHealth->SetCurrentHealth(newHealth);
}

void AquatisAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive || !IsFighting())
    {
        return;
    }

    if (m_StalactiteTimer >= 0)
    {
        m_StalactiteTimer -= msDiff;
        if (m_StalactiteTimer < 0)
        {
            if (StalactiteComponent* pStalactite = StalactiteComponent::FindBossStalactite(m_NextStalactite))
            {
                pStalactite->Fall();
            }
            m_NextStalactite++;
        }
    }

    if (m_FrenzyLeft > 0)
    {
        m_FrenzyLeft -= msDiff;
    }
    m_TimeLeft -= msDiff;
    m_Invulnerable -= msDiff;

    Point position = m_pPositionComponent->GetPosition();
    Point clawOffset = EncounterUtil::GetClawPosition() - position;
    int imageId = GetCurrentImageId(m_pAnimationComponent);
    const bool bPunching = (m_Phase == Phase_HighPunch && imageId == 204) || (m_Phase == Phase_LowPunch && imageId == 207);
    if (!bPunching)
    {
        EncounterUtil::HitClaw(EncounterUtil::MakeArea(position, m_BodyArea.x, m_BodyArea.y, m_BodyArea.w, m_BodyArea.h,
            m_pRenderComponent->IsMirrored()), 15, m_pOwner->GetGUID());
    }

    switch (m_Phase)
    {
        case Phase_Idle:
        {
            m_pRenderComponent->SetMirrored(clawOffset.x > 0);
            bool bClawNear = EncounterUtil::IsClawAlive() && fabs(clawOffset.x) < 200 && fabs(clawOffset.y) < 40;
            if (IsInFrenzy())
            {
                Punch(!m_bLastPunchHigh);
            }
            else if (bClawNear && m_TimeLeft <= 0)
            {
                Punch(Util::RollDice(50));
            }
            break;
        }
        case Phase_HighPunch:
        case Phase_LowPunch:
        {
            bool bHigh = m_Phase == Phase_HighPunch;
            if (!m_bHitDone && imageId == (bHigh ? 204 : 207))
            {
                SDL_Rect area = bHigh ?
                    EncounterUtil::MakeArea(position, -118, -76, 0, 10, m_pRenderComponent->IsMirrored()) :
                    EncounterUtil::MakeArea(position, -130, 10, 0, 60, m_pRenderComponent->IsMirrored());
                m_bHitDone = EncounterUtil::HitClaw(area, 15, m_pOwner->GetGUID());
            }
            break;
        }
        case Phase_Scared:
        {
            // Dopo il terremoto resta spaventato finche' la stalattite non cade
            if (m_TimeLeft <= (m_bWaitStalactite ? -3000 : 0))
            {
                Idle();
            }
            break;
        }
        case Phase_Hurt:
        case Phase_Flinch:
            break;
    }
}

// Le armi non gli tolgono vita, ma lo fanno sussultare
void AquatisAIStateComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    if (!m_IsActive || !IsFighting() || IsInFrenzy() || m_Invulnerable > 0 ||
        m_Phase == Phase_Scared || m_Phase == Phase_Hurt || m_Phase == Phase_Flinch)
    {
        return;
    }
    m_Invulnerable = 500;
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    const bool bHigh = damageType == DamageType_MeleeAttack && pClaw &&
        pClaw->GetRawComponent<ClawControllableComponent>(true)->IsUppercut();
    ActorTemplates::CreateEnemyHitBurst(m_pOwner.get(), impactPoint.y);
    Util::PlaySimpleSound(bHigh ? SOUND_GAME_HIT_HIGH : SOUND_GAME_HIT_LOW);
    SetPhase(Phase_Flinch, bHigh ? "hithigh" : "hitlow", 0);
}

void AquatisAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (!m_IsActive || !IsFighting())
    {
        return;
    }

    if (m_Phase == Phase_HighPunch || m_Phase == Phase_LowPunch)
    {
        if (IsInFrenzy()) { Punch(!m_bLastPunchHigh); }
        else { Idle(); }
    }
    else if (m_Phase == Phase_Idle)
    {
        // Finito il gesto ne sceglie un altro, e l'attesa ricomincia
        Idle();
    }
    else if (m_Phase == Phase_Flinch)
    {
        if (++m_Flinches >= 3)
        {
            m_Flinches = 0;
            m_bWaitStalactite = false;
            Scare();
        }
        else if (Util::GetRandomNumber(0, 100) < 85)
        {
            m_pRenderComponent->SetMirrored(EncounterUtil::GetClawPosition().x > m_pPositionComponent->GetX());
            Punch(Util::GetRandomNumber(0, 1) == 0);
        }
        else
        {
            Idle();
        }
    }
    else if (m_Phase == Phase_Hurt)
    {
        Util::PlaySimpleSound(AQUATIS_SOUNDS + "00480002.WAV");
        m_FrenzyLeft = 4000;
        Punch(!m_bLastPunchHigh);
    }
}

void AquatisAIStateComponent::VOnBossFightStarted()
{
    // Per rinnovare i contatti dopo la morte di Claw
    g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());

    m_StalactiteTimer = -1;
    m_FrenzyLeft = 0;
    m_NextStalactite = 1;
    m_Invulnerable = 0;
    m_Flinches = 0;
    m_bWaitStalactite = false;
    if (m_BodyArea.w == 0)
    {
        // Il corpo e' l'immagine di quando aspetta
        EncounterUtil::GetImageArea(m_pOwner.get(), m_BodyArea.x, m_BodyArea.y, m_BodyArea.w, m_BodyArea.h);
    }
    Idle();
}

// Se Aquatis e' morto appare la gemma. Se e' morto Claw tutto torna come all'inizio
void AquatisAIStateComponent::VOnBossFightEnded(bool isBossDead)
{
    if (isBossDead)
    {
        Util::PlaySimpleSound(SOUND_GAME_AMULET_RISE);
        ActorTemplates::CreateActor(ActorPrototype_Level12_BossGem, m_GemPosition);
    }
    else
    {
        m_StalactiteTimer = -1;
        m_FrenzyLeft = 0;
        m_NextStalactite = 1;
        m_Phase = Phase_Idle;
        g_pApp->GetGameLogic()->VGetGamePhysics()->VDeactivate(m_pOwner->GetGUID());
    }
}

//=====================================================================================================================
// AquatisCrackComponent
//=====================================================================================================================

AquatisCrackComponent::~AquatisCrackComponent()
{
    if (s_pInstance == this)
    {
        s_pInstance = NULL;
    }
}

// Vero se l'esplosione tocca la crepa o Aquatis
bool AquatisCrackComponent::IsTouching(const Point& position)
{
    AquatisAIStateComponent* pKing = AquatisAIStateComponent::GetInstance();
    if (s_pInstance == NULL || pKing == NULL || !pKing->IsFighting())
    {
        return false;
    }

    Point crack = position - s_pInstance->m_pOwner->GetPositionComponent()->GetPosition();
    Point king = position - pKing->GetPosition();
    return (fabs(crack.x) < 40 && fabs(crack.y) < 70) || (fabs(king.x) < 80 && fabs(king.y) < 100);
}

void AquatisCrackComponent::NotifyExplosion(const Point& position)
{
    if (s_pInstance == NULL || AquatisAIStateComponent::GetInstance() == NULL)
    {
        return;
    }

    // La crepa sta dietro al re: vale anche la dinamite che gli scoppia addosso
    Point distance = position - s_pInstance->m_pOwner->GetPositionComponent()->GetPosition();
    if (fabs(distance.x) < 240 && fabs(distance.y) < 200)
    {
        AquatisAIStateComponent::GetInstance()->StartEarthquake();
    }
}

//=====================================================================================================================
// AquatisDynamiteComponent
//=====================================================================================================================

void AquatisDynamiteComponent::VPostInit()
{
    m_pOwner->GetRawComponent<ActorRenderComponent>(true)->SetVisible(false);
}

void AquatisDynamiteComponent::VUpdate(uint32 msDiff)
{
    if (!EncounterUtil::IsClawAlive())
    {
        return;
    }

    AmmoComponent* pAmmo = EncounterUtil::GetClaw()->GetRawComponent<AmmoComponent>(true);
    Point position = m_pOwner->GetPositionComponent()->GetPosition();

    if (m_bAvailable)
    {
        if (EncounterUtil::IsClawInArea(EncounterUtil::MakeArea(position, -20, -20, 20, 20)))
        {
            m_bAvailable = false;
            m_TimeLeft = 750;
            pAmmo->AddAmmo(AmmoType_Dynamite, 1);
            Util::PlaySimpleSound(SOUND_GAME_PICKUP_AMMUNITION);
        }
    }
    else
    {
        m_TimeLeft -= msDiff;
        if (m_TimeLeft <= 0)
        {
            m_TimeLeft = 750;
            // Ricompare se Claw non ne ha piu' di quante ne aveva all'ultima comparsa
            const int dynamite = pAmmo->GetRemainingAmmo(AmmoType_Dynamite);
            if (m_LastDynamite < 0 || dynamite <= m_LastDynamite)
            {
                m_LastDynamite = dynamite;
                m_bAvailable = true;
            }
        }
    }

    m_pOwner->GetRawComponent<ActorRenderComponent>(true)->SetVisible(m_bAvailable);
}

//=====================================================================================================================
// AquatisTentacleStateComponent
//=====================================================================================================================

AquatisTentacleStateComponent::AquatisTentacleStateComponent()
    :
    BaseEnemyAIStateComponent("AquatisTentacleState"),
    m_Phase(Phase_Idle),
    m_TimeLeft(0),
    m_HoldTime(0),
    m_HoldDamage(0),
    m_KeyPresses(0),
    m_bHitDone(false)
{ }

void AquatisTentacleStateComponent::VPostInit()
{
    BaseEnemyAIStateComponent::VPostInit();
    m_pAnimationComponent->AddObserver(this);
    m_pOwner->GetRawComponent<HealthComponent>(true)->AddObserver(this);
}

void AquatisTentacleStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
    SetPhase(Phase_Idle, "idle", 1000);
}

// Cambia quello che sta facendo, con la sua animazione e la durata
void AquatisTentacleStateComponent::SetPhase(Phase phase, const std::string& animation, int duration)
{
    m_Phase = phase;
    m_TimeLeft = duration;
    m_bHitDone = false;
    EncounterUtil::PlayAnimation(m_pAnimationComponent, animation);
}

void AquatisTentacleStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive)
    {
        return;
    }

    AquatisAIStateComponent* pKing = AquatisAIStateComponent::GetInstance();
    bool bKingDead = pKing != NULL && pKing->IsDead();
    bool bFrenzy = pKing != NULL && pKing->IsInFrenzy();
    Point position = m_pPositionComponent->GetPosition();
    Point clawOffset = EncounterUtil::GetClawPosition() - position;
    int imageId = GetCurrentImageId(m_pAnimationComponent);

    m_TimeLeft -= msDiff;

    if (bKingDead && m_Phase != Phase_Dying && m_Phase != Phase_Cut)
    {
        SetPhase(Phase_Dying, "killfall", 0);
        return;
    }

    switch (m_Phase)
    {
        case Phase_Idle:
        {
            if (bFrenzy)
            {
                m_pRenderComponent->SetMirrored(!m_pRenderComponent->IsMirrored());
                SetPhase(Phase_Swipe, "strike1", 0);
                EncounterUtil::PlaySoundAt(TENTACLE_SOUNDS + "TENTSWIPE.WAV", position);
            }
            else if (m_TimeLeft <= 0 && EncounterUtil::IsClawAlive() &&
                     fabs(clawOffset.x) < 200 && fabs(clawOffset.y) < 300 &&
                     (clawOffset.x > 0) == m_pRenderComponent->IsMirrored())
            {
                // Il tentacolo non si gira: attacca solo chi gli sta davanti
                if (Util::RollDice(75))
                {
                    SetPhase(Phase_Swipe, "strike1", 0);
                    EncounterUtil::PlaySoundAt(TENTACLE_SOUNDS + "TENTSWIPE.WAV", position);
                }
                else
                {
                    SetPhase(Phase_Reach, "strike2", 0);
                }
            }
            break;
        }
        case Phase_Swipe:
        {
            if (!m_bHitDone && imageId == 301)
            {
                m_bHitDone = EncounterUtil::HitClaw(
                    EncounterUtil::MakeArea(position, -136, -44, 0, 39, m_pRenderComponent->IsMirrored()),
                    10, m_pOwner->GetGUID());
            }
            break;
        }
        case Phase_Reach:
        {
            if (imageId == 301 && EncounterUtil::IsClawInArea(
                    EncounterUtil::MakeArea(position, -136, -44, 0, 39, m_pRenderComponent->IsMirrored())))
            {
                SetPhase(Phase_Hold, "strike3", 3000);
                m_KeyPresses = 0;
                while (EncounterUtil::GetClaw()->GetRawComponent<ClawControllableComponent>(true)->TakeHugKeyPress()) { }
                m_HoldTime = 0;
                m_HoldDamage = 0;
            }
            break;
        }
        case Phase_Hold:
        {
            // Con dieci tasti premuti Claw si libera
            while (EncounterUtil::GetClaw()->GetRawComponent<ClawControllableComponent>(true)->TakeHugKeyPress())
            {
                m_KeyPresses++;
            }
            if (!EncounterUtil::IsClawAlive() || m_TimeLeft <= 0 || m_HoldDamage >= 20 || m_KeyPresses >= 10)
            {
                SetPhase(Phase_Idle, "idle", Util::GetRandomNumber(1000, 1300));
                break;
            }

            // Claw resta fermo nella presa e perde un punto di vita ogni decimo di secondo
            double holdX = position.x + (m_pRenderComponent->IsMirrored() ? 75 : -75);
            EncounterUtil::MoveActor(EncounterUtil::GetClaw().get(), Point(holdX, EncounterUtil::GetClawPosition().y));
            m_HoldTime += msDiff;
            while (m_HoldTime >= 100 && m_HoldDamage < 20)
            {
                m_HoldTime -= 100;
                m_HoldDamage++;
                HealthComponent* pHealth = EncounterUtil::GetClaw()->GetRawComponent<HealthComponent>(true);
                if (pHealth->GetHealth() > 0 && !pHealth->IsInvulnerable() && !g_pApp->GetGameCheats()->clawInvincible)
                {
                    pHealth->SetCurrentHealth(pHealth->GetHealth() - 1);
                }
            }
            break;
        }
        case Phase_Cut:
        {
            if (!bKingDead && (m_TimeLeft <= 0 || bFrenzy))
            {
                m_pRenderComponent->SetVisible(true);
                SetPhase(Phase_Growing, "respawn", 0);
                EncounterUtil::PlaySoundAt(TENTACLE_SOUNDS + "TENTGROW.WAV", position);
            }
            break;
        }
        case Phase_Dying:
        case Phase_Growing:
            break;
    }
}

// Il tentacolo colpito viene tagliato
void AquatisTentacleStateComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    if (!m_IsActive || m_Phase == Phase_Dying || m_Phase == Phase_Cut || m_Phase == Phase_Growing)
    {
        return;
    }

    ActorTemplates::CreateEnemyHitBurst(m_pOwner.get(), impactPoint.y);
    EncounterUtil::PlaySoundAt(TENTACLE_SOUNDS + "TENTDEATH.WAV", m_pPositionComponent->GetPosition());
    SetPhase(Phase_Dying, "killfall", 0);
}

// Finito il colpo il tentacolo riposa. Se e' tagliato ricresce dopo 20 secondi
void AquatisTentacleStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (!m_IsActive)
    {
        return;
    }

    if (m_Phase == Phase_Swipe || m_Phase == Phase_Reach || m_Phase == Phase_Growing)
    {
        SetPhase(Phase_Idle, "idle", Util::GetRandomNumber(1000, 1300));
    }
    else if (m_Phase == Phase_Dying)
    {
        m_Phase = Phase_Cut;
        m_TimeLeft = 20000;
        m_pRenderComponent->SetVisible(false);
    }
}
