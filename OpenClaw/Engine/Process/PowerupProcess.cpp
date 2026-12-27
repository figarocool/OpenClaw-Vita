#include "PowerupProcess.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"

PowerupProcess::PowerupProcess(int32 msDuration)
    :
    m_MsTimeLeft(msDuration)
{ }

// Funzioni di Process
void PowerupProcess::VOnUpdate(uint32 msDiff)
{
    int32 prevSecsLeft = m_MsTimeLeft % 1000;

    m_MsTimeLeft -= msDiff;
    if (m_MsTimeLeft <= 0)
    {
        SetState(SUCCEEDED);
        return;
    }

    int32 currSecsLeft = m_MsTimeLeft % 1000;
    if (prevSecsLeft != currSecsLeft)
    {
        // Aggiorna il cronometro sullo schermo
    }
}

void PowerupProcess::VOnSuccess()
{
    // Nasconde il cronometro: va fatto subito, non messo in coda
}

void PowerupProcess::VOnAbort()
{
    // Nasconde il cronometro: va fatto subito, non messo in coda
}