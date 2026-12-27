#ifndef __EVENTMGR_H__
#define __EVENTMGR_H__

#include <memory>
#include <sstream>
#include <string>

#include <FastDelegate/FastDelegate.h>

#include "../Interfaces.h"

using fastdelegate::MakeDelegate;

//---------------------------------------------------------------------------------------------------------------------
// Dichiarazioni e nomi abbreviati
//---------------------------------------------------------------------------------------------------------------------
class IEventData;

typedef unsigned long EventType;
typedef std::shared_ptr<IEventData> IEventDataPtr;
typedef fastdelegate::FastDelegate1<IEventDataPtr> EventListenerDelegate;

//---------------------------------------------------------------------------------------------------------------------
// Macro per registrare gli eventi
//---------------------------------------------------------------------------------------------------------------------
extern GenericObjectFactory<IEventData, EventType> g_EventFactory;
#define REGISTER_EVENT(eventClass) g_EventFactory.Register<eventClass>(eventClass::sk_EventType)
#define CREATE_EVENT(eventType) g_EventFactory.Create(eventType)


//---------------------------------------------------------------------------------------------------------------------
// IEventData
// Base di tutti gli eventi. Basta da sola per quelli che non portano dati;
// chi ne porta deve avere una sua classe.
//---------------------------------------------------------------------------------------------------------------------
class IEventData
{
public:
    virtual ~IEventData(void) {}
    virtual const EventType& VGetEventType(void) const = 0;
    virtual float GetTimeStamp(void) const = 0;
    virtual void VSerialize(std::ostringstream& out) const = 0;
    virtual void VDeserialize(std::istringstream& in) = 0;
    virtual IEventDataPtr VCopy(void) const = 0;
    virtual const char* GetName(void) const = 0;

    //GCC_MEMORY_WATCHER_DECLARATION();
};


//---------------------------------------------------------------------------------------------------------------------
// BaseEventData
//---------------------------------------------------------------------------------------------------------------------
class BaseEventData : public IEventData
{
public:
    explicit BaseEventData(const float timeStamp = 0.0f) : m_TimeStamp(timeStamp) { }

    // Tipo dell'evento
    virtual const EventType& VGetEventType(void) const = 0;

    float GetTimeStamp(void) const { return m_TimeStamp; }

    // Scrittura e lettura per la rete
    virtual void VSerialize(std::ostringstream &out) const    { }
    virtual void VDeserialize(std::istringstream& in) { }

private:
    const float m_TimeStamp;
};


//---------------------------------------------------------------------------------------------------------------------
// IEventManager
//
// Tiene l'elenco degli eventi e di chi li ascolta.
//
// Uno stesso ascoltatore puo' seguire piu' eventi, e uno stesso evento puo' avere piu' ascoltatori.
//
// Usa puntatori intelligenti: niente viene distrutto finche' e' nell'elenco, e il resto del
// programma non deve tenerne un secondo.
//
// Distruggendo il gestore si libera tutto, se nessun altro lo sta ancora usando.
//---------------------------------------------------------------------------------------------------------------------
class IEventMgr
{
public:

    enum eConstants { kINFINITE = 0xffffffff };

    explicit IEventMgr(const char* pName, bool setAsGlobal);
    virtual ~IEventMgr(void);

    // Registra una funzione da chiamare quando arriva quell'evento. Vero se e' riuscita.
    virtual bool VAddListener(const EventListenerDelegate& eventDelegate, const EventType& type) = 0;

    // Toglie la coppia funzione ed evento. Falso se non c'era.
    virtual bool VRemoveListener(const EventListenerDelegate& eventDelegate, const EventType& type) = 0;

    // Manda l'evento SUBITO: salta la coda e chiama tutte le funzioni registrate.
    virtual bool VTriggerEvent(const IEventDataPtr& pEvent) const = 0;

    // Mette l'evento in coda: le funzioni saranno chiamate al prossimo aggiornamento,
    // se c'e' abbastanza tempo.
    virtual bool VQueueEvent(const IEventDataPtr& pEvent) = 0;
    virtual bool VThreadSafeQueueEvent(const IEventDataPtr& pEvent) = 0;

    // Toglie dalla coda il prossimo evento di quel tipo. Si puo' fare fino a quando non viene
    // elaborato, anche mentre si elaborano gli altri.
    //
    // Se allOfType e' vero toglie tutti quelli dello stesso tipo.
    //
    // Vero se l'evento c'era ed e' stato tolto
    virtual bool VAbortEvent(const EventType& type, bool allOfType = false) = 0;

    // Toglie tutti gli eventi in coda
    virtual void VAbortAllEvents() = 0;

    // Vero se in questo momento sta elaborando eventi
    virtual bool VIsUpdating() = 0;

    // Elabora gli eventi in coda, volendo con un tempo massimo per non tenere fermo il gioco.
    // Con un tempo massimo, pero', qualche evento puo' restare per la volta dopo.
    //
    // Vero se li ha elaborati tutti, falso altrimenti (per esempio se il tempo e' finito)
    virtual bool VUpdate(unsigned long maxMillis = kINFINITE) = 0;

    // Il gestore degli eventi principale, quello usato quasi dappertutto. Se ne possono creare
    // altri con setAsGlobal falso: quello principale deve essere uno solo.
    static IEventMgr* Get(void);

};

#endif
