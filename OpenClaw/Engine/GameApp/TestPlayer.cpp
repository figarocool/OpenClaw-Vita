#include "TestPlayer.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "BaseGameApp.h"
#include "BaseGameLogic.h"
#include "../Actor/Actor.h"
#include "../Actor/Components/AnimationComponent.h"
#include "../Actor/Components/PhysicsComponent.h"
#include "../Actor/Components/PositionComponent.h"
#include "../Actor/Components/ControllerComponents/AmmoComponent.h"
#include "../Actor/Components/ControllerComponents/HealthComponent.h"
#include "../Actor/Components/ControllerComponents/LifeComponent.h"
#include "../Actor/Components/EnemyAI/EnemyAIComponent.h"
#include "../Actor/Components/PickupComponents/PickupComponent.h"
#include "../Events/Events.h"
#include "../Util/SpeedLog.h"

static const double FLY_SPEED = 420.0;      // Punti al secondo: poco piu' di una corsa
static const int FIGHT_TIME = 5000;         // Dopo questo tempo il nemico si lascia dov'e'

TestPlayer& TestPlayer::Get()
{
    static TestPlayer instance;
    return instance;
}

// Si accende con un file sulla Vita, con una variabile sul PC
TestPlayer::TestPlayer()
{
#ifdef VITA
    if (FILE* pWanted = fopen("ux0:data/openclaw/gioca.txt", "r"))
    {
        int fast = 0;
        if (fscanf(pWanted, "%d %d %d", &m_MaxSeconds, &m_FirstPlace, &fast) < 1)
        {
            m_MaxSeconds = 0;
        }
        fclose(pWanted);
        m_bFast = fast != 0;
        m_bActive = true;
    }
#else
    if (const char* pWanted = SDL_getenv("OPENCLAW_GIOCA"))
    {
        sscanf(pWanted, "%d %d", &m_MaxSeconds, &m_FirstPlace);
        m_bActive = true;
    }
#endif
}

// Un posto per ogni nemico e uno per ogni riquadro con oggetti, sempre andando al piu' vicino
void TestPlayer::PlanRoute(const Point& start)
{
    std::vector<Place> places;
    std::set<std::pair<int, int>> squares;
    for (const auto& entry : g_pApp->GetGameLogic()->GetActors())
    {
        const StrongActorPtr& pActor = entry.second;
        if (!pActor || !pActor->GetPositionComponent() || pActor == g_pApp->GetGameLogic()->GetClawActor())
        {
            continue;
        }
        const Point position = pActor->GetPositionComponent()->GetPosition();
        const bool bEnemy = pActor->GetRawComponent<EnemyAIComponent>() != NULL;
        const std::string name = pActor->GetName();
        // Chi fa finire il livello si evita, se no la prova si ferma a meta'
        if (position.x < 100 || position.y < 100 || pActor->GetRawComponent<EndLevelPickupComponent>())
        {
            continue;
        }
        if (bEnemy || squares.insert(std::make_pair((int)position.x / 400, (int)position.y / 300)).second)
        {
            places.push_back({ position, bEnemy ? entry.first : 0, name });
            m_Enemies += bEnemy;
        }
    }

    Point from = start;
    while (!places.empty())
    {
        auto nearest = std::min_element(places.begin(), places.end(), [&](const Place& a, const Place& b)
        {
            return std::hypot(a.position.x - from.x, a.position.y - from.y) < std::hypot(b.position.x - from.x, b.position.y - from.y);
        });
        from = nearest->position;
        m_Route.push_back(*nearest);
        places.erase(nearest);
    }
    m_bPlanned = true;
    LOG("Giocatore automatico: " + ToStr((int)m_Route.size()) + " posti, " + ToStr(m_Enemies) + " nemici");
}

// Preme o lascia un tasto, se non era gia' cosi'
void TestPlayer::Press(SDL_Keycode key, bool bDown)
{
    auto held = std::find(m_Held.begin(), m_Held.end(), key);
    if ((held != m_Held.end()) == bDown)
    {
        return;
    }
    if (bDown)
    {
        m_Held.push_back(key);
    }
    else
    {
        m_Held.erase(held);
    }
    g_pApp->PressKey(key, bDown);
}

// Lascia tutti i tasti
void TestPlayer::ReleaseAll()
{
    while (!m_Held.empty())
    {
        Press(m_Held.back(), false);
    }
}

// Sempre le stesse mosse: spada, spada saltando, pistola, magia, dinamite
void TestPlayer::Fight(uint32_t msDiff)
{
    static const SDL_Keycode s_Moves[] = { SDLK_LCTRL, SDLK_LCTRL, SDLK_SPACE, SDLK_LCTRL, SDLK_LALT, SDLK_LALT, SDLK_LSHIFT, SDLK_LCTRL };
    const int kMove = 450;

    m_FightTime += (int)msDiff;
    const int move = (m_FightTime / kMove) % 8;
    const bool bDown = m_FightTime % kMove < 200;
    ReleaseAll();
    Press(s_Moves[move], bDown);
}

bool TestPlayer::Update(uint32_t msDiff)
{
    auto pLogic = g_pApp->GetGameLogic();
    StrongActorPtr pClaw = pLogic->GetClawActor();
    if (!pClaw || pLogic->GetGameState() != GameState_IngameRunning)
    {
        return true;
    }
    msDiff = (std::min)(msDiff, (uint32_t)100);
    m_Time += msDiff;

    // Via gli oggetti che chiudono il livello, anche quelli lasciati dai boss: la prova deve arrivare in fondo
    // (si guardano solo i nuovi arrivati: ripassarli tutti faceva scattare il gioco quattro volte al secondo)
    const auto& actors = pLogic->GetActors();
    for (auto entry = actors.upper_bound(m_LastSeenActor); entry != actors.end(); ++entry)
    {
        m_LastSeenActor = entry->first;
        if (entry->second && entry->second->GetRawComponent<EndLevelPickupComponent>())
        {
            IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(entry->first)));
        }
    }

    if (!m_bPlanned)
    {
        m_Position = pClaw->GetPositionComponent()->GetPosition();
        PlanRoute(m_Position);
        m_Next = (std::min)((size_t)m_FirstPlace, m_Route.size());
        if (m_FirstPlace > 0 && m_Next < m_Route.size())
        {
            m_Position = m_Route[m_Next].position;
        }
    }

    // Morto (acqua, spuntoni): si aspetta che torni, poi si riprende dal posto dopo
    HealthComponent* pHealth = pClaw->GetRawComponent<HealthComponent>(true);
    if (pHealth->GetHealth() <= 0)
    {
        if (m_DeadTime == 0)
        {
            ReleaseAll();
            const Point claw = pClaw->GetPositionComponent()->GetPosition();
            LOG("Giocatore automatico: Claw morto a " + ToStr((int)claw.x) + "," + ToStr((int)claw.y) + " al posto " + ToStr((int)m_Next));
            m_Next++;
            m_FightTime = -1;
        }
        m_DeadTime += msDiff;
        if (m_DeadTime > 30000)
        {
            LOG_ERROR("Giocatore automatico: Claw non torna in vita, animazione " + pClaw->GetRawComponent<AnimationComponent>()->GetCurrentAnimationName());
            return false;
        }
        return true;
    }
    if (m_DeadTime > 0)
    {
        // Si riprende dal posto dopo, senza ripassare sopra quello che l'ha ucciso
        m_DeadTime = 0;
        m_Position = m_Next < m_Route.size() ? m_Route[m_Next].position : m_Position;
    }
    pHealth->SetCurrentHealth(100);
    pClaw->GetRawComponent<LifeComponent>(true)->SetCurrentLives(5);

    if (m_Next >= m_Route.size() || (m_MaxSeconds > 0 && m_Time > m_MaxSeconds * 1000))
    {
        ReleaseAll();
        LOG("Giocatore automatico: finito al posto " + ToStr((int)m_Next) + " in " + ToStr((int)m_Time / 1000) + " s, nemici uccisi " + ToStr(m_Killed) + " su " + ToStr(m_Enemies));
        return false;
    }

    // Se il gioco si blocca, dal registro si capisce dove
    static size_t s_Logged = 0;
    if (m_Next / 10 != s_Logged)
    {
        s_Logged = m_Next / 10;
        LOG("Giocatore automatico: posto " + ToStr((int)m_Next));
    }

    const Place& place = m_Route[m_Next];
    Point target = place.position;
    StrongActorPtr pEnemy;
    if (place.enemyId != 0)
    {
        pEnemy = MakeStrongPtr(pLogic->VGetActor(place.enemyId));
        HealthComponent* pLife = pEnemy ? pEnemy->GetRawComponent<HealthComponent>() : NULL;
        if (!pLife || pLife->GetHealth() <= 0)
        {
            m_Killed += m_FightTime >= 0;
            m_FightTime = -1;
            ReleaseAll();
            m_Position = pClaw->GetPositionComponent()->GetPosition();
            m_Next++;
            return true;
        }
        target = pEnemy->GetPositionComponent()->GetPosition();
        target.x -= 60;
    }

    if (m_FightTime >= 0)
    {
        const Point claw = pClaw->GetPositionComponent()->GetPosition();
        if (m_FightTime > FIGHT_TIME)
        {
            m_FightTime = -1;
            ReleaseAll();
            m_Position = claw;
            m_Next++;
            return true;
        }
        // Se il nemico si allontana lo si raggiunge
        if (std::hypot(target.x - claw.x, target.y - claw.y) < 130)
        {
            Fight(msDiff);
            return true;
        }
        m_FightTime += msDiff;
        m_Position = claw;
    }
    if (m_FightTime < 0 || std::hypot(target.x - m_Position.x, target.y - m_Position.y) >= 130)
    {
        const double distance = std::hypot(target.x - m_Position.x, target.y - m_Position.y);
        const double step = FLY_SPEED * msDiff / 1000;
        if (distance > step)
        {
            m_Position.x += (target.x - m_Position.x) * step / distance;
            m_Position.y += (target.y - m_Position.y) * step / distance;
        }
        else
        {
            m_Position = target;
            if (pEnemy)
            {
                // Ci si gira verso il nemico, che sta a destra
                m_FightTime = m_FightTime < 0 ? 0 : m_FightTime;
                Press(SDLK_RIGHT, true);
                AmmoComponent* pAmmo = pClaw->GetRawComponent<AmmoComponent>(true);
                for (int i = 0; i < AmmoType_Max; i++)
                {
                    pAmmo->SetAmmo((AmmoType)i, 20);
                }
            }
            else
            {
                m_Next++;
            }
        }
        pLogic->VGetGamePhysics()->VSetLinearSpeed(pClaw->GetGUID(), Point(0, 0));
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Teleport_Actor(pClaw->GetGUID(), m_Position)));
    }
    return true;
}
