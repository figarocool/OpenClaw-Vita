#include <cassert>
#include "TapRecognizer.h"

// Il tocco da mandare al gioco
Touch_Event TapRecognizer::VGetEvent(SDL_FingerID finger) {
    auto it = m_Events.find(finger);
    assert (it != m_Events.end());
    it->second.second = EventState::UP;
    return Touch_Event{GetId(), TAP, it->second.first};
}

// A che punto e' il gesto di quel dito
RecognizerState TapRecognizer::VGetState(SDL_FingerID finger) {
    auto it = m_Events.find(finger);
    if (it != m_Events.end()) {
        return RecognizerStateByEventState(it->second.second);
    }
    return RecognizerState::Failed;
}

void TapRecognizer::VFingerDetached(SDL_FingerID finger) {
    m_Events.erase(finger);
}

RecognizerState TapRecognizer::VOnFingerDown(const SDL_TouchFingerEvent &evt) {
    m_Events[evt.fingerId] = std::make_pair(Touch_TapEvent{evt}, EventState::DOWN);
    return RecognizerStateByEventState(EventState::DOWN);
}

// Il dito si muove, ma puo' essere ancora un tocco
RecognizerState TapRecognizer::VOnFingerMotion(const SDL_TouchFingerEvent &evt) {
    auto it = m_Events.find(evt.fingerId);
    if (it != m_Events.end()) {
        return RecognizerStateByEventState(it->second.second);
    }
    return RecognizerState::Failed;
}

// Il dito si alza: e' un tocco
RecognizerState TapRecognizer::VOnFingerUp(const SDL_TouchFingerEvent &evt) {
    auto it = m_Events.find(evt.fingerId);
    if (it != m_Events.end()) {
        it->second.second = EventState::UP_READY;
        return RecognizerStateByEventState(EventState::UP_READY);
    }
    return RecognizerState::Failed;
}

// Dallo stato del tocco a quello di un gesto qualsiasi
RecognizerState TapRecognizer::RecognizerStateByEventState(TapRecognizer::EventState eventState) {
    switch (eventState) {
        case EventState::DOWN:
            return RecognizerState::Recognizing;
        case EventState::UP_READY:
            return RecognizerState::EventReady;
        case EventState::UP:
            return RecognizerState::Done;
        default:
            assert (false && "Unknown state !");
            return RecognizerState::Failed;
    }
}
