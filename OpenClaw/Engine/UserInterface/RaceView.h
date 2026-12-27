#ifndef RACE_VIEW_H_
#define RACE_VIEW_H_

#include <SDL2/SDL.h>

#include "../SharedDefines.h"

class Scene;

// Quello che si vede della gara durante il livello: avversari, classifica, messaggi e chiacchiere
namespace RaceView
{
    // Il livello e' stato appena creato
    void OnLevelCreated(Scene* pScene);

    void Update(uint32 msDiff);
    void Render(SDL_Renderer* pRenderer);
    // true se l'evento e' servito alla gara
    bool OnEvent(SDL_Event& evt);

    // Lascia la gara e torna al menu
    void Abort();
}

#endif
