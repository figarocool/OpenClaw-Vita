#ifndef __ABSTRACTRECOGNIZER_H__
#define __ABSTRACTRECOGNIZER_H__

#include "../TouchEvents.h"

enum class RecognizerState {
    DoNothing,   // Non segue questo dito: non chiamare piu' VOnFinger* e VGetState per lui
    Recognizing, // Segue questo dito e aspetta altri movimenti; intanto si chiamano anche gli altri riconoscitori

    EventReady, // L'evento e' pronto: si puo' chiamare VGetEvent() se nessuno ha uno zIndex piu' alto
    Hold, // Ha mandato tutti gli eventi e aspetta altri movimenti. Gli altri si staccano

    Failed, // Non segue piu' questo dito: non chiamare piu' VOnFinger* e VGetState per lui
    Done // L'evento e' finito: stacca questo dito
};

// Un riquadro dello schermo
struct Rect {
    float x, y, w, h;

    Rect() = default;
    Rect(float x, float y, float w, float h) : x(x), y(y), w(w), h(h) {}
};

// Riconosce un tipo di gesto in una parte dello schermo
class AbstractRecognizer {
private:
    const int id;
    bool enabled;
    const int zIndex;

protected:
    Rect frame;

    // Queste funzioni raccolgono i dati dei tocchi e cambiano la risposta di VGetState
    virtual RecognizerState VOnFingerDown(const SDL_TouchFingerEvent &evt) = 0;
    virtual RecognizerState VOnFingerMotion(const SDL_TouchFingerEvent &evt) = 0;
    virtual RecognizerState VOnFingerUp(const SDL_TouchFingerEvent &evt) = 0;

    bool isTouchWithinFrame(float x, float y);

public:

    AbstractRecognizer(int id, int zIndex);

    int GetId() const {
        return id;
    }

    bool IsEnabled() const {
        return enabled;
    }

    void SetEnabled(bool enabled) {
        this->enabled = enabled;
    }

    void SetFrame(const Rect &rect) {
        frame = rect;
    }

    // Da chiamare prima di VGetState
    virtual void VOnUpdate() {}

    // Da chiamare solo se VGetState risponde EventReady.
    // Gli eventi vanno tenuti fino a VGetEvent o VFingerDetached.
    virtual Touch_Event VGetEvent(SDL_FingerID finger) = 0;

    virtual RecognizerState VGetState(SDL_FingerID finger) = 0;

    // Dimentica questo dito e tutti i suoi dati.
    virtual void VFingerDetached(SDL_FingerID finger) = 0;

    RecognizerState OnFingerDown(const SDL_TouchFingerEvent &evt);
    RecognizerState OnFingerMotion(const SDL_TouchFingerEvent &evt);
    RecognizerState OnFingerUp(const SDL_TouchFingerEvent &evt);

    bool operator<(const AbstractRecognizer &b) const {
        return this->zIndex < b.zIndex;
    }

};

#endif
