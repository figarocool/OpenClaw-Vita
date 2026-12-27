#ifndef __POWERUP_PROCESS_H__
#define __POWERUP_PROCESS_H__

#include "../SharedDefines.h"
#include "Process.h"

// Potere che dura un certo tempo
class PowerupProcess : public Process
{
public:
    PowerupProcess(int32 msDuration);

    // Funzioni di Process
    virtual void VOnUpdate(uint32 msDiff) override;
    virtual void VOnSuccess() override;
    virtual void VOnAbort() override;

protected:
    int32 m_MsTimeLeft;
};

#endif