#include "LootComponent.h"
#include "../ActorTemplates.h"
#include "PositionComponent.h"
#include "PhysicsComponent.h"
#include "RenderComponent.h"
#include "EnemyAI/EnemyAIComponent.h"
#include "HazardComponents.h"

#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"
#include "../../Physics/ClawPhysics.h"
#include "../../Util/Util.h"
#include "../../SoundStrings.h"

#include "../../Events/EventMgr.h"
#include "../../Events/Events.h"

const char* LootComponent::g_Name = "LootComponent";
const char* BouncingPickupComponent::g_Name = "BouncingPickupComponent";

BouncingPickupComponent::BouncingPickupComponent()
    :
    m_bFalling(false),
    m_BouncesLeft(4)
{

}

void BouncingPickupComponent::VUpdate(uint32 msDiff)
{
    if (m_BouncesLeft <= 0)
    {
        return;
    }

    shared_ptr<IGamePhysics> pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    const uint32 id = m_pOwner->GetGUID();
    if (m_bHasLaunch)
    {
        m_bHasLaunch = false;
        pPhysics->VSetLinearSpeed(id, m_LaunchSpeed);
        return;
    }
    const double speedY = pPhysics->VGetVelocity(id).y;
    if (speedY > 0.1)
    {
        m_bFalling = true;
    }
    else if (m_bFalling)
    {
        // Ha toccato terra
        m_bFalling = false;
        Util::PlaySimpleSound(SOUND_GAME_PICKUP_BOUNCE);
        if (--m_BouncesLeft == 0)
        {
            pPhysics->VSetGravityScale(id, 0.0f);
            pPhysics->VSetLinearSpeed(id, Point(0, 0));
        }
    }
}

LootComponent::LootComponent()
    : 
    m_LootSoundChance(0)
{

}

// Legge gli oggetti da lasciare cadere
bool LootComponent::VInit(TiXmlElement* pData)
{
    assert(pData != NULL);

    for (TiXmlElement* pElem = pData->FirstChildElement("Item");
        pElem; pElem = pElem->NextSiblingElement("Item"))
    {
        PickupType loot = PickupType(std::stoi(pElem->GetText()));
        
        if (!(loot >= PickupType_Default && loot < PickupType_Max))
        {
            LOG_ERROR("Conflicting pickup: " + ToStr((int)loot));
            return false;
        }

        m_Loot.push_back(loot);
    }

    ParseValueFromXmlElem(&m_LootSoundChance, pData->FirstChildElement("LootSoundChance"));

    return true;
}

// Segue la salute, per sapere quando muore
void LootComponent::VPostInit()
{
    shared_ptr<HealthComponent> pHealthComponent = MakeStrongPtr(m_pOwner->GetComponent<HealthComponent>(HealthComponent::g_Name));
    if (pHealthComponent)
    {
        pHealthComponent->AddObserver(this);
    }
    else
    {
        assert(false && "Loot component without health component. Is this intentional ?");
    }
}

TiXmlElement* LootComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    //

    return baseElement;
}

void LootComponent::VOnHealthBelowZero(DamageType damageType, int sourceActorId)
{
    // Gli oggetti si aprono a ventaglio. Da una cassa con una cosa sola, la direzione e' a caso
    const bool bIsEnemy = m_pOwner->GetRawComponent<EnemyAIComponent>() != NULL;
    const bool bStatue = m_pOwner->GetName() == "Level5_LootStatue";
    const bool bContainer = !bIsEnemy && m_pOwner->GetRawComponent<CrateStackComponent>() == NULL;
    int speedX = -25 * (int)m_Loot.size() / 2;
    if (!bIsEnemy && m_Loot.size() == 1)
    {
        speedX = Util::GetRandomNumber(-200, 200);
    }

    for (PickupType item : m_Loot)
    {
        shared_ptr<PositionComponent> pPositionComponent = m_pOwner->GetPositionComponent();
        assert(pPositionComponent);

        StrongActorPtr pLoot = ActorTemplates::CreateActorPickup(item, pPositionComponent->GetPosition(), false);
        if (bContainer)
        {
            // Dalle casse singole e dalle statue davanti il bottino esce appena dietro, dalle statue in fondo appena
            // davanti. Quello dei nemici e delle casse in pila sta davanti a Claw
            if (ActorRenderComponent* pLootRender = pLoot->GetRawComponent<ActorRenderComponent>())
            {
                const int depth = ActorRenderComponent::GetDepthOf(m_pOwner);
                pLootRender->SetZCoord(depth + (bStatue && depth < (int)zIndexes::ClawActor ? 1 : -1));
            }
        }
        const bool bMoon = g_pApp->GetGameCheats()->moonGoodies;
        const int speedY = bMoon ? Util::GetRandomNumber(500, 1500) : Util::GetRandomNumber(200, 500);
        const Point speed(speedX / METERS_TO_PIXELS, -speedY / METERS_TO_PIXELS);
        if (BouncingPickupComponent* pBouncing = pLoot->GetRawComponent<BouncingPickupComponent>())
        {
            pBouncing->SetLaunchSpeed(speed);
        }
        speedX += 25;
    }

    int randChance = Util::GetRandomNumber(1, 100);
    if (!m_Loot.empty() && randChance <= m_LootSoundChance)
    {
        SoundInfo sound(SOUND_GAME_TREASURE_RARE_SPAWNED);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Request_Play_Sound(sound)));
    }

    m_Loot.clear();
};
