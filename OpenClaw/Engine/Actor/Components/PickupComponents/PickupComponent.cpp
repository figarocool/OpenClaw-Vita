#include "PickupComponent.h"
#include "../TriggerComponents/TriggerComponent.h"
#include "../ControllerComponents/ScoreComponent.h"
#include "../ControllerComponents/LifeComponent.h"
#include "../ControllerComponents/HealthComponent.h"
#include "../ControllerComponents/PowerupComponent.h"
#include "../ControllerComponents/AmmoComponent.h"
#include "../ControllableComponent.h"
#include "../RenderComponent.h"
#include "../PositionComponent.h"
#include "../EncounterUtil.h"
#include "../../../Graphics2D/Image.h"
#include "../GlitterComponent.h"

#include "../../../GameApp/BaseGameApp.h"
#include "../../../UserInterface/HumanView.h"
#include "../../../Scene/SceneNodes.h"
#include "../../../SoundStrings.h"

#include "../LootComponent.h"
#include "../../../Events/EventMgr.h"
#include "../../../Events/Events.h"
#include "../../../Network/Race.h"

const char* PickupComponent::g_Name = "PickupComponent";
const char* TreasurePickupComponent::g_Name = "TreasurePickupComponent";
const char* LifePickupComponent::g_Name = "LifePickupComponent";
const char* HealthPickupComponent::g_Name = "HealthPickupComponent";
const char* TeleportPickupComponent::g_Name = "TeleportPickupComponent";
const char* PowerupPickupComponent::g_Name = "PowerupPickupComponent";
const char* AmmoPickupComponent::g_Name = "AmmoPickupComponent";
const char* CursePickupComponent::g_Name = "CursePickupComponent";
const char* EndLevelPickupComponent::g_Name = "EndLevelPickupComponent";

//=====================================================================================================================
//
// PickupComponent
//
//=====================================================================================================================

bool PickupComponent::VInit(TiXmlElement* data)
{
    assert(data != NULL);

    ParseValueFromXmlElem(&m_PickupSound, data->FirstChildElement("PickupSound"));

    m_PickupType = PickupType_None;

    int pickupType = -1;
    ParseValueFromXmlElem(&pickupType, data->FirstChildElement("PickupType"));
    if (pickupType != -1)
    {
        m_PickupType = PickupType(pickupType);
    }
    

    if (m_PickupSound.empty())
    {
        //LOG_ERROR("No pickup sound for actor: " + std::string(data->Parent()->ToElement()->Attribute("Type")));
        //assert(false && "No pickup sound for TreasurePickupComponent");
    }

    if (!VDelegateInit(data))
    {
        return false;
    }

    return true;
}

void PickupComponent::VPostInit()
{
    shared_ptr<TriggerComponent> pTriggerComponent =
        MakeStrongPtr(m_pOwner->GetComponent<TriggerComponent>(TriggerComponent::g_Name));
    assert(pTriggerComponent);

    if (!VUsesPickupArea())
    {
        pTriggerComponent->AddObserver(this);
        return;
    }

    ActorRenderComponent* pRender = m_pOwner->GetRawComponent<ActorRenderComponent>();
    shared_ptr<Image> pImage = pRender ? MakeStrongPtr(pRender->GetCurrentImage()) : nullptr;
    if (pImage)
    {
        m_PickupArea = { pImage->GetOffsetX() - pImage->GetWidth() / 2, pImage->GetOffsetY() - pImage->GetHeight() / 2,
            pImage->GetWidth(), pImage->GetHeight() };
    }

    // Vita, munizioni, erba gatta e pezzi di mappa messi nel livello si prendono solo toccandoli davvero.
    // Tutto il resto, e quello che salta fuori dalle casse, da un po' piu' lontano.
    const bool bTouchOnly = dynamic_cast<HealthPickupComponent*>(this) || dynamic_cast<EndLevelPickupComponent*>(this) ||
        (dynamic_cast<AmmoPickupComponent*>(this) && m_PickupType != PickupType_Ammo_Dynamite) ||
        m_PickupType == PickupType_Powerup_Catnip_1 || m_PickupType == PickupType_Powerup_Catnip_2;
    m_bIsWide = !bTouchOnly || m_pOwner->GetRawComponent<BouncingPickupComponent>() != NULL;
}

// Il corpo di Claw contro l'immagine, allargata di 6 punti ai lati, 10 sopra e 2 sotto se m_bIsWide
bool PickupComponent::IsClawTouching()
{
    if (m_PickupArea.w <= 0 || !EncounterUtil::IsClawAlive())
    {
        return false;
    }
    SDL_Rect claw = EncounterUtil::GetClawRect();
    if (m_bIsWide)
    {
        claw.x -= 6;
        claw.w += 12;
        claw.y -= 2;
        claw.h += 12;
    }
    const Point position = m_pOwner->GetPositionComponent()->GetPosition();
    SDL_Rect area = m_PickupArea;
    area.x += (int)position.x;
    area.y += (int)position.y;
    return SDL_HasIntersection(&claw, &area) == SDL_TRUE;
}

// Controlla se Claw tocca l'oggetto. Se non puo' prenderlo adesso, alcuni riprovano finche' resta li'
void PickupComponent::VUpdate(uint32 msDiff)
{
    if (m_bPicked || !VUsesPickupArea())
    {
        return;
    }
    const bool bWasInside = m_bClawInside;
    m_bClawInside = IsClawTouching();
    if (m_bClawInside && (!bWasInside || VRetriesWhileInside()))
    {
        VOnActorEnteredTrigger(EncounterUtil::GetClaw().get(), FixtureType_Trigger);
    }
}

TiXmlElement* PickupComponent::VGenerateXml()
{
    // TODO: da scrivere
    return NULL;
}

void PickupComponent::VOnActorEnteredTrigger(Actor* pActorWhoEntered, FixtureType triggerType)
{
    // Guarda se e' stato raccolto davvero.
    // L'attore non viene tolto qui: ci pensano le classi derivate
    if (VOnApply(pActorWhoEntered))
    {
        m_bPicked = true;
        if (m_PickupType != PickupType_None)
        {
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Item_Picked_Up(m_PickupType)));
        }

        // TODO: serve davvero?
        shared_ptr<TriggerComponent> pTriggerComponent =
            MakeStrongPtr(m_pOwner->GetComponent<TriggerComponent>(TriggerComponent::g_Name));
        if (pTriggerComponent)
        {
            //pTriggerComponent->Deactivate();
            pTriggerComponent->Destroy();
        }

        // Suono della raccolta, se c'e'
        if (m_PickupSound.length() > 0)
        {
            SoundInfo soundInfo(m_PickupSound);
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Request_Play_Sound(soundInfo)));
        }

        //LOG("Pickup up");
    }
    else
    {
        //LOG("Not picked up");
    }
}

//=====================================================================================================================
//
// TreasurePickupComponent
//
//=====================================================================================================================

TreasurePickupComponent::TreasurePickupComponent()
    :
    m_ScorePoints(0),
    m_IsPickedUp(false)
{
}

// Legge quanti punti vale il tesoro
bool TreasurePickupComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    if (TiXmlElement* pElem = data->FirstChildElement("ScorePoints"))
    {
        m_ScorePoints = std::stoi(pElem->GetText());
    }

    return true;
}

// Prende immagine e posizione, che servono quando il tesoro vola via
void TreasurePickupComponent::VPostInit()
{
    PickupComponent::VPostInit();

    m_pRenderComponent = MakeStrongPtr(m_pOwner->GetComponent<ActorRenderComponent>(ActorRenderComponent::g_Name));
    m_pPositionComponent = m_pOwner->GetPositionComponent();
    assert(m_pRenderComponent);
    assert(m_pPositionComponent);
}

void TreasurePickupComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

bool TreasurePickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    shared_ptr<ScoreComponent> pScoreComponent =
        MakeStrongPtr(pActorWhoPickedThis->GetComponent<ScoreComponent>(ScoreComponent::g_Name));
    if (pScoreComponent && !m_IsPickedUp)
    {
        pScoreComponent->AddScorePoints(m_ScorePoints);

        m_IsPickedUp = true;

        // Toglie il luccichio, se c'e'
        shared_ptr<GlitterComponent> pGlitterComponent =
            MakeStrongPtr(m_pOwner->GetComponent<GlitterComponent>(GlitterComponent::g_Name));
        if (pGlitterComponent)
        {
            pGlitterComponent->Deactivate();
        }

        ActorTemplates::CreateScorePopupActor(m_pPositionComponent->GetPosition(), m_ScorePoints);

        return true;
    }

    return false;
}

// Il tesoro raccolto vola al forziere in alto a sinistra e ci arriva sempre in 400 ms
void TreasurePickupComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsPickedUp)
    {
        PickupComponent::VUpdate(msDiff);
        return;
    }

    static const int FLY_TIME = 400;
    m_FlyFrame++;
    if (m_FlyFrame == 1)
    {
        HumanView* pHumanView = g_pApp->GetHumanView();
        shared_ptr<CameraNode> pCamera = pHumanView ? pHumanView->GetCamera() : nullptr;
        if (!pCamera)
        {
            LOG_ERROR("Could not retrieve camera");
            return;
        }
        const SDL_Rect camera = pCamera->GetCameraRect();
        m_FlySpeedX = ((int)m_pPositionComponent->GetX() - camera.x - 20) * 1000 / FLY_TIME;
        m_FlySpeedY = ((int)m_pPositionComponent->GetY() - camera.y + 40) * 1000 / FLY_TIME;
        m_FlyTime = FLY_TIME;
        return;
    }

    m_FlyTime -= (int)msDiff;
    m_pPositionComponent->SetPosition(
        m_pPositionComponent->GetX() - (int)msDiff * m_FlySpeedX / 1000,
        m_pPositionComponent->GetY() - (int)msDiff * m_FlySpeedY / 1000);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(m_pOwner->GetGUID(), m_pPositionComponent->GetPosition())));
    if (m_FlyTime <= 0)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pOwner->GetGUID())));
    }
}

//=====================================================================================================================
//
// LifePickupComponent
//
//=====================================================================================================================

LifePickupComponent::LifePickupComponent()
    :
    m_NumLives(1)
{ }

bool LifePickupComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    if (TiXmlElement* pElem = data->FirstChildElement("Lives"))
    {
        m_NumLives = std::stoi(pElem->GetText());
    }

    return true;
}

void LifePickupComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

// Claw prende una vita
bool LifePickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    shared_ptr<LifeComponent> pLifeComponent =
        MakeStrongPtr(pActorWhoPickedThis->GetComponent<LifeComponent>(LifeComponent::g_Name));
    if (pLifeComponent)
    {
        pLifeComponent->AddLives(m_NumLives);

        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
        IEventMgr::Get()->VQueueEvent(pEvent);



        return true;
    }

    return false;
}

//=====================================================================================================================
//
// HealthPickupComponent
//
//=====================================================================================================================

HealthPickupComponent::HealthPickupComponent()
    :
    m_NumRestoredHealth(0)
{ }

bool HealthPickupComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    if (TiXmlElement* pElem = data->FirstChildElement("Health"))
    {
        m_NumRestoredHealth = std::stoi(pElem->GetText());
    }

    return true;
}

void HealthPickupComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

// Claw prende della salute, se non e' gia' al massimo
bool HealthPickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    shared_ptr<HealthComponent> pHealthComponent =
        MakeStrongPtr(pActorWhoPickedThis->GetComponent<HealthComponent>(HealthComponent::g_Name));
    if (pHealthComponent)
    {
        if (pHealthComponent->HasMaxHealth())
        {
            return false;
        }

        pHealthComponent->AddHealth(m_NumRestoredHealth, DamageType_None, Point(0, 0), m_pOwner->GetGUID());

        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
        IEventMgr::Get()->VQueueEvent(pEvent);

        return true;
    }

    return false;
}

//=====================================================================================================================
//
// TeleportPickupComponent
//
//=====================================================================================================================

TeleportPickupComponent::TeleportPickupComponent()
    :
    m_Destination(Point(0, 0)),
    m_bIsBossWarp(false),
    m_bIsPermanent(false)
{ }

bool TeleportPickupComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    if (TiXmlElement* pElem = data->FirstChildElement("Destination"))
    {
        pElem->Attribute("x", &m_Destination.x);
        pElem->Attribute("y", &m_Destination.y);
    }
    else
    {
        LOG_ERROR("TeleportPickupComponent does not have destination set.");
        return false;
    }

    ParseValueFromXmlElem(&m_bIsBossWarp, data->FirstChildElement("IsBossWarp"));
    ParseValueFromXmlElem(&m_bIsPermanent, data->FirstChildElement("IsPermanent"));
    if (m_bIsBossWarp)
    {
        s_pBossWarp = this;
    }

    if (m_Destination.x <= 0 || m_Destination.y <= 0)
    {
        LOG_ERROR("Teleport destination has invalid coordinates");
        return false;
    }

    return true;
}

void TeleportPickupComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

TeleportPickupComponent* TeleportPickupComponent::s_pBossWarp = NULL;

// Se era il passaggio verso il capo, non c'e' piu'
TeleportPickupComponent::~TeleportPickupComponent()
{
    if (s_pBossWarp == this)
    {
        s_pBossWarp = NULL;
    }
}

// Dove porta il passaggio verso il capo, falso se non c'e'
bool TeleportPickupComponent::GetBossWarpDestination(Point& destination)
{
    if (s_pBossWarp == NULL)
    {
        return false;
    }
    destination = s_pBossWarp->m_Destination;
    return true;
}

bool TeleportPickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    shared_ptr<EventData_Teleport_Actor> pTeleportEvent(new EventData_Teleport_Actor(pActorWhoPickedThis->GetGUID(), m_Destination, true));
    IEventMgr::Get()->VQueueEvent(pTeleportEvent);

    // TODO: arrangiato
    if (m_bIsBossWarp)
    {
        SoundInfo soundInfo(m_PickupSound);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(soundInfo)));

        shared_ptr<EventData_Checkpoint_Reached> pEvent(new EventData_Checkpoint_Reached(
            pActorWhoPickedThis->GetGUID(),
            m_Destination,
            false,
            0));
        IEventMgr::Get()->VTriggerEvent(pEvent);
    }

    if (m_bIsPermanent)
    {
        // Falso: per il gioco non e' stato raccolto, quindi il suono lo fa qui
        if (!m_bIsBossWarp && !m_PickupSound.empty())
        {
            SoundInfo soundInfo(m_PickupSound);
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Request_Play_Sound(soundInfo)));
        }
        return false;
    }

    shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
    IEventMgr::Get()->VQueueEvent(pEvent);

    /*SoundInfo soundInfo(SOUND_GAME_ENTER_WARP);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
        new EventData_Request_Play_Sound(soundInfo)));*/

    return true;
}

//=====================================================================================================================
//
// PowerupPickupComponent
//
//=====================================================================================================================

PowerupPickupComponent::PowerupPickupComponent()
    :
    m_PowerupType(PowerupType_None),
    m_PowerupDuration(0)
{ }

bool PowerupPickupComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    std::string powerupTypeStr;
    if (TiXmlElement* pElem = data->FirstChildElement("Type"))
    {
        powerupTypeStr = pElem->GetText();
    }
    if (powerupTypeStr == "Invulnerability") { m_PowerupType = PowerupType_Invulnerability; }
    else if (powerupTypeStr == "Invisibility") { m_PowerupType = PowerupType_Invisibility; }
    else if (powerupTypeStr == "Catnip") { m_PowerupType = PowerupType_Catnip; }
    else if (powerupTypeStr == "IceSword") { m_PowerupType = PowerupType_FrostSword; }
    else if (powerupTypeStr == "FireSword") { m_PowerupType = PowerupType_FireSword; }
    else if (powerupTypeStr == "LightningSword") { m_PowerupType = PowerupType_LightningSword; }

    if (TiXmlElement* pElem = data->FirstChildElement("Duration"))
    {
        m_PowerupDuration = std::stoi(pElem->GetText());
    }

    
    if (m_PowerupType == PowerupType_None || m_PowerupType >= PowerupType_Max)
    {
        LOG_ERROR("Invalid powerup type.");
        return false;
    }
    if (m_PowerupDuration <= 0)
    {
        LOG_ERROR("Invalid powerup duration.");
        return false;
    }

    return true;
}

void PowerupPickupComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

bool PowerupPickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    shared_ptr<PowerupComponent> pPowerupComponent =
        MakeStrongPtr(pActorWhoPickedThis->GetComponent<PowerupComponent>(PowerupComponent::g_Name));
    if (pPowerupComponent)
    {
        const bool bRenewed = pPowerupComponent->HasPowerup(m_PowerupType);
        pPowerupComponent->ApplyPowerup(m_PowerupType, m_PowerupDuration);

        // Chi riceve un potere nuovo lo dice a voce: per le spade e' l'unico suono
        std::string voice;
        if (m_PickupSound.find("/CLAW/") == 0)
        {
            voice = m_PickupSound;
            m_PickupSound = "";
        }
        else if (m_PowerupType == PowerupType_Invisibility || m_PowerupType == PowerupType_Invulnerability)
        {
            voice = SOUND_CLAW_YES_SHORT;
        }
        ClawControllableComponent* pClaw = pActorWhoPickedThis->GetRawComponent<ClawControllableComponent>();
        if (pClaw && !bRenewed && !voice.empty())
        {
            pClaw->Say(100, voice);
        }

        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
        IEventMgr::Get()->VQueueEvent(pEvent);

        return true;
    }

    return false;
}

//=====================================================================================================================
//
// AmmoPickupComponent
//
//=====================================================================================================================

AmmoPickupComponent::AmmoPickupComponent()
{ }

bool AmmoPickupComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    for (TiXmlElement* pElem = data->FirstChildElement("Ammo");
        pElem != NULL; pElem = pElem->NextSiblingElement("Ammo"))
    {
        std::string ammoTypeStr = pElem->Attribute("ammoType");
        int ammoCount = std::stoi(pElem->Attribute("ammoCount"));

        AmmoType ammoType;
        if (ammoTypeStr == "Pistol") { ammoType = AmmoType_Pistol; }
        else if (ammoTypeStr == "Magic") { ammoType = AmmoType_Magic;; }
        else if (ammoTypeStr == "Dynamite") { ammoType = AmmoType_Dynamite; }
        else
        {
            LOG_ERROR("Unknown ammo type: " + ammoTypeStr);
            return false;
        }

        assert(ammoType > AmmoType_None && ammoType < AmmoType_Max);
        assert(ammoCount > 0);

        m_AmmoPickupList.push_back(std::make_pair(ammoType, ammoCount));
    }

    assert(m_AmmoPickupList.size() > 0);

    return true;
}

void AmmoPickupComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

// Claw prende delle munizioni
bool AmmoPickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    shared_ptr<AmmoComponent> pAmmoComponent =
        MakeStrongPtr(pActorWhoPickedThis->GetComponent<AmmoComponent>(AmmoComponent::g_Name));
    if (pAmmoComponent)
    {
        for (const auto &ammoPair : m_AmmoPickupList)
        {
            pAmmoComponent->AddAmmo(ammoPair.first, ammoPair.second);
        }

        shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
        IEventMgr::Get()->VQueueEvent(pEvent);

        return true;
    }

    return false;
}

//=====================================================================================================================
//
// CursePickupComponent
//
//=====================================================================================================================

void CursePickupComponent::VUpdate(uint32 msDiff)
{
    // Quando la prende un avversario sparisce per tutti
    if (!m_bPicked && Race::Get().IsCurseTaken(m_pOwner->GetPositionComponent()->GetPosition()))
    {
        m_bPicked = true;
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pOwner->GetGUID())));
        return;
    }
    PickupComponent::VUpdate(msDiff);
}

bool CursePickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    Race::Get().OnCurseTaken(m_PickupType, m_pOwner->GetPositionComponent()->GetPosition());
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(m_pOwner->GetGUID())));
    return true;
}

//=====================================================================================================================
//
// EndLevelPickupComponent
//
//=====================================================================================================================

EndLevelPickupComponent::EndLevelPickupComponent()
{ }

bool EndLevelPickupComponent::VDelegateInit(TiXmlElement* data)
{
    assert(data);

    return true;
}

void EndLevelPickupComponent::VCreateInheritedXmlElements(TiXmlElement* pBaseElement)
{

}

bool EndLevelPickupComponent::VOnApply(Actor* pActorWhoPickedThis)
{
    // Solo Claw puo' raccoglierlo
    shared_ptr<ClawControllableComponent> pClawComponent = MakeStrongPtr(pActorWhoPickedThis->GetComponent<ClawControllableComponent>());
    assert(pClawComponent != nullptr && "Only claw should be able to pick end level item !");

    shared_ptr<EventData_Finished_Level> pEvent(new EventData_Finished_Level());
    IEventMgr::Get()->VQueueEvent(pEvent);

    // Qui parte il suono
    assert(!m_PickupSound.empty());
    SoundInfo soundInfo(m_PickupSound);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
        new EventData_Request_Play_Sound(soundInfo)));

    // TODO: arrangiato, ma basta

    // Aspetta un momento.
    // In gara no: gli altri vanno avanti
    int waitDuration = Race::Get().IsRacing() ? 0 : 1500;
    SDL_Event evt;
    while (waitDuration > 0)
    {
        // Assorbe gli eventi
        while (SDL_PollEvent(&evt));
        SDL_Delay(10);
        waitDuration -= 10;
    }

    // Gia' suonato
    m_PickupSound = "";

    return true;
}
