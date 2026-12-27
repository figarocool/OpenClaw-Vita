#ifndef __ENCOUNTER_UTIL_H__
#define __ENCOUNTER_UTIL_H__

#include "../../SharedDefines.h"
#include "../Actor.h"

class AnimationComponent;

// Funzioni comuni a trappole e boss: dove si trova Claw, se un colpo lo tocca,
// spostamento degli attori e scossa dello schermo.
// Le aree sono scritte come nel gioco originale: sinistra, alto, destra, basso rispetto al centro,
// con il nemico rivolto a sinistra.
namespace EncounterUtil
{
    StrongActorPtr GetClaw();
    bool IsClawAlive();
    Point GetClawPosition();
    SDL_Rect GetClawRect();

    SDL_Rect MakeArea(const Point& center, int left, int top, int right, int bottom, bool isMirrored = false);
    bool IsClawInArea(const SDL_Rect& area);

    // Toglie vita a Claw se tocca l'area. Vero se lo ha toccato
    // Riquadro dell'immagine attuale di un oggetto, relativo alla sua posizione
    bool GetImageArea(Actor* pActor, int& left, int& top, int& right, int& bottom);

    // Vero se la sua immagine si vede, anche in parte
    bool IsOnScreen(Actor* pActor);
    bool HitClaw(const SDL_Rect& area, int damage, int sourceActorId, DamageType damageType = DamageType_EnemyAura);

    // Suono che si sente meno da lontano
    void PlaySoundAt(const std::string& sound, const Point& position);

    void ShakeCamera(int durationMs);
    bool IsNearCamera(const Point& position, float scale = 1.5f);

    // Sposta l'attore e, se lo ha, il suo corpo fisico
    void MoveActor(Actor* pActor, const Point& position);
    void DestroyActor(uint32 actorId);

    // Fa ripartire l'animazione dall'inizio anche se era gia' in corso
    void PlayAnimation(AnimationComponent* pAnimationComponent, const std::string& name);

    // Altezza del terreno sotto un punto. Se non lo trova torna maxDistance piu' in basso
    double FindGroundY(const Point& from, double maxDistance);
}

#endif
