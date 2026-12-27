#include "EnemyBrain.h"
#include "EnemyAIComponent.h"
#include "../AnimationComponent.h"
#include "../FollowableComponent.h"
#include "../ControllableComponent.h"
#include "../ControllerComponents/HealthComponent.h"
#include "../ControllerComponents/PowerupComponent.h"
#include "../PhysicsComponent.h"
#include "../PositionComponent.h"
#include "../RenderComponent.h"
#include "../EncounterUtil.h"

#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"
#include "../../../UserInterface/HumanView.h"
#include "../../../SoundStrings.h"
#include "../../../Resource/Loaders/WavLoader.h"
#include "../../../Audio/Audio.h"

#include <sstream>

//=====================================================================================================================
// Abitudini di ogni nemico
//=====================================================================================================================

typedef std::vector<std::string> Sounds;

// Le misure sono in punti, le velocita' in punti al secondo, i tempi in millesimi.
// I riquadri dei colpi (sinistra, sopra, destra, sotto) valgono per il nemico girato a sinistra
struct EnemyKindData
{
    const char* pName;
    EnemyKind kind;
    int zoneX[5];
    int zoneY[5];
    int runSpeed;
    int walkSpeed;
    // Insegue Claw solo se lo vede, non gli basta averlo vicino
    bool bNeedsSight;
    int dodgeChance;

    const char* pStrikeAnimation;
    SDL_Rect strikeRect;
    const char* pDuckStrikeAnimation;   // NULL: colpisce sempre allo stesso modo
    SDL_Rect duckStrikeRect;

    const char* pShotAnimation;         // NULL: non tira niente
    const char* pDuckShotAnimation;
    int shotX;
    int shotY;
    int duckShotY;

    const char* pHomeAnimation;
    const char* pIdleAnimations;
    const char* pBlockAnimation;

    const char* pSoundFolder;
    int seeChance;
    const char* pSeeSounds;
    int idleChance;
    const char* pIdleSounds;
    const char* pHitSounds;
    const char* pDodgeSounds;
    const char* pBlockSounds;
    int strikeChance;
    const char* pStrikeSounds;
};

static const SDL_Rect NO_RECT = { 0, 0, 0, 0 };
static const SDL_Rect CRAB_RECT = { -44, -34, 44, 34 };

static const EnemyKindData s_Kinds[] =
{
    { "Officer", EnemyKind_Officer, { 100, 100, 100, 100, 100 }, { 40, 40, 40, 40, 40 }, 120, 60, false, 0,
      "strike", { -137, -27, 0, -7 }, "strike1", { -137, 20, 0, 40 }, NULL, NULL, 0, 0, 0,
      "home", "stand1;stand2;stand3;stand4;stand5", NULL,
      "OFFICER", 0, "", 33, "EHEM1;EHEM2", "", "", "", 33, "00340024" },

    { "Soldier", EnemyKind_Soldier, { 400, 300, 300, 80, 80 }, { 50, 50, 50, 50, 50 }, 120, 60, true, 0,
      "strike1", { -77, -50, 0, -30 }, NULL, NO_RECT, "strike", "strike2", 65, -38, 10,
      "home", "stand;stand1", NULL,
      "SOLDIER", 100, "00320020", 0, "", "00320005", "", "", 0, "" },

    { "CutThroat", EnemyKind_CutThroat, { 400, 300, 200, 75, 50 }, { 50, 50, 50, 50, 50 }, 120, 60, true, 0,
      "strike1", { -75, 0, 0, 27 }, NULL, NO_RECT, "strike2", "strike3", 65, -15, 20,
      "home", "stand1;stand2;stand3;stand4", NULL,
      "CUTTHROAT", 100, "00350013", 33, "00350003;00350012", "", "", "", 0, "" },

    { "RobberThief", EnemyKind_RobberThief, { 400, 300, 200, 100, 50 }, { 50, 40, 50, 50, 50 }, 120, 60, true, 0,
      "strike1", { -75, 0, 0, 27 }, NULL, NO_RECT, "strike1", "strike2", 65, -15, 20,
      "home", "idle", NULL,
      "ROBBERTHIEF", 0, "", 33, "00340004;00360002;00360009;00360010", "", "", "", 0, "" },

    { "TownGuard1", EnemyKind_TownGuard1, { 500, 300, 200, 110, 100 }, { 40, 40, 40, 40, 40 }, 120, 60, false, 90,
      "strike2", { -88, -35, -20, 7 }, "strike1", { -90, 4, -22, 35 }, NULL, NULL, 0, 0, 0,
      "home", "idle1", NULL,
      "TOWNGUARD", 70, "00390002;00390028", 20, "00390035", "OFCHITHI;00350009", "00390034;00390015", "BLOCK1;BLOCK2", 0, "" },

    { "TownGuard2", EnemyKind_TownGuard2, { 500, 300, 200, 110, 100 }, { 40, 40, 40, 40, 40 }, 120, 60, false, 90,
      "strike2", { -88, -14, -21, 27 }, "strike1", { -102, 7, -33, 46 }, NULL, NULL, 0, 0, 0,
      "home", "idle1", NULL,
      "TOWNGUARD", 70, "00370019;00370021", 20, "00370009", "OFCHITHI;00370012", "00370013;00370014", "BLOCK1;BLOCK2", 0, "" },

    { "BearSailor", EnemyKind_BearSailor, { 500, 300, 150, 100, 50 }, { 40, 40, 40, 40, 10 }, 300, 120, false, 0,
      "strike1", { -101, -60, -41, -21 }, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "home", "idle", NULL,
      "BEARSAILOR", 70, "00380000;00380007", 60, "00380015;00380018;00380019", "", "", "", 0, "" },

    { "RedTailPirate", EnemyKind_RedTailPirate, { 500, 200, 200, 100, 60 }, { 40, 40, 40, 40, 40 }, 240, 120, false, 90,
      "strike1", { -96, -50, -20, 50 }, "strike2", { -96, 29, 4, 74 }, NULL, NULL, 0, 0, 0,
      "home", "idle", "block",
      "REDTAILPIRATE", 50, "00490001;00490019", 0, "", "", "", "BLOCK1;BLOCK2", 25, "00490021;00490022;00490016;00490008" },

    { "CrazyHook", EnemyKind_CrazyHook, { 500, 300, 200, 100, 100 }, { 40, 40, 40, 40, 40 }, 120, 60, false, 0,
      "strike2", { -80, 10, -30, 34 }, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "idle1", "idle1", "block",
      "CRAZYHOOK", 70, "00420000;00420021", 20, "00420002;00420003", "00420009;00420010", "", "BLOCK1;BLOCK2", 0, "" },

    { "PegLeg", EnemyKind_PegLeg, { 500, 300, 200, 150, 100 }, { 40, 40, 40, 40, 40 }, 120, 60, false, 0,
      "strike1", NO_RECT, NULL, NO_RECT, "strike1", "strike2", 55, -24, 15,
      "idle", "idle", NULL,
      "PEGLEG", 50, "00410001;00410002", 0, "", "", "", "", 25, "00410005;00410006;00410007;00410008" },

    { "Mercat", EnemyKind_Mercat, { 500, 300, 200, 150, 100 }, { 40, 40, 40, 40, 40 }, 300, 150, false, 90,
      "strike1", { -111, -5, -22, 22 }, NULL, NO_RECT, "strike1", "strike1", 28, 0, 0,
      "home", "idle1;idle2;idle3;idle4", "block",
      "MERCAT", 0, "", 0, "", "00440012;00440013", "00440009;00440007", "BLOCK1;BLOCK2", 20, "00440002;00440003;00440004" },

    { "Siren", EnemyKind_Siren, { 500, 300, 200, 150, 100 }, { 40, 40, 40, 40, 40 }, 120, 60, false, 90,
      "strike1", NO_RECT, NULL, NO_RECT, "strike1", "strike1", 28, -10, -10,
      "idle", "idle", NULL,
      "SIREN", 0, "", 0, "", "", "", "", 0, "" },

    { "Tiger", EnemyKind_Tiger, { 500, 300, 200, 150, 100 }, { 40, 40, 40, 40, 40 }, 180, 180, false, 40,
      "strike1", { -63, -58, 0, -1 }, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "idle", "idle", "block",
      "TIGERGUARD", 50, "00510012;00510013;00510025", 0, "", "", "", "BLOCK1", 40, "00510004;00510006;00510018;00510029" },

    // Il suo colpo vale 5 e prende tutto attorno al corpo
    { "HermitCrab", EnemyKind_HermitCrab, { 400, 300, 300, 100, 50 }, { 50, 50, 50, 50, 50 }, 300, 300, false, 0,
      "strike1", CRAB_RECT, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "idle", "idle", NULL,
      "HERMITCRAB", 0, "", 0, "", "", "", "", 0, "" },

    { "Chameleon", EnemyKind_Chameleon, { 500, 300, 200, 150, 100 }, { 40, 40, 40, 40, 40 }, 180, 60, false, 0,
      "strike1", { -127, -32, -16, -8 }, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "idle", "idle", NULL,
      "CHAMELEON", 0, "", 0, "", "", "", "", 0, "" },

    { "Rat", EnemyKind_Rat, { 500, 300, 200, 150, 100 }, { 50, 50, 50, 50, 50 }, 60, 60, true, 0,
      "throweastwest", NO_RECT, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "idle", "idle", NULL,
      "RAT", 0, "", 0, "", "", "", "", 0, "" },

    { "Fish", EnemyKind_Fish, { 400, 400, 300, 100, 50 }, { 50, 50, 50, 300, 50 }, 180, 90, false, 0,
      "strike1", NO_RECT, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "swim", "swim", NULL,
      "FISH", 0, "", 0, "", "", "", "", 0, "" },

    { "LaRaux", EnemyKind_LaRaux, { 500, 300, 300, 150, 100 }, { 20, 20, 20, 20, 20 }, 120, 60, false, 0,
      "strike", { -117, -4, -30, 21 }, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "home", "idle", "blocklow",
      "RAUX", 0, "", 50, "00840003", "", "", "BLOCK1;BLOCK2", 0, "" },

    { "Katherine", EnemyKind_Katherine, { 500, 200, 200, 100, 50 }, { 40, 40, 40, 40, 40 }, 200, 200, false, 0,
      "strike1", { -175, -22, -13, 9 }, NULL, NO_RECT, NULL, NULL, 0, 0, 0,
      "home", "idle", "blocklow",
      "KATHERINE", 0, "", 100, "00470018", "", "", "BLOCK1;BLOCK2", 0, "" },

    { "Wolvington", EnemyKind_Wolvington, { 500, 300, 200, 56, 56 }, { 40, 40, 40, 40, 40 }, 120, 60, false, 0,
      "strike2", { -59, -63, -36, -8 }, NULL, NO_RECT, "strike3", "strike4", 65, -20, 10,
      "home", "idle", "block",
      "WOLVINGTON", 0, "", 0, "", "", "", "", 0, "" },

    { "Marrow", EnemyKind_Marrow, { 500, 300, 300, 150, 100 }, { 20, 20, 20, 20, 20 }, 120, 60, false, 0,
      "strike2", { -117, -4, -30, 21 }, NULL, NO_RECT, "strike1", "strike1", 65, -24, -24,
      "home", "home", "block",
      "MARROW", 0, "", 0, "", "", "", "BLOCK1;BLOCK2", 0, "" },
};

// Dove si trova il punto e dove fa atterrare
static std::vector<std::pair<Point, Point>> s_JumpSwitches;

static const double TICK_MS = 1000.0 / 60.0;
static const double PIXELS_PER_METER = 75.0;
static const double JUMP_GRAVITY = 2000.0;
static const int ATTACK_CHANCE = 99;
static const int KNOCKBACK_SPEED = 200;
// I dadi si tirano solo ogni 33 millesimi: negli altri fotogrammi nessuno para, salta o cambia idea
static const int DICE_INTERVAL = 33;
static const int NO_DICE = 0x1fffffff;

// Numero a caso da 0 a max - 1
static int Random(int max)
{
    return Util::GetRandomNumber(0, max - 1);
}

// Divide un elenco scritto con il punto e virgola
static std::vector<std::string> Split(const char* pText)
{
    std::vector<std::string> list;
    std::stringstream stream(pText);
    std::string item;
    while (std::getline(stream, item, ';'))
    {
        list.push_back(item);
    }
    return list;
}

static std::string PickOne(const std::vector<std::string>& list)
{
    return list[Random((int)list.size())];
}

//=====================================================================================================================
// Preparazione
//=====================================================================================================================

EnemyBrain::EnemyBrain()
    :
    m_pKind(NULL), m_Level(0), m_bAlwaysChase(false), m_bBomber(false),
    m_pOwner(NULL), m_pPhysics(NULL), m_pPosition(NULL), m_pAnimation(NULL), m_pRender(NULL), m_pEnemyAI(NULL), m_pClaw(NULL),
    m_State(State_Home), m_bActive(false), m_bSpoke(false), m_bAngry(false), m_bShot(false), m_bCannotWalk(false),
    m_bDucking(false), m_bHighShot(true), m_bAnimationEnded(false), m_bFacingRight(false), m_bWasOffGround(false),
    m_TickRest(0.0), m_ExactNow(100000.0), m_StillTicks(0), m_LastSwitch(-1), m_bNeedsBorders(false), m_bSecondIdle(false), m_LastX(0.0),
    m_Left(0), m_Right(0), m_Zone(6), m_ZoneExitTime(-1), m_Now(100000), m_StateStart(0), m_Wait(0),
    m_bBitten(false), m_NextAttack(0), m_NextPhase(0), m_Alpha(255), m_bHidden(false), m_NextShot(0), m_NextDodge(0), m_NextIdleAnimation(0), m_DodgeChance(0), m_InvulnerableUntil(0),
    m_RageUntil(0), m_ShotsLeft(0), m_StabsLeft(0), m_Dice(0), m_DiceTimer(0), m_BossRect(NO_RECT), m_BossDamage(0), m_HealthMark(100),
    m_StartY(0.0), m_CallOffset(0.0), m_bCalling(false), m_SettleTicks(0), m_HugKeys(0), m_NextHugDamage(0), m_TargetX(0.0), m_CrabLastX(0.0), m_Speed(0.0),
    m_bJustBorn(true), m_bCounter(false), m_Reaction(Reaction_None)
{
}

// Riconosce il tipo di nemico dal nome nell'XML
bool EnemyBrain::Init(TiXmlElement* pData)
{
    std::string name;
    DO_AND_CHECK(ParseValueFromXmlElem(&name, pData->FirstChildElement("Kind")));
    ParseValueFromXmlElem(&m_bAlwaysChase, pData->FirstChildElement("AlwaysChase"));
    ParseValueFromXmlElem(&m_bBomber, pData->FirstChildElement("Bomber"));

    for (const EnemyKindData& kind : s_Kinds)
    {
        if (name == kind.pName)
        {
            m_pKind = &kind;
            m_DodgeChance = kind.dodgeChance;
            return true;
        }
    }

    LOG_ERROR("Unknown enemy kind: " + name);
    return false;
}

// Prende i componenti del nemico e il livello in cui sta
void EnemyBrain::PostInit(Actor* pOwner)
{
    m_pOwner = pOwner;
    m_pPhysics = pOwner->GetRawComponent<PhysicsComponent>(true);
    m_pPosition = pOwner->GetRawComponent<PositionComponent>(true);
    m_pAnimation = pOwner->GetRawComponent<AnimationComponent>(true);
    m_pRender = pOwner->GetRawComponent<ActorRenderComponent>(true);
    m_pEnemyAI = pOwner->GetRawComponent<EnemyAIComponent>(true);
    m_pEnemyAI->SetBrain(this);
    m_bFacingRight = m_pRender->IsMirrored();
    m_StartY = m_pPosition->GetY();
    m_Level = (int)g_pApp->GetGameLogic()->GetCurrentLevelData()->GetLevelNumber();
    m_LevelPath = "/LEVEL" + ToStr(m_Level);
}

void EnemyBrain::SetBorders(int left, int right, bool bCannotWalk)
{
    m_Left = left;
    m_Right = right;
    m_bCannotWalk = bCannotWalk;
}

// Boss, pesci e i camaleonti senza limiti nel livello hanno bisogno di limiti calcolati; gli altri usano quelli del livello e li stringono camminando
bool EnemyBrain::UsesLevelBorders() const
{
    return !IsBoss() && m_pKind->kind != EnemyKind_Fish &&
        (m_pKind->kind != EnemyKind_Chameleon || m_bHasLevelBorders);
}

void EnemyBrain::SetLevelBorders(int left, int right)
{
    m_Left = left != 0 ? left : INT_MIN / 2;
    m_Right = right != 0 ? right : INT_MAX / 2;
    m_bCannotWalk = IsOnNarrowFloor();
}

// Il pavimento sotto i piedi: terra nella riga sotto e niente nella riga dei piedi
bool EnemyBrain::HasFloorTile(int x) const
{
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    const int row = (int)floor(Y() + 0.5) + GetFeet() + 1;
    const int type = pPhysics->VGetTileType(x, row);
    return type >= 1 && type <= 3 && pPhysics->VGetTileType(x, row - 1) == 0;
}

// Se il pavimento finisce a meno di 50 punti da tutti e due i lati, il nemico non cammina
bool EnemyBrain::IsOnNarrowFloor() const
{
    const int x = (int)X();
    if (!HasFloorTile(x))
    {
        return false;
    }
    bool bLeftEnds = false;
    bool bRightEnds = false;
    for (int i = 1; i < 50; i++)
    {
        bLeftEnds = bLeftEnds || !HasFloorTile(x - i);
        bRightEnds = bRightEnds || !HasFloorTile(x + i);
    }
    return bLeftEnds && bRightEnds;
}

// Dove il pavimento finisce o c'e' un muro, torna al punto di prima e lo tiene come nuovo limite
void EnemyBrain::TightenBorders()
{
    const double x = X();
    const double oldX = m_LastX;
    m_LastX = x;
    const bool bWalks = m_State == State_Pace || m_State == State_Run || m_State == State_Walk ||
        m_State == State_RollForward || m_State == State_RollBackward || m_State == State_StepTo;
    if (!UsesLevelBorders() || !bWalks || x == oldX || fabs(x - oldX) > 20 || !HasFloorTile((int)oldX))
    {
        return;
    }
    int left, right, feet;
    GetBody(left, right, feet);
    // Quanto poggia davanti e dietro: non e' uguale per tutti (la tigre ha la coda)
    int front = 0;
    int back = 0;
    switch (m_pKind->kind)
    {
        case EnemyKind_Rat: front = 10; back = 10; break;
        case EnemyKind_HermitCrab: front = 25; back = 30; break;
        case EnemyKind_Soldier: front = 11; back = 11; break;
        case EnemyKind_CutThroat:
        case EnemyKind_RobberThief: front = 15; back = 15; break;
        case EnemyKind_PegLeg: front = 12; back = 39; break;
        case EnemyKind_Mercat: front = 51; back = 40; break;
        case EnemyKind_Siren: front = 33; back = 26; break;
        case EnemyKind_Chameleon: front = 27; back = 64; break;
        case EnemyKind_Tiger: front = 23; back = 48; break;
        default: break;
    }
    if (front != 0)
    {
        left = m_bFacingRight ? -back : -front;
        right = m_bFacingRight ? front : back;
    }
    double stop = x;
    if (x < oldX)
    {
        if (!HasFloorTile((int)x + left)) { m_Left = (int)oldX; }
        stop = (std::max)(x, (std::min)(oldX, (double)m_Left));
    }
    else
    {
        if (!HasFloorTile((int)x + right)) { m_Right = (int)oldX; }
        stop = (std::min)(x, (std::max)(oldX, (double)m_Right));
    }
    if (stop != x)
    {
        const Point position(stop, Y());
        g_pApp->GetGameLogic()->VGetGamePhysics()->VSetPosition(m_pOwner->GetGUID(), position);
        m_pPosition->SetPosition(position);
        m_LastX = stop;
    }
}

void EnemyBrain::ClearJumpSwitches()
{
    s_JumpSwitches.clear();
}

void EnemyBrain::AddJumpSwitch(const Point& position, const Point& target)
{
    s_JumpSwitches.push_back(std::make_pair(position, target));
}

bool EnemyBrain::TakeNeedsBorders()
{
    bool bNeeds = m_bNeedsBorders;
    m_bNeedsBorders = false;
    return bNeeds;
}

// Larghezza del corpo e altezza dei piedi. Falso per gli animali
bool EnemyBrain::GetBody(int& left, int& right, int& feet) const
{
    left = -20;
    right = 20;
    feet = 61;
    switch (m_pKind->kind)
    {
        case EnemyKind_Rat: left = -23; right = 28; feet = 33; return false;
        case EnemyKind_HermitCrab: left = -25; right = 30; feet = 23; return false;
        case EnemyKind_Fish: left = -19; right = 24; return false;
        case EnemyKind_Soldier: left = -15; right = 15; feet = 50; break;
        case EnemyKind_Officer:
        case EnemyKind_TownGuard1: feet = 51; break;
        case EnemyKind_CutThroat:
        case EnemyKind_RobberThief: feet = 55; break;
        case EnemyKind_TownGuard2: feet = 71; break;
        case EnemyKind_PegLeg:
        case EnemyKind_Katherine: feet = 50; break;
        case EnemyKind_LaRaux: left = 0; feet = 52; break;
        default: break;
    }
    return true;
}

bool EnemyBrain::CanBeGrabbed() const
{
    switch (m_State)
    {
        // Si puo' afferrare anche chi colpisce, spara o sta per saltare: se e' gia' in aria
        // lo esclude l'altezza dei piedi
        case State_StartHug: case State_Hug:
        case State_CrabFall: case State_PhaseOut: case State_PhaseIn:
        case State_Swim: case State_Bite: case State_Leap: case State_Flounder:
            return false;
        default:
            return true;
    }
}

void EnemyBrain::Enter()
{
    m_bActive = true;
    RememberHealth();
    // Marrow comincia a chiamare il pappagallo solo dopo che il pavimento si e' chiuso, o se Claw e' gia' morto una volta
    m_HealthMark = m_bJustBorn ? 0 : 100;
    // Appena nati quasi tutti stanno fermi ad aspettare
    const bool bStartsIdle = !IsBoss() && m_pKind->kind != EnemyKind_Siren && m_pKind->kind != EnemyKind_Tiger &&
        m_pKind->kind != EnemyKind_PegLeg && m_pKind->kind != EnemyKind_Rat && m_pKind->kind != EnemyKind_Fish &&
        m_pKind->kind != EnemyKind_HermitCrab && m_pKind->kind != EnemyKind_Chameleon;
    if (m_bJustBorn && bStartsIdle)
    {
        Idle();
    }
    else
    {
        Home();
    }
    m_bJustBorn = false;
}

// Quanto sono piu' in basso i piedi rispetto al centro. Zero: non sta per terra
int EnemyBrain::GetFeet() const
{
    switch (m_pKind->kind)
    {
        case EnemyKind_Fish: return 0;
        case EnemyKind_Rat: return 33;
        case EnemyKind_HermitCrab: return 23;
        case EnemyKind_Chameleon: return 25;
        case EnemyKind_Siren: return 44;
        case EnemyKind_Tiger: return 48;
        case EnemyKind_Soldier: case EnemyKind_Mercat: case EnemyKind_PegLeg: case EnemyKind_Katherine: return 50;
        case EnemyKind_Officer: case EnemyKind_TownGuard1: return 51;
        case EnemyKind_LaRaux: case EnemyKind_Marrow: return 52;
        case EnemyKind_CutThroat: case EnemyKind_RobberThief: return 55;
        case EnemyKind_TownGuard2: return 71;
        default: return 61;
    }
}

// I nemici si appoggiano subito a terra, partendo da 32 punti piu' in alto
void EnemyBrain::PutOnGround()
{
    const int feet = GetFeet();
    if (feet == 0)
    {
        return;
    }
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    const int x = (int)X();
    const int start = (int)Y() - 32 + feet;
    for (int y = start; y < start + 2000; y++)
    {
        const int type = pPhysics->VGetTileType(x, y);
        if (type >= 1 && type <= 3)
        {
            const Point position(X(), y - 1 - feet);
            pPhysics->VSetPosition(m_pOwner->GetGUID(), position);
            m_pPosition->SetPosition(position);
            m_StartY = position.y;
            return;
        }
    }
}

// Il nemico smette di decidere da solo: rimette a posto gravita', trasparenza e corpo
void EnemyBrain::Leave()
{
    if (m_State == State_Hug || m_State == State_StartHug)
    {
        EndHug();
    }
    if (m_State == State_Jump || m_State == State_JumpBack || m_State == State_Flip || m_State == State_Carried ||
        m_State == State_CrabFall || m_State == State_Leap || m_State == State_Flounder)
    {
        m_pPhysics->RestoreGravityScale();
    }
    if (m_State == State_PhaseOut || m_State == State_PhaseIn)
    {
        m_pRender->SetAlpha(255);
        if (m_bHidden)
        {
            m_bHidden = false;
            g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());
        }
    }
    m_bActive = false;
    m_State = State_Home;
}

void EnemyBrain::OnDeath()
{
    Leave();
}

//=====================================================================================================================
// Piccoli aiuti
//=====================================================================================================================

double EnemyBrain::X() const { return m_pPosition->GetX(); }
double EnemyBrain::Y() const { return m_pPosition->GetY(); }

// Cambia animazione. Se il nemico non ce l'ha usa quella da fermo
void EnemyBrain::Play(const char* pAnimation, bool bRestart)
{
    std::string name(pAnimation);
    if (!m_pAnimation->HasAnimation(name))
    {
        name = "idle";
        if (!m_pAnimation->HasAnimation(name))
        {
            return;
        }
    }
    if (bRestart || m_pAnimation->GetCurrentAnimationName() != name)
    {
        m_pAnimation->SetAnimation(name);
        if (bRestart)
        {
            m_pAnimation->ResetAnimation();
        }
    }
    m_bAnimationEnded = false;
}

// Ogni tanto dice una frase scelta a caso
void EnemyBrain::Speak(int chance, const Sounds& sounds)
{
    if (sounds.empty() || Random(100) >= chance)
    {
        return;
    }
    Sounds paths;
    paths.push_back(m_LevelPath + "/SOUNDS/" + m_pKind->pSoundFolder + "/" + PickOne(sounds) + ".WAV");
    m_pEnemyAI->TryPlaySpeechSound(100, paths);
}

// Fa un suono, solo se il nemico e' vicino allo schermo
void EnemyBrain::Sound(const Sounds& sounds)
{
    if (!sounds.empty() && m_pEnemyAI->IsOnScreen(150))
    {
        Util::PlaySimpleSound(m_LevelPath + "/SOUNDS/" + m_pKind->pSoundFolder + "/" + PickOne(sounds) + ".WAV");
    }
}

void EnemyBrain::Face()
{
    m_bFacingRight = m_ClawPosition.x >= X();
    m_pRender->SetMirrored(m_bFacingRight);
}

// La velocita' in altezza non si tocca, se no il nemico resterebbe sospeso
void EnemyBrain::Move(double pixelsPerSecond)
{
    m_Speed = pixelsPerSecond;
    Point velocity = m_pPhysics->GetVelocity();
    m_pPhysics->SetVelocity(Point(pixelsPerSecond / PIXELS_PER_METER, velocity.y));
}

bool EnemyBrain::IsBlocked(double speed)
{
    return m_bCannotWalk || (speed < 0 && X() <= m_Left) || (speed > 0 && X() >= m_Right);
}

// Vero se laggiu' c'e' pavimento e nessun muro in mezzo
bool EnemyBrain::HasGroundAt(double x)
{
    if (x < m_Left || x > m_Right)
    {
        return false;
    }
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    Point there(x, Y());
    if (pPhysics->VRayCast(Point(X(), Y()), there, CollisionFlag_Solid).foundIntersection)
    {
        return false;
    }
    return pPhysics->VRayCast(there, Point(x, Y() + 100), CollisionFlag_Solid | CollisionFlag_Ground).foundIntersection;
}

// Il salto piu' leggero possibile che arriva nel punto dato
void EnemyBrain::LaunchTo(const Point& delta)
{
    double distance = sqrt(delta.x * delta.x + delta.y * delta.y);
    double time = sqrt(2.0 * distance / JUMP_GRAVITY);
    if (time < 0.05)
    {
        Home();
        return;
    }
    Point speed(delta.x / time, delta.y / time - JUMP_GRAVITY * time / 2.0);
    double worldGravity = g_pApp->GetGameLogic()->VGetGamePhysics()->GetGravity().y;
    g_pApp->GetGameLogic()->VGetGamePhysics()->VSetGravityScale(
        m_pOwner->GetGUID(), (float)(JUMP_GRAVITY / PIXELS_PER_METER / worldGravity));
    m_Speed = speed.x;
    m_bWasOffGround = false;
    m_StillTicks = 0;
    m_Wait = (int)(time * 1000.0);
    m_pPhysics->SetVelocity(Point(speed.x / PIXELS_PER_METER, speed.y / PIXELS_PER_METER));
}

bool EnemyBrain::ShowsHitBurst() const
{
    return m_pKind == NULL || (m_pKind->kind != EnemyKind_Rat && m_pKind->kind != EnemyKind_HermitCrab &&
        m_pKind->kind != EnemyKind_Fish);
}

// I pesci hanno un morso tutto loro
bool EnemyBrain::HurtsByTouch() const
{
    return m_pKind != NULL && m_pKind->kind != EnemyKind_Fish;
}

// Anche quando non sta colpendo resta attivo un quadratino al centro del nemico: se Claw ci finisce sopra si fa male
void EnemyBrain::HurtByTouch()
{
    // L'orso che stringe non ferisce anche col corpo: spezzerebbe la sua stessa presa
    if (!HurtsByTouch() || m_bHidden || m_State == State_Carried || m_State == State_Hug ||
        m_pOwner->GetRawComponent<HealthComponent>(true)->GetHealth() <= 0)
    {
        return;
    }
    int damage = 10;
    switch (m_pKind->kind)
    {
        case EnemyKind_Rat: case EnemyKind_HermitCrab: damage = 5; break;
        case EnemyKind_Tiger: damage = 20; break;
        case EnemyKind_Wolvington: damage = 30; break;
        default: break;
    }
    const SDL_Rect center = { (int)X() - 1, (int)Y() - 1, 2, 2 };
    EncounterUtil::HitClaw(center, damage, m_pOwner->GetGUID());
}

void EnemyBrain::AreaDamage(const SDL_Rect& rect, int damage)
{
    // Le quattro misure sono i lati, non la larghezza
    Point size(rect.w - rect.x, rect.h - rect.y);
    Point center((rect.x + rect.w) / 2.0, (rect.y + rect.h) / 2.0);
    if (m_bFacingRight)
    {
        center.x = -center.x;
    }
    ActorTemplates::CreateAreaDamage(Point(X(), Y()) + center, size, damage, CollisionFlag_EnemyAIAttack, "Rectangle",
        DamageType_MeleeAttack, m_bFacingRight ? Direction_Right : Direction_Left, m_pOwner->GetGUID());
}

//=====================================================================================================================
// Dove si trova Claw
//=====================================================================================================================

void EnemyBrain::UpdateZone()
{
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    if (!pClaw)
    {
        m_pClaw = NULL;
        m_Zone = 6;
        return;
    }
    m_pClaw = pClaw->GetRawComponent<ClawControllableComponent>(true);
    m_ClawPosition = pClaw->GetPositionComponent()->GetPosition();
    m_ClawPosition.y += m_pClaw->GetFallDeathOffset();
    m_bDucking = m_pClaw->IsDucking();

    // Con l'invisibilita' i nemici non si accorgono di niente e restano a quello che sapevano prima
    if (pClaw->GetRawComponent<PowerupComponent>(true)->HasPowerup(PowerupType_Invisibility))
    {
        return;
    }

    // Chi lo ha ucciso continua a colpirlo finche' lo vede cadere
    if (!m_pClaw->IsDying() || m_pClaw->IsFallDying())
    {
        // Le zone non escono dal giro di guardia, se non per la larghezza della zona 3
        const double x = floor(m_ClawPosition.x + 0.5);
        const double y = floor(m_ClawPosition.y + 0.5);
        const double margin = m_pKind->zoneX[3];
        for (int zone = 4; zone >= 0; zone--)
        {
            double width = m_pKind->zoneX[zone];
            double height = m_pKind->zoneY[zone];
            double left = (std::max)(X() - width, m_Left - margin);
            double right = (std::min)(X() + width, m_Right + margin);
            if (m_bAlwaysChase && zone < 2)
            {
                height = 10000;
                left = X() - height;
                right = X() + height;
            }
            if (x >= left && x < right && y >= Y() - height && y < Y() + height)
            {
                m_Zone = zone;
                m_ZoneExitTime = -1;
                return;
            }
        }
    }

    HumanView* pView = g_pApp->GetHumanView();
    if (pView && pView->GetCamera())
    {
        SDL_Rect camera = pView->GetCamera()->GetCameraRect();
        SDL_Rect mine = m_pRender->VGetPositionRect();
        if (!SDL_HasIntersection(&camera, &mine))
        {
            m_Zone = 6;
            m_ZoneExitTime = -1;
            return;
        }
    }

    // Prima di lasciar perdere aspetta mezzo secondo
    if (m_ZoneExitTime < 0)
    {
        m_ZoneExitTime = m_Now + 500;
    }
    else if (m_Now >= m_ZoneExitTime)
    {
        m_Zone = 5;
    }
}

// Claw e' alla stessa altezza, nello schermo e senza muri in mezzo
bool EnemyBrain::SeesClaw()
{
    if (m_pClaw == NULL || (m_pClaw->IsDying() && !m_pClaw->IsFallDying()) || fabs(m_ClawPosition.y - Y()) >= 50)
    {
        return false;
    }
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    if (pClaw->GetRawComponent<PowerupComponent>(true)->HasPowerup(PowerupType_Invisibility))
    {
        return false;
    }
    HumanView* pView = g_pApp->GetHumanView();
    if (pView && pView->GetCamera())
    {
        SDL_Rect camera = pView->GetCamera()->GetCameraRect();
        SDL_Rect mine = m_pRender->VGetPositionRect();
        if (!SDL_HasIntersection(&camera, &mine))
        {
            return false;
        }
    }
    // Guarda una casella ogni 32 punti, piu' quella dove sta Claw
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    const int y = (int)Y();
    const int target = (int)floor(m_ClawPosition.x + 0.5);
    const int step = target > (int)X() ? 32 : -32;
    for (int x = (int)X(); step > 0 ? x <= target : x >= target; x += step)
    {
        if (pPhysics->VGetTileType(x, y) == CollisionType_Solid)
        {
            return false;
        }
    }
    return pPhysics->VGetTileType(target, y) != CollisionType_Solid;
}

// Claw sta per colpire dalla mia parte, con la spada o con un'altra arma
bool EnemyBrain::IsClawAttackingMe()
{
    return m_pClaw != NULL && m_pClaw->IsAboutToHit() && m_pClaw->IsFacingRight() != m_bFacingRight;
}

// Quasi tutti saltano indietro quando vedono arrivare la spada, ma ogni volta con meno voglia
void EnemyBrain::TryDodge()
{
    if (m_DodgeChance <= 0 || m_Now < m_NextDodge || m_Zone < 3 || m_Zone > 4)
    {
        return;
    }
    if ((m_pKind->kind == EnemyKind_Siren && m_Level != 12) || !IsClawAttackingMe())
    {
        return;
    }
    switch (m_State)
    {
        case State_Strike: case State_Hit: case State_Block: case State_Jump: case State_JumpBack:
        case State_RollForward: case State_RollBackward: case State_Lunge:
            return;
        default:
            break;
    }
    if (Random(100) < m_DodgeChance)
    {
        if (m_pKind->kind != EnemyKind_Tiger)
        {
            m_DodgeChance = max(0, m_DodgeChance - 30);
            Speak(100, Split(m_pKind->pDodgeSounds));
        }
        m_NextDodge = m_Now + 500;
        JumpBack();
    }
}

//=====================================================================================================================
// Azioni
//=====================================================================================================================

void EnemyBrain::SetState(State state)
{
    if ((m_State == State_Jump || m_State == State_JumpBack || m_State == State_Flip) &&
        state != State_Jump && state != State_JumpBack && state != State_Flip)
    {
        m_pPhysics->RestoreGravityScale();
    }
    m_State = state;
    m_StateStart = m_Now;
    m_bShot = false;
    m_bAnimationEnded = false;
}

void EnemyBrain::Home()
{
    if (m_pKind->kind == EnemyKind_Fish)
    {
        Swim();
        return;
    }
    const bool bAfterStrike = m_bAnimationEnded && (m_State == State_Strike || m_State == State_Stab);
    SetState(State_Home);
    Move(0);
    m_bCounter = false;
    if (bAfterStrike)
    {
        // Finito il colpo resta nell'ultima posa, senza ricominciare l'animazione
        shared_ptr<Animation> pAnimation = m_pAnimation->GetCurrentAnimation();
        const std::vector<AnimationFrame>& frames = pAnimation->GetAnimFrames();
        if (!frames.empty() && frames.back().command == ANI_FRAME_HOLD_LAST)
        {
            pAnimation->SetAnimationFrame((int)frames.size() - 1);
            pAnimation->Pause();
        }
    }
    switch (m_pKind->kind)
    {
        case EnemyKind_Mercat:
            Play(m_pKind->pHomeAnimation, false);
            m_Wait = 1000 + Random(1001);
            m_NextIdleAnimation = m_Now + m_Wait;
            break;
        case EnemyKind_Siren:
        {
            Play(m_pKind->pHomeAnimation, false);
            m_Wait = 1000 + Random(1001);
            int dice = Random(101);
            if (dice < 25) { Speak(100, Split("00460010")); }
            else if (dice > 75) { Speak(100, Split("00980002")); }
            break;
        }
        case EnemyKind_PegLeg:
        case EnemyKind_Tiger:
            Play(m_pKind->pHomeAnimation, false);
            break;
        default:
            break;
    }
}

void EnemyBrain::Idle()
{
    SetState(State_Idle);
    Move(0);
    // Questi brontolano solo se Claw e' nei paraggi
    const bool bNeedsClaw = m_pKind->kind == EnemyKind_BearSailor || m_pKind->kind == EnemyKind_CrazyHook ||
        m_pKind->kind == EnemyKind_TownGuard1 || m_pKind->kind == EnemyKind_TownGuard2;
    if (!bNeedsClaw || m_Zone != 6)
    {
        Speak(m_pKind->idleChance, Split(m_pKind->pIdleSounds));
    }
    Play(Split(m_pKind->pIdleAnimations)[0].c_str(), false);
    bool bLongWait = m_pKind->kind == EnemyKind_Officer || m_pKind->kind == EnemyKind_Soldier || m_pKind->kind == EnemyKind_CutThroat;
    m_Wait = bLongWait ? 4000 : 2000;
    m_bSecondIdle = false;
}

// Le guardie della citta' non badano a Claw finche' non hanno finito tutta l'attesa
void EnemyBrain::DecideTownGuardIdle()
{
    if (!m_bAnimationEnded && !m_bSecondIdle)
    {
        return;
    }
    shared_ptr<Animation> pAnimation;
    if (!m_bSecondIdle)
    {
        m_bSecondIdle = true;
        m_StateStart = m_Now;
        m_Wait = Random(2001);
        Play("idle2");
        pAnimation = m_pAnimation->GetCurrentAnimation();
        pAnimation->Pause();
        m_bAnimationEnded = false;
        return;
    }
    if (m_Now - m_StateStart < m_Wait)
    {
        return;
    }
    pAnimation = m_pAnimation->GetCurrentAnimation();
    if (pAnimation->IsPaused())
    {
        pAnimation->Resume();
    }
    if (m_bAnimationEnded)
    {
        Pace();
    }
}

// Va avanti e indietro nella sua zona
void EnemyBrain::Pace()
{
    if (m_bCannotWalk)
    {
        const bool bTownGuard = m_pKind->kind == EnemyKind_TownGuard1 || m_pKind->kind == EnemyKind_TownGuard2;
        if (m_State != State_Idle || bTownGuard)
        {
            Idle();
        }
        return;
    }
    SetState(State_Pace);
    m_bFacingRight = X() < m_Right;
    m_pRender->SetMirrored(m_bFacingRight);
    const bool bRat = m_pKind->kind == EnemyKind_Rat;
    const int speed = bRat ? m_pKind->walkSpeed : 120;
    Play(m_pKind->kind == EnemyKind_CutThroat || bRat ? "walk" : "fastadvance", false);
    Move(m_bFacingRight ? speed : -speed);
}

// Corre verso Claw. Se la strada e' chiusa aspetta
void EnemyBrain::Run()
{
    SetState(State_Run);
    Face();
    double speed = m_bFacingRight ? m_pKind->runSpeed : -m_pKind->runSpeed;
    bool bBlocked = IsBlocked(speed);
    Play(bBlocked ? m_pKind->pHomeAnimation : "fastadvance", false);
    Move(bBlocked ? 0 : speed);
}

// Cammina verso Claw. Se la strada e' chiusa aspetta
void EnemyBrain::Walk()
{
    SetState(State_Walk);
    Face();
    double speed = m_bFacingRight ? m_pKind->walkSpeed : -m_pKind->walkSpeed;
    bool bBlocked = IsBlocked(speed);
    std::string advance("advance");
    Play(bBlocked ? m_pKind->pHomeAnimation : (m_pAnimation->HasAnimation(advance) ? "advance" : "fastadvance"), false);
    Move(bBlocked ? 0 : speed);
}

// Colpisce da vicino
void EnemyBrain::Strike()
{
    if (IsBoss())
    {
        StrikeWith(m_pKind->pStrikeAnimation, m_pKind->strikeRect, m_pKind->kind == EnemyKind_Wolvington ? 30 : 10);
        return;
    }
    SetState(State_Strike);
    Move(0);
    Face();
    Speak(m_pKind->strikeChance, Split(m_pKind->pStrikeSounds));
    if (m_bCounter)
    {
        Play("strike1");
    }
    else
    {
        Play(m_bDucking && m_pKind->pDuckStrikeAnimation ? m_pKind->pDuckStrikeAnimation : m_pKind->pStrikeAnimation);
    }
}

// Falso se non e' ancora pronto a tirare di nuovo
bool EnemyBrain::Fire()
{
    if (m_Now < m_NextShot)
    {
        return false;
    }
    SetState(State_Fire);
    Move(0);
    Face();

    m_bHighShot = !m_bDucking;
    switch (m_pKind->kind)
    {
        case EnemyKind_Soldier:
            m_NextShot = m_Now + 500;
            m_bHighShot = m_Level != 2 || !m_bDucking;
            break;
        case EnemyKind_CutThroat:
            m_NextShot = m_Now + (m_Level == 3 ? 2000 : 1500);
            break;
        case EnemyKind_RobberThief:
            m_NextShot = m_Now + 1500;
            break;
        case EnemyKind_PegLeg:
            Speak(m_pKind->strikeChance, Split(m_pKind->pStrikeSounds));
            // Arrabbiato, o nel livello 10, spara una volta alto e una basso
            if (m_Now < m_RageUntil || m_Level == 10)
            {
                m_bCounter = !m_bCounter;
                m_bHighShot = m_bCounter;
            }
            break;
        case EnemyKind_Siren:
            m_ShotsLeft = 4;
            m_Wait = 0;
            break;
        default:
            break;
    }
    Play(m_bHighShot ? m_pKind->pShotAnimation : m_pKind->pDuckShotAnimation);
    return true;
}

// Sta fermo per un po'
void EnemyBrain::Pause(int ms)
{
    SetState(State_Pause);
    Move(0);
    Play(m_pKind->pHomeAnimation, false);
    m_Wait = ms;
}

// Fa un salto indietro, se dietro c'e' pavimento
void EnemyBrain::JumpBack()
{
    Face();
    double delta = m_bFacingRight ? -100 : 100;
    if (!HasGroundAt(X() + delta))
    {
        return;
    }
    SetState(State_JumpBack);
    if (m_pKind->kind == EnemyKind_TownGuard1 || m_pKind->kind == EnemyKind_TownGuard2)
    {
        Sound(Split("LEJUMP2"));
    }
    Play(m_pKind->kind == EnemyKind_LaRaux ? "jumpback" : "jump");
    if (m_pKind->kind == EnemyKind_Wolvington)
    {
        Speak(100, Split("00880005"));
    }
    LaunchTo(Point(delta, 0));
}

// Ogni punto vale una volta sola, finche' il nemico non se ne allontana
void EnemyBrain::CheckJumpSwitches()
{
    int touched = -1;
    for (size_t i = 0; i < s_JumpSwitches.size(); i++)
    {
        const Point& position = s_JumpSwitches[i].first;
        if (fabs(position.x - X()) < 24 && fabs(position.y - Y()) < 64)
        {
            touched = (int)i;
            break;
        }
    }
    if (touched == m_LastSwitch)
    {
        return;
    }
    // Salta solo chi sta camminando
    if (touched >= 0 && m_State != State_Pace && m_State != State_Run && m_State != State_Walk)
    {
        return;
    }
    m_LastSwitch = touched;
    if (touched >= 0)
    {
        JumpTo(s_JumpSwitches[touched].second);
    }
}

void EnemyBrain::JumpTo(const Point& target)
{
    SetState(State_Jump);
    m_bFacingRight = target.x >= X();
    m_pRender->SetMirrored(m_bFacingRight);
    Play("jump");
    // Dopo il salto i vecchi limiti del cammino non valgono piu'
    m_Left = INT_MIN / 2;
    m_Right = INT_MAX / 2;
    LaunchTo(Point(target.x - X(), target.y - Y()));
}

// Para il colpo. Alcuni nemici scivolano indietro
void EnemyBrain::Block()
{
    SetState(State_Block);
    Move(0);
    Face();
    Play(m_pKind->pBlockAnimation ? m_pKind->pBlockAnimation : "home");
    if (SlidesWhenBlocking())
    {
        Move(m_bFacingRight ? -KNOCKBACK_SPEED : KNOCKBACK_SPEED);
    }
    if (m_pKind->kind == EnemyKind_Wolvington)
    {
        Util::PlaySimpleSound(m_LevelPath + "/SOUNDS/BLOCK2.WAV");
    }
    Sound(Split(m_pKind->pBlockSounds));
    m_Wait = m_pKind->kind == EnemyKind_Tiger ? 250 : 0;
    if (m_pKind->kind == EnemyKind_TownGuard1 || m_pKind->kind == EnemyKind_TownGuard2)
    {
        Speak(40, Split(m_pKind->pDodgeSounds));
    }
    else if (m_pKind->kind == EnemyKind_CrazyHook)
    {
        Speak(40, Split("00420015"));
    }
}

// I capi e i pirati di Red Tail parando scivolano indietro, e intanto non si possono colpire
bool EnemyBrain::SlidesWhenBlocking() const
{
    return IsBoss() || m_pKind->kind == EnemyKind_RedTailPirate;
}

// Scivola all'indietro sempre piu' piano
void EnemyBrain::SlowDown()
{
    if (fabs(m_Speed) > 0)
    {
        double speed = m_Speed > 0 ? max(0.0, m_Speed - 25) : std::min(0.0, m_Speed + 25);
        Move(IsBlocked(speed) ? 0 : speed);
    }
}

void EnemyBrain::Hit(bool bMelee)
{
    SetState(State_Hit);
    Face();
    std::string low("hitlow");
    const bool bHigh = bMelee && m_pClaw != NULL && m_pClaw->IsUppercut();
    Play(bHigh ? "hithigh" : (m_pAnimation->HasAnimation(low) ? "hitlow" : "hithigh"));

    // L'uncino non indietreggia, gli altri si'
    if (m_pKind->kind == EnemyKind_CrazyHook)
    {
        Move(0);
    }
    else
    {
        Move(m_bFacingRight ? -KNOCKBACK_SPEED : KNOCKBACK_SPEED);
    }
}

// Il colpo di base e in piu', per qualcuno, la voce
void EnemyBrain::PlayHitSounds(bool bHigh)
{
    switch (m_pKind->kind)
    {
        case EnemyKind_Fish:
        case EnemyKind_Rat:
            Util::PlayRandomHitSound();
            return;
        case EnemyKind_TownGuard1: case EnemyKind_TownGuard2: case EnemyKind_CrazyHook:
            Sound(Split(m_pKind->pHitSounds));
            break;
        case EnemyKind_Mercat:
            Speak(100, Split(m_pKind->pHitSounds));
            break;
        default:
            break;
    }

    if (m_pKind->kind == EnemyKind_Soldier) { Sound(Split("00320005")); }
    else if (m_pKind->kind == EnemyKind_PegLeg && !bHigh) { Sound(Split("00410003")); }
    // Il pirata di Coda Rossa ha solo il rumore del colpo
    else if (m_pKind->kind != EnemyKind_RedTailPirate)
    {
        Util::PlaySimpleSound(bHigh ? SOUND_GAME_HIT_HIGH : SOUND_GAME_HIT_LOW);
    }

    if (bHigh) { Util::PlayRandomHitSound(); }
    else { Util::PlaySimpleSound(SOUND_GAME_HIT1); }
}

// Claw lo afferra e lo alza sopra la testa
void EnemyBrain::OnLifted()
{
    switch (m_pKind->kind)
    {
        case EnemyKind_Officer: Speak(33, Split("00340017;00340018")); break;
        case EnemyKind_Soldier: Speak(33, Split("00340016")); break;
        case EnemyKind_CutThroat: Speak(33, Split("00350017")); break;
        case EnemyKind_RobberThief: Speak(33, Split("00340012")); break;
        case EnemyKind_TownGuard1: Speak(33, Split("00390011")); break;
        case EnemyKind_TownGuard2: Speak(33, Split("00370027")); break;
        case EnemyKind_BearSailor: Speak(100, Split(Random(100) < 35 ? "00380023" : "00380020")); break;
        case EnemyKind_CrazyHook: Speak(100, Split(Random(100) < 35 ? "00420004" : "00420016")); break;
        case EnemyKind_RedTailPirate: Speak(100, Split("00490010;00490011;00490012;00490013;00490018")); break;
        case EnemyKind_PegLeg: Speak(100, Split("00410015;00410016;00410017;00410009")); break;
        case EnemyKind_Mercat: Speak(100, Split("00440006")); break;
        case EnemyKind_Siren:
            // Smette quello che stava dicendo
            m_pOwner->GetRawComponent<FollowableComponent>(true)->Deactivate();
            Speak(100, Split("00980003"));
            break;
        case EnemyKind_Tiger: Speak(100, Split(Random(101) < 10 ? "00510000" : "00510020")); break;
        default: break;
    }
}

void EnemyBrain::Roll(bool bForward)
{
    const bool bTiger = m_pKind->kind == EnemyKind_Tiger;
    Face();
    double direction = (m_bFacingRight == bForward) ? 1 : -1;
    if (!bForward && IsBlocked(direction))
    {
        // Spalle al muro
        if (bTiger) { Roll(true); }
        else if (!Fire()) { Home(); }
        return;
    }

    SetState(bForward ? State_RollForward : State_RollBackward);
    m_TargetX = X() + direction * (bTiger ? 100 : 150);
    m_Wait = bTiger ? 1000 : 1500;
    if (bTiger)
    {
        Play(bForward ? "frontflip" : "backflip");
        Sound(Split("FLIP;FLIP2"));
    }
    else
    {
        // Nel livello 9 si ferma a fianco di Claw
        if (bForward && m_Level == 9 && (m_ClawPosition.x - m_TargetX) * direction < 0)
        {
            m_TargetX = m_ClawPosition.x - direction * 35;
            if ((m_TargetX - X()) * direction <= 0)
            {
                if (!Fire()) { Home(); }
                return;
            }
        }
        Play(bForward ? "forwardroll" : "backwardroll");
        Sound(Split("ROLL1"));
    }
    Move(direction * 250);
}

// Balzo della tigre: rincorre il punto dove si trovava Claw
void EnemyBrain::Lunge()
{
    SetState(State_Lunge);
    Move(0);
    Face();
    m_TargetX = m_ClawPosition.x;
    Sound(Split("00510009"));
    Play("strike3");
}

// Colpisce piu' volte di fila, se Claw e' vicino. Altrimenti gli corre incontro
void EnemyBrain::Stab(int times)
{
    Face();
    if (m_Zone != 4)
    {
        Run();
        return;
    }
    SetState(State_Stab);
    Move(0);
    m_StabsLeft = times;
    Speak(m_pKind->strikeChance, Split(m_pKind->pStrikeSounds));
    Play("strike1");
}

// Afferra Claw e lo stringe
void EnemyBrain::StartHug()
{
    SetState(State_StartHug);
    Move(0);
    Face();
    Sound(Split("00380024"));
    Play("strike2");
    m_pClaw->SetHugged(true);
}

static const char* const BEAR_HUG_SOUND = "/SOUNDS/BEARSAILOR/BEARHUG.WAV";

// Lascia Claw e ferma il suono
void EnemyBrain::EndHug()
{
    if (m_pClaw != NULL && m_pClaw->IsHugged())
    {
        m_pClaw->SetHugged(false);
        g_pApp->GetAudio()->StopSound(WavResourceLoader::LoadAndReturnSound((m_LevelPath + BEAR_HUG_SOUND).c_str()).get());
    }
}

// L'orso stringe Claw per tre secondi. Dieci tasti premuti lo liberano prima
void EnemyBrain::TickHug()
{
    if (m_State == State_StartHug)
    {
        if (m_bAnimationEnded)
        {
            // Claw viene tirato dentro le braccia
            m_pClaw->MoveHugged(Point(X() + (m_bFacingRight ? 10 : -10), m_ClawPosition.y), !m_bFacingRight);
            SetState(State_Hug);
            Play("strike3");
            // Questo suona a volume pieno, e si ferma quando l'orso lascia Claw
            Util::PlaySimpleSound(m_LevelPath + BEAR_HUG_SOUND, 100 * 100 / (std::max)(1, g_pApp->GetAudio()->GetSoundVolume()));
            m_HugKeys = 0;
            m_NextHugDamage = m_Now;
        }
        return;
    }

    if (m_pClaw->TakeHugKeyPress())
    {
        m_HugKeys++;
    }
    if (!m_pClaw->IsHugged() || m_Now - m_StateStart >= 3000 || m_HugKeys >= 10)
    {
        EndHug();
        m_NextAttack = m_Now + 50;
        Home();
        return;
    }
    if (m_Now >= m_NextHugDamage)
    {
        m_NextHugDamage = m_Now + 100;
        StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
        HealthComponent* pHealth = pClaw->GetRawComponent<HealthComponent>(true);
        if (!g_pApp->GetGameCheats()->clawInvincible && !g_pApp->GetGameCheats()->clawGodMode &&
            !pClaw->GetRawComponent<PowerupComponent>(true)->HasPowerup(PowerupType_Invulnerability))
        {
            if (pHealth->GetHealth() <= 1)
            {
                EndHug();
                Home();
                pHealth->SetCurrentHealth(0);
                return;
            }
            pHealth->SetCurrentHealth(pHealth->GetHealth() - 1);
        }
    }
    // Le tre immagini dell'orso (302-304) vanno insieme a tre immagini di Claw (450-452)
    int image = (int)m_pAnimation->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId;
    if (image >= 302 && image <= 304)
    {
        m_pClaw->ShowHugImage(image - 302 + 450);
    }
}

//=====================================================================================================================
// Colpi e tiri: partono quando compare il fotogramma giusto
//=====================================================================================================================

void EnemyBrain::StrikeFrame()
{
    AnimationFrame* pFrame = m_pAnimation->GetCurrentAnimation()->GetCurrentAnimationFrame();
    if (m_State == State_Lunge)
    {
        // Resta accucciata finche' non parte
        Move(pFrame->imageId == 800 ? 0 : (m_bFacingRight ? 300 : -300));
        if (!m_bShot && pFrame->imageId == 402)
        {
            m_bShot = true;
            static const SDL_Rect rect = { -74, -39, -1, 15 };
            AreaDamage(rect, 20);
        }
        return;
    }

    if (m_pKind->kind == EnemyKind_Rat)
    {
        if (!m_bShot && pFrame->isStrike)
        {
            m_bShot = true;
            ActorPrototype proto = m_Level == 1 ? ActorPrototype_Level1_RatBomb :
                (m_Level == 4 ? ActorPrototype_Level4_RatBomb : ActorPrototype_Level3_RatBomb);
            ActorTemplates::CreateActor_Projectile(proto, Point(X() + (m_bFacingRight ? 13 : -13), Y() - 22),
                m_bFacingRight ? Direction_Right : Direction_Left, m_pOwner->GetGUID());
        }
        return;
    }
    if (m_pKind->kind == EnemyKind_HermitCrab)
    {
        if (!m_bShot && pFrame->imageId == 203)
        {
            m_bShot = true;
            AreaDamage(CRAB_RECT, 5);
            Sound(Split("CRABSNIP"));
        }
        return;
    }

    bool bNow = m_State == State_Stab ? pFrame->imageId == 202 : pFrame->isStrike;
    // Il tritone non ha il segno nei fotogrammi
    if (m_pKind->kind == EnemyKind_Mercat)
    {
        bNow = pFrame->isStrike || pFrame->imageId == 203;
    }
    if (m_bShot || !bNow)
    {
        return;
    }
    m_bShot = true;

    if (IsBoss())
    {
        AreaDamage(m_BossRect, m_BossDamage);
        if (m_pKind->kind == EnemyKind_Katherine && m_BossRect.x == m_pKind->strikeRect.x)
        {
            Sound(Split("WHIP1"));
        }
        else if (m_pKind->kind == EnemyKind_Katherine || m_pKind->kind == EnemyKind_LaRaux)
        {
            Util::PlaySimpleSound(m_LevelPath + "/SOUNDS/" + PickOne(Split(m_Level == 2 ? "STAB;STAB2;STAB3" : "STAB2;STAB3")) + ".WAV");
        }
        else if (m_pKind->kind == EnemyKind_Marrow)
        {
            Sound(Split("STAB2"));
        }
        return;
    }

    if (m_bCounter && m_pKind->kind == EnemyKind_CrazyHook)
    {
        static const SDL_Rect rect = { -67, -46, -18, 26 };
        AreaDamage(rect, 10);
        Sound(Split("HOOKSWING1"));
        return;
    }
    bool bDuck = m_pKind->pDuckStrikeAnimation != NULL && m_pAnimation->GetCurrentAnimationName() == m_pKind->pDuckStrikeAnimation;
    AreaDamage(bDuck ? m_pKind->duckStrikeRect : m_pKind->strikeRect, m_State == State_Stab ? 15 : 10);
    if (m_pKind->kind == EnemyKind_CrazyHook)
    {
        Sound(Split("DAGGERSTAB1"));
    }
    else if (m_pKind->kind == EnemyKind_TownGuard1 || m_pKind->kind == EnemyKind_TownGuard2)
    {
        // Una volta su due la pugnalata, una volta su due un grido
        Sound(Split("OFCDKSTB;00390016"));
    }
    else
    {
        Util::PlayRandomSoundFromList(m_pEnemyAI->GetMeleeAttackSounds());
    }
}

void EnemyBrain::ShootFrame()
{
    AnimationFrame* pFrame = m_pAnimation->GetCurrentAnimation()->GetCurrentAnimationFrame();
    ActorPrototype proto = ActorPrototype_None;
    bool bNow = pFrame->isStrike;
    switch (m_pKind->kind)
    {
        case EnemyKind_CutThroat:
            proto = m_Level == 3 ? ActorPrototype_Level3_KnifeProjectile : ActorPrototype_Level4_KnifeProjectile;
            break;
        case EnemyKind_RobberThief:
            proto = m_Level == 3 ? ActorPrototype_Level3_ArrowProjectile : ActorPrototype_Level4_ArrowProjectile;
            break;
        case EnemyKind_PegLeg:
            proto = ActorPrototype_Level9_BulletProjectile;
            break;
        case EnemyKind_Mercat:
            proto = ActorPrototype_Level11_TridentProjectile;
            bNow = pFrame->imageId == 203;
            break;
        case EnemyKind_Siren:
            proto = ActorPrototype_Level11_SirenProjectile;
            bNow = m_bShot || pFrame->imageId == 202;
            if (bNow && !m_bShot)
            {
                m_bShot = true;
                Util::PlayRandomSoundFromList(m_pEnemyAI->GetRangedAttackSounds());
                int duration = Util::GetSoundDurationMs(m_LevelPath + "/SOUNDS/SIREN/SIRENCALL.WAV");
                m_Wait = m_Now + (duration > 0 ? duration : 1500);
                m_NextShot = m_Now + 4000;
                m_NextAttack = m_Now;
            }
            // Una serie di onde, una ogni tre decimi di secondo
            if (!bNow || m_ShotsLeft <= 0 || m_Now < m_NextAttack)
            {
                return;
            }
            m_ShotsLeft--;
            m_NextAttack = m_Now + 300;
            break;
        case EnemyKind_Wolvington:
            proto = ActorPrototype_Level6_WolvingtonMagic;
            break;
        default:
            break;
    }
    if (!bNow || (m_bShot && m_pKind->kind != EnemyKind_Siren))
    {
        return;
    }
    m_bShot = true;

    Direction direction = m_bFacingRight ? Direction_Right : Direction_Left;
    Point position(X() + (m_bFacingRight ? m_pKind->shotX : -m_pKind->shotX), Y() + (m_bHighShot ? m_pKind->shotY : m_pKind->duckShotY));
    if (m_pKind->kind == EnemyKind_Soldier)
    {
        ActorTemplates::CreateProjectile(m_LevelPath + "/IMAGES/MUSKETBALL/*", 10, DamageType_Bullet, direction, position,
            CollisionFlag_EnemyAIProjectile, (CollisionFlag_Controller | CollisionFlag_Solid | CollisionFlag_InvisibleController), m_pOwner->GetGUID());
    }
    else if (m_pKind->kind == EnemyKind_Marrow)
    {
        ActorTemplates::CreateProjectile("GAME_BULLETS", 20, DamageType_Bullet, direction, position,
            CollisionFlag_EnemyAIProjectile, (CollisionFlag_Controller | CollisionFlag_Solid | CollisionFlag_InvisibleController), m_pOwner->GetGUID(), 600);
    }
    else
    {
        ActorTemplates::CreateActor_Projectile(proto, position, direction, m_pOwner->GetGUID());
    }

    if (m_pKind->kind == EnemyKind_Mercat)
    {
        m_NextShot = m_Now + (m_Level == 11 ? 1000 : 750);
    }
    else if (m_pKind->kind == EnemyKind_PegLeg)
    {
        m_NextShot = m_Now + 1000;
    }
    if (!m_bHighShot && m_pKind->kind == EnemyKind_CutThroat)
    {
        Sound(Split("THROWLOW"));
    }
    else if (m_bHighShot && m_pKind->kind == EnemyKind_RobberThief)
    {
        // Nei dati del gioco i due suoni sono scambiati: ARROWHIGH e' il tiro basso
        Sound(Split("ARROWLOW"));
    }
    else if (m_pKind->kind != EnemyKind_Siren && m_pKind->kind != EnemyKind_Wolvington)
    {
        Util::PlayRandomSoundFromList(m_pEnemyAI->GetRangedAttackSounds());
    }
}

//=====================================================================================================================
// Danni
//=====================================================================================================================

bool EnemyBrain::ResistsDamage(DamageType damageType)
{
    m_Reaction = Reaction_None;
    if (!m_bActive)
    {
        return false;
    }

    const bool bMelee = damageType == DamageType_MeleeAttack;
    const bool bShot = damageType == DamageType_Bullet || damageType == DamageType_Magic;
    if (m_State == State_WaitParrot || m_State == State_Carried)
    {
        return true;
    }
    if ((m_State == State_Block && SlidesWhenBlocking()) || m_State == State_JumpBack || m_State == State_Flip)
    {
        return true;
    }
    // I capi parano tutto quello che gli si tira
    if (IsBoss() && !bMelee && damageType != DamageType_None)
    {
        m_Reaction = Reaction_Block;
        return true;
    }
    // Mentre sparisce e ricompare non si puo' colpire
    if (m_State == State_PhaseOut || m_State == State_PhaseIn)
    {
        return true;
    }
    if (m_pKind->kind == EnemyKind_HermitCrab)
    {
        // Dentro il guscio lo prendono solo le spade magiche. Fuori basta un colpo qualunque
        const uint32 imageId = m_pAnimation->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId;
        const bool bMagicSword = damageType == DamageType_FireSword || damageType == DamageType_LightningSword ||
            damageType == DamageType_FrostSword;
        if (imageId == 800 || (!bMagicSword && (imageId == 801 || imageId == 802)))
        {
            m_Reaction = Reaction_Shell;
            return true;
        }
        return false;
    }
    if (!bMelee && !bShot)
    {
        return false;
    }

    // Per un attimo dopo un colpo di spada non sente altro
    if (m_Now < m_InvulnerableUntil)
    {
        return true;
    }
    // Colpito mentre barcolla ancora: si riprende e basta
    if (bMelee && m_State == State_Hit)
    {
        m_Reaction = Reaction_Home;
        return true;
    }

    const bool bClawStands = m_pClaw != NULL && m_pClaw->IsOnFeet();
    int blockChance = 0;
    switch (m_pKind->kind)
    {
        case EnemyKind_TownGuard1:
            blockChance = (bMelee && m_Level == 6 && bClawStands) ? 25 : 0;
            break;
        case EnemyKind_TownGuard2:
            blockChance = (bMelee && (bClawStands || m_bDucking)) ? (m_Level == 6 ? 50 : 25) : 0;
            break;
        case EnemyKind_RedTailPirate:
            if (m_Level == 8) { blockChance = 25; }
            else if (m_Level == 13) { blockChance = bMelee ? 50 : 75; }
            break;
        case EnemyKind_CrazyHook:
            // Nel livello 9 la spada lo prende solo da accucciati o in salto, gli spari solo a uncino alzato
            if (bMelee) { blockChance = (m_Level == 9 && bClawStands) ? 100 : 0; }
            else { blockChance = m_State == State_HoldHook ? 0 : 100; }
            break;
        case EnemyKind_Mercat:
            if (bMelee) { blockChance = m_bDucking ? 100 : 0; }
            else { blockChance = m_Level == 11 ? 25 : 50; }
            break;
        case EnemyKind_PegLeg:
            if (m_State == State_RollForward || m_State == State_RollBackward)
            {
                return true;
            }
            if (bShot)
            {
                m_Reaction = Reaction_Roll;
                return true;
            }
            // Una sciabolata su due non gli fa niente
            return Random(101) > 49;
        case EnemyKind_Tiger:
            if (m_State == State_Lunge || m_State == State_RollForward || m_State == State_RollBackward)
            {
                return true;
            }
            blockChance = bShot ? 100 : 0;
            break;
        case EnemyKind_LaRaux:
            blockChance = m_Dice < 100 ? 100 : 0;
            break;
        case EnemyKind_Katherine:
            blockChance = m_Dice < 600 ? 100 : 0;
            break;
        case EnemyKind_Marrow:
            blockChance = m_Dice < 400 ? 100 : 0;
            if (m_Dice >= 300 && m_Dice < 400) { Sound(Split("00430015")); }
            break;
        default:
            break;
    }
    if (blockChance > 0 && Random(100) < blockChance)
    {
        m_Reaction = Reaction_Block;
        return true;
    }
    return false;
}

// Reagisce a un colpo che non l'ha ferito: para, si chiude nel guscio o rotola
void EnemyBrain::OnResisted()
{
    Reaction reaction = m_Reaction;
    m_Reaction = Reaction_None;
    if (!m_bActive)
    {
        return;
    }
    switch (reaction)
    {
        case Reaction_Block: Block(); break;
        case Reaction_Shell:
            if (m_Now >= m_NextShot)
            {
                m_NextShot = m_Now + 200;
                Util::PlaySimpleSound("/GAME/SOUNDS/BOINKJR.WAV");
            }
            Home();
            break;
        case Reaction_Roll: Roll(true); break;
        case Reaction_Home: EndHit(); break;
        default: break;
    }
}

void EnemyBrain::OnDamaged(DamageType damageType)
{
    if (!m_bActive)
    {
        return;
    }
    if (m_State == State_Hug || m_State == State_StartHug)
    {
        EndHug();
    }

    const bool bMelee = damageType == DamageType_MeleeAttack;
    if (bMelee)
    {
        switch (m_pKind->kind)
        {
            case EnemyKind_LaRaux: m_InvulnerableUntil = m_Now + 350; break;
            case EnemyKind_Katherine: m_InvulnerableUntil = m_Now + 500; break;
            default: m_InvulnerableUntil = m_Now + 300; break;
        }
    }
    else if (damageType == DamageType_Explosion)
    {
        m_InvulnerableUntil = m_Now + 2000;
    }

    if (m_pKind->kind == EnemyKind_Marrow && bMelee && m_bDucking)
    {
        StrikeWith("strike2", m_pKind->strikeRect, 10);
        return;
    }
    if (m_pKind->kind == EnemyKind_CrazyHook && bMelee)
    {
        // Risponde subito con l'uncino
        m_bCounter = true;
        Strike();
        return;
    }
    Hit(bMelee);
}

//=====================================================================================================================
// I capi: Le Rauxe, Katherine, Wolvington e Marrow
//=====================================================================================================================

bool EnemyBrain::IsBoss() const
{
    return m_pKind->kind >= EnemyKind_LaRaux;
}

// Il pappagallo di Marrow lo solleva
void EnemyBrain::PickUp()
{
    if (!m_bActive)
    {
        return;
    }
    SetState(State_Carried);
    m_bCalling = false;
    g_pApp->GetGameLogic()->VGetGamePhysics()->VSetGravityScale(m_pOwner->GetGUID(), 0.0f);
    Speak(100, Split("00430006"));
}

// Il pappagallo lo porta in giro
void EnemyBrain::CarryTo(const Point& position)
{
    if (m_State != State_Carried)
    {
        return;
    }
    m_pPhysics->SetVelocity(Point(0, 0));
    g_pApp->GetGameLogic()->VGetGamePhysics()->VSetPosition(m_pOwner->GetGUID(), position);
    m_pPosition->SetPosition(position);
}

// Torna a terra e ricomincia a muoversi
void EnemyBrain::PutDown()
{
    if (m_State == State_Carried)
    {
        m_pPhysics->RestoreGravityScale();
        RememberHealth();
        Home();
    }
}

// Ricorda la salute di adesso, per accorgersi dei prossimi colpi
void EnemyBrain::RememberHealth()
{
    if (m_pOwner)
    {
        m_HealthMark = m_pOwner->GetRawComponent<HealthComponent>(true)->GetHealth();
        m_SettleTicks = 3;
    }
}

// Colpo di un capo: animazione, zona e danno
void EnemyBrain::StrikeWith(const char* pAnimation, const SDL_Rect& rect, int damage)
{
    SetState(State_Strike);
    Move(0);
    Face();
    m_BossRect = rect;
    m_BossDamage = damage;
    Play(pAnimation);
}

// Indietreggia camminando, sempre girato verso Claw
void EnemyBrain::StepBack()
{
    double side = m_ClawPosition.x >= X() ? -1 : 1;
    double target = X() + side * (75 + Random(51));
    if (HasGroundAt(target))
    {
        SetState(State_StepTo);
        Face();
        m_TargetX = target;
        Play("advance");
        Move(side * 150);
    }
}

// Si avvicina fin quasi addosso a Claw
void EnemyBrain::StepAhead()
{
    double side = m_ClawPosition.x >= X() ? 1 : -1;
    double target = m_ClawPosition.x - side * (40 + Random(41));
    if ((target - X()) * side > 0 && HasGroundAt(target))
    {
        SetState(State_StepTo);
        Face();
        m_TargetX = target;
        Play("advance");
        Move(side * 150);
    }
}

// Salto sul posto
void EnemyBrain::Hop()
{
    SetState(State_JumpBack);
    Face();
    Play("jump");
    double worldGravity = g_pApp->GetGameLogic()->VGetGamePhysics()->GetGravity().y;
    g_pApp->GetGameLogic()->VGetGamePhysics()->VSetGravityScale(
        m_pOwner->GetGUID(), (float)(JUMP_GRAVITY / PIXELS_PER_METER / worldGravity));
    m_Speed = 0;
    m_bWasOffGround = false;
    m_StillTicks = 0;
    m_Wait = 600;
    m_pPhysics->SetVelocity(Point(0, -600 / PIXELS_PER_METER));
}

// Le Rauxe salta dall'altra parte, scavalcando Claw
void EnemyBrain::JumpOver()
{
    double target = m_ClawPosition.x < X() ? m_Left + 20 : m_Right - 20;
    if (HasGroundAt(target))
    {
        SetState(State_JumpBack);
        Face();
        Play("jump");
        LaunchTo(Point(target - X(), 0));
    }
}

// La capriola di Katherine: atterra alle spalle di Claw
void EnemyBrain::Flip()
{
    double side = m_ClawPosition.x >= X() ? 1 : -1;
    double target = m_ClawPosition.x + side * (200 + Random(201));
    if (HasGroundAt(target))
    {
        SetState(State_Flip);
        Face();
        Play("flip1");
        Sound(Split("FLIP1"));
        LaunchTo(Point(target - X(), 0));
    }
}

// Wolvington lancia magie una dopo l'altra, alte o basse. Una volta su undici quella che parte e' l'ultima
void EnemyBrain::Magic()
{
    const int dice = Random(11);
    SetState(State_Fire);
    Move(0);
    Face();
    m_ShotsLeft = dice == 10 ? 0 : 1;
    m_bHighShot = (dice & 1) == 0;
    Play(m_bHighShot ? "strike3" : "strike4");
    Sound(Split(m_bHighShot ? "WMAGIC" : "WMAGICLOW"));
}

void EnemyBrain::Uppercut()
{
    Sound(Split("UPPERCUT"));
    static const SDL_Rect rect = { -59, -63, -36, -8 };
    StrikeWith("strike2", rect, 30);
}

// Corre verso Claw per dargli un montante
void EnemyBrain::RunUppercut()
{
    if (m_State != State_RunUppercut)
    {
        SetState(State_RunUppercut);
        Play("fastadvance");
    }
    Face();
    double speed = m_pKind->runSpeed * (m_bFacingRight ? 4 : -4);
    Move(IsBlocked(speed) ? 0 : speed);
}

// Si riprende dal colpo. Wolvington risponde subito con una rincorsa
void EnemyBrain::EndHit()
{
    if (m_pKind->kind == EnemyKind_Wolvington)
    {
        m_InvulnerableUntil = m_Now + 500;
        RunUppercut();
    }
    else
    {
        Home();
    }
}

// Marrow fischia e aspetta il pappagallo
void EnemyBrain::CallParrot()
{
    SetState(State_WaitParrot);
    Move(0);
    m_bCalling = false;
    m_bFacingRight = X() <= 40808;
    m_pRender->SetMirrored(m_bFacingRight);
    m_CallOffset = m_bFacingRight ? 58 : -58;
    Play("idle1");
    Sound(Split("WHISTLE"));
}

// Spara solo se ha gia' ricaricato, ogni volta dopo un tempo diverso
bool EnemyBrain::FireMarrow()
{
    if (m_Now < m_NextShot)
    {
        return false;
    }
    SetState(State_Fire);
    Move(0);
    Face();
    m_bHighShot = true;
    Play("strike1");
    m_NextShot = m_Now + (1 + Random(4)) * 1000;
    if (m_Dice < 100)
    {
        Sound(Split("00430010"));
    }
    return true;
}

// Cosa fa un capo quando vede arrivare la spada
void EnemyBrain::ReactToSword()
{
    if (m_Zone < 3 || m_Zone > 4 || !IsClawAttackingMe())
    {
        return;
    }
    switch (m_State)
    {
        case State_Home: case State_Idle: case State_Pace: case State_Run: case State_Walk: case State_Pause:
        case State_StepTo: case State_Fire: case State_RunUppercut:
            break;
        case State_Strike:
            if (m_pKind->kind != EnemyKind_Wolvington) { return; }
            break;
        default:
            return;
    }
    switch (m_pKind->kind)
    {
        case EnemyKind_LaRaux:
            if (m_Dice < 100) { JumpBack(); }
            else if (m_Dice < 200) { Hop(); }
            else if (m_Dice < 500) { JumpOver(); }
            break;
        case EnemyKind_Katherine:
            if (m_Dice < 200) { Flip(); }
            break;
        case EnemyKind_Wolvington:
            // Pugni e calci non li scansa
            if (m_pClaw->IsAttackingWithSword() && !m_pClaw->IsPunching() && Random(100) < 50) { JumpBack(); }
            break;
        case EnemyKind_Marrow:
            if (m_Dice < 200) { JumpBack(); }
            else if (m_Dice < 600) { Hop(); }
            break;
        default:
            break;
    }
}

// La Raux: colpisce, salta sopra Claw o cambia distanza
void EnemyBrain::DecideLaRaux()
{
    const int dice = Random(121);
    if (m_Zone == 2 && dice < 20) { JumpOver(); }
    else if (m_Zone == 3 && dice < 100) { StrikeWith("strike", m_pKind->strikeRect, 10); }
    else if (m_Zone == 3) { StepAhead(); }
    else if (m_Zone == 4 && Random(100) < 50) { StepBack(); }
    else if (m_Zone == 4) { StrikeWith("strike", m_pKind->strikeRect, 10); }

    if (m_State == State_Home)
    {
        DecideCommon();
    }
}

// Katherine a mezza distanza colpisce o si gira; da vicino colpisce basso oppure si allontana
void EnemyBrain::DecideKatherine()
{
    if (m_Zone >= 1 && m_Zone <= 3)
    {
        if (m_Dice < 400)
        {
            Speak(100, Split(Random(100) < 50 ? "00470000" : "00470003"));
            StrikeWith("strike1", m_pKind->strikeRect, 10);
        }
        else if (m_Dice < 600)
        {
            Flip();
        }
    }
    else if (m_Zone == 4)
    {
        if (Random(100) > 49)
        {
            static const SDL_Rect rect = { -48, -45, 1, -7 };
            StrikeWith("strike2", rect, 10);
        }
        else
        {
            StepBack();
        }
    }
    else
    {
        DecideCommon();
    }
}

// Wolvington: da lontano magia o rincorsa, da vicino colpi e passi indietro
void EnemyBrain::DecideWolvington()
{
    if (m_Zone <= 2)
    {
        if (m_Dice < 300) { Magic(); }
        else if (m_Dice < 400) { RunUppercut(); }
        else if (m_Dice != NO_DICE) { Walk(); }
    }
    else if (m_Zone <= 4)
    {
        if (m_Dice >= 500)
        {
            StepBack();
        }
        else if (m_bDucking)
        {
            static const SDL_Rect rect = { -95, 1, -24, 42 };
            StrikeWith("strike1", rect, 30);
        }
        else
        {
            Uppercut();
        }
    }
    else
    {
        Pace();
    }
}

// Marrow: da vicino colpisce, da lontano spara
void EnemyBrain::DecideMarrow()
{
    const int dice = Random(121);
    if (m_Zone == 2 || m_Zone == 3)
    {
        if (dice < 100) { StrikeWith("strike2", m_pKind->strikeRect, 10); }
        else if (dice < 120) { StepAhead(); }
    }
    else if (m_Zone == 4)
    {
        if (Random(100) > 39) { StrikeWith("strike2", m_pKind->strikeRect, 10); }
        else { StepBack(); }
    }

    if (m_Zone == 6 || SeesClaw())
    {
        FireMarrow();
    }
    else if (m_State == State_Home)
    {
        DecideCommon();
    }
}

//=====================================================================================================================
// Scelte
//=====================================================================================================================

void EnemyBrain::DecideCommon()
{
    switch (m_Zone)
    {
        case 0:
        case 1:
            Run();
            break;
        case 2:
            Walk();
            break;
        case 3:
        case 4:
            if (Random(421) < ATTACK_CHANCE)
            {
                Strike();
            }
            else
            {
                Pause(300 + Random(301));
            }
            break;
        default:
            Pace();
            break;
    }
}

// Soldati, tagliagole e ladri: finche' vedono Claw gli tirano addosso
void EnemyBrain::DecideShooter()
{
    const bool bSees = SeesClaw();
    if (m_pKind->kind == EnemyKind_RobberThief)
    {
        if (!bSees) { Idle(); }
        else if (Random(100) < ATTACK_CHANCE) { Fire(); }
        return;
    }

    if (m_Zone <= 2)
    {
        if (!bSees)
        {
            Idle();
        }
        if (!m_bSpoke)
        {
            m_bSpoke = true;
            Speak(m_pKind->seeChance, Split(m_pKind->pSeeSounds));
        }
        if (bSees)
        {
            Fire();
        }
        return;
    }
    if (m_Zone <= 4)
    {
        if (m_pKind->kind == EnemyKind_Soldier)
        {
            Strike();
        }
        else if (!(bSees && Fire()))
        {
            if (Random(121) < ATTACK_CHANCE) { Strike(); }
            else if (!bSees) { DecideCommon(); }
        }
        return;
    }
    if (bSees)
    {
        Fire();
    }
    else
    {
        Pace();
    }
}

// Le guardie di citta' incalzano: da vicino colpiscono quasi sempre o fanno un passo
void EnemyBrain::DecideTownGuard()
{
    const int dice = Random(121);
    if (m_Zone == 3 && dice < ATTACK_CHANCE) { Strike(); }
    else if (m_Zone == 3 && dice < ATTACK_CHANCE + 20) { StepAhead(); }
    else if (m_Zone == 4 && Random(100) < 50) { StepBack(); }
    else if (m_Zone == 4) { Strike(); }

    if (m_State == State_Home)
    {
        DecideCommon();
    }
}

void EnemyBrain::DecideCrazyHook()
{
    const int dice = Random(121);
    switch (m_Zone)
    {
        case 0:
            Run();
            break;
        case 1:
        case 2:
            if (m_Now >= m_NextAttack && dice < 60)
            {
                if (m_Level == 9 && dice < 30)
                {
                    // Tiene l'uncino teso davanti a se'
                    SetState(State_HoldHook);
                    Move(0);
                    Play("block");
                }
                else
                {
                    m_bCounter = true;
                    Strike();
                }
                m_NextAttack = m_Now + 2000;
            }
            else if (m_Zone == 1) { Run(); }
            else { Walk(); }
            break;
        case 3:
        case 4:
            if (m_Now >= m_NextAttack && (m_Zone == 4 || dice < ATTACK_CHANCE))
            {
                Strike();
                m_NextAttack = m_Now + 1000;
            }
            break;
        default:
            Pace();
            break;
    }
}

// Il pirata di Coda Rossa non sta mai fermo: colpisce a raffica, avanza e arretra
void EnemyBrain::DecideRedTailPirate()
{
    const int dice = Random(121);
    const bool bReady = m_Now >= m_NextAttack;
    switch (m_Zone)
    {
        case 0:
            Run();
            return;
        case 1:
        case 2:
            if (!bReady || dice >= 60) { Walk(); return; }
            Strike();
            m_NextAttack = m_Now + 2000;
            return;
        case 3:
            if (!bReady || dice >= ATTACK_CHANCE)
            {
                if (dice < ATTACK_CHANCE + 30) { StepAhead(); }
                return;
            }
            break;
        case 4:
            if (Random(100) < 50) { StepBack(); return; }
            if (!bReady) { return; }
            break;
        default:
            Pace();
            return;
    }
    Strike();
    m_NextAttack = m_Now + 250;
}

// Gamba di legno: da lontano cammina o rotola verso Claw, a mezza distanza spara due volte,
// da vicino scappa rotolando. Se viene colpito si arrabbia e spara subito
void EnemyBrain::DecidePegLeg()
{
    if (m_bAngry && SeesClaw())
    {
        m_bAngry = false;
        Speak(100, Split("00410010;00410011"));
        m_RageUntil = m_Now + 3000;
        Fire();
        return;
    }
    const int dice = Random(101);
    switch (m_Zone)
    {
        case 0:
        case 1:
            if (dice < 50) { Walk(); }
            else { Roll(true); }
            break;
        case 2:
            if (dice >= 70) { Roll(false); }
            else { m_ShotsLeft = 2; Fire(); }
            break;
        case 3:
        case 4:
            if (dice < 70) { Roll(false); }
            break;
        default:
            if (!SeesClaw()) { Pace(); }
            break;
    }
}

void EnemyBrain::DecideMercat()
{
    if (m_Now - m_StateStart < m_Wait)
    {
        return;
    }
    switch (m_Zone)
    {
        case 0:
        case 1:
        case 2:
            if (Random(101) < 20)
            {
                Speak(100, Split(m_pKind->pStrikeSounds));
                if (m_Zone == 2) { Walk(); }
                else { Run(); }
            }
            break;
        case 3:
        case 4:
            if (m_Now >= m_NextAttack)
            {
                Strike();
                m_NextAttack = m_Now + 100;
            }
            break;
        default:
            m_DodgeChance = m_pKind->dodgeChance;
            Pace();
            break;
    }

    // Appena vede Claw tira, anche da lontano
    if (SeesClaw())
    {
        Move(0);
        Fire();
    }
    else if (m_State == State_Home)
    {
        DecideCommon();
    }
}

// La sirena da lontano a volte si avvicina, altrimenti attacca.
// Se non puo' arrivare a Claw va avanti e indietro
void EnemyBrain::DecideSiren()
{
    if (m_Now - m_StateStart < m_Wait)
    {
        return;
    }
    const int dice = Random(101);
    if (m_Zone > 4)
    {
        m_DodgeChance = m_pKind->dodgeChance;
        Pace();
    }
    else if ((m_Zone == 0 && dice < 50) || (m_Zone == 1 && dice < 25))
    {
        Speak(100, Split("00460007"));
        Walk();
    }
    else
    {
        Fire();
    }
}

// La tigre corre verso Claw, e quando e' il momento sceglie tra affondo, colpi di fila e capriola.
// Se viene colpita risponde subito
void EnemyBrain::DecideTiger()
{
    if (m_bAngry && SeesClaw())
    {
        m_bAngry = false;
        Speak(100, Split("00510028"));
        if (Random(101) >= 50) { Stab(2 + Random(3)); }
        else { Lunge(); }
        return;
    }

    const int dice = Random(101);
    switch (m_Zone)
    {
        case 0:
        case 1:
            if (dice < 80) { Run(); return; }
            break;
        case 2:
            if (dice >= 70) { Run(); return; }
            break;
        case 3:
        case 4:
            if (dice < 10) { Roll(false); return; }
            break;
        default:
            Pace();
            return;
    }

    if (m_Now < m_NextAttack)
    {
        return;
    }
    // Tra un attacco e l'altro passano da 1,25 a 2 secondi
    m_NextAttack = m_Now + 1250 + Random(751);
    const int attack = Random(101);
    if (attack < 40) { Lunge(); }
    else if (attack < 80) { Stab(2 + Random(3)); }
    else { Roll(true); }
}

void EnemyBrain::Decide()
{
    Face();
    switch (m_pKind->kind)
    {
        case EnemyKind_Soldier:
        case EnemyKind_CutThroat:
        case EnemyKind_RobberThief:
            DecideShooter();
            return;
        case EnemyKind_HermitCrab:
            // Con Claw lontano a volte si chiude nel guscio, se no fa capolino
            if ((m_Zone <= 1 || m_Zone >= 5) && Random(100) < 40)
            {
                CrabHide();
            }
            else
            {
                SetState(State_Peek);
                Play("crouch4");
            }
            return;
        case EnemyKind_Chameleon:
            DecideChameleon();
            return;
        case EnemyKind_Rat:
            DecideRat();
            return;
        case EnemyKind_Officer:
            if (m_Zone <= 4) { Strike(); }
            else { Pace(); }
            return;
        default:
            break;
    }

    // La prima volta che vede Claw qualcuno dice la sua
    if (!m_bSpoke && m_pKind->seeChance > 0 && SeesClaw())
    {
        m_bSpoke = true;
        Speak(m_pKind->seeChance, Split(m_pKind->pSeeSounds));
    }

    // Rialzatosi dopo che Claw lo ha lanciato, se la prende
    if (m_bAngry && m_pKind->kind == EnemyKind_RedTailPirate && SeesClaw())
    {
        m_bAngry = false;
        Speak(100, Split("00490014;00490028"));
    }

    switch (m_pKind->kind)
    {
        case EnemyKind_BearSailor:
            if (m_Zone == 4 && m_Now >= m_NextAttack && m_pClaw != NULL && m_pClaw->CanBeHugged())
            {
                StartHug();
                return;
            }
            DecideCommon();
            break;
        case EnemyKind_TownGuard1: case EnemyKind_TownGuard2: DecideTownGuard(); break;
        case EnemyKind_CrazyHook: DecideCrazyHook(); break;
        case EnemyKind_PegLeg: DecidePegLeg(); break;
        case EnemyKind_RedTailPirate: DecideRedTailPirate(); break;
        case EnemyKind_Mercat: DecideMercat(); break;
        case EnemyKind_Siren: DecideSiren(); break;
        case EnemyKind_Tiger: DecideTiger(); break;
        case EnemyKind_LaRaux: DecideLaRaux(); break;
        case EnemyKind_Katherine: DecideKatherine(); break;
        case EnemyKind_Wolvington: DecideWolvington(); break;
        case EnemyKind_Marrow: DecideMarrow(); break;
        default: DecideCommon(); break;
    }
}

void EnemyBrain::DecideIdle()
{
    if (m_pKind->kind == EnemyKind_TownGuard1 || m_pKind->kind == EnemyKind_TownGuard2)
    {
        DecideTownGuardIdle();
        return;
    }
    std::vector<std::string> animations = Split(m_pKind->pIdleAnimations);
    // Il tagliagole usa lo stesso orologio per cambiare posa e per lanciare il coltello
    int& nextPose = m_pKind->kind == EnemyKind_CutThroat ? m_NextShot : m_NextIdleAnimation;
    if (animations.size() > 1 && m_Now >= nextPose)
    {
        nextPose = m_Now + 1000;
        Play(PickOne(animations).c_str());
    }

    const bool bShooter = m_pKind->bNeedsSight;
    if (m_pKind->kind == EnemyKind_Soldier ? SeesClaw() :
        m_Zone <= 4 || (m_pKind->kind == EnemyKind_RobberThief && SeesClaw()))
    {
        // Chi tira da lontano senza vedere Claw tornerebbe subito fermo
        if (!bShooter || m_Zone >= 3 || SeesClaw())
        {
            Home();
        }
        return;
    }
    if (m_Now - m_StateStart < m_Wait)
    {
        return;
    }

    int chance = 0;
    int outOf = 100;
    switch (m_pKind->kind)
    {
        case EnemyKind_Officer: case EnemyKind_CutThroat: case EnemyKind_Mercat: chance = 20; break;
        case EnemyKind_Soldier: case EnemyKind_LaRaux: case EnemyKind_Katherine: case EnemyKind_Marrow: chance = 5; break;
        default: chance = 1; outOf = 201; break;
    }
    if (chance == 5 && m_Dice == NO_DICE)
    {
        return;
    }
    if (Random(outOf) < chance)
    {
        if (m_pKind->kind == EnemyKind_Mercat)
        {
            int dice = Random(101);
            if (dice < 25) { Speak(100, Split("00440000")); }
            else if (dice > 50) { Speak(100, Split("00440001")); }
        }
        if (m_pKind->kind == EnemyKind_Marrow) { Speak(25, Split("00430008")); }
        Pace();
    }
}

//=====================================================================================================================
// Un sessantesimo di secondo
//=====================================================================================================================

// Alcune animazioni finiscono sull'ultima immagine e la tengono, finche' dura l'azione
void EnemyBrain::HoldLastFrame()
{
    switch (m_State)
    {
        case State_HoldHook: case State_Lunge: case State_Jump: case State_JumpBack: case State_Flip: case State_Carried:
            break;
        case State_WaitParrot:
            if (m_bCalling) { break; }
            return;
        case State_Block:
            if (m_Wait > 0) { break; }
            return;
        case State_Fire:
            if (m_pKind->kind == EnemyKind_Siren) { break; }
            return;
        default:
            return;
    }
    shared_ptr<Animation> pAnimation = m_pAnimation->GetCurrentAnimation();
    if (pAnimation->IsAtLastAnimFrame() && !pAnimation->IsPaused() &&
        pAnimation->GetCurrentAnimationFrame()->command == ANI_FRAME_HOLD_LAST)
    {
        pAnimation->Pause();
    }
}

void EnemyBrain::OnAnimationLooped()
{
    m_bAnimationEnded = true;
}

//=====================================================================================================================
// Il camaleonte: sparisce piano piano, ricompare in un punto a caso della sua zona e colpisce con la lingua
//=====================================================================================================================

void EnemyBrain::DecideChameleon()
{
    Play("idle", false);
    if (m_Zone >= 5)
    {
        if (Random(100) < 3) { Sound(Split("CHAMELEONROAM2")); }
        Pace();
        return;
    }
    const int dice = Random(101);
    if (m_Zone <= 1)
    {
        if (dice < 66) { Run(); }
        else { PhaseOut(); }
    }
    else if (dice < 40)
    {
        if (m_Now >= m_NextAttack)
        {
            m_NextAttack = m_Now + 500 + Random(501);
            Strike();
        }
    }
    else if (dice < 80)
    {
        PhaseOut();
    }
}

// Il nemico comincia a svanire
void EnemyBrain::PhaseOut()
{
    if (m_Now < m_NextPhase)
    {
        return;
    }
    SetState(State_PhaseOut);
    Move(0);
    m_Alpha = 255;
}

void EnemyBrain::TickPhase()
{
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (m_State == State_PhaseOut)
    {
        m_Alpha -= 10;
        m_pRender->SetAlpha(max(0, m_Alpha));
        if (m_Alpha >= 0)
        {
            return;
        }
        SetState(State_PhaseIn);
        m_Alpha = 0;
        m_Wait = Random(1501);
        m_bHidden = true;
        pPhysics->VDeactivate(m_pOwner->GetGUID());
        // Mai dentro Claw: in quel caso resta dov'e'
        const int x = (m_bCannotWalk && !m_bHasLevelBorders) || m_Right <= m_Left ? (int)X() : m_Left + Random(m_Right - m_Left + 1);
        if (fabs(x - m_ClawPosition.x) > 20)
        {
            const Point position(x, Y());
            pPhysics->VSetPosition(m_pOwner->GetGUID(), position);
            m_pPosition->SetPosition(position);
        }
        return;
    }

    if (m_Now - m_StateStart < m_Wait)
    {
        return;
    }
    if (m_bHidden)
    {
        m_bHidden = false;
        pPhysics->VActivate(m_pOwner->GetGUID());
    }
    m_Alpha += 10;
    m_pRender->SetAlpha(std::min(255, m_Alpha));
    if (m_Alpha > 255)
    {
        m_NextPhase = m_Now + 1000;
        Home();
    }
}

//=====================================================================================================================
// Il topo: cammina avanti e indietro e, se vede Claw, gli tira una bomba
//=====================================================================================================================

void EnemyBrain::DecideRat()
{
    if (Random(100) < 10) { Util::PlaySimpleSound("/GAME/SOUNDS/EEHH.WAV"); }
    Pace();
}

// Il ratto tira una bomba. La prossima tra almeno un secondo
void EnemyBrain::ThrowRatBomb()
{
    m_NextAttack = m_Now + 1000;
    SetState(State_Strike);
    Move(0);
    Face();
    Play("throweastwest");
}

//=====================================================================================================================
// Il pesce: nuota avanti e indietro, scatta verso Claw o salta fuori dall'acqua. Se finisce a terra si dimena
//=====================================================================================================================

bool EnemyBrain::IsFish() const
{
    return m_pKind != NULL && m_pKind->kind == EnemyKind_Fish;
}

// Suono del pesce, solo se Claw e' vicino
void EnemyBrain::FishSound(const char* pName)
{
    if (fabs(m_ClawPosition.x - X()) < 400 && fabs(m_ClawPosition.y - Y()) < 300)
    {
        Util::PlaySimpleSound(m_LevelPath + "/SOUNDS/FISH/" + pName + ".WAV");
    }
}

// Mentre nuota passa attraverso le rocce; fuori dall'acqua invece deve posarsi a terra
void EnemyBrain::SetFishSolid(bool bSolid)
{
    const uint32_t SOLID_MASK = 1793;           // la stessa di BASE_ENEMY.XML
    const uint32_t GHOST_MASK = 0x40000000;     // non tocca niente
    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    std::vector<std::pair<uint32_t, uint32_t>> filters = pPhysics->VGetCollisionFilters(m_pOwner->GetGUID());
    for (auto& filter : filters)
    {
        if (filter.second == (bSolid ? GHOST_MASK : SOLID_MASK))
        {
            filter.second = bSolid ? SOLID_MASK : GHOST_MASK;
        }
    }
    pPhysics->VSetCollisionFilters(m_pOwner->GetGUID(), filters);
}

// Il morso ferisce per tutto lo scatto, non in un solo fotogramma
void EnemyBrain::FishBite()
{
    const SDL_Rect rect = { -19, -30, 24, 13 };
    if (!m_bBitten && fabs(m_ClawPosition.x - X()) < 40 && fabs(m_ClawPosition.y - Y()) < 75)
    {
        m_bBitten = true;
        AreaDamage(rect, 10);
    }
}

void EnemyBrain::Swim()
{
    SetFishSolid(false);
    if (m_State == State_Leap || m_State == State_Flounder)
    {
        // Dopo un salto torna alla sua profondita'. Alla nascita no: i limiti non ci sono ancora
        const Point place(X(), m_StartY);
        m_pPhysics->RestoreGravityScale();
        m_pPhysics->SetVelocity(Point(0, 0));
        g_pApp->GetGameLogic()->VGetGamePhysics()->VSetPosition(m_pOwner->GetGUID(), place);
        m_pPosition->SetPosition(place);
    }
    SetState(State_Swim);
    m_bFacingRight = X() < m_Right && Random(2) == 1;
    m_pRender->SetMirrored(m_bFacingRight);
    Play("swim");
    Move(m_bFacingRight ? m_pKind->walkSpeed : -m_pKind->walkSpeed);
}

void EnemyBrain::TickFish()
{
    const double x = X();
    const bool bInLimits = x >= m_Left && x <= m_Right;

    if (m_State == State_Swim)
    {
        if (x <= m_Left) { m_bFacingRight = true; }
        else if (x >= m_Right) { m_bFacingRight = false; }
        m_pRender->SetMirrored(m_bFacingRight);
        Move(m_bFacingRight ? m_pKind->walkSpeed : -m_pKind->walkSpeed);

        // Attacca solo se sta nuotando verso Claw
        if (m_Zone != 3 || m_bFacingRight != (m_ClawPosition.x > x))
        {
            return;
        }
        if (Y() <= m_ClawPosition.y)
        {
            if (m_ClawPosition.x >= m_Left && m_ClawPosition.x <= m_Right && Random(101) < 90)
            {
                SetState(State_Bite);
                m_bShot = m_bBitten = false;
                m_TargetX = m_ClawPosition.x;
                Play("strike1");
                Move(m_bFacingRight ? m_pKind->runSpeed : -m_pKind->runSpeed);
            }
        }
        else if (Random(101) < 80)
        {
            SetState(State_Leap);
            m_bShot = m_bBitten = false;
            SetFishSolid(true);
            Play("strike1");
            FishSound("WATEROUT");
            LaunchTo(Point(m_bFacingRight ? 150 : -150, m_StartY - 150 - Y()));
        }
        return;
    }

    if ((m_State == State_Bite || m_State == State_Leap) && !m_bShot &&
        m_pAnimation->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId == 202)
    {
        m_bShot = true;
        FishSound("CHOMP1");
    }

    if (m_State == State_Bite)
    {
        FishBite();
        Move(m_bFacingRight ? m_pKind->runSpeed : -m_pKind->runSpeed);
        if (m_bFacingRight ? x >= m_TargetX : x <= m_TargetX)
        {
            Swim();
        }
        return;
    }

    const double speedY = m_pPhysics->GetVelocity().y;
    m_pPhysics->SetVelocity(Point(m_Speed / PIXELS_PER_METER, speedY));

    if (Y() > m_StartY && bInLimits)
    {
        FishSound("WATERIN");
        Swim();
        return;
    }

    if (m_State == State_Leap)
    {
        if (!m_pAnimation->GetCurrentAnimation()->IsAtLastAnimFrame())
        {
            FishBite();
        }
        m_StillTicks = fabs(speedY) < 0.05 ? m_StillTicks + 1 : 0;
        if (m_StillTicks >= 4)
        {
            // Caduto sulla terra: striscia verso l'acqua
            SetState(State_Flounder);
            m_Speed = x >= m_Right ? -60 : 60;
            m_Wait = 250;
            Play("flounder");
            FishSound("FISHFLOP");
        }
        return;
    }

    if (m_Now - m_StateStart >= m_Wait)
    {
        m_Wait += 250;
        m_bFacingRight = !m_bFacingRight;
        m_pRender->SetMirrored(m_bFacingRight);
        FishSound("FISHFLOP");
    }
}

//=====================================================================================================================
// Il granchio: sta nel guscio, fa capolino, poi corre a pizzicare Claw. Alcuni invece tirano bombe
//=====================================================================================================================

void EnemyBrain::ThrowFromNest(const Point& speed)
{
    SetState(State_CrabFall);
    Play("fall");
    double worldGravity = g_pApp->GetGameLogic()->VGetGamePhysics()->GetGravity().y;
    g_pApp->GetGameLogic()->VGetGamePhysics()->VSetGravityScale(
        m_pOwner->GetGUID(), (float)(800.0 / PIXELS_PER_METER / worldGravity));
    m_Speed = speed.x;
    m_StillTicks = 0;
    m_pPhysics->SetVelocity(Point(speed.x / PIXELS_PER_METER, speed.y / PIXELS_PER_METER));
}

// Il granchio si nasconde nel guscio per qualche secondo
void EnemyBrain::CrabHide()
{
    if (m_State != State_Hide)
    {
        SetState(State_Hide);
        Play("hide");
    }
    Move(0);
    m_StateStart = m_Now;
    m_Wait = 1000 + Random(2001);
}

// Il lanciatore ha una bomba ogni 4 secondi
void EnemyBrain::CrabAttack()
{
    Move(0);
    if (!m_bBomber)
    {
        SetState(State_CrabAttack);
        return;
    }
    if (m_Now < m_NextAttack)
    {
        Home();
        return;
    }
    m_NextAttack = m_Now + 4000;
    SetState(State_CrabThrow);
    Play("strike1");
}

// Il granchio va verso un punto, se laggiu' c'e' pavimento
void EnemyBrain::CrabMove(State state, double targetX, int speed)
{
    if (!HasGroundAt(targetX))
    {
        return;
    }
    Face();
    SetState(state);
    m_TargetX = targetX;
    Play("fastadvance");
    Move(speed);
}

void EnemyBrain::TickCrab()
{
    // La corsa finisce anche se un muro lo tiene fermo dove era
    const bool bStuck = m_Now - m_StateStart > 60 && fabs(X() - m_CrabLastX) < 0.5;
    m_CrabLastX = X();
    const bool bArrived = (m_Speed <= 0 && X() <= m_TargetX) || (m_Speed >= 0 && X() >= m_TargetX) || IsBlocked(m_Speed) ||
        bStuck;
    const double clawSide = m_ClawPosition.x >= X() ? 1 : -1;

    switch (m_State)
    {
        case State_Hide:
            if (m_Now - m_StateStart >= m_Wait && Random(100) < 90) { Home(); }
            break;

        case State_Peek:
        {
            if (!m_bAnimationEnded) { break; }
            // Quante volte su cento si nasconde e, se no, quante volte indietreggia
            static const int s_Hide[5] = { 50, 50, 30, 20, 10 };
            static const int s_Back[5] = { 20, 20, 40, 30, 20 };
            static const int s_BomberHide[5] = { 10, 10, 10, 20, 40 };
            static const int s_BomberBack[5] = { 0, 0, 10, 20, 40 };
            if (m_Zone > 4)
            {
                Home();
            }
            else if (Random(100) < (m_bBomber ? s_BomberHide : s_Hide)[m_Zone])
            {
                CrabHide();
            }
            else if (Random(100) < (m_bBomber ? s_BomberBack : s_Back)[m_Zone])
            {
                Sound(Split("CRABLEFT"));
                CrabMove(State_CrabBack, X() - clawSide * (75 + Random(51)), (int)(clawSide * -150));
            }
            else
            {
                CrabAttack();
            }
            break;
        }

        case State_CrabAttack:
            if (m_Zone == 4)
            {
                Face();
                SetState(State_Strike);
                Play("strike1");
            }
            else if (m_Zone == 2 || m_Zone == 3)
            {
                CrabMove(State_CrabRun, m_ClawPosition.x - clawSide * (40 + Random(41)), (int)clawSide * (300 + Random(201)));
            }
            else
            {
                Home();
            }
            break;

        case State_CrabRun:
            if (m_Now >= m_NextShot)
            {
                m_NextShot = m_Now + 200;
                Sound(Split("CRABLEFT"));
            }
            if (bArrived) { CrabAttack(); }
            break;

        case State_CrabBack:
            if (bArrived) { Home(); }
            break;

        case State_CrabThrow:
            if (!m_bShot && m_pAnimation->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId == 201)
            {
                m_bShot = true;
                Util::PlaySimpleSound("/GAME/SOUNDS/THRWBOMB.WAV");
                ActorTemplates::CreateActor_Projectile(ActorPrototype_Level7_CrabBomb, Point(X(), Y()),
                    m_bFacingRight ? Direction_Right : Direction_Left, m_pOwner->GetGUID());
            }
            if (m_bAnimationEnded) { Home(); }
            break;

        case State_CrabFall:
        {
            const double speedY = m_pPhysics->GetVelocity().y;
            m_pPhysics->SetVelocity(Point(m_Speed / PIXELS_PER_METER, speedY));
            m_StillTicks = fabs(speedY) < 0.05 ? m_StillTicks + 1 : 0;
            if (m_StillTicks >= 4)
            {
                m_pPhysics->RestoreGravityScale();
                m_bNeedsBorders = true;
                Home();
            }
            break;
        }

        default:
            Home();
            break;
    }
}

// Il nemico decide sempre allo stesso ritmo, qualunque sia la velocita' del gioco
void EnemyBrain::Update(uint32 msDiff)
{
    if (!m_bActive)
    {
        return;
    }
    m_TickRest = std::min(m_TickRest + msDiff, 100.0);
    while (m_TickRest >= TICK_MS && m_bActive)
    {
        m_TickRest -= TICK_MS;
        Tick();
    }
}

void EnemyBrain::Tick()
{
    const int before = m_Now;
    m_ExactNow += TICK_MS;
    m_Now = (int)m_ExactNow;
    if (m_DiceTimer <= 0) { m_DiceTimer = DICE_INTERVAL; }
    else { m_DiceTimer = (std::max)(0, m_DiceTimer - (m_Now - before)); }
    m_Dice = m_DiceTimer == 0 ? Random(1001) : NO_DICE;
    if (m_bFirstTick)
    {
        m_bFirstTick = false;
        if (m_pKind->kind == EnemyKind_Rat) { Util::PlaySimpleSound("/GAME/SOUNDS/EEHH.WAV"); }
    }
    TightenBorders();
    UpdateZone();
    HurtByTouch();
    CheckJumpSwitches();
    TryDodge();
    if (m_pKind->kind == EnemyKind_HermitCrab && m_State != State_Home && m_State != State_Strike)
    {
        TickCrab();
        return;
    }
    if (m_State == State_Swim || m_State == State_Bite || m_State == State_Leap || m_State == State_Flounder)
    {
        TickFish();
        return;
    }
    if (m_State == State_PhaseOut || m_State == State_PhaseIn)
    {
        TickPhase();
        return;
    }
    if (m_pKind->kind == EnemyKind_Rat && (m_State == State_Pace || m_State == State_Idle))
    {
        if (SeesClaw() && m_Now >= m_NextAttack)
        {
            ThrowRatBomb();
        }
    }
    if (IsBoss())
    {
        ReactToSword();
    }
    if (m_pKind->kind == EnemyKind_Marrow)
    {
        // Ogni 25 punti persi chiama il pappagallo
        bool bBusy = m_State == State_WaitParrot || m_State == State_Carried || m_State == State_Hit || m_State == State_Strike ||
            m_State == State_JumpBack || m_State == State_Block;
        if (!bBusy && m_pOwner->GetRawComponent<HealthComponent>(true)->GetHealth() <= m_HealthMark - 25)
        {
            CallParrot();
        }
        if (m_SettleTicks > 0 && m_State != State_Carried && fabs(m_pPhysics->GetVelocity().y) < 0.1 && --m_SettleTicks == 0)
        {
            m_bNeedsBorders = true;
        }
        // Se cade nella botola torna su
        if (m_State != State_Carried && Y() > m_StartY + 60)
        {
            Point back(X() < 40808 ? 40553 : 41063, m_StartY - 10);
            m_pPhysics->SetVelocity(Point(0, 0));
            g_pApp->GetGameLogic()->VGetGamePhysics()->VSetPosition(m_pOwner->GetGUID(), back);
            m_pPosition->SetPosition(back);
            m_SettleTicks = 3;
            Home();
        }
    }
    HoldLastFrame();

    switch (m_State)
    {
        case State_Home:
            Decide();
            break;

        case State_Idle:
            DecideIdle();
            break;

        case State_Pace:
        {
            const bool bLooks = m_pKind->bNeedsSight || m_pKind->kind == EnemyKind_Mercat ||
                m_pKind->kind == EnemyKind_Siren || m_pKind->kind == EnemyKind_PegLeg;
            if (m_pKind->kind != EnemyKind_Rat && (bLooks ? SeesClaw() : m_Zone <= 4))
            {
                Home();
                break;
            }
            if ((m_Speed < 0 && X() <= m_Left) || (m_Speed > 0 && X() >= m_Right) || fabs(m_pPhysics->GetVelocity().x) < 0.1)
            {
                // In fondo al giro meta' delle volte si ferma un po'
                bool bGoRight = m_Speed < 0;
                if (m_pKind->kind != EnemyKind_Rat && Random(100) < 50)
                {
                    Idle();
                    break;
                }
                m_bFacingRight = bGoRight;
                m_pRender->SetMirrored(m_bFacingRight);
                const int speed = m_pKind->kind == EnemyKind_Rat ? m_pKind->walkSpeed : 120;
                Move(m_bFacingRight ? speed : -speed);
            }
            break;
        }

        case State_Run:
            if (m_pKind->kind == EnemyKind_Katherine && m_Zone >= 1 && m_Zone <= 4) { Home(); }
            else if (m_Zone == 2) { Walk(); }
            else if (m_Zone == 3 || m_Zone == 4) { Home(); }
            else if (m_Zone == 6) { Pace(); }
            else { Run(); }
            break;

        case State_Walk:
            if (m_pKind->kind == EnemyKind_Wolvington && (m_Zone == 1 || m_Zone == 2) && m_Dice < 20)
            {
                if (m_Dice < 10) { Magic(); }
                else { RunUppercut(); }
            }
            else if (m_Zone == 0) { Run(); }
            else if (m_Zone >= 3) { Home(); }
            else { Walk(); }
            break;

        case State_Strike:
        case State_Stab:
        case State_Lunge:
        {
            StrikeFrame();
            if (m_State == State_Lunge)
            {
                double side = m_bFacingRight ? 1 : -1;
                if ((X() - m_TargetX) * side >= 0 || IsBlocked(side) || m_bAnimationEnded || m_Now - m_StateStart > 2500)
                {
                    Home();
                }
            }
            else if (m_bAnimationEnded)
            {
                if (m_State == State_Stab && m_StabsLeft > 1) { Stab(m_StabsLeft - 1); }
                else { Home(); }
            }
            break;
        }

        case State_Fire:
            ShootFrame();
            if (m_pKind->kind == EnemyKind_Siren)
            {
                if (m_bShot && m_Now >= m_Wait) { Home(); }
            }
            else if (m_pKind->kind == EnemyKind_Wolvington)
            {
                if (m_bAnimationEnded)
                {
                    if (m_ShotsLeft > 0) { Magic(); }
                    else { Home(); }
                }
            }
            else if (m_pKind->kind == EnemyKind_Mercat ? m_bShot : m_bAnimationEnded)
            {
                // Gamba di legno continua a sparare finche' e' arrabbiato, e nel livello 10 fa sempre due colpi
                if (m_pKind->kind == EnemyKind_PegLeg && (m_Now < m_RageUntil || (m_Level == 10 && --m_ShotsLeft > 0)))
                {
                    m_NextShot = m_Now;
                    Fire();
                }
                else
                {
                    Home();
                }
            }
            break;

        case State_Pause:
            if (m_Now - m_StateStart >= m_Wait) { Home(); }
            break;

        case State_Jump:
        case State_JumpBack:
        case State_Flip:
        {
            double speedY = m_pPhysics->GetVelocity().y;
            if (fabs(speedY) > 0.5) { m_bWasOffGround = true; }
            m_pPhysics->SetVelocity(Point(m_Speed / PIXELS_PER_METER, speedY));
            // In cima al salto resta fermo un istante solo, a terra di piu'
            m_StillTicks = fabs(speedY) < 0.05 ? m_StillTicks + 1 : 0;
            if ((m_bWasOffGround && m_StillTicks >= 4) || m_Now - m_StateStart > m_Wait + 3000)
            {
                m_bNeedsBorders = m_State == State_Jump;
                if (m_State == State_Flip)
                {
                    SetState(State_Land);
                    Move(0);
                    Play("flip3");
                }
                else
                {
                    Home();
                }
            }
            break;
        }

        case State_Block:
            if (SlidesWhenBlocking()) { SlowDown(); }
            if (m_Wait > 0 ? m_Now - m_StateStart >= m_Wait : m_bAnimationEnded) { Home(); }
            break;

        case State_Hit:
        {
            SlowDown();
            if (m_bAnimationEnded) { EndHit(); }
            break;
        }

        case State_HoldHook:
            if (m_Now - m_StateStart >= 1000) { Home(); }
            break;

        case State_RollForward:
        case State_RollBackward:
        {
            bool bArrived = (m_Speed > 0 && X() >= m_TargetX) || (m_Speed < 0 && X() <= m_TargetX);
            if (bArrived || IsBlocked(m_Speed) || m_Now - m_StateStart >= m_Wait)
            {
                bool bForward = m_State == State_RollForward;
                if (m_pKind->kind == EnemyKind_PegLeg)
                {
                    m_ShotsLeft = 2;
                    if (!Fire()) { Home(); }
                }
                else if (bForward) { Stab(1); }
                else { Home(); }
            }
            break;
        }

        case State_StepTo:
        {
            bool bArrived = (m_Speed > 0 && X() >= m_TargetX) || (m_Speed < 0 && X() <= m_TargetX);
            if (bArrived || IsBlocked(m_Speed) || m_Now - m_StateStart > 1500) { Home(); }
            break;
        }

        case State_Land:
            if (m_bAnimationEnded)
            {
                if (Random(100) < 10) { Speak(100, Split("00470015")); }
                Home();
            }
            break;

        case State_RunUppercut:
            // I passi vanno quattro volte piu' in fretta
            m_pAnimation->GetCurrentAnimation()->Update((uint32)(TICK_MS * 3));
            if (m_Zone == 3 || m_Zone == 4) { Uppercut(); }
            else if (m_Zone != 6) { RunUppercut(); }
            break;

        case State_WaitParrot:
            if (!m_bCalling && m_bAnimationEnded)
            {
                m_bCalling = true;
                Sound(Split("WHISTLE"));
            }
            if (m_Now - m_StateStart >= 5000)
            {
                m_bCalling = false;
                RememberHealth();
                Home();
            }
            break;

        case State_Carried:
            break;

        case State_StartHug:
        case State_Hug:
            TickHug();
            break;
    }
}
