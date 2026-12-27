#include "ScoreScreenProcesses.h"
#include "../../Actor/ActorTemplates.h"
#include "../../Actor/Actor.h"
#include "../../Actor/Components/PositionComponent.h"
#include "../../Actor/Components/RenderComponent.h"

//=================================================================================================
// DelayedProcess
//=================================================================================================

DelayedProcess::DelayedProcess(int delay)
    :
    m_Delay(delay),
    Process()
{

}

// Aspetta il tempo dato, poi finisce
void DelayedProcess::VOnUpdate(uint32 msDiff)
{
    m_Delay -= msDiff;
    if (m_Delay <= 0)
    {
        Succeed();
    }
}


//=================================================================================================
// ImageSpawnProcess
//=================================================================================================

ImageSpawnProcess::ImageSpawnProcess(const std::string& imagePath, const Point& position, const AnimationDef& aniDef)
    :
    m_ImagePath(imagePath),
    m_Position(position),
    m_AniDef(aniDef),
    Process()
{

}

void ImageSpawnProcess::VOnUpdate(uint32 msDiff)
{
    SpawnImageActor(m_ImagePath, m_Position, m_AniDef);
    Succeed();
}

//=================================================================================================
// PlaySoundProcess
//=================================================================================================

PlaySoundProcess::PlaySoundProcess(const SoundInfo& sound)
    :
    m_Sound(sound),
    Process()
{
}

void PlaySoundProcess::VOnUpdate(uint32 msDiff)
{
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(m_Sound)));
    Succeed();
}

//=================================================================================================
// FireEventProcess
//=================================================================================================

FireEventProcess::FireEventProcess(IEventDataPtr pEvent, bool isTriggered)
    :
    m_pEvent(pEvent),
    m_bIsTriggered(isTriggered),
    Process()
{
}

void FireEventProcess::VOnUpdate(uint32 msDiff)
{
    IEventMgr::Get()->VTriggerEvent(m_pEvent);
    Succeed();
}

//=================================================================================================
// SpawnScoreRowProcess
//=================================================================================================

SpawnScoreRowProcess::SpawnScoreRowProcess(const ScoreRowDef& scoreRowDef)
        :
        m_ScoreRowDef(scoreRowDef),
        m_State(ScoreRowState_None),
        m_TimeSinceLastSpawnedItem(0),
        m_CountOfSpawnedScoreItems(0),
        m_CountOfCollectedSpawnedScoreItems(0),
        m_CurrentScore(0),
        Process()
{
    // Prepara gli elenchi di attori divisi per gruppo
    m_ActorCategoryToActorListMap[ScoreRowActorType_Numbers_ItemsPickedUp] = {};
    m_ActorCategoryToActorListMap[ScoreRowActorType_Numbers_ScorePointsFromThisRow] = {};
    m_ActorCategoryToActorListMap[ScoreRowActorType_MovingScoreItems] = {};

    m_ScoreItemDefaultSpeed = 300.0;
}

// Toglie dallo schermo la fila di tesori
SpawnScoreRowProcess::~SpawnScoreRowProcess()
{
    for (Actor* pActor : m_ChildrenActorList)
    {
        assert(pActor != NULL);

        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Destroy_Actor(pActor->GetGUID())));
    }

    for (Actor* pActor : m_ActorCategoryToActorListMap[ScoreRowActorType_MovingScoreItems])
    {
        assert(pActor != NULL);

        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
            new EventData_Destroy_Actor(pActor->GetGUID())));
    }
}

//-----------------------------------------------------------------------------
// VOnInit()
//-----------------------------------------------------------------------------
void SpawnScoreRowProcess::VOnInit()
{
    Process::VOnInit();

    if (m_State == ScoreRowState_None)
    {
        m_State = ScoreRowState_SpawnInitialScoreItem;
    }
}

//-----------------------------------------------------------------------------
// VOnUpdate() - Segue i passi descritti nel file .h
//-----------------------------------------------------------------------------
void SpawnScoreRowProcess::VOnUpdate(uint32 msDiff)
{
    assert(m_State != ScoreRowState_None);

    if (m_State == ScoreRowState_SpawnInitialScoreItem)
    {
        //=========================================================================
        // PASSO 1 - Crea il primo tesoro
        //=========================================================================

        // Stessa altezza della riga, ma ancora nascosto a sinistra dello schermo
        Point initialPosition(-50, m_ScoreRowDef.rowStartPosition.y);

        StrongActorPtr pInitialScoreItemActor = SpawnImageActor(
            m_ScoreRowDef.scoreItemImagePath,
            initialPosition,
            m_ScoreRowDef.scoreItemAnimationDef);

        m_pInitialScoreItemActor = pInitialScoreItemActor.get();

        m_ChildrenActorList.push_back(pInitialScoreItemActor.get());

        // Cambia stato
        m_State = ScoreRowState_MoveInitialScoreItem;
    }
    else if (m_State == ScoreRowState_MoveInitialScoreItem)
    {
        //=========================================================================
        // PASSO 2 - Porta il primo tesoro al suo posto
        //=========================================================================

        // Per ora c'e' solo il tesoro
        assert(m_ChildrenActorList.size() == 1);
        assert(m_pInitialScoreItemActor != NULL);

        // Lo sposta
        Point scoreItemSpeed(m_ScoreItemDefaultSpeed, 0);

        Point updatedPos = CalculateUpdatedPosition(
            msDiff,
            scoreItemSpeed,
            m_pInitialScoreItemActor->GetPositionComponent()->GetPosition());

        // Guarda se e' arrivato
        if (updatedPos.x > m_ScoreRowDef.rowStartPosition.x)
        {
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(
                m_pInitialScoreItemActor->GetGUID(), 
                m_ScoreRowDef.rowStartPosition)));

            // Cambia stato
            m_State = ScoreRowState_SpawnScoreRowImages;
            return;
        }
        else
        {
            // Se non e' arrivato, lo sposta
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(
                m_pInitialScoreItemActor->GetGUID(),
                updatedPos)));
        }
    }
    else if (m_State == ScoreRowState_SpawnScoreRowImages)
    {
        //=========================================================================
        // PASSO 3 - Mette tutto il resto della riga: numeri e simboli
        //=========================================================================

        SoundInfo sound(m_ScoreRowDef.scoreItemPickupSound);
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(sound)));

        // TODO: vanno bene questi numeri scritti qui?
        // Sono quelli della schermata del gioco...

        // Si potrebbe leggere da un file, ma non serve:
        // e' uguale in tutti i livelli

        //
        // NUMERI: quanti ne sono stati presi
        //
        {
            Point totalCollectedItemsRowOffset(40, 0);

            AddNumberImageActors(
                0,
                m_ScoreRowDef.countOfPickedUpScoreItems,
                m_ScoreRowDef.rowStartPosition + totalCollectedItemsRowOffset,
                ScoreRowActorType_Numbers_ItemsPickedUp);
        }

        //
        // SIMBOLO: "OF"
        //
        {
            Point ofSymbolRowOffset(110, 4);
            std::string symbolImagePath = "/STATES/BOOTY/IMAGES/SYMBOLS/OF1.PID";

            StrongActorPtr pOfSymbolImageActor = SpawnImageActor(
                symbolImagePath,
                m_ScoreRowDef.rowStartPosition + ofSymbolRowOffset);

            m_ChildrenActorList.push_back(pOfSymbolImageActor.get());
        }

        //
        // NUMERI: quanti ce n'erano nel livello
        //
        {
            Point totalMapItemsRowOffset(150, 0);

            AddNumberImageActors(
                m_ScoreRowDef.countOfMapScoreItems,
                m_ScoreRowDef.countOfMapScoreItems,
                m_ScoreRowDef.rowStartPosition + totalMapItemsRowOffset,
                ScoreRowActorType_None);
        }

        //
        // SIMBOLO: "X"
        //
        {
            Point xSymbolRowOffset(215, 4);
            std::string symbolImagePath = "/STATES/BOOTY/IMAGES/SYMBOLS/TIMES2.PID";

            StrongActorPtr pXSymbolImageActor = SpawnImageActor(
                symbolImagePath,
                m_ScoreRowDef.rowStartPosition + xSymbolRowOffset);

            m_ChildrenActorList.push_back(pXSymbolImageActor.get());
        }

        //
        // NUMBERS: Score per score item number
        //
        {
            Point scorePerScoreNumberItemOffset(233, 0);

            AddNumberImageActors(
                m_ScoreRowDef.scoreItemPointsWorth,
                m_ScoreRowDef.scoreItemPointsWorth,
                m_ScoreRowDef.rowStartPosition + scorePerScoreNumberItemOffset,
                ScoreRowActorType_None);
        }

        //
        // SIMBOLO: "="
        //
        {
            Point equalsSymbolRowOffset(299, 0);
            std::string symbolImagePath = "/STATES/BOOTY/IMAGES/SYMBOLS/EQUALS3.PID";

            StrongActorPtr pEqualsSymbolImageActor = SpawnImageActor(
                symbolImagePath,
                m_ScoreRowDef.rowStartPosition + equalsSymbolRowOffset);

            m_ChildrenActorList.push_back(pEqualsSymbolImageActor.get());
        }

        //
        // NUMERI: punti in tutto
        //
        {
            Point totalScoreNumberRowOffset(321, 0);

            AddNumberImageActors(
                0,
                m_ScoreRowDef.countOfPickedUpScoreItems * m_ScoreRowDef.scoreItemPointsWorth,
                m_ScoreRowDef.rowStartPosition + totalScoreNumberRowOffset,
                ScoreRowActorType_Numbers_ScorePointsFromThisRow);
        }

        // Cambia stato
        m_State = ScoreRowState_SpawnCollectedItems;
    }
    else if (m_State == ScoreRowState_SpawnCollectedItems)
    {
        //=========================================================================
        // PASSO 4 - Fa arrivare uno a uno i tesori presi
        //=========================================================================

        // Guarda se sono gia' usciti tutti
        if (m_CountOfSpawnedScoreItems == m_ScoreRowDef.countOfPickedUpScoreItems &&
            m_ActorCategoryToActorListMap[ScoreRowActorType_MovingScoreItems].empty())
        {
            // CAMBIO DI STATO
            m_State = ScoreRowState_FinalizeScoreRowLoading;
            return;
        }

        Point spawnedScoreItemSpeed = CalculateSpawnedScoreItemSpeed();
        int spawnInterval = CalculateScoreItemSpawnInterval();

        UpdateSpawnedScoreItemPositions(msDiff, spawnedScoreItemSpeed);

        // Guarda se puo' uscirne un altro
        m_TimeSinceLastSpawnedItem += msDiff;
        if ((m_CountOfSpawnedScoreItems < m_ScoreRowDef.countOfPickedUpScoreItems) &&
            (m_TimeSinceLastSpawnedItem > spawnInterval))
        {
            std::string spawnedImagePath = m_ScoreRowDef.scoreItemImagePath;
            // Guarda se ci sono piu' immagini tra cui scegliere
            if (m_ScoreRowDef.alternativeImagesList.size() > 0)
            {
                spawnedImagePath = Util::GetRandomValueFromVector(m_ScoreRowDef.alternativeImagesList);
            }

            StrongActorPtr pSpawnedItemActor = SpawnImageActor(
                spawnedImagePath,
                m_ScoreRowDef.collectedScoreItemSpawnPosition);

            m_ActorCategoryToActorListMap[ScoreRowActorType_MovingScoreItems].push_back(pSpawnedItemActor.get());
            m_CountOfSpawnedScoreItems++;
            m_TimeSinceLastSpawnedItem = 0;
        }
    }
    else if (m_State == ScoreRowState_FinalizeScoreRowLoading)
    {
        //=========================================================================
        // PASSO 5 - Fa comparire la scintilla e avvisa che la riga e' completa
        //=========================================================================

        // TODO: creare le scintille

        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Finished_Loading_Row()));
        m_State = ScoreRowState_FinishedLoading;
    }
    else if (m_State == ScoreRowState_FinishedLoading)
    {
        //=========================================================================
        // PASSO 6 - Non fa niente finche' la riga non va tolta
        //=========================================================================
    }
    else
    {
        LOG_ERROR("Unknown state: " + ToStr((int)m_State));
        assert(false && "Unknown state !");
    }
}

//-----------------------------------------------------------------------------
// ForceSpawnImmediately() - Completa subito la riga
//-----------------------------------------------------------------------------
void SpawnScoreRowProcess::ForceSpawnImmediately()
{
    // Se e' gia' completa non c'e' niente da fare
    if (m_State == ScoreRowState_FinishedLoading)
    {
        return;
    }

    // Fa tutti i passi
    if (m_State == ScoreRowState_None)
    {
        m_State = ScoreRowState_SpawnInitialScoreItem;
    }
    if (m_State == ScoreRowState_SpawnInitialScoreItem)
    {
        VOnUpdate(0);
        assert(m_State == ScoreRowState_MoveInitialScoreItem);
    }
    if (m_State == ScoreRowState_MoveInitialScoreItem)
    {
        IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(
            m_pInitialScoreItemActor->GetGUID(),
            m_ScoreRowDef.rowStartPosition)));

        // Cambia stato
        m_State = ScoreRowState_SpawnScoreRowImages;
    }
    if (m_State == ScoreRowState_SpawnScoreRowImages)
    {
        VOnUpdate(0);
        assert(m_State == ScoreRowState_SpawnCollectedItems);
    }
    if (m_State == ScoreRowState_SpawnCollectedItems)
    {
        SetScore(m_ScoreRowDef.countOfPickedUpScoreItems * m_ScoreRowDef.scoreItemPointsWorth);
        SetCollectedSpawnedScoreItems(m_ScoreRowDef.countOfPickedUpScoreItems);

        // I tesori ancora in movimento si distruggono
        for (auto iter = m_ActorCategoryToActorListMap[ScoreRowActorType_MovingScoreItems].begin();
            iter != m_ActorCategoryToActorListMap[ScoreRowActorType_MovingScoreItems].end();
            /*iter++*/)
        {
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(
                new EventData_Destroy_Actor((*iter)->GetGUID())));

            iter = m_ActorCategoryToActorListMap[ScoreRowActorType_MovingScoreItems].erase(iter);
        }

        m_State = ScoreRowState_FinalizeScoreRowLoading;
    }
    if (m_State == ScoreRowState_FinalizeScoreRowLoading)
    {
        VOnUpdate(0);
        assert(m_State == ScoreRowState_FinishedLoading);
    }
    
    m_State = ScoreRowState_FinishedLoading;
}

//=============================================================================
//
// Funzioni interne
//
//=============================================================================

// Posizione nuova, dalla posizione di ora, dalla velocita' e dal tempo passato
Point SpawnScoreRowProcess::CalculateUpdatedPosition(uint32 msDiff, const Point& speed, const Point& currentPosition)
{
    double secondsDiff = (double)msDiff / 1000.0;
    Point positionDiff(speed.x * secondsDiff, speed.y * secondsDiff);

    return currentPosition + positionDiff;
}

//-----------------------------------------------------------------------------
// CalculateSpawnedScoreItemSpeed() - Velocita' dei tesori in arrivo:
//   piu' ne sono usciti, piu' vanno veloci
//-----------------------------------------------------------------------------
Point SpawnScoreRowProcess::CalculateSpawnedScoreItemSpeed()
{
    double xDifference = m_ScoreRowDef.rowStartPosition.x - m_ScoreRowDef.collectedScoreItemSpawnPosition.x;
    double yDifference = m_ScoreRowDef.rowStartPosition.y - m_ScoreRowDef.collectedScoreItemSpawnPosition.y;

    double speedFactor = (double)m_CountOfSpawnedScoreItems / 15.0;
    double speedIncrement = speedFactor * m_ScoreItemDefaultSpeed;

    double speed = m_ScoreItemDefaultSpeed + speedIncrement;

    // Non oltre il massimo
    if (speed > 3 * m_ScoreItemDefaultSpeed)
    {
        speed = 3 * m_ScoreItemDefaultSpeed;
    }

    return Point(speed, speed * (yDifference / xDifference));
}

//-----------------------------------------------------------------------------
// CalculateScoreItemSpawnInterval() - Attesa prima del prossimo tesoro:
//   piu' ne sono usciti, piu' e' breve
//-----------------------------------------------------------------------------
int SpawnScoreRowProcess::CalculateScoreItemSpawnInterval()
{
    const int spawnInterval = 250;

    double spawnFactor = (double)m_CountOfSpawnedScoreItems / 15.0;
    double intervalDecrement = spawnFactor * spawnInterval / 2;

    // Non oltre il massimo
    if (intervalDecrement > 175)
    {
        intervalDecrement = 175;
    }

    return spawnInterval - (int)intervalDecrement;
}

void SpawnScoreRowProcess::UpdateSpawnedScoreItemPositions(uint32 msDiff, const Point& speed)
{
    auto findIt = m_ActorCategoryToActorListMap.find(ScoreRowActorType_MovingScoreItems);
    // Deve esserci
    assert(findIt != m_ActorCategoryToActorListMap.end());

    ActorList& movingSpawnedScoreItemsList = findIt->second;

    for (auto iter = movingSpawnedScoreItemsList.begin(); iter != movingSpawnedScoreItemsList.end();)
    {
        Actor* pSpawnedElem = (*iter);
        assert(pSpawnedElem != NULL);

        Point updatedPos = CalculateUpdatedPosition(
            msDiff,
            speed,
            pSpawnedElem->GetPositionComponent()->GetPosition());

        // Guarda se il tesoro e' arrivato
        if (updatedPos.x > (m_ScoreRowDef.rowStartPosition.x - 10))
        {
            // Fa partire il suono
            SoundInfo sound("/STATES/BOOTY/SOUNDS/BOUNCE1.WAV");
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(sound)));
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Destroy_Actor(pSpawnedElem->GetGUID())));
            iter = movingSpawnedScoreItemsList.erase(iter);

            AddScore(m_ScoreRowDef.scoreItemPointsWorth);
            IncrementCollectedSpawnedScoreItems();
        }
        else
        {
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Move_Actor(pSpawnedElem->GetGUID(), updatedPos)));
            ++iter;
        }
    }
}

void SpawnScoreRowProcess::AddNumberImageActors(int numberToDisplay, int futureMaximumNumber, Point position, ScoreRowActorType numberType)
{
    std::string numberStr = ToStr(numberToDisplay);
    std::string maximumNumberStr = ToStr(futureMaximumNumber);
    if (numberStr.length() != maximumNumberStr.length())
    {
        assert(maximumNumberStr.length() > numberStr.length());
        numberStr.reserve(maximumNumberStr.length());
        int zerosToAdd = maximumNumberStr.length() - numberStr.length();
        for (int i = 0; i < zerosToAdd; i++)
        {
            numberStr.insert(0, "0");
        }
    }

    m_ChildrenActorList.reserve(m_ChildrenActorList.size() + numberStr.length());
    for (char charDigit : numberStr)
    {
        int digit = DigitCharToInt(charDigit);
        std::string numberImagePath;

        // Se il numero non cambia mai non serve tenere pronte tutte le cifre
        if (numberType == ScoreRowActorType_None)
        {
            numberImagePath = "/STATES/BOOTY/IMAGES/SCORENUMBERS/" +
                Util::ConvertToThreeDigitsString(digit) + ".PID";
        }
        else
        {
            numberImagePath = "/STATES/BOOTY/IMAGES/SCORENUMBERS/*.PID";
        }

        StrongActorPtr pNumberActor = SpawnImageActor(numberImagePath, position);

        m_ChildrenActorList.push_back(pNumberActor.get());

        if (numberType != ScoreRowActorType_None)
        {
            auto findIt = m_ActorCategoryToActorListMap.find(numberType);
            assert(findIt != m_ActorCategoryToActorListMap.end());

            ActorList& dynamicNumberImagesList = findIt->second;
            dynamicNumberImagesList.push_back(pNumberActor.get());
        }

        const Point numberOffset(11, 0);

        position += numberOffset;
    }
}

void SpawnScoreRowProcess::AddScore(int addedScore)
{
    SetScore(m_CurrentScore + addedScore);
}

void SpawnScoreRowProcess::SetScore(int score)
{
    int scoreDiff = score - m_CurrentScore;
    assert(scoreDiff >= 0 && "Setting lesser score ?");

    m_CurrentScore = score;

    auto findIt = m_ActorCategoryToActorListMap.find(ScoreRowActorType_Numbers_ScorePointsFromThisRow);
    assert(findIt != m_ActorCategoryToActorListMap.end());

    ActorList& totalScoreImageNumberList = findIt->second;

    UpdateScoreImageNumbers(m_CurrentScore, totalScoreImageNumberList);

    // Avvisa chi deve saperlo
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_ScoreScreen_Level_Score_Added(scoreDiff)));
}

// Sembra di troppo
void SpawnScoreRowProcess::IncrementCollectedSpawnedScoreItems()
{
    m_CountOfCollectedSpawnedScoreItems++;
    SetCollectedSpawnedScoreItems(m_CountOfCollectedSpawnedScoreItems);
}

// Aggiorna quanti tesori sono stati contati
void SpawnScoreRowProcess::SetCollectedSpawnedScoreItems(int newCount)
{
    m_CountOfCollectedSpawnedScoreItems = newCount;

    auto findIt = m_ActorCategoryToActorListMap.find(ScoreRowActorType_Numbers_ItemsPickedUp);
    assert(findIt != m_ActorCategoryToActorListMap.end());

    ActorList& totalCollectedSpawnedItemsActorList = findIt->second;

    UpdateScoreImageNumbers(m_CountOfCollectedSpawnedScoreItems, totalCollectedSpawnedItemsActorList);
}
