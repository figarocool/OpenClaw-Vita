#include "../Util/SpeedLog.h"
#include "EventMgrImpl.h"

#include "../SharedDefines.h"


//---------------------------------------------------------------------------------------------------------------------
// EventMgr::EventMgr
//---------------------------------------------------------------------------------------------------------------------
EventMgr::EventMgr(const char* pName, bool setAsGlobal)
    : IEventMgr(pName, setAsGlobal)
{
    m_ActiveQueue = 0;
    m_bIsUpdating = false;
}

//---------------------------------------------------------------------------------------------------------------------
// EventMgr::~EventMgr
//---------------------------------------------------------------------------------------------------------------------
EventMgr::~EventMgr()
{
}

//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VAddListener
//---------------------------------------------------------------------------------------------------------------------
bool EventMgr::VAddListener(const EventListenerDelegate& eventDelegate, const EventType& type)
{
    //LOG_TAG("Events", "Attempting to add delegate function for event type: " + ToStr(type, 16));

    EventListenerList& eventListenerList = m_EventListeners[type];  // lo trova, o lo crea
    for (auto it = eventListenerList.begin(); it != eventListenerList.end(); ++it)
    {
        if (eventDelegate == (*it))
        {
            LOG_WARNING("Attempting to double-register a delegate");
            return false;
        }
    }

    eventListenerList.push_back(eventDelegate);
    //LOG_TAG("Events", "Successfully added delegate for event type: " + ToStr(type, 16));

    return true;
}

//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VRemoveListener
//---------------------------------------------------------------------------------------------------------------------
bool EventMgr::VRemoveListener(const EventListenerDelegate& eventDelegate, const EventType& type)
{
    //LOG_TAG("Events", "Attempting to remove delegate function from event type: " + ToStr(type, 16));
    bool success = false;

    auto findIt = m_EventListeners.find(type);
    if (findIt != m_EventListeners.end())
    {
        EventListenerList& listeners = findIt->second;
        for (auto it = listeners.begin(); it != listeners.end(); ++it)
        {
            if (eventDelegate == (*it))
            {
                listeners.erase(it);
                //LOG_TAG("Events", "Successfully removed delegate function from event type: " + ToStr(type, 16));
                success = true;
                break;  // basta cosi': la stessa funzione non puo' essere registrata due volte per lo stesso evento
            }
        }
    }

    return success;
}


//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VTrigger
//---------------------------------------------------------------------------------------------------------------------
bool EventMgr::VTriggerEvent(const IEventDataPtr& pEvent) const
{
    //LOG_TAG("Events", "Attempting to trigger event " + std::string(pEvent->GetName()));
    bool processed = false;

    auto findIt = m_EventListeners.find(pEvent->VGetEventType());
    if (findIt != m_EventListeners.end())
    {
        const EventListenerList& eventListenerList = findIt->second;
        for (EventListenerList::const_iterator it = eventListenerList.begin(); it != eventListenerList.end(); ++it)
        {
            EventListenerDelegate listener = (*it);
            //LOG_TAG("Events", "Sending Event " + std::string(pEvent->GetName()) + " to delegate.");
            SpeedLog::SlowTimer timer(pEvent->GetName());
            listener(pEvent);  // chiama la funzione
            processed = true;
        }
    }

    return processed;
}


//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VQueueEvent
//---------------------------------------------------------------------------------------------------------------------
bool EventMgr::VQueueEvent(const IEventDataPtr& pEvent)
{
    assert(m_ActiveQueue >= 0);
    assert(m_ActiveQueue < EVENTMANAGER_NUM_QUEUES);

    // controlla che l'evento sia valido
    if (!pEvent)
    {
        LOG_ERROR("Invalid event in VQueueEvent()");
        return false;
    }

    //LOG_TAG("Events", "Attempting to queue event: " + std::string(pEvent->GetName()));

    auto findIt = m_EventListeners.find(pEvent->VGetEventType());
    if (findIt != m_EventListeners.end())
    {
        m_Queues[m_ActiveQueue].push_back(pEvent);
        //LOG_TAG("Events", "Successfully queued event: " + std::string(pEvent->GetName()));
        return true;
    }
    else
    {
        //LOG_TAG("Events", "Skipping event since there are no delegates registered to receive it: " + std::string(pEvent->GetName()));
        return false;
    }
}


//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VThreadSafeQueueEvent
//---------------------------------------------------------------------------------------------------------------------
bool EventMgr::VThreadSafeQueueEvent(const IEventDataPtr& pEvent)
{
    //m_RealtimeEventQueue.push(pEvent);
    return true;
}


//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VAbortEvent
//---------------------------------------------------------------------------------------------------------------------
bool EventMgr::VAbortEvent(const EventType& inType, bool allOfType)
{
    assert(m_ActiveQueue >= 0);
    assert(m_ActiveQueue < EVENTMANAGER_NUM_QUEUES);

    bool success = false;
    EventListenerMap::iterator findIt = m_EventListeners.find(inType);

    if (findIt != m_EventListeners.end())
    {
        EventQueue& eventQueue = m_Queues[m_ActiveQueue];
        auto it = eventQueue.begin();
        while (it != eventQueue.end())
        {
            // Togliere un elemento rovina l'iteratore: lo si porta prima sul prossimo
            // e nel ciclo si lavora con thisIt.
            auto thisIt = it;
            ++it;

            if ((*thisIt)->VGetEventType() == inType)
            {
                eventQueue.erase(thisIt);
                success = true;
                if (!allOfType)
                    break;
            }
        }
    }

    return success;
}

//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VAbortAllEvents
//---------------------------------------------------------------------------------------------------------------------
void EventMgr::VAbortAllEvents()
{
    assert(m_ActiveQueue >= 0);
    assert(m_ActiveQueue < EVENTMANAGER_NUM_QUEUES);

    for (EventQueue& queue : m_Queues)
    {
        queue.clear();
    }
}

//---------------------------------------------------------------------------------------------------------------------
// EventMgr::VTick
//---------------------------------------------------------------------------------------------------------------------
bool EventMgr::VUpdate(unsigned long maxMillis)
{
    assert(!m_bIsUpdating && "Attempted to nest updating events - EventMgr::VUpdate inside EventMgr::VUpdate");

    m_bIsUpdating = true;
    unsigned long currMs = SDL_GetTicks();
    unsigned long maxMs = ((maxMillis == IEventMgr::kINFINITE) ? (IEventMgr::kINFINITE) : (currMs + maxMillis));

    // Eventi arrivati da altri thread
    /*IEventDataPtr pRealtimeEvent;
    while (m_RealtimeEventQueue.try_pop(pRealtimeEvent))
    {
        VQueueEvent(pRealtimeEvent);

        currMs = GetTickCount();
        if (maxMillis != IEventManager::kINFINITE)
        {
            if (currMs >= maxMs)
            {
                GCC_ERROR("A realtime process is spamming the event manager!");
            }
        }
    }*/

    // scambia le due code e svuota quella nuova
    int queueToProcess = m_ActiveQueue;
    m_ActiveQueue = (m_ActiveQueue + 1) % EVENTMANAGER_NUM_QUEUES;
    m_Queues[m_ActiveQueue].clear();

    //LOG_TAG("EventLoop", "Processing Event Queue " + ToStr(queueToProcess) + "; " + ToStr((unsigned long)m_Queues[queueToProcess].size()) + " events to process");

    // Elabora la coda
    while (!m_Queues[queueToProcess].empty())
    {
        // prende il primo della coda
        IEventDataPtr pEvent = m_Queues[queueToProcess].front();
        m_Queues[queueToProcess].pop_front();
        //LOG_TAG("EventLoop", "\t\tProcessing Event " + std::string(pEvent->GetName()));

        const EventType& eventType = pEvent->VGetEventType();

        // cerca le funzioni registrate per questo evento
        auto findIt = m_EventListeners.find(eventType);
        if (findIt != m_EventListeners.end())
        {
            const EventListenerList& eventListeners = findIt->second;
            //LOG_TAG("EventLoop", "\t\tFound " + ToStr((unsigned long)eventListeners.size()) + " delegates");

            // le chiama una per una
            for (auto it = eventListeners.begin(); it != eventListeners.end(); ++it)
            {
                EventListenerDelegate listener = (*it);
                //LOG_TAG("EventLoop", "\t\tSending event " + std::string(pEvent->GetName()) + " to delegate");
                SpeedLog::SlowTimer timer(pEvent->GetName());
                listener(pEvent);
            }
        }

        // guarda se il tempo e' finito
        currMs = SDL_GetTicks();
        if (maxMillis != IEventMgr::kINFINITE && currMs >= maxMs)
        {
            LOG_TAG("EventLoop", "Aborting event processing; time ran out");
            break;
        }
    }

    // Quelli rimasti passano nella coda nuova.
    // Si va dall'ultimo al primo mettendoli in testa, cosi' l'ordine resta giusto
    bool queueFlushed = (m_Queues[queueToProcess].empty());
    if (!queueFlushed)
    {
        while (!m_Queues[queueToProcess].empty())
        {
            IEventDataPtr pEvent = m_Queues[queueToProcess].back();
            m_Queues[queueToProcess].pop_back();
            m_Queues[m_ActiveQueue].push_front(pEvent);
        }
    }

    m_bIsUpdating = false;

    return queueFlushed;
}

