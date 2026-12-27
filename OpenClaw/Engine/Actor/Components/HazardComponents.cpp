#include "HazardComponents.h"

#include "EncounterUtil.h"
#include "ControllableComponent.h"
#include "EnemyAI/Aquatis/AquatisEncounter.h"
#include "EnemyAI/EnemyAIComponent.h"
#include "EnemyAI/EnemyBrain.h"
#include "PositionComponent.h"
#include "RenderComponent.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

const char* TimedTrapComponent::g_Name = "TimedTrapComponent";
const char* BombBlastComponent::g_Name = "BombBlastComponent";
const char* CrateStackComponent::g_Name = "CrateStackComponent";
const char* CrabNestComponent::g_Name = "CrabNestComponent";
const char* LavaHandComponent::g_Name = "LavaHandComponent";
const char* EarthquakeComponent::g_Name = "EarthquakeComponent";
const char* StalactiteComponent::g_Name = "StalactiteComponent";

static const double GRAVITY = 2000.0; // Pixel al secondo per secondo

static void ParseArea(TiXmlElement* pElem, SDL_Rect& area)
{
    if (pElem == NULL)
    {
        return;
    }

    int left = 0, top = 0, right = 0, bottom = 0;
    pElem->Attribute("left", &left);
    pElem->Attribute("top", &top);
    pElem->Attribute("right", &right);
    pElem->Attribute("bottom", &bottom);
    area = { left, top, right - left, bottom - top };
}

static bool IsClawCenterIn(const SDL_Rect& area)
{
    Point claw = EncounterUtil::GetClawPosition();
    SDL_Point point = { (int)claw.x, (int)claw.y };
    return EncounterUtil::IsClawAlive() && SDL_PointInRect(&point, &area);
}

//=====================================================================================================================
// BombBlastComponent
//=====================================================================================================================

BombBlastComponent::BombBlastComponent()
    :
    m_Delay(0),
    m_Size(100),
    m_Damage(0),
    m_bMirrored(false),
    m_ContactArea({ 0, 0, 0, 0 }),
    m_BlastArea({ 0, 0, 0, 0 }),
    m_SourceActorId(-1)
{ }

bool BombBlastComponent::VInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_Delay, pData->FirstChildElement("Delay"));
    ParseValueFromXmlElem(&m_Size, pData->FirstChildElement("Size"));
    ParseArea(pData->FirstChildElement("ContactArea"), m_ContactArea);
    m_BlastArea = { -m_Size / 2, -m_Size / 2, m_Size, m_Size };
    ParseArea(pData->FirstChildElement("BlastArea"), m_BlastArea);
    return true;
}

void BombBlastComponent::Start(int damage, int sourceActorId, bool bMirrored)
{
    m_Damage = damage;
    m_SourceActorId = sourceActorId;
    m_bMirrored = bMirrored;
    if (m_ContactArea.w > 0)
    {
        // Per Claw il contatto conta come un proiettile: la protezione dopo un colpo non lo ferma
        const Point position = m_pOwner->GetPositionComponent()->GetPosition();
        SDL_Rect area = m_ContactArea;
        area.x = (int)position.x + (m_bMirrored ? -m_ContactArea.x - m_ContactArea.w : m_ContactArea.x);
        area.y += (int)position.y;
        EncounterUtil::HitClaw(area, m_Damage, m_pOwner->GetGUID(), DamageType_Bullet);
        Hurt(m_ContactArea);
    }
}

// Ferisce chi sta nel riquadro
void BombBlastComponent::Hurt(const SDL_Rect& area)
{
    Point center(area.x + area.w / 2.0, area.y + area.h / 2.0);
    if (m_bMirrored)
    {
        center.x = -center.x;
    }
    ActorTemplates::CreateAreaDamage(m_pOwner->GetPositionComponent()->GetPosition() + center, Point(area.w, area.h), m_Damage,
        CollisionFlag_Explosion, "Rectangle", DamageType_Explosion, Direction_None, m_SourceActorId);
}

// Dopo un attimo arriva anche il danno dello scoppio
void BombBlastComponent::VUpdate(uint32 msDiff)
{
    if (m_Damage <= 0)
    {
        return;
    }
    m_Delay -= msDiff;
    if (m_Delay <= 0)
    {
        Hurt(m_BlastArea);
        m_Damage = 0;
    }
}

//=====================================================================================================================
// CrateStackComponent
//=====================================================================================================================

// Le casse ancora intere di ogni pila, dalla piu' bassa alla piu' alta
static std::map<int, std::vector<CrateStackComponent*> > s_CrateStacks;

CrateStackComponent::CrateStackComponent()
    :
    m_StackId(-1),
    m_BaseY(0.0),
    m_SpeedY(0.0)
{ }

CrateStackComponent::~CrateStackComponent()
{
    LeaveStack();
}

bool CrateStackComponent::VInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_StackId, pData->FirstChildElement("StackId"));
    ParseValueFromXmlElem(&m_BaseY, pData->FirstChildElement("BaseY"));
    return true;
}

// Si aggiunge alla sua pila
void CrateStackComponent::VPostInit()
{
    m_Place = m_pOwner->GetPositionComponent()->GetPosition();
    if (m_StackId >= 0)
    {
        s_CrateStacks[m_StackId].push_back(this);
    }
}

// La cassa non fa piu' parte della pila
void CrateStackComponent::LeaveStack()
{
    auto findIt = s_CrateStacks.find(m_StackId);
    if (findIt != s_CrateStacks.end())
    {
        std::vector<CrateStackComponent*>& crates = findIt->second;
        crates.erase(std::remove(crates.begin(), crates.end(), this), crates.end());
        if (crates.empty())
        {
            s_CrateStacks.erase(findIt);
        }
    }
    m_StackId = -1;
}

// Quando si rompe una cassa della pila, quelle sopra cadono e rimbalzano un po'
void CrateStackComponent::VUpdate(uint32 msDiff)
{
    if (m_pOwner->GetRawComponent<HealthComponent>(true)->GetHealth() <= 0)
    {
        LeaveStack();
        return;
    }

    if (m_StackId >= 0)
    {
        const std::vector<CrateStackComponent*>& crates = s_CrateStacks[m_StackId];
        // Ogni cassa e' alta 40 punti e poggia su quella sotto
        double targetY = m_BaseY;
        for (size_t i = 1; i < crates.size() && crates[i - 1] != this; i++)
        {
            targetY = crates[i - 1]->m_Place.y - 40.0;
        }

        if (m_Place.y < targetY || m_SpeedY != 0.0)
        {
            const double seconds = msDiff / 1000.0;
            m_SpeedY += 2000.0 * seconds;
            m_Place.y += m_SpeedY * seconds;
            if (m_Place.y >= targetY)
            {
                m_Place.y = targetY;
                m_SpeedY = m_SpeedY > 200.0 ? m_SpeedY * -0.5 : 0.0;
            }
        }
    }

    const Point position = m_pOwner->GetPositionComponent()->GetPosition();
    if (fabs(position.x - m_Place.x) > 0.01 || fabs(position.y - m_Place.y) > 0.01)
    {
        EncounterUtil::MoveActor(m_pOwner.get(), m_Place);
    }
}

//=====================================================================================================================
// CrabNestComponent
//=====================================================================================================================

CrabNestComponent::CrabNestComponent()
    :
    m_Area({ 0, 0, 0, 0 }),
    m_CrabCount(3),
    m_bOpening(false),
    m_bEmpty(false),
    m_pAnimationComponent(NULL)
{ }

bool CrabNestComponent::VInit(TiXmlElement* pData)
{
    ParseArea(pData->FirstChildElement("Area"), m_Area);
    ParseValueFromXmlElem(&m_CrabCount, pData->FirstChildElement("CrabCount"));
    m_CrabCount = m_CrabCount == 0 ? 3 : (std::min)(m_CrabCount, 9);
    return true;
}

void CrabNestComponent::VPostInit()
{
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
}

void CrabNestComponent::VUpdate(uint32 msDiff)
{
    if (m_bEmpty && !m_bOpening)
    {
        return;
    }

    if (!m_bOpening)
    {
        if (m_Area.w <= 0 || m_Area.h <= 0)
        {
            // Senza una zona vale il buco stesso
            m_Area = m_pOwner->GetRawComponent<ActorRenderComponent>(true)->VGetPositionRect();
        }
        StrongActorPtr pClaw = EncounterUtil::GetClaw();
        if (!pClaw || !pClaw->GetRawComponent<ClawControllableComponent>(true)->IsOnFeet())
        {
            return;
        }
        SDL_Rect claw = EncounterUtil::GetClawRect();
        if (SDL_HasIntersection(&claw, &m_Area))
        {
            m_bOpening = true;
            m_pAnimationComponent->ResumeAnimation();
        }
        return;
    }

    shared_ptr<Animation> pAnimation = m_pAnimationComponent->GetCurrentAnimation();
    if (!m_bEmpty && pAnimation->GetCurrentAnimationFrame()->imageId >= 2)
    {
        m_bEmpty = true;
        ThrowCrabs();
    }
    else if (!m_bEmpty && (int)m_Crabs.size() < m_CrabCount)
    {
        // Uno per fotogramma mentre il buco si apre: tutti insieme fermavano il gioco
        PrepareCrab();
    }
    if (pAnimation->IsAtLastAnimFrame())
    {
        m_pAnimationComponent->PauseAnimation();
        m_bOpening = false;
    }
}

// Prepara un granchio, meta' delle volte quello con le bombe
void CrabNestComponent::PrepareCrab()
{
    const bool bBomber = Util::GetRandomNumber(0, 99) < 50;
    StrongActorPtr pCrab = ActorTemplates::CreateActor(
        bBomber ? ActorPrototype_Level7_BomberCrab : ActorPrototype_Level7_HermitCrab,
        m_pOwner->GetPositionComponent()->GetPosition());
    g_pApp->GetGameLogic()->HoldActor(pCrab);
    m_Crabs.push_back(pCrab);
}

// I granchi saltano fuori dal nido, ognuno verso un lato
void CrabNestComponent::ThrowCrabs()
{
    while ((int)m_Crabs.size() < m_CrabCount)
    {
        PrepareCrab();
    }
    Util::PlaySimpleSound("/GAME/SOUNDS/BOINK.WAV");
    int speedX = m_CrabCount * -50 / 2;
    for (int i = 0; i < m_CrabCount; i++)
    {
        const StrongActorPtr& pCrab = m_Crabs[i];
        g_pApp->GetGameLogic()->ReleaseActor(pCrab);
        if (EnemyBrain* pBrain = pCrab->GetRawComponent<EnemyAIComponent>(true)->GetBrain())
        {
            const int side = m_CrabCount == 1 ? Util::GetRandomNumber(-200, 200) : speedX;
            pBrain->ThrowFromNest(Point(side, -Util::GetRandomNumber(200, 400)));
        }
        speedX += 50;
    }
    m_Crabs.clear();
}

//=====================================================================================================================
// TimedTrapComponent
//=====================================================================================================================

TimedTrapComponent::TimedTrapComponent()
    :
    m_StartDelay(0),
    m_RepeatDelay(-1),
    m_Damage(10),
    m_bWaiting(true),
    m_TimeLeft(0),
    m_bClawWasAlive(true),
    m_pAnimationComponent(NULL),
    m_pRenderComponent(NULL)
{ }

// Legge tempi, zona di danno e suoni della trappola
bool TimedTrapComponent::VInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_StartDelay, pData->FirstChildElement("StartDelay"));
    ParseValueFromXmlElem(&m_RepeatDelay, pData->FirstChildElement("RepeatDelay"));
    ParseValueFromXmlElem(&m_Damage, pData->FirstChildElement("Damage"));

    for (TiXmlElement* pElem = pData->FirstChildElement("DamageArea"); pElem; pElem = pElem->NextSiblingElement("DamageArea"))
    {
        int frame = -1;
        DamageArea area = { 0, 0, 0, 0 };
        pElem->Attribute("frame", &frame);
        pElem->Attribute("left", &area.left);
        pElem->Attribute("top", &area.top);
        pElem->Attribute("right", &area.right);
        pElem->Attribute("bottom", &area.bottom);
        m_DamageAreas[frame] = area;
    }

    for (TiXmlElement* pElem = pData->FirstChildElement("FrameSound"); pElem; pElem = pElem->NextSiblingElement("FrameSound"))
    {
        int frame = 0;
        pElem->Attribute("frame", &frame);
        m_FrameSounds[frame] = pElem->Attribute("sound");
    }

    return true;
}

// Prende animazione e immagine
void TimedTrapComponent::VPostInit()
{
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    m_pRenderComponent = m_pOwner->GetRawComponent<ActorRenderComponent>(true);
    m_pAnimationComponent->AddObserver(this);

    StartWaiting(m_StartDelay);
}

void TimedTrapComponent::StartWaiting(int delay)
{
    m_bWaiting = true;
    m_TimeLeft = delay;
    // Mentre aspetta si vede ferma la prima immagine
    m_pAnimationComponent->ResetAnimation();
    m_pAnimationComponent->PauseAnimation();
}

void TimedTrapComponent::VUpdate(uint32 msDiff)
{
    // Quelle che girano senza pause ricominciano da capo quando Claw muore
    const bool bClawAlive = EncounterUtil::IsClawAlive();
    if (m_bClawWasAlive && !bClawAlive && m_RepeatDelay < 0)
    {
        StartWaiting(m_StartDelay);
    }
    m_bClawWasAlive = bClawAlive;

    if (m_bWaiting)
    {
        m_TimeLeft -= msDiff;
        if (m_TimeLeft <= 0)
        {
            m_bWaiting = false;
            m_pAnimationComponent->ResetAnimation();
            m_pAnimationComponent->ResumeAnimation();
        }
        return;
    }

    Point position = m_pOwner->GetPositionComponent()->GetPosition();
    if (!EncounterUtil::IsNearCamera(position))
    {
        return;
    }

    // Le trappole fatte di una sola immagine non hanno animazione
    std::shared_ptr<Animation> pAnimation = m_pAnimationComponent->GetCurrentAnimation();
    int imageId = pAnimation ? pAnimation->GetCurrentAnimationFrame()->imageId : -1;
    auto findIt = m_DamageAreas.find(imageId);
    if (findIt == m_DamageAreas.end())
    {
        findIt = m_DamageAreas.find(-1);
    }
    if (findIt != m_DamageAreas.end())
    {
        const DamageArea& area = findIt->second;
        EncounterUtil::HitClaw(
            EncounterUtil::MakeArea(position, area.left, area.top, area.right, area.bottom),
            m_Damage,
            m_pOwner->GetGUID(),
            DamageType_Explosion);
    }
}

// Finito il colpo si ferma e poi ricomincia
void TimedTrapComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (!m_bWaiting && m_RepeatDelay >= 0)
    {
        StartWaiting(m_RepeatDelay);
    }
}

// Suoni della trappola, solo se si trova vicino all'inquadratura
void TimedTrapComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    if (m_bWaiting)
    {
        return;
    }

    auto findIt = m_FrameSounds.find(pNewFrame->imageId);
    if (findIt != m_FrameSounds.end())
    {
        Point position = m_pOwner->GetPositionComponent()->GetPosition();
        if (EncounterUtil::IsNearCamera(position))
        {
            EncounterUtil::PlaySoundAt(findIt->second, position);
        }
    }
}

//=====================================================================================================================
// LavaHandComponent
//=====================================================================================================================

LavaHandComponent::LavaHandComponent()
    :
    m_Interval(2000),
    m_ThrowCount(1),
    m_bThrowing(false),
    m_ThrowsLeft(0),
    m_TimeSinceHidden(0),
    m_pAnimationComponent(NULL),
    m_pRenderComponent(NULL)
{
    m_TriggerArea = { 0, 0, 0, 0 };
}

// Legge zona, tempi e numero di tiri
bool LavaHandComponent::VInit(TiXmlElement* pData)
{
    ParseArea(pData->FirstChildElement("TriggerArea"), m_TriggerArea);
    ParseValueFromXmlElem(&m_Interval, pData->FirstChildElement("Interval"));
    ParseValueFromXmlElem(&m_ThrowCount, pData->FirstChildElement("ThrowCount"));
    m_ThrowCount = (std::max)(1, m_ThrowCount);
    return true;
}

void LavaHandComponent::VPostInit()
{
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    m_pRenderComponent = m_pOwner->GetRawComponent<ActorRenderComponent>(true);
    m_pAnimationComponent->AddObserver(this);
    Hide();
    m_TimeSinceHidden = m_Interval; // La prima volta esce subito
}

// La mano torna sotto la lava
void LavaHandComponent::Hide()
{
    m_bThrowing = false;
    m_TimeSinceHidden = 0;
    m_pRenderComponent->SetVisible(false);
    m_pAnimationComponent->PauseAnimation();
}

void LavaHandComponent::StartThrow()
{
    // L'immagine guarda a sinistra
    m_pRenderComponent->SetMirrored(EncounterUtil::GetClawPosition().x >= m_pOwner->GetPositionComponent()->GetX());
    m_pRenderComponent->SetVisible(true);
    m_pAnimationComponent->ResetAnimation();
    m_pAnimationComponent->ResumeAnimation();
}

// Passato abbastanza tempo, se Claw e' vicino esce dalla lava e comincia a tirare
void LavaHandComponent::VUpdate(uint32 msDiff)
{
    if (m_bThrowing)
    {
        return;
    }

    m_TimeSinceHidden += msDiff;
    if (m_TimeSinceHidden >= m_Interval && IsClawCenterIn(m_TriggerArea))
    {
        m_bThrowing = true;
        m_ThrowsLeft = m_ThrowCount;
        StartThrow();
    }
}

// Nel fotogramma giusto tira la palla di fuoco
void LavaHandComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    if (!m_bThrowing || pNewFrame->imageId != 10)
    {
        return;
    }

    Direction direction = m_pRenderComponent->IsMirrored() ? Direction_Right : Direction_Left;
    ActorTemplates::CreateActor_Projectile(
        ActorPrototype_Level14_LavaHandProjectile,
        m_pOwner->GetPositionComponent()->GetPosition(),
        direction,
        m_pOwner->GetGUID());
}

// Tira ancora o si nasconde
void LavaHandComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (!m_bThrowing)
    {
        return;
    }

    if (--m_ThrowsLeft > 0)
    {
        StartThrow();
    }
    else
    {
        Hide();
    }
}

//=====================================================================================================================
// EarthquakeComponent
//=====================================================================================================================

bool EarthquakeComponent::VInit(TiXmlElement* pData)
{
    ParseArea(pData->FirstChildElement("TriggerArea"), m_TriggerArea);
    return true;
}

void EarthquakeComponent::PlayRandomSound()
{
    Util::PlaySimpleSound("/LEVEL12/SOUNDS/EARTHQUAKE" + ToStr(Util::GetRandomNumber(1, 5)) + ".WAV");
}

// Trema tutto quando Claw entra nella zona, al massimo una volta ogni 12 secondi
void EarthquakeComponent::VUpdate(uint32 msDiff)
{
    if (m_CooldownLeft > 0)
    {
        m_CooldownLeft -= msDiff;
        return;
    }

    if (IsClawCenterIn(m_TriggerArea))
    {
        PlayRandomSound();
        EncounterUtil::ShakeCamera(5000);
        m_CooldownLeft = 5000 + 7000;
    }
}

//=====================================================================================================================
// StalactiteComponent
//=====================================================================================================================

std::vector<StalactiteComponent*> StalactiteComponent::s_BossStalactites;

StalactiteComponent::StalactiteComponent()
    :
    m_FallDelay(0),
    m_Order(0),
    m_Damage(5),
    m_State(State_Hanging),
    m_TimeLeft(0),
    m_Speed(0),
    m_StopY(0),
    m_bHasHitClaw(false),
    m_bClawWasDead(false),
    m_pAnimationComponent(NULL),
    m_pRenderComponent(NULL)
{
    m_TriggerArea = { 0, 0, 0, 0 };
}

StalactiteComponent::~StalactiteComponent()
{
    s_BossStalactites.erase(
        std::remove(s_BossStalactites.begin(), s_BossStalactites.end(), this), s_BossStalactites.end());
}

// Legge zona, ritardo e, per quelle di Aquatis, il numero d'ordine
bool StalactiteComponent::VInit(TiXmlElement* pData)
{
    ParseArea(pData->FirstChildElement("TriggerArea"), m_TriggerArea);
    ParseValueFromXmlElem(&m_FallDelay, pData->FirstChildElement("FallDelay"));
    ParseValueFromXmlElem(&m_Order, pData->FirstChildElement("Order"));
    ParseValueFromXmlElem(&m_Damage, pData->FirstChildElement("Damage"));
    return true;
}

// Le stalattiti della stanza di Aquatis si ricordano in ordine
void StalactiteComponent::VPostInit()
{
    m_pAnimationComponent = m_pOwner->GetRawComponent<AnimationComponent>(true);
    m_pRenderComponent = m_pOwner->GetRawComponent<ActorRenderComponent>(true);
    m_pAnimationComponent->AddObserver(this);
    m_StartPosition = m_pOwner->GetPositionComponent()->GetPosition();

    if (m_Order > 0)
    {
        s_BossStalactites.push_back(this);
    }

    ResetStalactite();
}

// La stalattite di Aquatis con quel numero, NULL se non c'e'
StalactiteComponent* StalactiteComponent::FindBossStalactite(int order)
{
    for (StalactiteComponent* pStalactite : s_BossStalactites)
    {
        if (pStalactite->m_Order == order)
        {
            return pStalactite;
        }
    }
    return NULL;
}

// La riappende al suo posto
void StalactiteComponent::ResetStalactite()
{
    if (m_State != State_Hanging)
    {
        EncounterUtil::MoveActor(m_pOwner.get(), m_StartPosition);
    }
    m_State = State_Hanging;
    m_Speed = 0;
    m_pAnimationComponent->SetAnimation("home");
    m_pRenderComponent->SetVisible(true);
}

void StalactiteComponent::Fall()
{
    m_State = State_Falling;
    m_bHasHitClaw = false;
    m_Speed = 0;
    m_StopY = EncounterUtil::FindGroundY(Point(m_StartPosition.x, m_StartPosition.y + 45), 5000) - 30;

    if (m_Order > 0 && AquatisAIStateComponent::GetInstance())
    {
        // Si rompe sulla testa del re
        m_StopY = AquatisAIStateComponent::GetInstance()->GetHeadY();
    }

    // Strappo e rottura si sentono anche se la stalattite e' fuori dallo schermo
    Util::PlaySimpleSound("/LEVEL12/SOUNDS/STALACTITESNAP2.WAV");
}

void StalactiteComponent::VUpdate(uint32 msDiff)
{
    bool bClawAlive = EncounterUtil::IsClawAlive();
    if (!bClawAlive)
    {
        m_bClawWasDead = true;
    }
    else if (m_bClawWasDead)
    {
        m_bClawWasDead = false;
        ResetStalactite();
    }

    if (m_State == State_Hanging)
    {
        if (m_Order == 0 && bClawAlive && IsClawCenterIn(m_TriggerArea))
        {
            m_State = State_Delay;
            m_TimeLeft = m_FallDelay;
        }
    }
    else if (m_State == State_Delay)
    {
        m_TimeLeft -= msDiff;
        if (m_TimeLeft <= 0)
        {
            Fall();
        }
    }
    else if (m_State == State_Falling)
    {
        double seconds = msDiff / 1000.0;
        // Non scende mai piu' di 24 pixel per fotogramma
        m_Speed = (std::min)(1500.0, m_Speed + GRAVITY * seconds);

        Point position = m_pOwner->GetPositionComponent()->GetPosition();
        position.y += m_Speed * seconds;
        bool bFinished = position.y >= m_StopY;
        if (bFinished)
        {
            position.y = m_StopY;
        }

        // Ferisce Claw una volta sola e continua a cadere: si rompe solo a terra
        if (!m_bHasHitClaw)
        {
            m_bHasHitClaw = EncounterUtil::HitClaw(
                EncounterUtil::MakeArea(position, -10, -40, 10, 40), m_Damage, m_pOwner->GetGUID(), DamageType_Explosion);
        }
        EncounterUtil::MoveActor(m_pOwner.get(), position);

        if (bFinished)
        {
            m_State = State_Crumbling;
            m_pAnimationComponent->SetAnimation("crumble");
            Util::PlaySimpleSound("/LEVEL12/SOUNDS/STALACTITEHIT2.WAV");

            if (m_Order > 0 && AquatisAIStateComponent::GetInstance())
            {
                AquatisAIStateComponent::GetInstance()->OnHitByStalactite();
            }
        }
    }
}

// Dopo essersi spaccata a terra sparisce
void StalactiteComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_State == State_Crumbling)
    {
        m_State = State_Gone;
        m_pRenderComponent->SetVisible(false);
    }
}
