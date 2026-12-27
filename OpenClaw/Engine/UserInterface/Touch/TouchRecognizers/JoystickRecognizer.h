#ifndef __JOYSTICKRECOGNIZER_H__
#define __JOYSTICKRECOGNIZER_H__

#include <map>
#include "AbstractRecognizer.h"

// Usa il dito come una levetta
class JoystickRecognizer : public AbstractRecognizer {
public:
    JoystickRecognizer(int id, int zIndex,
                       float thresholdDistance, int thresholdTime) : AbstractRecognizer(id, zIndex),
                                                                     m_ThresholdDistance(thresholdDistance),
                                                                     m_ThresholdTime(thresholdTime) {};

    Touch_Event VGetEvent(SDL_FingerID finger) override;
    RecognizerState VGetState(SDL_FingerID finger) override;
    void VFingerDetached(SDL_FingerID finger) override;

    void VOnUpdate() override;

protected:
    RecognizerState VOnFingerDown(const SDL_TouchFingerEvent &evt) override;
    RecognizerState VOnFingerMotion(const SDL_TouchFingerEvent &evt) override;
    RecognizerState VOnFingerUp(const SDL_TouchFingerEvent &evt) override;

private:
    enum class EventState {
        MOVE_READY,
        MOVED,
        RESET_READY,
        RESETED
    };

    RecognizerState RecognizerStateByEventState(EventState eventState);

    // Dove il dito ha toccato e dove si trova adesso
    struct EventData {
        SDL_TouchFingerEvent firstEvent;
        SDL_TouchFingerEvent lastEvent;

        EventData() = default;
        EventData(const SDL_TouchFingerEvent &firstEvent,
                  const SDL_TouchFingerEvent &lastEvent) : firstEvent(firstEvent),
                                                           lastEvent(lastEvent) {}
    };

    std::map<SDL_FingerID, std::pair<EventData, EventState>> m_Events;

    // Prende le dita nuove e aspetta che si spostino di thresholdDistance entro thresholdMs
    std::map<SDL_FingerID, SDL_TouchFingerEvent> m_Candidates;
    float m_ThresholdDistance;
    int m_ThresholdTime;
};


#endif
