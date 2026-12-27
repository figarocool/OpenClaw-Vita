#include "ProcessMgr.h"

ProcessMgr::~ProcessMgr()
{
    ClearAllProcesses();
}

uint32_t ProcessMgr::UpdateProcesses(uint32_t msDiff)
{
    uint16_t successCount = 0;
    uint16_t failCount = 0;

    ProcessList::iterator processIter = _processList.begin();
    while (processIter != _processList.end())
    {
        StrongProcessPtr currentProcess = (*processIter);

        // Tiene da parte l'iteratore e va avanti: forse questo processo va tolto
        ProcessList::iterator currentIter = processIter;
        ++processIter;

        if (currentProcess->GetState() == Process::UNITIALIZED)
        {
            currentProcess->VOnInit();
        }

        if (currentProcess->GetState() == Process::RUNNING)
        {
            currentProcess->VOnUpdate(msDiff);
        }

        if (currentProcess->IsDead())
        {
            // Chiama la funzione di chiusura giusta
            switch (currentProcess->GetState())
            {
                case Process::SUCCEEDED:
                {
                    currentProcess->VOnSuccess();
                    StrongProcessPtr child = currentProcess->RemoveChild();
                    if (child)
                    {
                        AttachProcess(child);
                    }
                    else
                    {
                        ++successCount;
                    }
                    break;
                }
                case Process::FAILED:
                {
                    currentProcess->VOnFail();
                    ++failCount;
                    break;
                }
                case Process::ABORTED:
                {
                    currentProcess->VOnAbort();
                    ++failCount;
                    break;
                }
                default:
                {
                    break;
                }
            }

            // Toglie il processo e lo distrugge
            _processList.erase(currentIter);
        }
    }

    return ((successCount << 16) | failCount);
}

WeakProcessPtr ProcessMgr::AttachProcess(StrongProcessPtr process)
{
    _processList.push_front(process);
    return WeakProcessPtr(process);
}

void ProcessMgr::ClearAllProcesses()
{
    _processList.clear();
}

// Interrompe tutti i processi, subito o al prossimo giro
void ProcessMgr::AbortAllProcesses(bool immediate)
{
    ProcessList::iterator processIter = _processList.begin();
    while (processIter != _processList.end())
    {
        ProcessList::iterator currentIter = processIter;
        ++processIter;

        StrongProcessPtr currentProcess = (*currentIter);
        if (currentProcess->IsAlive())
        {
            currentProcess->SetState(Process::ABORTED);
            if (immediate)
            {
                currentProcess->VOnAbort();
                _processList.erase(currentIter);
            }
        }
    }
}
