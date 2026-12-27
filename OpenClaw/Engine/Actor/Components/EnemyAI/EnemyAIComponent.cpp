#include "EnemyAIComponent.h"
#include "../../../Audio/Audio.h"
#include "EnemyAIStateComponent.h"
#include "EnemyBrain.h"
#include "PunkRatAIStateComponent.h"
#include "../RenderComponent.h"
#include "../../ActorTemplates.h"
#include "../PositionComponent.h"
#include "../ControllerComponents/HealthComponent.h"
#include "../PhysicsComponent.h"
#include "../AnimationComponent.h"
#include "../FollowableComponent.h"

#include "../ControllableComponent.h"

#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"
#include "../../../UserInterface/HumanView.h"
#include "../../../Scene/SceneNodes.h"
#include "../../../SoundStrings.h"

#include "../../../Events/EventMgr.h"
#include "../../../Events/Events.h"

const char* EnemyAIComponent::g_Name = "EnemyAIComponent";

EnemyAIComponent::EnemyAIComponent()
    :
    m_bInitialized(false),
    m_bDead(false),
    m_bHasStateLock(true),
    m_bLifted(false),
    m_bFallAfterDeath(true),
    m_pBrain(NULL),
    m_bDepthFollowsClaw(false),
    m_DepthOffset(0)
{

}

EnemyAIComponent::~EnemyAIComponent()
{

}

// Legge l'animazione della morte e i suoni del nemico
bool EnemyAIComponent::VInit(TiXmlElement* pData)
{
    assert(pData);

    if (TiXmlElement* pElem = pData->FirstChildElement("DeathAnimation"))
    {
        m_DeathAnimation = pElem->GetText();
    }
    
    if (TiXmlElement* pSoundsElem = pData->FirstChildElement("Sounds"))
    {
        for (TiXmlElement* pElem = pSoundsElem->FirstChildElement("Sound");
            pElem != NULL;
            pElem = pElem->NextSiblingElement())
        {
            std::string soundType = pElem->Attribute("SoundType");
            std::string soundName = pElem->Attribute("SoundName");

            if (soundType == "TakeDamage")
            {
                m_TakeDamageSounds.push_back(soundName);
            }
            else if (soundType == "MeleeAttack")
            {
                m_MeleeAttackSounds.push_back(soundName);
            }
            else if (soundType == "RangedAttack")
            {
                m_RangedAttackSounds.push_back(soundName);
            }
            else if (soundType == "Death")
            {
                m_DeathSounds.push_back(soundName);
            }
            else if (soundType == "Quote")
            {
                m_QuoteToHostileUnitSounds.push_back(soundName);
            }
            else
            {
                LOG_ERROR("Conflicting sound type: " + soundType + ", SoundName: " + soundName);
                assert(false && "Unknown sound type");
            }
        }
    }

    ParseValueFromXmlElem(&m_bFallAfterDeath, pData->FirstChildElement("FallAfterDeath"));

    return true;
}

void EnemyAIComponent::VPostInit()
{
    m_pRenderComponent = MakeStrongPtr(m_pOwner->GetComponent<ActorRenderComponent>(ActorRenderComponent::g_Name));
    m_pPositionComponent = m_pOwner->GetPositionComponent();
    assert(m_pRenderComponent);
    assert(m_pPositionComponent);

    // Omar, il pappagallo e il topo del cannone restano sempre alla loro profondita'. Il gabbiano segue Claw appena si sveglia
    const int depth = m_pRenderComponent->GetZCoord();
    const bool bSeagull = m_pOwner->GetName().find("Seagull") != std::string::npos;
    m_DepthOffset = bSeagull ? 0 : depth - (int)zIndexes::ClawActor;
    m_bDepthFollowsClaw = m_DepthOffset >= 0 && m_DepthOffset < 100;

    shared_ptr<HealthComponent> pHealthComp = 
        MakeStrongPtr(m_pOwner->GetComponent<HealthComponent>(HealthComponent::g_Name));
    assert(pHealthComp);

    pHealthComp->AddObserver(this);
}

void EnemyAIComponent::VPostPostInit()
{
    assert(!m_StateMap.empty());
    EnterBestState(true);
}

void EnemyAIComponent::VUpdate(uint32 msDiff)
{
    if (m_bDead && !m_bFallAfterDeath)
    {
        AnimationComponent* pAnimation = m_pOwner->GetRawComponent<AnimationComponent>(true);
        if (pAnimation->GetCurrentAnimationName() != m_DeathAnimation)
        {
            pAnimation->SetAnimation(m_DeathAnimation);
        }
        else if (pAnimation->GetCurrentAnimation()->IsAtLastAnimFrame())
        {
            pAnimation->PauseAnimation();
        }
    }
    else if (m_bDead)
    {
        // Salta in aria e ricade fuori dallo schermo
        const double seconds = msDiff / 1000.0;
        m_DeathSpeed.y += 2000.0 * seconds;
        m_pPositionComponent->SetPosition(
            m_pPositionComponent->GetX() + m_DeathSpeed.x * seconds,
            m_pPositionComponent->GetY() + m_DeathSpeed.y * seconds);

        // Soluzione un po' arrangiata
        if (HumanView* pHumanView = g_pApp->GetHumanView())
        {
            shared_ptr<CameraNode> pCamera = pHumanView->GetCamera();
            if (pCamera)
            {
                shared_ptr<EventData_Move_Actor> pEvent(new EventData_Move_Actor(m_pOwner->GetGUID(), m_pPositionComponent->GetPosition()));
                IEventMgr::Get()->VTriggerEvent(pEvent);

                SDL_Rect renderRect = m_pRenderComponent->VGetPositionRect();
                SDL_Rect cameraRect = pCamera->GetCameraRect();
                if (!SDL_HasIntersection(&renderRect, &cameraRect))
                {
                    shared_ptr<EventData_Destroy_Actor> pEvent(new EventData_Destroy_Actor(m_pOwner->GetGUID()));
                    IEventMgr::Get()->VQueueEvent(pEvent);

                    // Sembra strano, ma nel gioco e' proprio cosi'
                    SoundInfo splashSound("/GAME/SOUNDS/SPLASH.WAV");
                    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                        new EventData_Request_Play_Sound(splashSound)));
                }
            }
            else
            {
                LOG_ERROR("Could not retrieve camera");
            }
        }

        if (!m_DeathAnimation.empty())
        {
            auto pAnimComp = MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>(AnimationComponent::g_Name));
            assert(pAnimComp);

            pAnimComp->SetAnimation(m_DeathAnimation);
            // Il verso di chi muore si sente una volta sola
            if (!pAnimComp->GetCurrentAnimation()->IsAtFirstAnimFrame())
            {
                pAnimComp->GetCurrentAnimation()->SetMuted(true);
            }
        }
    }
    else
    {
        UpdateDepth();
    }
}

void EnemyAIComponent::UpdateDepth()
{
    if (!m_bDepthFollowsClaw)
    {
        return;
    }
    if (m_bLifted)
    {
        m_pRenderComponent->SetZCoord((int32)zIndexes::ClawActor + 1);
        return;
    }

    if (m_pBrain != NULL)
    {
        int left, right, feet;
        m_pBrain->GetBody(left, right, feet);
        m_pRenderComponent->PlaceAroundClaw(m_DepthOffset, m_pPositionComponent->GetY() + feet);
        return;
    }
    // I capi con una scena tutta loro: i piedi sono il fondo del corpo
    const SDL_Rect body = g_pApp->GetGameLogic()->VGetGamePhysics()->VGetAABB(m_pOwner->GetGUID(), true);
    if (body.h > 0)
    {
        m_pRenderComponent->PlaceAroundClaw(m_DepthOffset, body.y + body.h);
    }
}

void EnemyAIComponent::VOnHealthBelowZero(DamageType damageType, int sourceActorId)
{
    m_bDead = true;
    for (const auto &stateComponentIter : m_StateMap)
    {
        if (stateComponentIter.second->IsActive())
        {
            stateComponentIter.second->VOnStateLeave(NULL);
        }
    }

    shared_ptr<PhysicsComponent> pPhysicsComponent = m_pOwner->GetPhysicsComponent();
    assert(pPhysicsComponent);

    pPhysicsComponent->Destroy();

    // Una volta su quattro Claw commenta e il nemico non grida
    bool bClawSpeaks = false;
    StrongActorPtr pKiller = MakeStrongPtr(g_pApp->GetGameLogic()->VGetActor(sourceActorId));
    if (pKiller != nullptr)
    {
        if (ClawControllableComponent* pClaw = pKiller->GetRawComponent<ClawControllableComponent>())
        {
            bClawSpeaks = pClaw->OnClawKilledEnemy(damageType, m_pOwner.get());
        }
    }
    if (!bClawSpeaks)
    {
        Util::PlayRandomSoundFromList(m_DeathSounds);
    }

    // Vola dalla parte opposta a Claw, davanti a tutto
    StrongActorPtr pClawActor = g_pApp->GetGameLogic()->GetClawActor();
    const bool bClawIsLeft = !pClawActor || pClawActor->GetPositionComponent()->GetX() < m_pPositionComponent->GetX();
    m_DeathSpeed = Point(bClawIsLeft ? 150 : -150, -700);
    if (m_bFallAfterDeath)
    {
        m_pRenderComponent->SetZCoord((int32)zIndexes::DyingActor);
    }
}

void EnemyAIComponent::VOnHealthChanged(int32 oldHealth, int32 newHealth, DamageType damageType, Point impactPoint, int sourceActorId)
{
    if (m_pBrain != NULL)
    {
        // L'onda della sirena vale zero ma non tocca i nemici
        if (newHealth > 0 && newHealth < oldHealth)
        {
            m_pBrain->OnDamaged(damageType);
        }
    }
    else
    // Se e' morto non importa
    if (newHealth >= 0)
    {
        if (HasState("TakeDamageState"))
        {
            EnterState("TakeDamageState");
        }
    }

    if (newHealth < oldHealth)
    {
        // Topi, granchi e pesci muoiono senza stella
        const bool bIsPunkRat = m_pOwner->GetRawComponent<PunkRatAIStateComponent>() != NULL;
        if (!bIsPunkRat && (m_pBrain == NULL || m_pBrain->ShowsHitBurst()))
        {
            ActorTemplates::CreateEnemyHitBurst(m_pOwner.get(), impactPoint.y);
        }
        PlayHitSounds(damageType);
    }
}

// Il montante e' il colpo alto. Spada, pugno, calcio, spari e tutto il resto: colpo basso
void EnemyAIComponent::PlayHitSounds(DamageType damageType)
{
    if (damageType == DamageType_None)
    {
        // Rialzarsi dopo un lancio fa male ma non fa rumore
        return;
    }

    bool bHigh = false;
    if (damageType == DamageType_MeleeAttack)
    {
        StrongActorPtr pClawActor = g_pApp->GetGameLogic()->GetClawActor();
        ClawControllableComponent* pClaw = pClawActor ? pClawActor->GetRawComponent<ClawControllableComponent>() : NULL;
        bHigh = pClaw != NULL && pClaw->IsUppercut();
    }

    if (m_pBrain != NULL)
    {
        m_pBrain->PlayHitSounds(bHigh);
        return;
    }

    bool bBoss = false;
    bool bRedTail = false;
    for (const auto& stateIter : m_StateMap)
    {
        bBoss = bBoss || dynamic_cast<BaseBossAIStateComponennt*>(stateIter.second) != NULL;
        bRedTail = bRedTail || stateIter.second->VGetStateType() == EnemyAIState_BrainRedTail;
    }
    if (bRedTail)
    {
        Util::PlaySimpleSound(bHigh ? "/LEVEL13/SOUNDS/REDTAIL/01040007.WAV" : "/LEVEL13/SOUNDS/REDTAIL/01040006.WAV");
    }
    else if (bBoss)
    {
        Util::PlaySimpleSound(bHigh ? SOUND_GAME_HIT_HIGH : SOUND_GAME_HIT_LOW);
    }

    if (bHigh || !bBoss) { Util::PlayRandomHitSound(); }
    else { Util::PlaySimpleSound(SOUND_GAME_HIT1); }
}

// Il colpo e' stato parato
void EnemyAIComponent::VOnResistDamage(DamageType damageType, Point impactPoint)
{
    if (m_pBrain != NULL)
    {
        m_pBrain->OnResisted();
        return;
    }
    if (HasState(EnemyAIState_Parry))
    {
        AcquireStateLock(GetState(EnemyAIState_Parry));
        EnterState(EnemyAIState_Parry);
    }
}

bool EnemyAIComponent::VCanResistDamage(DamageType damageType, Point impactPoint)
{
    // Chi e' sollevato o lanciato non ha uno stato attivo e non para
    if (m_bLifted)
    {
        return false;
    }

    if (m_pBrain != NULL)
    {
        return m_pBrain->ResistsDamage(damageType);
    }

    if (HasState(EnemyAIState_Parry))
    {
        shared_ptr<ParryEnemyAIStateComponent> pParryStateComponent =
            MakeStrongPtr(m_pOwner->GetComponent<ParryEnemyAIStateComponent>());
        assert(pParryStateComponent);

        assert(GetCurrentState() != NULL);

        return pParryStateComponent->CanParry(damageType, GetCurrentState()->VGetStateType());
    }

    return false;
}

// Esce dallo stato attivo per passare a un altro
void EnemyAIComponent::LeaveAllStates(BaseEnemyAIStateComponent* pNextState)
{
    for (const auto& stateIter : m_StateMap)
    {
        if (stateIter.second->IsActive())
        {
            stateIter.second->VOnStateLeave(pNextState);
        }
    }
}

// Preso in braccio da Claw il nemico non pensa. Quando torna a terra ricomincia
void EnemyAIComponent::SetLifted(bool bLifted)
{
    if (bLifted == m_bLifted)
    {
        return;
    }

    if (bLifted)
    {
        LeaveAllStates(NULL);
        m_bLifted = true;
    }
    else
    {
        m_bLifted = false;
        if (!m_bDead)
        {
            EnterBestState(true);
        }
    }
}

// Passa a uno stato, dato il nome
void EnemyAIComponent::EnterState(const std::string &stateName)
{
    if (m_bLifted)
    {
        return;
    }

    BaseEnemyAIStateComponent* pCurrentState = GetCurrentState();

    auto findIt = m_StateMap.find(stateName);
    assert(findIt != m_StateMap.end());

    LeaveAllStates(findIt->second);
    findIt->second->VOnStateEnter(pCurrentState);
}

// Passa a uno stato, dato il tipo
void EnemyAIComponent::EnterState(EnemyAIState state)
{
    if (m_bLifted)
    {
        return;
    }

    BaseEnemyAIStateComponent* pCurrentState = GetCurrentState();

    for (const auto &stateIter : m_StateMap)
    {
        if (stateIter.second->VGetStateType() == state)
        {
            LeaveAllStates(stateIter.second);
            stateIter.second->VOnStateEnter(pCurrentState);
            return;
        }
    }

    assert(false && "Did not find given state");
}

// Passa allo stato dato
void EnemyAIComponent::EnterState(BaseEnemyAIStateComponent* pState)
{
    if (m_bLifted)
    {
        return;
    }

    assert(pState != NULL);
    BaseEnemyAIStateComponent* pCurrentState = GetCurrentState();

    LeaveAllStates(pState);
    pState->VOnStateEnter(pCurrentState);
}

// Tiene fermo uno stato finche' non finisce, per esempio mentre viene colpito
void EnemyAIComponent::AcquireStateLock(BaseEnemyAIStateComponent* pNewState)
{
    if (m_bLifted)
    {
        return;
    }

    LeaveAllStates(pNewState);
    m_bHasStateLock = true;
}

bool EnemyAIComponent::EnterBestState(bool canForceEnter)
{
    if (m_bLifted)
    {
        return false;
    }

    BaseEnemyAIStateComponent* pCurrentState = GetCurrentState();

    // Se un altro stato e' bloccato non lo si fa uscire per forza.
    // Se non c'e' nessuno stato, si entra comunque.
    if ((!m_bHasStateLock && !canForceEnter && (pCurrentState != NULL)) /*&&
        pCurrentState->VCanEnter()*/)
    {
        return false;
    }

    BaseEnemyAIStateComponent* pBestState = NULL;
    int bestStatePrio = -1;

    for (const auto &stateIter : m_StateMap)
    {
        BaseEnemyAIStateComponent* pState = stateIter.second;
        if (pState == pCurrentState)
        {
            continue;
        }
        
        if (pState->VCanEnter() && 
            pState->VGetPriority() > bestStatePrio)
        {
            pBestState = pState;
            bestStatePrio = pState->VGetPriority();
        }
    }

    /*assert(pBestState != NULL);
    assert(bestStatePrio >= 0);*/

    if ((pCurrentState == NULL) ||
        !pCurrentState->VCanEnter() ||
        (pCurrentState->VGetPriority() < bestStatePrio))
    {
        AcquireStateLock(pBestState);
        // Se lo stato migliore ha una precedenza positiva, si puo' solo forzare il cambio
        if (bestStatePrio > 0)
        {
            m_bHasStateLock = false;
        }
        EnterState(pBestState);
        return true;
    }

    return false;
}

BaseEnemyAIStateComponent* EnemyAIComponent::GetCurrentState()
{
    for (const auto &stateIter : m_StateMap)
    {
        if (stateIter.second->IsActive())
        {
            return stateIter.second;
        }
    }

    //assert(false && "Could not find any state ?");

    return NULL;
}

// Lo stato di quel tipo, NULL se il nemico non ce l'ha
BaseEnemyAIStateComponent* EnemyAIComponent::GetState(EnemyAIState state)
{
    for (const auto &stateIter : m_StateMap)
    {
        if (stateIter.second->VGetStateType() == state)
        {
            return stateIter.second;
        }
    }

    return NULL;
}

bool EnemyAIComponent::HasState(const std::string &stateName)
{
    return m_StateMap.count(stateName) > 0;
}

// Vero se il nemico ha uno stato di quel tipo
bool EnemyAIComponent::HasState(EnemyAIState state)
{
    for (const auto &stateIter : m_StateMap)
    {
        if (stateIter.second->VGetStateType() == state)
        {
            return true;
        }
    }

    return false;
}

// Vero se il nemico si vede, o manca meno di margin punti
bool EnemyAIComponent::IsOnScreen(int margin)
{
    HumanView* pView = g_pApp->GetHumanView();
    if (!pView || !pView->GetCamera())
    {
        return true;
    }
    SDL_Rect camera = pView->GetCamera()->GetCameraRect();
    camera.x -= margin;
    camera.y -= margin;
    camera.w += 2 * margin;
    camera.h += 2 * margin;
    SDL_Rect mine = m_pRenderComponent->VGetPositionRect();
    return SDL_HasIntersection(&camera, &mine) == SDL_TRUE;
}

bool EnemyAIComponent::TryPlaySpeechSound(int chance, const SoundList& speechSounds)
{
    // Parla un nemico alla volta
    if (Util::RollDice(chance) && !FollowableComponent::IsEnemySpeaking() && IsOnScreen(150))
    {
        if (!g_pApp->GetGameConfig()->voiceOn)
        {
            return true;
        }
        // Le voci sono dieci punti piu' forti dei rumori, fino al massimo di 100 (80 e' il volume di partenza)
        const int soundVolume = g_pApp->GetAudio()->GetSoundVolume();
        const int volume = soundVolume > 0 ? (100 * (std::min)(100, soundVolume + 10) + soundVolume - 1) / soundVolume : 100;
        std::string playedSound = Util::PlayRandomSoundFromList(speechSounds, volume);

        // Punto esclamativo
        shared_ptr<FollowableComponent> pExclamationMark = 
            MakeStrongPtr(m_pOwner->GetComponent<FollowableComponent>());
        assert(pExclamationMark != nullptr);

        int duration = Util::GetSoundDurationMs(playedSound);
        pExclamationMark->Activate(duration);
        if (duration > 0)
        {
            pExclamationMark->SetSpeakingEnemy();
        }

        return true;
    }

    return false;
}

/*bool EnemyAIComponent::TryFindClosestHostileActorOffset(Point& outOffset)
{
    outOffset = Point(DBL_MAX, DBL_MAX);
    bool found = false;

    for (auto stateIter : m_StateMap)
    {
        if (BaseAttackAIStateComponent* pEnemyState = dynamic_cast<BaseAttackAIStateComponent*>(stateIter.second))
        {
            if (pEnemyState->FindClosestHostileActorOffset().Length() < outOffset.Length())
            {
                outOffset = pEnemyState->FindClosestHostileActorOffset();
                found = true;
            }
        }
    }

    return found;
}*/
