#ifndef ENGINE_PROCESS_H_
#define ENGINE_PROCESS_H_

#include <assert.h>
#include <stdint.h>
#include <memory>

class Process;
typedef std::shared_ptr<Process> StrongProcessPtr;
typedef std::weak_ptr<Process> WeakProcessPtr;

// Un lavoro che dura nel tempo. Quando finisce puo' farne partire un altro
class Process
{
public:
    enum State
    {
        // Processi ne' vivi ne' morti
        UNITIALIZED = 0, // Creato ma non partito
        REMOVED,         // Tolto dall'elenco ma non distrutto

        // Processi vivi
        RUNNING,         // Pronto e in corso
        PAUSED,          // Pronto ma in pausa

        // Processi morti
        SUCCEEDED,       // Finito bene
        FAILED,          // Finito male
        ABORTED          // Interrotto, forse prima di partire
    };

    Process();
    virtual ~Process();

    inline void Succeed();
    inline void Fail();

    inline void Pause();
    inline void UnPause();

    State GetState() const { return _state; }
    void SetState(State newState) { _state = newState; }

    bool IsAlive() const { return _state == RUNNING || _state == PAUSED; }
    bool IsDead() const { return _state == SUCCEEDED || _state == FAILED || _state == ABORTED; }
    bool IsRemoved() const { return _state == REMOVED; }
    bool IsPaused() const { return _state == PAUSED; }

    // Processi che partono dopo questo
    inline void AttachChild(StrongProcessPtr pChild);
    StrongProcessPtr RemoveChild();
    StrongProcessPtr PeekChild() { return _pChild; }

    // Funzioni pubbliche
    virtual void VOnInit() { _state = RUNNING; }
    virtual void VOnUpdate(uint32_t msDiff) = 0;
    virtual void VOnSuccess() { }
    virtual void VOnFail() { }
    virtual void VOnAbort() { }

private:
    State _state;
    StrongProcessPtr _pChild;
};

//-----------------------------------------------------------------------------
// Funzioni brevi
//-----------------------------------------------------------------------------

inline void Process::Succeed()
{
    assert(_state == RUNNING || _state == PAUSED);
    _state = SUCCEEDED;
}

inline void Process::Fail()
{
    assert(_state == RUNNING || _state == PAUSED);
    _state = FAILED;
}

// Mette in pausa il processo
inline void Process::Pause()
{
    if (_state == RUNNING)
    {
        _state = PAUSED;
    }
}

// Riprende il processo
inline void Process::UnPause()
{
    if (_state == PAUSED)
    {
        _state = RUNNING;
    }
}

// Mette il processo in fondo alla catena
inline void Process::AttachChild(StrongProcessPtr pChild)
{
    if (_pChild)
    {
        _pChild->AttachChild(pChild);
    }
    else
    {
        _pChild = pChild;
    }
}

#endif // ENGINE_PROCESS_H_