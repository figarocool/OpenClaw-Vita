#include "CheatCodes.h"

#include "../Actor/Actor.h"
#include "../Actor/Components/ControllerComponents/AmmoComponent.h"
#include "../Actor/Components/ControllerComponents/HealthComponent.h"
#include "../Actor/Components/ControllerComponents/LifeComponent.h"
#include "../Actor/Components/ControllerComponents/PowerupComponent.h"
#include "../Actor/Components/PickupComponents/PickupComponent.h"
#include "../Actor/Components/EnemyAI/EnemyAIComponent.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/BaseGameLogic.h"
#include "../Util/Util.h"

// Tempo massimo tra un tasto e l'altro
static const uint32 MAX_PAUSE = 1500;
static const int LAST_LEVEL = 14;

// Codici che portano a un livello, dal primo all'ultimo
static const char* const s_LevelCodes[LAST_LEVEL] =
{
    "MPCHEESESAUCE", "MPEXACTLY", "MPRACEROHBOY", "MPBUDDYWHAT", "MPMUGGER", "MPGOOFCYCLE", "MPROTARYPOWER",
    "MPSHIBSHANK", "MPWHYZEDF", "MPSUPERHAWK", "MPJOBNUMBER", "MPLISTENANDLEARN", "MPYEAHRIGHT", "MPCLAWTEAMRULEZ"
};

static const char* const s_OtherCodes[] =
{
    "MPKFA", "MPAPPLE", "MPLOADED", "MPGANDOLF", "MPBLASTER", "MPBUNZ", "MPWIMPY", "MPJORDAN", "MPFREAK", "MPCASPER",
    "MPVADER", "MPPENGUIN", "MPHOTSTUFF", "MPFRANKLIN", "MPPLAYALLDAY", "MPSCULLY", "MPMOULDER", "MPSKINNER",
    "MPFPS", "MPPOS", "MPSCORPIO", "MPGOBLE", "MPLITH", "MPLOGO", "MPMONOLITH", "NOLITH",
    "MPMOONGOODIES", "MPSUPERTHROW", "MPTOPLESS", "MPMIDLESS", "MPBOTLESS", "MPCULTIST", "MPOBJECTS", "MPNOINFO",
    "MPSTOPWATCH", "MPDEVHEADS", "MPSPOOKY", "MPSHADOW", "MPHAUNTED"
};

// All'inizio non e' stato ancora scritto niente
CheatCodes::CheatCodes() : m_LastKeyTime(0) { }

void CheatCodes::OnKey(SDL_Keycode key)
{
    const bool bLetter = key >= SDLK_a && key <= SDLK_z;
    const bool bDigit = key >= SDLK_0 && key <= SDLK_9;
    if (!bLetter && !bDigit)
    {
        m_Typed.clear();
        return;
    }

    const uint32 now = SDL_GetTicks();
    if (now - m_LastKeyTime > MAX_PAUSE || m_Typed.size() > 200)
    {
        m_Typed.clear();
    }
    m_LastKeyTime = now;
    m_Typed += (char)toupper((int)key);

    for (const char* pCode : s_LevelCodes)
    {
        if (m_Typed == pCode) { m_Typed.clear(); Execute(pCode); return; }
    }
    for (const char* pCode : s_OtherCodes)
    {
        if (m_Typed == pCode) { m_Typed.clear(); Execute(pCode); return; }
    }
}

// Con MPKFA vita, munizioni e vite restano sempre al massimo
void CheatCodes::Update()
{
    if (!g_pApp->GetGameCheats()->clawGodMode)
    {
        return;
    }
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    HealthComponent* pHealth = pClaw ? pClaw->GetRawComponent<HealthComponent>() : NULL;
    if (pHealth == NULL || pHealth->GetHealth() <= 0)
    {
        return;
    }
    if (pHealth->GetHealth() != 100)
    {
        pHealth->SetCurrentHealth(100);
    }
    AmmoComponent* pAmmo = pClaw->GetRawComponent<AmmoComponent>(true);
    for (int type = AmmoType_Pistol; type < AmmoType_Max; type++)
    {
        if (pAmmo->GetRemainingAmmo((AmmoType)type) != 99)
        {
            pAmmo->SetAmmo((AmmoType)type, 99);
        }
    }
    LifeComponent* pLives = pClaw->GetRawComponent<LifeComponent>(true);
    if (pLives->GetLives() != 9)
    {
        pLives->SetCurrentLives(9);
    }
}

void CheatCodes::Show(const std::string& text, bool bMajor)
{
    // Il segno = dice che dopo c'e' gia' il testo da mostrare
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Show_Message("=" + text)));
    Util::PlaySimpleSound(bMajor ? "/GAME/SOUNDS/MAJORCHEAT.WAV" : "/GAME/SOUNDS/MINORCHEAT.WAV");
}

void CheatCodes::Toggle(bool& value, const char* pName, bool bMajor)
{
    value = !value;
    Show(std::string(pName) + (value ? " is ON" : " is OFF"), bMajor);
}

void CheatCodes::GivePowerup(PowerupType type, int milliseconds, const char* pMessage)
{
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    pClaw->GetRawComponent<PowerupComponent>(true)->ApplyPowerup(type, milliseconds);
    Show(pMessage, true);
}

void CheatCodes::Execute(const std::string& code)
{
    StrongActorPtr pClaw = g_pApp->GetGameLogic()->GetClawActor();
    if (!pClaw || pClaw->GetRawComponent<HealthComponent>(true)->GetHealth() <= 0)
    {
        return;
    }
    LOG("Cheat: " + code);

    int level = 0;
    for (int i = 0; i < LAST_LEVEL; i++)
    {
        if (code == s_LevelCodes[i]) { level = i + 1; }
    }
    if (code == "MPMOULDER")
    {
        // Il livello precedente; dal primo si va all'ultimo
        level = g_pApp->GetGameLogic()->GetCurrentLevelData()->GetLevelNumber() - 1;
        if (level < 1) { level = LAST_LEVEL; }
    }
    if (level > 0)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Menu_LoadGame(level, true, 0)));
        return;
    }

    GameCheats& cheats = g_pApp->m_GameCheats;
    AmmoComponent* pAmmo = pClaw->GetRawComponent<AmmoComponent>(true);

    if (code == "MPKFA") { Toggle(cheats.clawGodMode, "God Mode", true); }
    else if (code == "MPAPPLE")
    {
        pClaw->GetRawComponent<HealthComponent>(true)->SetCurrentHealth(100);
        Show("Full Health", true);
    }
    else if (code == "MPLOADED") { pAmmo->SetAmmo(AmmoType_Pistol, 99); Show("Full Ammo", true); }
    else if (code == "MPGANDOLF") { pAmmo->SetAmmo(AmmoType_Magic, 99); Show("Full Magic", true); }
    else if (code == "MPBLASTER") { pAmmo->SetAmmo(AmmoType_Dynamite, 99); Show("Full Dynamite", true); }
    else if (code == "MPBUNZ") { cheats.clawWimpMode = false; Toggle(cheats.clawRoidsMode, "'Roids Mode", true); }
    else if (code == "MPWIMPY") { cheats.clawRoidsMode = false; Toggle(cheats.clawWimpMode, "Wimp Mode", true); }
    else if (code == "MPJORDAN") { Toggle(cheats.clawSuperJump, "Super Jump Mode", true); }
    else if (code == "MPPLAYALLDAY") { Toggle(cheats.clawInfiniteLives, "Infinite Lives Mode", true); }
    else if (code == "MPFREAK") { GivePowerup(PowerupType_Catnip, 30000, "Catnip...Yummy!"); }
    else if (code == "MPCASPER") { GivePowerup(PowerupType_Invisibility, 30000, "Now you see me...now you dont!"); }
    else if (code == "MPVADER") { GivePowerup(PowerupType_Invulnerability, 30000, "Sticks and stones won't break my bones..."); }
    else if (code == "MPPENGUIN") { GivePowerup(PowerupType_FrostSword, 20000, "Ice sword rules!!!"); }
    else if (code == "MPHOTSTUFF") { GivePowerup(PowerupType_FireSword, 20000, "Fire sword rules!!!"); }
    else if (code == "MPFRANKLIN") { GivePowerup(PowerupType_LightningSword, 20000, "Lightning sword rules!!!"); }
    else if (code == "MPFPS") { Toggle(g_pApp->m_GlobalOptions.showFps, "Frame Rate Display", false); }
    else if (code == "MPPOS") { Toggle(g_pApp->m_GlobalOptions.showPosition, "World Position Display", false); }
    else if (code == "MPSCORPIO" || code == "MPGOBLE") { Show("Brian L. Goble is a programming God!", false); }
    else if (code == "MPLITH" || code == "MPLOGO" || code == "MPMONOLITH" || code == "NOLITH")
    {
        cheats.monolith = !cheats.monolith;
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Show_Message("=Monolith Rulez!!!")));
        Util::PlaySimpleSound("/GAME/SOUNDS/MONOLITH.WAV");
    }
    else if (code == "MPMOONGOODIES") { Toggle(cheats.moonGoodies, "Moon Goodies Mode", true); }
    else if (code == "MPSUPERTHROW") { Toggle(cheats.superThrow, "Super Throw Mode", false); }
    else if (code == "MPTOPLESS") { cheats.hideFront = !cheats.hideFront; Show("Top Plane Toggled", false); }
    else if (code == "MPMIDLESS") { cheats.hideMain = !cheats.hideMain; Show("Middle Plane Toggled", false); }
    else if (code == "MPBOTLESS") { cheats.hideBack = !cheats.hideBack; Show("Background Plane Toggled", false); }
    else if (code == "MPOBJECTS") { Toggle(cheats.showObjects, "Object Count Display", false); }
    else if (code == "MPSTOPWATCH") { Toggle(cheats.showTime, "Elapsed Time Display", false); }
    else if (code == "MPNOINFO")
    {
        // Qui si sente solo il suono, senza scritta
        cheats.noInfo = !cheats.noInfo;
        Util::PlaySimpleSound("/GAME/SOUNDS/MINORCHEAT.WAV");
    }
    else if (code == "MPDEVHEADS") { cheats.devHeads = true; Show("Those crazy developers...", false); }
    else if (code == "MPSPOOKY")
    {
        cheats.spookyClaw = !cheats.spookyClaw;
        cheats.clawShadow = -1;
        Show(cheats.spookyClaw ? "You're scaring me..." : "Back from the dead?", false);
    }
    else if (code == "MPSHADOW")
    {
        cheats.clawShadow = cheats.clawShadow >= 0 ? -1 : Util::GetRandomNumber(0, 255);
        cheats.spookyClaw = false;
        Show(cheats.clawShadow >= 0 ? "Me and my..." : "Where did the sun go?", false);
    }
    else if (code == "MPHAUNTED")
    {
        cheats.haunted = !cheats.haunted;
        Show(cheats.haunted ? "This place is haunted!" : "Nothing to be scared about anymore...", false);
    }
    else if (code == "MPCULTIST")
    {
        Toggle(cheats.strongEnemies, "Strong Enemy Mode", true);
        const double factor = cheats.strongEnemies ? 5.0 : 0.2;
        for (const auto& actor : g_pApp->GetGameLogic()->GetActors())
        {
            if (actor.second->GetRawComponent<EnemyAIComponent>() == NULL) { continue; }
            if (HealthComponent* pHealth = actor.second->GetRawComponent<HealthComponent>()) { pHealth->ScaleHealth(factor); }
        }
    }
    else if (code == "MPSCULLY")
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Finished_Level()));
    }
    else if (code == "MPSKINNER")
    {
        Point destination;
        if (TeleportPickupComponent::GetBossWarpDestination(destination))
        {
            IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Teleport_Actor(pClaw->GetGUID(), destination, true)));
        }
    }
}
