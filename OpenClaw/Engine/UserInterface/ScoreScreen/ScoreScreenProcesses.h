#ifndef __SCORE_SCREEN_PROCESSES_H__
#define __SCORE_SCREEN_PROCESSES_H__

#include "ScoreScreenCommon.h"

//=================================================================================================
// Processi
//=================================================================================================

//=================================================================================================
// DelayedProcess
//
//    Aspetta un certo tempo (in millesimi) prima di far partire un altro processo
//=================================================================================================

class DelayedProcess : public Process
{
public:
    DelayedProcess(int delay);

    virtual void VOnUpdate(uint32 msDiff) override;

private:
    int m_Delay;
};

//=================================================================================================
// ImageSpawnProcess
//
//    Mette un'immagine ferma in un punto
//=================================================================================================

class ImageSpawnProcess : public Process
{
public:
    ImageSpawnProcess(const std::string& imagePath, const Point& position, const AnimationDef& aniDef);

    virtual void VOnUpdate(uint32 msDiff) override;

private:
    const std::string m_ImagePath;
    const Point m_Position;
    const AnimationDef m_AniDef;
};

//=================================================================================================
// PlaySoundProcess
//
//    Fa sentire un suono
//=================================================================================================

class PlaySoundProcess : public Process
{
public:
    PlaySoundProcess(const SoundInfo& sound);

    virtual void VOnUpdate(uint32 msDiff) override;

private:
    const SoundInfo m_Sound;
};

//=================================================================================================
// FireEventProcess
//
//   Manda un evento, subito o in coda
//=================================================================================================

class FireEventProcess : public Process
{
public:
    FireEventProcess(IEventDataPtr pEvent, bool isTriggered);

    virtual void VOnUpdate(uint32 msDiff) override;

private:
    IEventDataPtr m_pEvent;
    bool m_bIsTriggered;
};

//=================================================================================================
// SpawnScoreRowProcess
//
//   Crea una riga della schermata dei punti. I passi sono:
//
//            1) crea il tesoro della riga fuori dallo schermo (teschio, moneta, scettro...)
//            2) lo porta al suo posto
//            3) mette numeri (quanti presi, quanti ce n'erano, quanto valgono,
//               punti ottenuti) e simboli (=, X, OF)
//            4) dall'angolo in alto a sinistra fa arrivare uno a uno i tesori presi,
//               fino al posto del primo
//            5) aggiunge la scintilla e manda EventData_ScoreScreen_Finished_Loading_ScoreRow
//            6) aspetta che la riga vada tolta
//=================================================================================================

enum ScoreRowState
{
    ScoreRowState_None,
    ScoreRowState_SpawnInitialScoreItem,    // 1)
    ScoreRowState_MoveInitialScoreItem,     // 2)
    ScoreRowState_SpawnScoreRowImages,      // 3)
    ScoreRowState_SpawnCollectedItems,      // 4)
    ScoreRowState_FinalizeScoreRowLoading,  // 5)
    ScoreRowState_FinishedLoading           // 6)
};

enum ScoreRowActorType
{
    ScoreRowActorType_None,
    ScoreRowActorType_Numbers_ItemsPickedUp,
    ScoreRowActorType_Numbers_ScorePointsFromThisRow,
    ScoreRowActorType_MovingScoreItems
};

typedef std::map<ScoreRowActorType, ActorList> ScoreRowActorListMap;
// Conta una fila di tesori nella schermata del punteggio
class SpawnScoreRowProcess : public Process
{
public:
    SpawnScoreRowProcess(const ScoreRowDef& scoreRowDef);
    virtual ~SpawnScoreRowProcess();

    virtual void VOnInit() override;
    virtual void VOnUpdate(uint32 msDiff) override;

    void ForceSpawnImmediately();

private:
    Point CalculateUpdatedPosition(uint32 msDiff, const Point& speed, const Point& currentPosition);
    Point CalculateSpawnedScoreItemSpeed();
    int CalculateScoreItemSpawnInterval();
    void UpdateSpawnedScoreItemPositions(uint32 msDiff, const Point& speed);
    void AddNumberImageActors(int numberToDisplay, int futureMaximumNumber, Point position, ScoreRowActorType numberType);
    void AddScore(int addedScore);
    void SetScore(int newScore);
    void IncrementCollectedSpawnedScoreItems();
    void SetCollectedSpawnedScoreItems(int newCount);

    ScoreRowDef m_ScoreRowDef;

    ScoreRowState m_State;

    // Tutti gli attori di questa riga
    ActorList m_ChildrenActorList;

    // Attori divisi per gruppo, per ritrovarli dopo:
    // tesori arrivati, punti da aggiornare e cosi' via.
    ScoreRowActorListMap m_ActorCategoryToActorListMap;

    // Il primo tesoro
    Actor* m_pInitialScoreItemActor;

    // Velocita' in orizzontale dei tesori, in punti al secondo (quella in verticale si calcola)
    double m_ScoreItemDefaultSpeed;

    // Da quanto tempo e' uscito l'ultimo tesoro
    int m_TimeSinceLastSpawnedItem;
    // Quanti tesori sono usciti finora (qualcuno puo' non essere ancora arrivato)
    int m_CountOfSpawnedScoreItems;
    // Quanti tesori sono ARRIVATI finora
    int m_CountOfCollectedSpawnedScoreItems;
    // Punti della riga finora: tesori usciti per quanto valgono
    int m_CurrentScore;
};


#endif