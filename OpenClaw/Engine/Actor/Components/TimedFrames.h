#ifndef __TIMED_FRAMES_H__
#define __TIMED_FRAMES_H__

#include <algorithm>

#include "../Actor.h"
#include "AnimationComponent.h"
#include "RenderComponent.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../GameApp/BaseGameLogic.h"

// Come nell'originale, tutti gli oggetti a tempo leggono lo stesso orologio:
// cosi' una fila di pioli o di chiodi resta sempre in ordine.
struct TimedCycle
{
    TimedCycle() : delay(0), timeOn(1500), timeOff(1500) { }

    bool IsOn() const
    {
        const uint32 now = g_pApp->GetGameLogic()->GetLevelTime();
        const uint32 cycle = (uint32)(timeOn + timeOff);
        return cycle == 0 || (now - (uint32)delay) % cycle <= (uint32)timeOn;
    }

    int delay;
    int timeOn;
    int timeOff;
};

// Fa scorrere avanti o indietro le immagini di un oggetto, a passo fisso
class FrameRunner
{
public:
    FrameRunner() : m_pAnimation(NULL), m_pRender(NULL), m_FrameTime(50), m_Idx(0), m_Direction(0), m_Time(0), m_Hold(0), m_bEnding(false) { }

    void Init(Actor* pOwner, int frameTime)
    {
        m_pAnimation = pOwner->GetRawComponent<AnimationComponent>(true);
        m_pRender = pOwner->GetRawComponent<ActorRenderComponent>(true);
        m_FrameTime = frameTime;
        m_pAnimation->PauseAnimation();
        Show(0);
    }

    int GetLast() const { return (int)m_pAnimation->GetCurrentAnimation()->GetAnimFramesSize() - 1; }
    // L'immagine a meta' strada: li' l'oggetto diventa vuoto o solido
    int GetMiddle() const { return (GetLast() + 2) / 2 - 1; }
    int GetIdx() const { return m_Idx; }

    void Show(int idx)
    {
        m_Idx = idx;
        m_pRender->SetImage(m_pAnimation->GetCurrentAnimation()->GetAnimFrames()[idx].imageName);
    }

    void Forward() { Start(1, 0); }
    // All'indietro il primo scatto arriva un fotogramma piu' tardi
    void Backward() { Start(-1, 2); }

    // Vero quando la corsa e' finita. bPassedMiddle dice se ha gia' toccato la meta'.
    // Come nell'originale il conto riparte da zero a ogni immagine, e anche l'ultima dura il suo tempo
    bool Update(int msDiff, bool& bPassedMiddle)
    {
        const int steps = (std::max)(1, (msDiff + 8) / 17);
        bool bFinished = false;
        for (int i = 0; i < steps && !bFinished; i++)
        {
            bFinished = Advance(msDiff / steps + (i < msDiff % steps ? 1 : 0));
        }
        bPassedMiddle = m_Direction > 0 ? m_Idx >= GetMiddle() : m_Idx <= GetMiddle();
        return bFinished;
    }

private:
    void Start(int direction, int hold)
    {
        m_Direction = direction;
        m_Hold = hold;
        // Il primo scatto e' immediato
        m_Time = m_FrameTime;
        m_bEnding = false;
        Show(direction > 0 ? 0 : GetLast());
    }

    bool Advance(int msDiff)
    {
        if (m_bEnding)
        {
            return true;
        }
        m_Time += msDiff;
        if ((m_Hold > 0 && --m_Hold > 0) || m_Time < m_FrameTime)
        {
            return false;
        }
        m_Time = 0;
        if (m_Idx == (m_Direction > 0 ? GetLast() : 0))
        {
            // Se ne accorge al fotogramma dopo
            m_bEnding = true;
            return false;
        }
        Show(m_Idx + m_Direction);
        return false;
    }

    AnimationComponent* m_pAnimation;
    ActorRenderComponent* m_pRender;
    int m_FrameTime;
    int m_Idx;
    int m_Direction;
    int m_Time;
    int m_Hold;
    bool m_bEnding;
};

#endif
