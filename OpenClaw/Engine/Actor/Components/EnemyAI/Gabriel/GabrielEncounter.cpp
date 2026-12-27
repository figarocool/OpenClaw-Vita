#include "GabrielEncounter.h"

#include "../EnemyAIComponent.h"
#include "../../AnimationComponent.h"
#include "../../PhysicsComponent.h"
#include "../../PositionComponent.h"
#include "../../RenderComponent.h"

#include "../../../../GameApp/BaseGameLogic.h"
#include "../../../../GameApp/BaseGameApp.h"
#include "../../../../Physics/ClawPhysics.h"
#include "../../ControllableComponent.h"
#include "../../RenderComponent.h"
#include "../../FollowableComponent.h"
#include "../../EncounterUtil.h"
#include "../../ControllerComponents/HealthComponent.h"

#include "../../../../Events/EventMgr.h"
#include "../../../../Events/Events.h"

const char* GabrielAIStateComponent::g_Name = "GabrielAIStateComponent";
const char* GabrielCannonButtonComponent::g_Name = "GabrielCannonButtonComponent";
const char* GabrielCannonComponent::g_Name = "GabrielCannonComponent";

//=====================================================================================================================
// GabrielAIStateComponent
//=====================================================================================================================

// Misure in punti, punti al secondo e millisecondi
static const double GRAVITY = 2000.0;
static const double FLOOR_Y = 5234.0;
static const int SPEECH_DELAY = 500;
static const int IDLE1_TIME = 2420;
static const int IDLE2_TIME = 2320;
static const int THROW_TIME = 650;
static const int THROW_FRAME_TIME = 130;
static const int CANNON_HITS_TO_DIE = 5;
static const int CANNON_HIT_DAMAGE = 20;
static const int MAX_PIRATES = 2;
static const int BOMB_DAMAGE = 15;
static const double BOMB_DISTANCES[] = { -475.0, -350.0, -225.0, -100.0 };
static const double PIRATE_RUN_SPEED = 480.0;
// Poco sopra il molo: il pirata vero finisce la caduta da solo
static const double PIRATE_LANDING_Y = 5130.0;
static const std::string GABRIEL_SOUNDS = "/LEVEL8/SOUNDS/GABRIEL/";

// Velocita' del salto che arriva a quella distanza con lo sforzo minimo
static Point GetJumpSpeed(double dx, double dy)
{
    const double time = sqrt(2.0 * sqrt(dx * dx + dy * dy) / GRAVITY);
    return Point(dx / time, dy / time - GRAVITY * time / 2.0);
}

static void Fly(Point& position, Point& speed, double seconds)
{
    position.x += speed.x * seconds;
    position.y += speed.y * seconds + GRAVITY * seconds * seconds / 2.0;
    speed.y += GRAVITY * seconds;
}

GabrielAIStateComponent::GabrielAIStateComponent()
    :
    BaseBossAIStateComponennt("Gabriel"),
    m_pGabrielCannonComponent(NULL),
    m_pQuestionMark(NULL),
    m_Phase(Phase_Idle),
    m_Time(0),
    m_Delay(0),
    m_Duration(0),
    m_FlipTime(0),
    m_BlockCooldown(0),
    m_CannonHits(0),
    m_bEventDone(false)
{

}

bool GabrielAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    return BaseBossAIStateComponennt::VDelegateInit(pData);
}

// Prende il punto interrogativo che appare quando parla
void GabrielAIStateComponent::VPostInit()
{
    BaseBossAIStateComponennt::VPostInit();

    m_pAnimationComponent->AddObserver(this);
    m_pQuestionMark = m_pOwner->GetRawComponent<FollowableComponent>(true);
}

// Trova il suo cannone
void GabrielAIStateComponent::VOnWorldFinishedLoading()
{
    StrongActorPtr pGabrielCannonActor = g_pApp->GetGameLogic()->FindActorByName("Level8_GabrielCannon", true);
    assert(pGabrielCannonActor != nullptr);

    m_pGabrielCannonComponent = pGabrielCannonActor->GetRawComponent<GabrielCannonComponent>(true);
}

// Se la battaglia e' gia' cominciata si rimette a combattere
void GabrielAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
    if (m_bBossFightStarted && !IsDying())
    {
        StartIdle();
    }
}

void GabrielAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
}

void GabrielAIStateComponent::SetPhase(Phase phase, const std::string& animation, int duration, int delay)
{
    m_Phase = phase;
    m_Time = 0;
    m_Delay = delay;
    m_Duration = duration + delay;
    m_bEventDone = false;

    EncounterUtil::PlayAnimation(m_pAnimationComponent, animation);
    if (delay > 0)
    {
        // Prima parla, poi si muove
        m_pAnimationComponent->PauseAnimation();
    }
}

// Dice una frase e restituisce quanto dura
int GabrielAIStateComponent::Say(const char* pSound)
{
    const std::string sound = GABRIEL_SOUNDS + pSound + ".WAV";
    Util::PlaySimpleSound(sound);
    const int duration = Util::GetSoundDurationMs(sound);
    m_pQuestionMark->Activate(duration);
    return duration;
}

void GabrielAIStateComponent::StartIdle()
{
    const bool bFirst = Util::GetRandomNumber(0, 99) < 50;
    SetPhase(Phase_Idle, bFirst ? "idle1" : "idle2", bFirst ? IDLE1_TIME : IDLE2_TIME);
    m_pRenderComponent->SetMirrored(EncounterUtil::GetClawPosition().x > m_pPositionComponent->GetPosition().x);
}

// Comincia a tirare le bombe
void GabrielAIStateComponent::StartBombs()
{
    static const char* const s_Lines[] = { "00400002", "00400028", "00400029" };
    m_pRenderComponent->SetMirrored(false);
    SetPhase(Phase_Bombs, "strike7", THROW_TIME, SPEECH_DELAY);
    Say(s_Lines[Util::GetRandomNumber(0, 2)]);
}

// Gabriel chiama un pirata, se non ce ne sono gia' troppi
void GabrielAIStateComponent::StartPirate()
{
    if (CountPirates() >= MAX_PIRATES)
    {
        StartIdle();
        return;
    }
    static const char* const s_Lines[] = { "00400011", "00400012", "00400022", "00400022" };
    SetPhase(Phase_Pirate, "strike1", 200);
    Say(s_Lines[Util::GetRandomNumber(0, 3)]);
}

void GabrielAIStateComponent::StartCannon()
{
    static const char* const s_Lines[] = { "00400014", "00400015" };
    // Si gira verso la leva
    m_pRenderComponent->SetMirrored(true);
    SetPhase(Phase_Cannon, "strike7", THROW_TIME, SPEECH_DELAY);
    Say(s_Lines[Util::GetRandomNumber(0, 1)]);
}

void GabrielAIStateComponent::VUpdate(uint32 msDiff)
{
    // Le cose gia' lanciate continuano anche mentre lui fa altro
    const double seconds = msDiff / 1000.0;
    UpdateBombs(seconds);
    UpdateArrivals(seconds);

    if (!m_IsActive || !m_bBossFightStarted || m_Phase == Phase_Gone)
    {
        return;
    }

    m_BlockCooldown -= msDiff;

    const int previousTime = m_Time;
    m_Time += msDiff;
    if (m_Delay > 0 && previousTime < m_Delay && m_Time >= m_Delay)
    {
        m_pAnimationComponent->ResumeAnimation();
    }

    if (!m_bEventDone && m_Time >= m_Delay + THROW_FRAME_TIME)
    {
        if (m_Phase == Phase_Bombs)
        {
            m_bEventDone = true;
            ThrowBombs();
        }
        else if (m_Phase == Phase_Cannon)
        {
            m_bEventDone = true;
            m_pGabrielCannonComponent->Fire();
        }
    }

    if (m_Phase == Phase_DeathTalk)
    {
        // Barcolla girandosi di qua e di la'
        m_FlipTime += msDiff;
        if (m_FlipTime >= 100 && m_pAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->idx == 0)
        {
            m_FlipTime = 0;
            m_pRenderComponent->SetMirrored(!m_pRenderComponent->IsMirrored());
        }
    }
    else if (m_Phase == Phase_DeathJump)
    {
        Fly(m_FallPosition, m_FallSpeed, seconds);
        const bool bLanded = m_FallSpeed.y > 0 && m_FallPosition.y >= FLOOR_Y - 32.0;
        if (bLanded)
        {
            m_FallPosition.y = FLOOR_Y - 32.0;
        }
        EncounterUtil::MoveActor(m_pOwner.get(), m_FallPosition);
        if (bLanded)
        {
            SetPhase(Phase_DeathLand, "killfall3", 2070);
        }
        return;
    }
    else if (m_Phase == Phase_DeathLand || m_Phase == Phase_DeathLast)
    {
        EncounterUtil::MoveActor(m_pOwner.get(), m_FallPosition);
    }

    if (m_Time >= m_Duration)
    {
        EndPhase();
    }
}

void GabrielAIStateComponent::EndPhase()
{
    HealthComponent* pHealth = m_pOwner->GetRawComponent<HealthComponent>(true);

    switch (m_Phase)
    {
        case Phase_Idle:
        {
            const int choice = Util::GetRandomNumber(0, 2);
            if (choice == 0) { StartBombs(); }
            else if (choice == 1) { StartPirate(); }
            else { StartCannon(); }
            break;
        }

        case Phase_Pirate:
            CallPirate();
            StartIdle();
            break;

        case Phase_Hit:
            if (m_CannonHits < CANNON_HITS_TO_DIE)
            {
                // Si vendica subito con le bombe
                pHealth->SetCurrentHealth(pHealth->GetHealth() - CANNON_HIT_DAMAGE);
                StartBombs();
            }
            else
            {
                IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Boss_Health_Changed(0, 0)));
                SetPhase(Phase_DeathTalk, "killfall1", 0);
                m_Duration = Say("00400009") + 4000;
                m_FlipTime = 0;
            }
            break;

        case Phase_DeathTalk:
            // Cade dalla nave sul molo
            m_pRenderComponent->SetMirrored(true);
            m_FallPosition = m_pPositionComponent->GetPosition();
            m_FallSpeed = GetJumpSpeed(m_Home.x - 150.0 - m_FallPosition.x, FLOOR_Y - 100.0 - m_FallPosition.y);
            SetPhase(Phase_DeathJump, "killfall2", 0);
            break;

        case Phase_DeathLand:
            SetPhase(Phase_DeathLast, "killfall4", 5160);
            Say("00400010");
            break;

        case Phase_DeathLast:
            if (EncounterUtil::IsClawAlive())
            {
                m_Phase = Phase_Gone;
                pHealth->SetCurrentHealth(0);
            }
            break;

        default:
            StartIdle();
            break;
    }
}

void GabrielAIStateComponent::ThrowBombs()
{
    // Quattro distanze possibili, una a caso resta libera
    const int skipped = Util::GetRandomNumber(0, 3);
    for (int i = 0; i < 4; i++)
    {
        if (i == skipped)
        {
            continue;
        }

        Flying bomb;
        bomb.position = m_pPositionComponent->GetPosition() + Point(-75, -75);
        bomb.speed = GetJumpSpeed(BOMB_DISTANCES[i], 0);
        bomb.bJumping = true;
        StrongActorPtr pBomb = ActorTemplates::CreateRenderedActor(
            bomb.position, "/LEVEL8/IMAGES/GABRIELBOMB/*", "/LEVEL8/ANIS/GABRIELBOMB/FALL.ANI", (zIndexes)1999);
        if (pBomb)
        {
            bomb.actorId = pBomb->GetGUID();
            m_Bombs.push_back(bomb);
        }
    }
    Util::PlaySimpleSound("/LEVEL8/SOUNDS/GABRIELBOMB/BOMBWHISTLE1.WAV");
}

// Le bombe di Gabriel volano e scoppiano a terra o addosso a Claw
void GabrielAIStateComponent::UpdateBombs(double seconds)
{
    static const char* const s_Explosions[] = { "SEXPLOSION1", "SEXPLOSION2", "SEXPLOSION3" };

    for (size_t i = 0; i < m_Bombs.size();)
    {
        Flying& bomb = m_Bombs[i];
        StrongActorPtr pBomb = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(bomb.actorId));
        if (!pBomb)
        {
            m_Bombs.erase(m_Bombs.begin() + i);
            continue;
        }

        Fly(bomb.position, bomb.speed, seconds);
        const bool bOnFloor = bomb.position.y >= FLOOR_Y;
        if (!bOnFloor && !EncounterUtil::IsClawInArea(EncounterUtil::MakeArea(bomb.position, -12, -12, 12, 12)))
        {
            EncounterUtil::MoveActor(pBomb.get(), bomb.position);
            i++;
            continue;
        }

        EncounterUtil::HitClaw(EncounterUtil::MakeArea(bomb.position, -50, -50, 50, 50), BOMB_DAMAGE, m_pOwner->GetGUID(), DamageType_Explosion);
        EncounterUtil::PlaySoundAt(std::string("/LEVEL8/SOUNDS/GABRIELBOMB/") + s_Explosions[Util::GetRandomNumber(0, 2)] + ".WAV", bomb.position);
        StrongActorPtr pExplosion = ActorTemplates::CreateRenderedActor(
            bomb.position, "/LEVEL8/IMAGES/GABRIELBOMB/*", "/LEVEL8/ANIS/GABRIELBOMB/EXPLODE.ANI", (zIndexes)1999);
        if (pExplosion)
        {
            m_Explosions.push_back(std::make_pair(pExplosion->GetGUID(), 250));
        }
        EncounterUtil::DestroyActor(bomb.actorId);
        m_Bombs.erase(m_Bombs.begin() + i);
    }

    for (size_t i = 0; i < m_Explosions.size();)
    {
        m_Explosions[i].second -= (int)(seconds * 1000.0 + 0.5);
        if (m_Explosions[i].second <= 0)
        {
            EncounterUtil::DestroyActor(m_Explosions[i].first);
            m_Explosions.erase(m_Explosions.begin() + i);
        }
        else
        {
            i++;
        }
    }
}

// Un pirata arriva di corsa
void GabrielAIStateComponent::CallPirate()
{
    Flying pirate;
    pirate.position = m_pPositionComponent->GetPosition() + Point(150, -10);
    pirate.speed = Point(-PIRATE_RUN_SPEED, 0);
    pirate.bJumping = false;
    StrongActorPtr pPirate = ActorTemplates::CreateRenderedActor(
        pirate.position, "/LEVEL8/IMAGES/REDTAILPIRATE/*", "/LEVEL8/ANIS/REDTAILPIRATE/FASTADVANCE.ANI", (zIndexes)1999);
    if (pPirate)
    {
        pirate.actorId = pPirate->GetGUID();
        m_Arrivals.push_back(pirate);
    }
}

void GabrielAIStateComponent::UpdateArrivals(double seconds)
{
    for (size_t i = 0; i < m_Arrivals.size();)
    {
        Flying& pirate = m_Arrivals[i];
        StrongActorPtr pPirate = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(pirate.actorId));
        if (!pPirate)
        {
            m_Arrivals.erase(m_Arrivals.begin() + i);
            continue;
        }

        if (!pirate.bJumping)
        {
            // Corre sul ponte fino a Gabriel, poi salta sul molo
            pirate.position.x += pirate.speed.x * seconds;
            if (pirate.position.x <= m_Home.x)
            {
                pirate.bJumping = true;
                pirate.speed = GetJumpSpeed(m_Home.x - 150.0 - pirate.position.x, FLOOR_Y - 400.0 - pirate.position.y);
                const Point position = pirate.position;
                EncounterUtil::DestroyActor(pirate.actorId);
                StrongActorPtr pJumper = ActorTemplates::CreateRenderedActor(
                    position, "/LEVEL8/IMAGES/REDTAILPIRATE/802.PID", "", (zIndexes)1999);
                pirate.actorId = pJumper ? pJumper->GetGUID() : INVALID_ACTOR_ID;
                i++;
                continue;
            }
        }
        else
        {
            Fly(pirate.position, pirate.speed, seconds);
            if (pirate.speed.y > 0 && pirate.position.y >= PIRATE_LANDING_Y)
            {
                // Arrivato: da qui in poi e' un pirata come gli altri
                StrongActorPtr pReal = ActorTemplates::CreateActor(ActorPrototype_Level8_GabrielPirate, pirate.position);
                if (pReal)
                {
                    m_Pirates.push_back(pReal->GetGUID());
                }
                EncounterUtil::DestroyActor(pirate.actorId);
                m_Arrivals.erase(m_Arrivals.begin() + i);
                continue;
            }
        }
        EncounterUtil::MoveActor(pPirate.get(), pirate.position);
        i++;
    }
}

// Quanti pirati ci sono, compresi quelli in arrivo
int GabrielAIStateComponent::CountPirates()
{
    for (size_t i = 0; i < m_Pirates.size();)
    {
        StrongActorPtr pPirate = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(m_Pirates[i]));
        if (!pPirate || pPirate->GetRawComponent<HealthComponent>(true)->GetHealth() <= 0)
        {
            m_Pirates.erase(m_Pirates.begin() + i);
        }
        else
        {
            i++;
        }
    }
    return (int)(m_Pirates.size() + m_Arrivals.size());
}

// Toglie bombe e pirati
void GabrielAIStateComponent::ClearHelpers()
{
    for (const Flying& bomb : m_Bombs) { EncounterUtil::DestroyActor(bomb.actorId); }
    for (const Flying& pirate : m_Arrivals) { EncounterUtil::DestroyActor(pirate.actorId); }
    m_Bombs.clear();
    m_Arrivals.clear();
}

void GabrielAIStateComponent::VOnAnimationAtLastFrame(Animation* pAnimation)
{
    // Le animazioni si fermano sull'ultima immagine
    if (m_IsActive && m_bBossFightStarted && m_Phase != Phase_DeathTalk)
    {
        pAnimation->Pause();
    }
}

// Gabriel para i colpi e dice qualcosa. Solo il cannone lo ferisce
void GabrielAIStateComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    static const char* const s_Lines[] = { "00400016", "00400017", "00400030" };

    if (!IsInFight() || m_Phase == Phase_Blocked || m_Phase == Phase_Hit || m_BlockCooldown > 0)
    {
        return;
    }
    m_BlockCooldown = 500;
    m_pRenderComponent->SetMirrored(EncounterUtil::GetClawPosition().x > m_pPositionComponent->GetPosition().x);
    SetPhase(Phase_Blocked, "blocked", 500);
    Say(s_Lines[Util::GetRandomNumber(0, 2)]);
}

double GabrielAIStateComponent::GetY()
{
    return m_pPositionComponent->GetPosition().y;
}

// La palla di cannone l'ha colpito. Dopo un certo numero di colpi muore
void GabrielAIStateComponent::OnCannonHit()
{
    if (!IsInFight() || m_Phase == Phase_Hit)
    {
        return;
    }
    m_CannonHits++;
    m_BlockCooldown = 1000;

    const bool bLast = m_CannonHits >= CANNON_HITS_TO_DIE;
    SetPhase(Phase_Hit, "hithigh", 300, bLast ? 0 : SPEECH_DELAY);
    if (!bLast)
    {
        Util::PlaySimpleSound(GABRIEL_SOUNDS + "00400023.WAV");
    }
    ActorTemplates::CreateHitBurst(m_pOwner.get(), m_pPositionComponent->GetPosition(), false);
}

void GabrielAIStateComponent::VOnBossFightStarted()
{
    BaseBossAIStateComponennt::VOnBossFightStarted();

    // Per aggiornare i contatti dopo la morte di Claw
    g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());

    m_Home = m_pPositionComponent->GetPosition();
    m_CannonHits = 0;
    m_BlockCooldown = 0;
    m_Phase = Phase_Idle;
    m_pEnemyAIComponent->EnterBestState(true);
    StartIdle();
}

void GabrielAIStateComponent::VOnBossFightEnded(bool isBossDead)
{
    BaseBossAIStateComponennt::VOnBossFightEnded(isBossDead);

    ClearHelpers();
    CountPirates();
    for (uint32 pirateId : m_Pirates)
    {
        // Senza Gabriel i suoi pirati muoiono; se perde Claw spariscono
        if (!isBossDead)
        {
            EncounterUtil::DestroyActor(pirateId);
        }
        else if (StrongActorPtr pPirate = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(pirateId)))
        {
            pPirate->GetRawComponent<HealthComponent>(true)->SetCurrentHealth(0);
        }
    }
    m_Pirates.clear();

    if (isBossDead)
    {
        SoundInfo soundInfo(SOUND_GAME_AMULET_RISE);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));

        StrongActorPtr pGem = ActorTemplates::CreateActor(
            ActorPrototype_Level8_BossGem,
            m_pOwner->GetPositionComponent()->GetPosition());

        Point gemForce(-3.5, -7);
        g_pApp->GetGameLogic()->VGetGamePhysics()->VApplyLinearImpulse(pGem->GetGUID(), gemForce);
    }
    else
    {
        m_Phase = Phase_Idle;
        m_pRenderComponent->SetMirrored(false);

        // Per aggiornare i contatti dopo la morte di Claw
        g_pApp->GetGameLogic()->VGetGamePhysics()->VDeactivate(m_pOwner->GetGUID());
    }
}

//=====================================================================================================================
// GabrielCannonButtonComponent
//=====================================================================================================================

GabrielCannonButtonComponent::GabrielCannonButtonComponent()
{

}

GabrielCannonButtonComponent::~GabrielCannonButtonComponent()
{

}

// Legge le immagini del bottone
bool GabrielCannonButtonComponent::VInit(TiXmlElement* pData)
{
    DO_AND_CHECK(ParseValueFromXmlElem(&m_BlinkingAnim, pData->FirstChildElement("BlinkingAnim")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_PressedImageName, pData->FirstChildElement("PressedImageName")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_ButtonPressSound, pData->FirstChildElement("ButtonPressSound")));

    return true;
}

// Il bottone lampeggia finche' non viene premuto
void GabrielCannonButtonComponent::VPostInit()
{
    m_pRenderComponent = m_pOwner->GetRawComponent<ActorRenderComponent>(true);
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    DO_AND_CHECK(m_pAnimationComponent->SetAnimation(m_BlinkingAnim));

    m_pOwner->GetRawComponent<TriggerComponent>(true)->AddObserver(this);
}

void GabrielCannonButtonComponent::VUpdate(uint32 msDiff)
{
    /*static int delay = 2000;

    delay -= msDiff;
    if (delay < 0)
    {
        if (m_pGabrielCannonComponent->IsReadyToFire())
        {
            m_pGabrielCannonComponent->Fire();
            delay = 5000;
            Reset();
        }
    }*/
}

// Trova il cannone da far sparare
void GabrielCannonButtonComponent::VOnWorldFinishedLoading()
{
    StrongActorPtr pGabrielCannonActor = g_pApp->GetGameLogic()->FindActorByName("Level8_GabrielCannon", true);
    assert(pGabrielCannonActor != nullptr);

    m_pGabrielCannonComponent = pGabrielCannonActor->GetRawComponent<GabrielCannonComponent>(true);
}

void GabrielCannonButtonComponent::VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType)
{
    if (triggerType != FixtureType_Trigger_GabrielButton)
    {
        return;
    }

    // L'interruttore e' rosso
    if (m_pAnimationComponent->GetCurrentAnimation()->IsPaused())
    {
        return;
    }

    if (!m_pGabrielCannonComponent->Press())
    {
        return;
    }
    m_pAnimationComponent->PauseAnimation();
    m_pRenderComponent->SetImage(m_PressedImageName);
    Util::PlaySimpleSound(m_ButtonPressSound);
}

// Il bottone torna a lampeggiare
void GabrielCannonButtonComponent::Reset()
{
    if (m_pAnimationComponent->GetCurrentAnimation()->IsPaused())
    {
        m_pAnimationComponent->ResetAnimation();
    }
}

//=====================================================================================================================
// GabrielCannonComponent
//=====================================================================================================================

// Punti al secondo
static const double CANNON_BALL_SPEED = 500.0;

GabrielCannonComponent::GabrielCannonComponent()
    :
    m_pCannonButton(NULL),
    m_pGabriel(NULL),
    m_pAnimationComponent(NULL),
    m_State(State_Home),
    m_TimeLeft(0),
    m_bActive(false),
    m_bPressed(false),
    m_bFireRequested(false),
    m_bFired(false),
    m_bVertical(false),
    m_SwitchTime(-1),
    m_SwitchId(INVALID_ACTOR_ID),
    m_BallId(INVALID_ACTOR_ID)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &GabrielCannonComponent::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &GabrielCannonComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

GabrielCannonComponent::~GabrielCannonComponent()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &GabrielCannonComponent::BossFightStartedDelegate), EventData_Boss_Fight_Started::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &GabrielCannonComponent::BossFightEndedDelegate), EventData_Boss_Fight_Ended::sk_EventType);
}

// Legge le animazioni del cannone
bool GabrielCannonComponent::VInit(TiXmlElement* pData)
{
    DO_AND_CHECK(ParseValueFromXmlElem(&m_HorizontalFireAnim, pData->FirstChildElement("HorizontalFireAnim")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_VerticalFireAnim, pData->FirstChildElement("VerticalFireAnim")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_ToVerticalAnim, pData->FirstChildElement("ToVerticalAnim")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_ToHorizontalAnim, pData->FirstChildElement("ToHorizontalAnim")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_IdleAnim, pData->FirstChildElement("IdleAnim")));

    DO_AND_CHECK(ParseValueFromXmlElem(&m_CannonRiseSound, pData->FirstChildElement("CannonRiseSound")));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_CannonDropSound, pData->FirstChildElement("CannonDropSound")));


    return true;
}

void GabrielCannonComponent::VPostInit()
{
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    m_pAnimationComponent->SetAnimation(m_IdleAnim);
}

void GabrielCannonComponent::UpdateSwitch(uint32 msDiff)
{
    if (m_SwitchTime < 0)
    {
        return;
    }

    // La leva si alza e torna giu': un'immagine ogni decimo di secondo
    static const char* const s_Images[] = { "frame001", "frame002", "frame003", "frame002", "frame001" };
    m_SwitchTime += msDiff;
    int step = std::min(m_SwitchTime / 100, 4);
    StrongActorPtr pSwitch = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(m_SwitchId));
    if (pSwitch)
    {
        pSwitch->GetRawComponent<ActorRenderComponent>(true)->SetImage(s_Images[step]);
    }
    if (step == 4)
    {
        m_SwitchTime = -1;
    }
}

// La palla sale, e quando arriva all'altezza di Gabriel lo colpisce
void GabrielCannonComponent::UpdateBall(uint32 msDiff)
{
    StrongActorPtr pBall = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(m_BallId));
    if (m_BallId == INVALID_ACTOR_ID || !pBall)
    {
        return;
    }

    m_BallPosition.y -= CANNON_BALL_SPEED * msDiff / 1000.0;
    EncounterUtil::MoveActor(pBall.get(), m_BallPosition);
    const double gabrielY = m_pGabriel->GetY();
    if (m_BallPosition.y <= gabrielY + 40.0)
    {
        m_pGabriel->OnCannonHit();
        EncounterUtil::DestroyActor(m_BallId);
        m_BallId = INVALID_ACTOR_ID;
    }
}

// Ogni immagine del cannone dura 25 ms, cioe' due fotogrammi
static const int CANNON_FRAME_TIME = 32;

void GabrielCannonComponent::SetState(State state, const std::string& animation, int duration)
{
    m_State = state;
    m_TimeLeft = duration;
    EncounterUtil::PlayAnimation(m_pAnimationComponent, animation);
}

void GabrielCannonComponent::VUpdate(uint32 msDiff)
{
    UpdateSwitch(msDiff);
    UpdateBall(msDiff);

    if (m_State != State_Home)
    {
        m_TimeLeft -= msDiff;
        if (m_TimeLeft > 0)
        {
            return;
        }

        if (m_State == State_Dropping || (m_State == State_Firing && !m_bVertical))
        {
            EncounterUtil::PlayAnimation(m_pAnimationComponent, m_IdleAnim);
        }
        else
        {
            // Resta puntato in alto
            m_pAnimationComponent->PauseAnimation();
            m_pOwner->GetRawComponent<ActorRenderComponent>(true)->SetImage("frame019");
        }
        m_State = State_Home;
    }

    if (!m_bActive)
    {
        return;
    }

    if (m_bFired && m_bVertical)
    {
        // Dopo il colpo in alto torna giu' e il pulsante si puo' premere di nuovo
        m_bFired = false;
        m_bVertical = false;
        m_bPressed = false;
        m_pCannonButton->Reset();
        SetState(State_Dropping, m_ToHorizontalAnim, 19 * CANNON_FRAME_TIME);
        Util::PlaySimpleSound(m_CannonDropSound);
    }
    else if (m_bPressed && !m_bVertical)
    {
        m_bFired = false;
        m_bVertical = true;
        SetState(State_Rising, m_ToVerticalAnim, 19 * CANNON_FRAME_TIME);
        Util::PlaySimpleSound(m_CannonRiseSound);
    }
    else if (m_bFireRequested)
    {
        m_bFireRequested = false;
        m_bFired = true;
        Shoot();
    }
}

// Spara in alto contro Gabriel, oppure verso sinistra
void GabrielCannonComponent::Shoot()
{
    SetState(State_Firing, m_bVertical ? m_VerticalFireAnim : m_HorizontalFireAnim, 5 * CANNON_FRAME_TIME);
    Util::PlaySimpleSound("/LEVEL8/SOUNDS/GABRIELCANNON/CANNON.WAV");

    const Point position = m_pOwner->GetPositionComponent()->GetPosition();
    if (m_bVertical)
    {
        m_BallPosition = position + Point(26, -10);
        StrongActorPtr pBall = ActorTemplates::CreateRenderedActor(m_BallPosition, "/LEVEL8/IMAGES/CANNONBALL/*", "", (zIndexes)999);
        m_BallId = pBall ? pBall->GetGUID() : INVALID_ACTOR_ID;
        return;
    }

    StrongActorPtr pBall = ActorTemplates::CreateActor_Projectile(
        ActorPrototype_Level8_CannonBall, position + Point(-50, 54), Direction_Left, m_pOwner->GetGUID());
    if (pBall)
    {
        g_pApp->GetGameLogic()->VGetGamePhysics()->VSetLinearSpeed(pBall->GetGUID(), Point(-CANNON_BALL_SPEED / 75.0, 0));
    }
}

// Riporta cannone e bottone come all'inizio
void GabrielCannonComponent::Reset()
{
    m_bPressed = m_bFireRequested = m_bFired = m_bVertical = false;
    m_pCannonButton->Reset();
    SetState(State_Home, m_IdleAnim, 0);
    if (m_BallId != INVALID_ACTOR_ID)
    {
        EncounterUtil::DestroyActor(m_BallId);
        m_BallId = INVALID_ACTOR_ID;
    }
}

// Crea la leva e trova bottone e Gabriel
void GabrielCannonComponent::VOnWorldFinishedLoading()
{
    StrongActorPtr pSwitch = ActorTemplates::CreateRenderedActor(
        Point(43277, 5022), "/LEVEL8/IMAGES/CANNONSWITCH/*", "", (zIndexes)1000);
    if (pSwitch)
    {
        m_SwitchId = pSwitch->GetGUID();
        pSwitch->GetRawComponent<ActorRenderComponent>(true)->SetImage("frame001");
    }

    StrongActorPtr pGabrielCannonButtonActor = g_pApp->GetGameLogic()->FindActorByName("Level8_GabrielButton", true);
    assert(pGabrielCannonButtonActor != nullptr);

    m_pCannonButton = pGabrielCannonButtonActor->GetRawComponent<GabrielCannonButtonComponent>(true);

    StrongActorPtr pGabrielActor = g_pApp->GetGameLogic()->FindActorByName("Level8_Gabriel", true);
    assert(pGabrielCannonButtonActor != nullptr);

    m_pGabriel = pGabrielActor->GetRawComponent<GabrielAIStateComponent>(true);
}

void GabrielCannonComponent::Fire()
{
    m_bFireRequested = true;
    m_SwitchTime = 0;
    Util::PlaySimpleSound("/LEVEL8/SOUNDS/GABRIELCANNON/SWITCH1.WAV");
}

// Preme il bottone, falso se non si puo' o se e' gia' premuto
bool GabrielCannonComponent::Press()
{
    if (!m_bActive || m_bPressed)
    {
        return false;
    }
    m_bPressed = true;
    return true;
}

void GabrielCannonComponent::BossFightStartedDelegate(IEventDataPtr pEvent)
{
    m_bActive = true;
    Reset();
}

void GabrielCannonComponent::BossFightEndedDelegate(IEventDataPtr pEvent)
{
    m_bActive = false;
    Reset();
}
