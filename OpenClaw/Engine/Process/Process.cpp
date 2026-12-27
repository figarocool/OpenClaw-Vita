#include "Process.h"

Process::Process()
{
    _state = UNITIALIZED;
}

// Se sparisce, quello che doveva partire dopo non parte piu'
Process::~Process()
{
    if (_pChild)
    {
        _pChild->VOnAbort();
    }
}

// Toglie il processo che doveva partire dopo questo e lo restituisce
StrongProcessPtr Process::RemoveChild()
{
    if (_pChild)
    {
        StrongProcessPtr pChild = _pChild;
        _pChild.reset();

        return pChild;
    }

    return NULL;
}