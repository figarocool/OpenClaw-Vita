#include "CrumblingPegAIComponent.h"
#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"

#include "../../../Graphics2D/Image.h"
#include "../RenderComponent.h"
#include "../PositionComponent.h"
#include "../AnimationComponent.h"
#include "../PhysicsComponent.h"
#include "../EncounterUtil.h"
#include "../Animation.h"
#include "../../../Physics/ClawPhysics.h"

#include "../../../Events/EventMgr.h"
#include "../../../Events/Events.h"

const char* CrumblingPegAIComponent::g_Name = "CrumblingPegAIComponent";
std::vector<CrumblingPegAIComponent*> CrumblingPegAIComponent::s_RowPlanks;

CrumblingPegAIComponent::CrumblingPegAIComponent()
    :
    m_pPhysics(nullptr),
    m_bCrumbling(false),
    m_bWaiting(false),
    m_WaitTime(0)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &CrumblingPegAIComponent::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
}

CrumblingPegAIComponent::~CrumblingPegAIComponent()
{
    s_RowPlanks.erase(std::remove(s_RowPlanks.begin(), s_RowPlanks.end(), this), s_RowPlanks.end());
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &CrumblingPegAIComponent::ClawDiedDelegate), EventData_Claw_Died::sk_EventType);
}

// Legge i dati della piattaforma. Quelle messe in fila si ricordano
bool CrumblingPegAIComponent::VInit(TiXmlElement* data)
{
    assert(data != NULL);

    m_pPhysics = g_pApp->GetGameLogic()->VGetGamePhysics();
    if (!m_pPhysics)
    {
        LOG_WARNING("Attemtping to create physics component without valid physics");
        return false;
    }

    m_Properties.LoadFromXml(data, true);
    if (IsInRow())
    {
        s_RowPlanks.push_back(this);
    }

    return true;
}

void CrumblingPegAIComponent::VPostInit()
{
    shared_ptr<AnimationComponent> pAnimationComponent =
        MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>(AnimationComponent::g_Name));
    assert(pAnimationComponent && pAnimationComponent->GetCurrentAnimation());
    pAnimationComponent->AddObserver(this);
    // Diventa vuoto all'immagine di mezzo
    m_Properties.crumbleFrameIdx = ((int)pAnimationComponent->GetCurrentAnimation()->GetAnimFramesSize() + 1) / 2 - 1;
    pAnimationComponent->SetDelay(IsInRow() ? 0 : m_Properties.crumbleDelay);
}

TiXmlElement* CrumblingPegAIComponent::VGenerateXml()
{
    TiXmlElement* baseElement = new TiXmlElement(VGetName());

    return baseElement;
}

void CrumblingPegAIComponent::VOnAnimationFrameChanged(Animation* pAnimation, AnimationFrame* pLastFrame, AnimationFrame* pNewFrame)
{
    if (pNewFrame->idx == m_Properties.crumbleFrameIdx)
    {
        SetTileHidden(true);
        m_GivingWay = 2;
    }
    // TODO: VOnAnimationLooped non funziona bene
    if (pAnimation->IsAtLastAnimFrame())
    {
        pAnimation->Pause();
        auto pARC = MakeStrongPtr(m_pOwner->GetComponent<ActorRenderComponent>(ActorRenderComponent::g_Name));
        pARC->SetVisible(false);
    }
}

void CrumblingPegAIComponent::VOnAnimationLooped(Animation* pAnimation)
{

}

void CrumblingPegAIComponent::OnContact(b2Body* pBody)
{
    // Le assi in fila guardano da sole dove poggia Claw
    if (!IsInRow() && !m_bCrumbling)
    {
        Crumble();
    }
}

bool CrumblingPegAIComponent::IsClawStandingInside() const
{
    StrongActorPtr pClaw = EncounterUtil::GetClaw();
    if (!pClaw || !EncounterUtil::IsClawAlive())
    {
        return false;
    }

    // Tutto dentro l'asse. Le misure cambiano nei due livelli che hanno le assi
    const bool bLevel11 = g_pApp->GetGameLogic()->GetCurrentLevelData()->GetLevelNumber() == 11;
    const int left = bLevel11 ? -33 : -40;
    const int top = bLevel11 ? -87 : -88;
    const int right = bLevel11 ? 30 : 35;
    const int bottom = bLevel11 ? 86 : -25;
    const Point claw = pClaw->GetPositionComponent()->GetPosition();
    const Point plank = m_pOwner->GetPositionComponent()->GetPosition();
    const double feet = claw.y + 60.0;
    PhysicsComponent* pPhysics = pClaw->GetRawComponent<PhysicsComponent>();
    return claw.x - 16.0 > plank.x + left && claw.x + 16.0 < plank.x + right && feet > plank.y + top && feet < plank.y + bottom &&
        pPhysics && pPhysics->IsOnGround() && !pPhysics->IsInAir();
}

// L'asse sta sopra una casella del livello: quando si rompe sparisce anche quella
void CrumblingPegAIComponent::SetTileHidden(bool bHidden)
{
    if (IsInRow())
    {
        const bool bLevel11 = g_pApp->GetGameLogic()->GetCurrentLevelData()->GetLevelNumber() == 11;
        const Point position = m_pOwner->GetPositionComponent()->GetPosition();
        m_pPhysics->VSetTileHidden((int)position.x, (int)position.y - (bLevel11 ? 66 : 60), bHidden);
    }
}

// Qualcuno e' salito: tra poco si sbriciola
void CrumblingPegAIComponent::StartWaiting()
{
    if (!m_bWaiting && !m_bCrumbling)
    {
        m_bWaiting = true;
        m_WaitTime = 0;
    }
}

void CrumblingPegAIComponent::VUpdate(uint32 msDiff)
{
    // Smette di reggere dal fotogramma dopo
    if (m_GivingWay > 0 && --m_GivingWay == 0)
    {
        m_pPhysics->VDeactivate(m_pOwner->GetGUID());
    }
    if (!IsInRow() || m_bCrumbling)
    {
        return;
    }

    if (!m_bWaiting)
    {
        if (IsClawStandingInside())
        {
            StartWaiting();
        }
        return;
    }

    m_WaitTime += msDiff;
    if (m_WaitTime >= m_Properties.crumbleDelay)
    {
        // Questa si rompe e le due accanto cominciano ad aspettare
        for (CrumblingPegAIComponent* pPlank : s_RowPlanks)
        {
            if (pPlank->m_Properties.rowId == m_Properties.rowId &&
                abs(pPlank->m_Properties.rowIdx - m_Properties.rowIdx) == 1)
            {
                pPlank->StartWaiting();
            }
        }
        Crumble();
    }
}

void CrumblingPegAIComponent::Crumble()
{
    m_bWaiting = false;
    m_bCrumbling = true;

    shared_ptr<AnimationComponent> pAnimationComponent =
        MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>(AnimationComponent::g_Name));
    assert(pAnimationComponent && pAnimationComponent->GetCurrentAnimation());
    pAnimationComponent->ResumeAnimation();
    if (!IsInRow())
    {
        // La seconda immagine arriva tre fotogrammi dopo che Claw si e' posato
        pAnimationComponent->GetCurrentAnimation()->SetElapsed(30);
    }

    SoundInfo soundInfo(m_Properties.crumbleSound);
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
        new EventData_Request_Play_Sound(soundInfo)));
}

// Quando Claw muore i pioli che crollano tornano al loro posto
void CrumblingPegAIComponent::ClawDiedDelegate(IEventDataPtr pEventData)
{
    m_bCrumbling = false;
    m_GivingWay = 0;
    m_bWaiting = false;
    SetTileHidden(false);
    shared_ptr<AnimationComponent> pAnimationComponent =
        MakeStrongPtr(m_pOwner->GetComponent<AnimationComponent>(AnimationComponent::g_Name));
    pAnimationComponent->GetCurrentAnimation()->Reset();
    pAnimationComponent->GetCurrentAnimation()->Pause();
    pAnimationComponent->SetDelay(IsInRow() ? 0 : m_Properties.crumbleDelay);

    auto pARC = MakeStrongPtr(m_pOwner->GetComponent<ActorRenderComponent>(ActorRenderComponent::g_Name));
    pARC->SetVisible(true);
    pARC->SetImage(pAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageName);

    m_pPhysics->VActivate(m_pOwner->GetGUID());
}