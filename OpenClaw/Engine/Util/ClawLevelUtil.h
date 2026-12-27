#ifndef __CLAW_LEVEL_UTIL_H__
#define __CLAW_LEVEL_UTIL_H__

#include "../SharedDefines.h"

// Qui sta tutto quello che va scritto nel codice quando si aggiunge
// un livello, invece di averlo sparso in dieci file
// (a parte i componenti nuovi)
class LevelData;
namespace ClawLevelUtil
{
    // Dal nome dell'attore e dal livello al suo modello
    ActorPrototype ActorLogicToActorPrototype(int levelNumber, const std::string& logic);

    // Dal salvataggio e dal livello al punto in cui rinasce Claw
    Point GetClawSpawnLocation(int checkpointNumber, int levelNumber);

    // Dati usati quando si entra direttamente in un livello
    shared_ptr<LevelData> GetDebugLoadLevelData();

    // In alcuni livelli la morte ha un effetto (schizzi d'acqua, di catrame e cosi' via)
    // - nullptr se quel livello non ne ha (per esempio con gli spuntoni)
    StrongActorPtr CreateSpecialDeathEffect(const Point& location, int levelNumber);

    // In cima alle scale c'e' un pezzetto di pavimento, cosi' Claw ci puo' stare sopra
    // - Falso se in quel livello quella casella NON e' la cima di una scala
    // - Vero se lo e', e allora riempie @fixtureOffset
    bool TryGetTopLadderInfo(int levelNumber, int tileId, Point& fixtureOffset);
}

#endif