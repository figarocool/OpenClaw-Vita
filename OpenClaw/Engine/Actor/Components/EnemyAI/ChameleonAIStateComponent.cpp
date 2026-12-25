#include "ChameleonAIStateComponent.h"

#include "../EncounterUtil.h"
#include "../PositionComponent.h"
#include "../RenderComponent.h"

#include "../../../GameApp/BaseGameApp.h"
#include "../../../GameApp/BaseGameLogic.h"

const char* ChameleonAIStateComponent::g_Name = "ChameleonAIStateComponent";

static const int IDLE_TIME = 1000;
static const int FADE_TIME = 130;

ChameleonAIStateComponent::ChameleonAIStateComponent()
    :
    BaseEnemyAIStateComponent("ChameleonState"),
    m_LeftBorder(0),
    m_RightBorder(0),
    m_Phase(Phase_Idle),
    m_TimeLeft(IDLE_TIME),
    m_bHitDone(false)
{ }

bool ChameleonAIStateComponent::VDelegateInit(TiXmlElement* pData)
{
    ParseValueFromXmlElem(&m_LeftBorder, pData->FirstChildElement("LeftBorder"));
    ParseValueFromXmlElem(&m_RightBorder, pData->FirstChildElement("RightBorder"));
    ParseValueFromXmlElem(&m_SoundsPath, pData->FirstChildElement("SoundsPath"));
    return true;
}

void ChameleonAIStateComponent::VPostInit()
{
    BaseEnemyAIStateComponent::VPostInit();
    m_pAnimationComponent->AddObserver(this);

    if (m_RightBorder <= m_LeftBorder)
    {
        // Alcuni camaleonti non hanno una zona: restano dove sono
        m_LeftBorder = m_RightBorder = (int)m_pPositionComponent->GetX();
    }
}

void ChameleonAIStateComponent::VOnStateEnter(BaseEnemyAIStateComponent* pPreviousState)
{
    m_IsActive = true;
    m_Phase = Phase_Idle;
    m_TimeLeft = IDLE_TIME;
    m_pRenderComponent->SetAlpha(255);
    m_pAnimationComponent->SetAnimation("idle");
}

void ChameleonAIStateComponent::VOnStateLeave(BaseEnemyAIStateComponent* pNextState)
{
    m_IsActive = false;
    m_pRenderComponent->SetAlpha(255);
}

void ChameleonAIStateComponent::FaceClaw()
{
    m_pRenderComponent->SetMirrored(EncounterUtil::GetClawPosition().x > m_pPositionComponent->GetX());
}

bool ChameleonAIStateComponent::CanStrike()
{
    Point diff = EncounterUtil::GetClawPosition() - m_pPositionComponent->GetPosition();
    return EncounterUtil::IsClawAlive() && fabs(diff.x) < 140 && fabs(diff.y) < 60;
}

void ChameleonAIStateComponent::StartStrike()
{
    FaceClaw();
    m_Phase = Phase_Strike;
    m_bHitDone = false;
    m_pAnimationComponent->SetAnimation("strike1");
    EncounterUtil::PlaySoundAt(m_SoundsPath + "TONGUESTRIKE.WAV", m_pPositionComponent->GetPosition());
}

void ChameleonAIStateComponent::VUpdate(uint32 msDiff)
{
    if (!m_IsActive)
    {
        return;
    }

    m_TimeLeft -= msDiff;

    switch (m_Phase)
    {
        case Phase_Idle:
        {
            // Lontano dallo schermo non serve che si muova
            if (m_TimeLeft <= 0 && IsVisibleOnScreen())
            {
                m_Phase = Phase_FadeOut;
                m_TimeLeft = FADE_TIME;
                EncounterUtil::PlaySoundAt(m_SoundsPath + "CHAMELEONROAM2.WAV", m_pPositionComponent->GetPosition());
            }
            break;
        }
        case Phase_FadeOut:
        {
            m_pRenderComponent->SetAlpha((std::max)(0, 255 * m_TimeLeft / FADE_TIME));
            if (m_TimeLeft <= 0)
            {
                m_Phase = Phase_Hidden;
                m_TimeLeft = Util::GetRandomNumber(0, 1500);
                g_pApp->GetGameLogic()->VGetGamePhysics()->VDeactivate(m_pOwner->GetGUID());
            }
            break;
        }
        case Phase_Hidden:
        {
            if (m_TimeLeft <= 0)
            {
                Point position = m_pPositionComponent->GetPosition();
                position.x = Util::GetRandomNumber(m_LeftBorder, m_RightBorder);
                EncounterUtil::MoveActor(m_pOwner.get(), position);
                g_pApp->GetGameLogic()->VGetGamePhysics()->VActivate(m_pOwner->GetGUID());

                FaceClaw();
                m_Phase = Phase_FadeIn;
                m_TimeLeft = FADE_TIME;
                m_pAnimationComponent->SetAnimation("idle");
            }
            break;
        }
        case Phase_FadeIn:
        {
            m_pRenderComponent->SetAlpha((std::min)(255, 255 - 255 * (std::max)(0, m_TimeLeft) / FADE_TIME));
            if (m_TimeLeft <= 0)
            {
                if (CanStrike())
                {
                    StartStrike();
                }
                else
                {
                    m_Phase = Phase_Idle;
                    m_TimeLeft = IDLE_TIME;
                }
            }
            break;
        }
        case Phase_Strike:
        {
            int imageId = m_pAnimationComponent->GetCurrentAnimation()->GetCurrentAnimationFrame()->imageId;
            if (!m_bHitDone && imageId >= 202 && imageId <= 204)
            {
                m_bHitDone = EncounterUtil::HitClaw(
                    EncounterUtil::MakeArea(m_pPositionComponent->GetPosition(), -127, -32, -16, -8, m_pRenderComponent->IsMirrored()),
                    10,
                    m_pOwner->GetGUID());
            }
            break;
        }
    }
}

void ChameleonAIStateComponent::VOnAnimationLooped(Animation* pAnimation)
{
    if (m_IsActive && m_Phase == Phase_Strike)
    {
        m_Phase = Phase_Idle;
        m_TimeLeft = IDLE_TIME / 2;
        m_pAnimationComponent->SetAnimation("idle");
    }
}
