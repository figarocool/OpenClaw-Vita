#include "EndLevelScoreScreen.h"
#include "../../GameApp/BaseGameApp.h"
#include "../../Resource/Loaders/PalLoader.h"
#include "../../Resource/Loaders/PcxLoader.h"
#include "../../Resource/Loaders/PidLoader.h"
#include "../../Graphics2D/Image.h"

#include "../../Actor/ActorTemplates.h"
#include "../../Actor/Actor.h"
#include "../../Actor/Components/PositionComponent.h"

#include "ScoreScreenProcesses.h"
#include "../Cutscene.h"

//=================================================================================================
//
// Variabili globali
//
//=================================================================================================

static Point g_ScreenScale(1.0, 1.0);

uint8_t g_ScoreScreenPalette[] =
{
    0x00, 0x00, 0x00, // 0
    255, 252, 202, // 1 - fatto
    240, 238, 90, // 2 - fatto
    223, 220, 76, // 3 - fatto
    219, 217, 74, // 4 - fatto
    210, 208, 72, // 5 - fatto
    189, 187, 63, // 6 - fatto
    154, 153, 52, // 7 - fatto
    130, 115, 44, // 8 - fatto
    98, 97, 33, // 9 - fatto
    64, 63, 21, // 10 - fatto
    41, 41, 14, // 11 - fatto
    38, 35, 44, // 12 - fatto
    13, 11, 113, // 13 - fatto
    19, 19, 170, // 14 - fatto
    0, 104, 144, // 15 - fatto
    178, 187, 188, // 16 - fatto
    18, 157, 18, // 17 - fatto
    75, 74, 68, // 18 - fatto
    112, 111, 105, // 19 - fatto
    220, 96, 0, // 20 - fatto
    99, 4, 0, // 21 - fatto
    138, 138, 138, // 22 - fatto
    125, 41, 0, // 23 - fatto
    44, 44, 44, // 24 - fatto
    53, 6, 0, // 25 - fatto
    253, 247, 202, // 26 - fatto
    0xFE, 0xF4, 0x91, // 27 - fatto
    252, 236, 67, // 28 - fatto
    247, 232, 11, // 29 - fatto
    240, 212, 95, // 30 - fatto
    224, 183, 31, // 31 - fatto
    205, 156, 15, // 32 - fatto
    190, 134, 18, // 33 - fatto
    250, 238, 140, // 34 - fatto
    239, 222, 97, // 35 - fatto
    217, 201, 90, // 36 - fatto
    194, 179, 78, // 37 - fatto
    161, 149, 65, // 38 - fatto
    129, 119, 52, // 39 - fatto
    91, 0, 18, // 40 - fatto
    251, 221, 29, // 41 - fatto
    247, 227, 121, // 42 - fatto
    219, 136, 15, // 43 - fatto
    171, 73, 9, // 44 - fatto
    125, 38, 17, // 45 - fatto
    219, 217, 254, // 46 - fatto
    143, 137, 251, // 47 - fatto
    45, 40, 218, // 48 - fatto
    7, 6, 182, // 49 - fatto
    172, 251, 203, // 50 - fatto
    21, 233, 60, // 51 - fatto
    0, 158, 0, // 52 - fatto
    0, 48, 0, // 53 - fatto
    243, 199, 254, // 54 - fatto
    0xFF, 0x00, 0xFF, // 55                 55
    0x5B, 0x5F, 0xFF, // 56                 56
    0x97, 0x9C, 0xFF, // 57                 57
    254, 193, 194, // 58 - fatto
    253, 56, 57, // 59 - fatto
    247, 2, 3, // 60 - fatto
    146, 11, 24, // 61 - fatto
    250, 222, 109, // 62 - fatto
    251, 239, 191, // 63 - fatto
    242, 198, 81, // 64 - fatto
    243, 187, 48, // 65 - fatto
    205, 138, 15, // 66 - fatto
    232, 152, 13, // 67 - fatto
    157, 101, 24, // 68 - fatto
    221, 150, 53, // 69 - fatto
    199, 138, 57, // 70 - fatto
    196, 112, 25, // 71 - fatto
    143, 67, 10, // 72 - fatto
    79, 36, 5, // 73 - fatto
    0, 255, 156, // 74 - fatto
    8, 48, 121, // 75 - fatto
    255, 0, 255, // 76 - fatto
    90, 10, 59, // 77 - fatto
    250, 234, 152, // 78 - fatto
    241, 188, 0, // 79 - fatto
    238, 189, 37, // 80 - fatto
    209, 117, 5, // 81 - fatto
    145, 72, 6, // 82 - fatto
    11, 174, 11, // 83 - fatto
    127, 211, 129, // 84 - fatto
    112, 50, 3, // 85 - fatto
    9, 86, 0, // 86 - fatto
    70, 208, 46, // 87 - fatto
    0xF9, 0xDB, 0x42, // 88                 88
    232, 251, 212, // 89 - fatto
    86, 219, 212, // 90 - fatto
    0xF0, 0x58, 0x02, // 91
    34, 96, 250, // 92 - fatto
    18, 100, 28, // 93 - fatto
    55, 157, 56, // 94 - fatto
    7, 52, 3, // 95 - fatto
    120, 208, 110, // 96 - fatto
    192, 109, 134, // 97 - fatto
    197, 45, 93, // 98 - fatto
    145, 18, 58, // 99 - fatto
    95, 64, 28, // 100 - fatto
    110, 74, 32, // 101 - fatto
    18, 8, 43, // 102 - fatto
    41, 0, 0, // 103 - fatto
    106, 57, 8, // 104 - fatto
    0xF3, 0xC3, 0x4D, // 105
    0xF4, 0xD7, 0x5C, // 106
    0xD7, 0xA8, 0x18, // 107
    115, 90, 41, // 108 - fatto
    115, 82, 33, // 109 - fatto
    115, 75, 24, // 110 - fatto
    114, 75, 16, // 111 - fatto
    112, 66, 14, // 112 - fatto
    109, 57, 16, // 113 - fatto
    0x9A, 0x11, 0xC5, // 114                114
    0x05, 0xFF, 0xA1, // 115                115
    108, 49, 9, // 116 - fatto
    99, 49, 16, // 117 - fatto
    0xEC, 0x75, 0xFF, // 118                118
    0xF8, 0x9F, 0xFF, // 119                119
    90, 49, 5, // 120 - fatto
    100, 41, 5, // 121 - fatto
    90, 41, 8, // 122 - fatto
    90, 41, 0, // 123 - fatto
    81, 42, 8, // 124 - fatto
    0xBC, 0x08, 0x7D, // 125                125
    91, 32, 2, // 126 - fatto
    80, 33, 8, // 127 - fatto
    82, 33, 0, // 128 - fatto
    0x9A, 0x53, 0x16, // 129                129
    0x90, 0x40, 0x0D, // 130                130
    82, 24, 0, // 131 - fatto
    79, 24, 8, // 132 - fatto
    74, 24, 0, // 133 - fatto
    65, 24, 0, // 134 - fatto
    75, 16, 0, // 135 - fatto
    61, 16, 0, // 136 - fatto
    43, 15, 0, // 137 - fatto
    0xD4, 0x03, 0xC8, // 138                138
    0xB8, 0x06, 0xAB, // 139                139
    0x9C, 0x0C, 0x83, // 140                140
    0x79, 0x05, 0x73, // 141                141
    0x68, 0x03, 0x65, // 142                142
    0x52, 0x00, 0x5B, // 143                143
    0x9A, 0x9B, 0x9B, // 144                144
    0xAB, 0xAB, 0xAB, // 145                145
    0x47, 0x30, 0x13, // 146                146
    0x5D, 0x3C, 0x14, // 147                147
    0x71, 0x4B, 0x14, // 148                148
    0x69, 0x42, 0x1D, // 149                149
    0x51, 0x32, 0x14, // 150                150
    10, 10, 10, // 151 - fatto
    9, 9, 9, // 152 - fatto
    0x38, 0x2E, 0x2E, // 153                153
    0x61, 0x53, 0x48, // 154                154
    0x88, 0x79, 0x60, // 155                155
    130, 130, 130, // 156 - fatto
    0xBC, 0x74, 0x83, // 157                157
    100, 100, 100, // 158 - fatto
    0x5E, 0x3E, 0x71, // 159                159
    0x03, 0x21, 0x36, // 160                160
    77, 77, 77, // 161 - fatto
    0x03, 0x4F, 0x74, // 162                INIZIO
    0x03, 0x59, 0x7F, // 163
    58, 58, 58, // 164 - fatto
    0x03, 0x75, 0xA3, // 165
    0x03, 0x85, 0xBB, // 166
    0x03, 0x94, 0xC3, // 167
    0x00, 0x27, 0x4E, // 168
    8, 8, 8, // 169 - fatto
    114, 70, 88, // 170 - fatto
    0x03, 0x03, 0x03, // 171
    0x57, 0xA9, 0xC1, // 172
    0x3F, 0x88, 0xA8, // 173
    0x24, 0x56, 0x79, // 174
    0x18, 0x39, 0x54, // 175
    0x11, 0x25, 0x37, // 176                FINE
    123, 132, 0, // 177 - fatto
    97, 97, 7, // 178 - fatto
    102, 91, 23, // 179 - fatto
    137, 118, 32, // 180 - fatto
    186, 176, 141, // 181 - fatto
    134, 103, 3, // 182 - fatto
    0x03, 0x07, 0x0B, // 183                183
    0x02, 0x05, 0x08, // 184                184
    148, 90, 0, // 185 - fatto
    0x00, 0x01, 0x02, // 186                186
    214, 135, 30, // 187 - fatto
    240, 154, 52, // 188 - fatto
    0x66, 0x0F, 0x08, // 189                189
    215, 123, 26, // 190 - fatto
    192, 109, 22, // 191 - fatto
    214, 129, 41, // 192 - fatto
    206, 109, 13, // 193 - fatto
    221, 145, 71, // 194 - fatto
    179, 91, 6, // 195 - fatto
    241, 139, 41, // 196 - fatto
    214, 110, 13, // 197 - fatto
    236, 127, 30, // 198 - fatto
    189, 92, 7, // 199 - fatto
    206, 110, 26, // 200 - fatto
    214, 111, 26, // 201 - fatto
    210, 123, 51, // 202 - fatto
    226, 112, 21, // 203 - fatto
    202, 93, 7, // 204 - fatto
    178, 82, 7, // 205 - fatto
    201, 111, 41, // 206 - fatto
    135, 99, 71, // 207 - fatto
    170, 74, 0, // 208 - fatto
    178, 86, 16, // 209 - fatto
    189, 89, 16, // 210 - fatto
    182, 91, 24, // 211 - fatto
    154, 67, 5, // 212 - fatto
    198, 92, 16, // 213 - fatto
    189, 82, 7, // 214 - fatto
    228, 113, 33, // 215 - fatto
    170, 74, 8, // 216 - fatto
    210, 94, 16, // 217 - fatto
    198, 96, 27, // 218 - fatto
    168, 66, 0, // 219 - fatto
    178, 93, 38, // 220 - fatto
    155, 115, 89, // 221 - fatto
    212, 97, 25, // 222 - fatto
    185, 74, 6, // 223 - fatto
    143, 73, 30, // 224 - fatto
    136, 50, 0, // 225 - fatto
    170, 74, 19, // 226 - fatto
    168, 66, 8, // 227 - fatto
    152, 54, 0, // 228 - fatto
    135, 51, 8, // 229 - fatto
    189, 74, 17, // 230 - fatto
    103, 34, 0, // 231 - fatto
    125, 41, 0, // 232 - fatto
    168, 66, 17, // 233 - fatto
    152, 54, 8, // 234 - fatto
    185, 62, 8, // 235 - fatto
    167, 54, 5, // 236 - fatto
    144, 41, 0, // 237 - fatto
    87, 24, 0, // 238 - fatto
    134, 51, 19, // 239 - fatto
    68, 18, 0, // 240 - fatto
    115, 30, 0, // 241 - fatto
    129, 32, 0, // 242 - fatto
    129, 38, 8, // 243 - fatto
    103, 24, 0, // 244 - fatto
    96, 31, 15, // 245 - fatto
    82, 15, 0, // 246 - fatto
    94, 16, 0, // 247 - fatto
    61, 25, 20, // 248 - fatto
    69, 8, 0, // 249 - fatto
    53, 6, 0, // 250 - fatto
    34, 3, 0, // 251 - fatto
    0x00, 0x53, 0x98, // 252                252
    8, 0, 0, // 253 - fatto
    123, 49, 49, // 254 - fatto
    0xFF, 0xFF, 0xFF, // 255                255
};

//=================================================================================================
//
// Funzioni di aiuto
//
//=================================================================================================

static SDL_Rect GetScreenRect()
{
    Point windowSize = g_pApp->GetWindowSize();
    Point scale = g_pApp->GetScale();
    int targetWidth = (int)(windowSize.x / scale.x);
    int targetHeight = (int)(windowSize.y / scale.y);

    return{ 0, 0, targetWidth, targetHeight };
}

//=================================================================================================
//
// Eventi di questa schermata
//
//=================================================================================================

class EventData_ScoreScreen_Finished_Intro : public BaseEventData
{
public:
    static const EventType sk_EventType;

    EventData_ScoreScreen_Finished_Intro() { }

    virtual const EventType& VGetEventType(void) const { return sk_EventType; }
    virtual IEventDataPtr VCopy() const
    {
        return IEventDataPtr(new EventData_ScoreScreen_Finished_Intro());
    }
    virtual void VSerialize(std::ostringstream& out) const { assert(false && "Cannot be serialized"); }
    virtual void VDeserialize(std::istringstream& in) { assert(false && "Cannot be serialized"); }

    virtual const char* GetName(void) const { return "EventData_ScoreScreen_Finished_Intro"; }
};

const EventType EventData_ScoreScreen_Finished_Intro::sk_EventType(0xb71eff5b);

//=================================================================================================
//
// ScreenElementScoreScreen
//
//=================================================================================================

ScreenElementScoreScreen::ScreenElementScoreScreen(SDL_Renderer* pRenderer)
    :
    Scene(pRenderer),
    m_pBackground(nullptr),
    m_pRenderer(pRenderer),
    m_bInScoreScreen(false),
    m_State(ScoreScreenState_None),
    m_NextLevelNumber(0),
    m_ScorePointsOnLevelStart(0),
    m_ScorePointsCollectedInLevel(0),
    m_DisplayedLevelScore(0),
    m_DisplayedGameScore(0)
{
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &ScreenElementScoreScreen::FinishedLoadingRowDelegate), EventData_Finished_Loading_Row::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &ScreenElementScoreScreen::ScoreScreenFinishedIntroDelegate), EventData_ScoreScreen_Finished_Intro::sk_EventType);
    IEventMgr::Get()->VAddListener(MakeDelegate(this, &ScreenElementScoreScreen::ScoreScreenLevelScoreAddedDelegate), EventData_ScoreScreen_Level_Score_Added::sk_EventType);
}

// Smette di ascoltare gli eventi e libera la fila in corso
ScreenElementScoreScreen::~ScreenElementScoreScreen()
{
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &ScreenElementScoreScreen::FinishedLoadingRowDelegate), EventData_Finished_Loading_Row::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &ScreenElementScoreScreen::ScoreScreenFinishedIntroDelegate), EventData_ScoreScreen_Finished_Intro::sk_EventType);
    IEventMgr::Get()->VRemoveListener(MakeDelegate(this, &ScreenElementScoreScreen::ScoreScreenLevelScoreAddedDelegate), EventData_ScoreScreen_Level_Score_Added::sk_EventType);

    m_SpawnRowProcessList.clear();

    SAFE_DELETE(m_pProcessMgr);

    g_pApp->SetScale(m_OriginalScale);
}

void ScreenElementScoreScreen::VOnUpdate(uint32 msDiff)
{
    m_pProcessMgr->UpdateProcesses(msDiff);

    Scene::OnUpdate(msDiff);
}

void ScreenElementScoreScreen::VOnRender(uint32 msDiff)
{
    assert(m_pBackground != nullptr);

    SDL_Rect backgroundRect = GetScreenRect();
    SDL_RenderCopy(m_pRenderer, m_pBackground->GetTexture(), &backgroundRect, NULL);
    //LOG("Rendered. Image width: " + ToStr(m_pBackground->GetWidth()));

    Scene::OnRender();
}

// Invio, spazio o Esc fanno saltare al passo dopo
bool ScreenElementScoreScreen::VOnEvent(SDL_Event& evt)
{
    switch (evt.type)
    {
        case SDL_KEYDOWN:
        {
            if (evt.key.repeat == 0)
            {
                if (SDL_GetScancodeFromKey(evt.key.keysym.sym) == SDL_SCANCODE_KP_ENTER ||
                    SDL_GetScancodeFromKey(evt.key.keysym.sym) == SDL_SCANCODE_RETURN ||
                    SDL_GetScancodeFromKey(evt.key.keysym.sym) == SDL_SCANCODE_SPACE ||
                    SDL_GetScancodeFromKey(evt.key.keysym.sym) == SDL_SCANCODE_ESCAPE)
                {
                    ForceNextState();
                    return true;
                }
            }
            break;
        }
    }

    return false;
}

void ScreenElementScoreScreen::ForceNextState()
{
    if (m_State == ScoreScreenState_Intro)
    {
        // Ferma tutti i processi in attesa
        m_pProcessMgr->AbortAllProcesses(true);

        // Passa avanti per forza
        IEventDataPtr pFinishedIntroEvent(new EventData_ScoreScreen_Finished_Intro());
        IEventMgr::Get()->VTriggerEvent(pFinishedIntroEvent);
    }
    else if (m_State == ScoreScreenState_SpawningScoreRows)
    {
        // Fa comparire tutte le righe
        for (auto iter = m_ScoreRowList.begin(); iter != m_ScoreRowList.end();)
        {
            StrongProcessPtr pRowProcess(new SpawnScoreRowProcess((*iter)));
            m_pProcessMgr->AttachProcess(pRowProcess);

            m_SpawnRowProcessList.push_back(pRowProcess);

            iter = m_ScoreRowList.erase(iter);
        }

        // E le fa finire subito
        for (StrongProcessPtr pProc : m_SpawnRowProcessList)
        {
            if (SpawnScoreRowProcess* pSpawnRowProc = dynamic_cast<SpawnScoreRowProcess*>(pProc.get()))
            {
                pSpawnRowProc->ForceSpawnImmediately();
            }
            else
            {
                assert(false && "Could not cast");
            }
        }

        m_State = ScoreScreenState_Finished;
    }
    else if (m_State == ScoreScreenState_Finished)
    {
        // Fa sparire le righe
        for (StrongProcessPtr pProc : m_SpawnRowProcessList)
        {
            if (SpawnScoreRowProcess* pSpawnRowProc = dynamic_cast<SpawnScoreRowProcess*>(pProc.get()))
            {
                // Fa sparire la riga
            }
            else
            {
                assert(false && "Could not cast");
            }
        }

        // Carica il livello dopo e aspetta di essere tolta
        LoadNextLevel();

        m_State = ScoreScreenState_Exiting;
    }
    else if (m_State == ScoreScreenState_Exiting)
    {
        // Qui non c'e' niente da fare
    }
    else
    {
        LOG_ERROR("Invalid state: " + ToStr((int)m_State));
        assert(false && "Invalid state");
    }
}

void ScreenElementScoreScreen::LoadNextLevel()
{
    if (m_State == ScoreScreenState_Exiting)
    {
        return;
    }

    // Da precisare
    int nextLevelNum = m_NextLevelNumber;

    m_pProcessMgr->AbortAllProcesses(true);
    SAFE_DELETE(m_pProcessMgr);
    IEventMgr::Get()->VAbortAllEvents();

    IEventDataPtr pEvent(new EventData_Menu_LoadGame(nextLevelNum, false, 0));

    if (nextLevelNum == 0)
    {
        // Era un livello personalizzato
        pEvent.reset(new EventData_Enter_Menu());
    }

    // Dopo alcuni livelli c'e' un filmato: il livello seguente si carica alla fine
    int movie = Cutscenes::GetMovieAfterLevel(nextLevelNum - 1);
    if (movie != -1 && Cutscenes::AreAvailable())
    {
        IEventDataPtr pLoadLevelEvent = pEvent;
        pEvent.reset(new EventData_Play_Cutscene(std::vector<int>(1, movie), pLoadLevelEvent));
    }

    IEventMgr::Get()->VQueueEvent(pEvent);
}

void ScreenElementScoreScreen::FinishedLoadingRowDelegate(IEventDataPtr pEventData)
{
    if (m_State == ScoreScreenState_Finished)
    {
        return;
    }

    // Continua finche' ci sono righe
    if (!m_ScoreRowList.empty())
    {
        ScoreRowDef row = m_ScoreRowList.front();

        StrongProcessPtr pRowProcess(new SpawnScoreRowProcess(row));
        m_pProcessMgr->AttachProcess(pRowProcess);

        m_SpawnRowProcessList.push_back(pRowProcess);

        m_ScoreRowList.erase(m_ScoreRowList.begin());
    }

    // Righe finite: si puo' chiudere
    if (m_ScoreRowList.empty())
    {
        m_State = ScoreScreenState_Finished;
    }
}

void ScreenElementScoreScreen::ScoreScreenFinishedIntroDelegate(IEventDataPtr pEventData)
{
    // La schermata e' gia' pronta?
    if (m_State == ScoreScreenState_SpawningScoreRows ||
        m_State == ScoreScreenState_Finished)
    {
        return;
    }

    m_State = ScoreScreenState_SpawningScoreRows;

    assert(m_pScoreBackgroundImage != nullptr);
    m_pBackground = m_pScoreBackgroundImage;

    // Distrugge gli attori creati
    for (const auto &actorIter : m_ActorMap)
    {
        IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Destroy_Actor(actorIter.first)));
    }

    // Mostra i punti fatti in tutta la partita e nel livello

    //
    // SCRITTA: partita
    //
    {
        Point position(90, 466);
        std::string symbolImagePath = "/STATES/BOOTY/IMAGES/SYMBOLS/GAME4.PID";

        StrongActorPtr pOfSymbolImageActor = SpawnImageActor(
            symbolImagePath,
            position);
    }

    //
    // NUMERI: punti della partita
    //
    {
        Point position(155, 465);

        AddNumberImageActorsToList(
            m_ScorePointsOnLevelStart,
            m_ScorePointsOnLevelStart + m_ScorePointsCollectedInLevel,
            position,
            m_GameScoreNumbersList);
    }

    //
    // SCRITTA: livello
    //
    {
        Point position(420, 466);
        std::string symbolImagePath = "/STATES/BOOTY/IMAGES/SYMBOLS/LEVEL5.PID";

        StrongActorPtr pOfSymbolImageActor = SpawnImageActor(
            symbolImagePath,
            position);
    }

    //
    // NUMERI: punti del livello
    //
    {
        Point position(490, 465);

        AddNumberImageActorsToList(
            0,
            m_ScorePointsCollectedInLevel,
            position,
            m_LevelScoreNumbersList);
    }

    // Fa comparire la prima riga. Quando e' completa manda un evento, che arriva qui

    assert(!m_ScoreRowList.empty());
    ScoreRowDef row = m_ScoreRowList[0];

    StrongProcessPtr pRowProcess(new SpawnScoreRowProcess(row));
    m_pProcessMgr->AttachProcess(pRowProcess);

    m_ScoreRowList.erase(m_ScoreRowList.begin());
}

void ScreenElementScoreScreen::ScoreScreenLevelScoreAddedDelegate(IEventDataPtr pEventData)
{
    shared_ptr<EventData_ScoreScreen_Level_Score_Added> pCastEventData =
        static_pointer_cast<EventData_ScoreScreen_Level_Score_Added>(pEventData);

    m_DisplayedGameScore += pCastEventData->GetAddedScore();
    m_DisplayedLevelScore += pCastEventData->GetAddedScore();

    // Aggiorna i punti della partita
    UpdateScoreImageNumbers(m_DisplayedGameScore, m_GameScoreNumbersList);

    // Aggiorna i punti del livello
    UpdateScoreImageNumbers(m_DisplayedLevelScore, m_LevelScoreNumbersList);
}

bool ScreenElementScoreScreen::Initialize(TiXmlElement* pScoreScreenRootElem)
{
    m_pProcessMgr = new ProcessMgr();
    IEventMgr::Get()->VAbortAllEvents();

    m_State = ScoreScreenState_Intro;

    // Mette i colori giusti
    WapPal* pScoreScreenPalette = WAP_PalLoadFromData((char*)g_ScoreScreenPalette, 768);
    assert(pScoreScreenPalette != NULL);
    g_pApp->SetCurrentPalette(pScoreScreenPalette);

    // Suono di sottofondo
    SoundInfo backgroundSound;
    if (TiXmlElement* pBackgroundSoundElem = pScoreScreenRootElem->FirstChildElement("BackgroundSound"))
    {
        ParseValueFromXmlElem(&backgroundSound.soundToPlay, pBackgroundSoundElem->FirstChildElement("SoundPath"));
        ParseValueFromXmlElem(&backgroundSound.soundVolume, pBackgroundSoundElem->FirstChildElement("Volume"));
        ParseValueFromXmlElem(&backgroundSound.isMusic, pBackgroundSoundElem->FirstChildElement("IsMusic"));
    }
    DO_AND_CHECK(ParseValueFromXmlElem(&backgroundSound.soundToPlay, pScoreScreenRootElem, "FinishedLevelScreen.BackgroundSound.SoundPath"));
    DO_AND_CHECK(ParseValueFromXmlElem(&backgroundSound.soundVolume, pScoreScreenRootElem, "FinishedLevelScreen.BackgroundSound.Volume"));
    DO_AND_CHECK(ParseValueFromXmlElem(&backgroundSound.isMusic, pScoreScreenRootElem, "FinishedLevelScreen.BackgroundSound.IsMusic"));
    bool isLooping = true;
    ParseValueFromXmlElem(&isLooping, pScoreScreenRootElem, "FinishedLevelScreen.BackgroundSound.IsLooping");
    backgroundSound.loops = isLooping ? -1 : 0;
    assert(!backgroundSound.soundToPlay.empty());
    IEventMgr::Get()->VQueueEvent(IEventDataPtr(new EventData_Request_Play_Sound(backgroundSound)));

    // Sfondo dell'introduzione
    std::string initialBackgroundImagePath;
    DO_AND_CHECK(ParseValueFromXmlElem(&initialBackgroundImagePath, pScoreScreenRootElem->FirstChildElement("InitialBackgroundScreen")));
    m_pBackground = PcxResourceLoader::LoadAndReturnImage(initialBackgroundImagePath.c_str());

    // Sfondo della schermata dei punti
    std::string scoreBackgroundImagePath;
    DO_AND_CHECK(ParseValueFromXmlElem(&scoreBackgroundImagePath, pScoreScreenRootElem->FirstChildElement("ScoreBackgroundScreen")));
    m_pScoreBackgroundImage = PcxResourceLoader::LoadAndReturnImage(scoreBackgroundImagePath.c_str());

    if (TiXmlElement* pAcquiredPieceElem = pScoreScreenRootElem->FirstChildElement("AcquiredPiece"))
    {
        std::string acquiredPieceImagePath;
        Point acquiredPiecePosition;
        AnimationDef aniDef;
        int delay;
        std::string sound;

        DO_AND_CHECK(ParseValueFromXmlElem(&acquiredPieceImagePath, pAcquiredPieceElem->FirstChildElement("ImagePath")));
        DO_AND_CHECK(ParseValueFromXmlElem(&acquiredPiecePosition, pAcquiredPieceElem->FirstChildElement("Position"), "x", "y"));
        DO_AND_CHECK(ParseValueFromXmlElem(&delay, pAcquiredPieceElem->FirstChildElement("Delay")));
        DO_AND_CHECK(ParseValueFromXmlElem(&sound, pAcquiredPieceElem->FirstChildElement("SoundPath")));
        if (TiXmlElement* pAnimElem = pAcquiredPieceElem->FirstChildElement("AnimationDef"))
        {
            DO_AND_CHECK(ParseValueFromXmlElem(&aniDef.hasAnimation, pAnimElem->FirstChildElement("HasAnimation")));
            DO_AND_CHECK(ParseValueFromXmlElem(&aniDef.isCycleAnimation, pAnimElem->FirstChildElement("IsCycleAnimation")));
            DO_AND_CHECK(ParseValueFromXmlElem(&aniDef.cycleAnimationDuration, pAnimElem->FirstChildElement("CycleDuration")));
        }

        StrongProcessPtr pShowAcquiredPieceImageProc(new ImageSpawnProcess(
            acquiredPieceImagePath,
            acquiredPiecePosition,
            aniDef));
        QueueDelayedProcess(pShowAcquiredPieceImageProc, delay);

        SoundInfo soundInfo(sound);
        StrongProcessPtr pAcquiredPieceSoundProc(new PlaySoundProcess(soundInfo));
        QueueDelayedProcess(pAcquiredPieceSoundProc, delay);
    }
    else
    {
        //assert(false && "Acquired piece XML element is missing");
        LOG_WARNING("Acquired piece element is not present !");
    }

    int clawFinishDialogTime = 0;
    if (TiXmlElement* pClawCommentSound = pScoreScreenRootElem->FirstChildElement("ClawCommentSound"))
    {
        int delay;
        std::string sound;

        DO_AND_CHECK(ParseValueFromXmlElem(&delay, pClawCommentSound->FirstChildElement("Delay")));
        DO_AND_CHECK(ParseValueFromXmlElem(&sound, pClawCommentSound->FirstChildElement("SoundPath")));

        SoundInfo soundInfo(sound);
        StrongProcessPtr pClawCommentSoundProc(new PlaySoundProcess(soundInfo));
        QueueDelayedProcess(pClawCommentSoundProc, delay);

        // Alcune edizioni tradotte (per esempio "Kapitan Pazur") non hanno
        // i commenti di Claw in questa schermata: in quel caso si saltano
        int soundDurationMs = Util::GetSoundDurationMs(sound);
        clawFinishDialogTime = delay + (soundDurationMs > 0 ? soundDurationMs : 0);
    }
    // Senza commento (livelli personalizzati) il conteggio parte subito
    clawFinishDialogTime = max(1, clawFinishDialogTime);
    //LOG("Claw will finish dialog in: " + ToStr(clawFinishDialogTime));

    IEventDataPtr pFinishedIntroEvent(new EventData_ScoreScreen_Finished_Intro());
    StrongProcessPtr pSpawnFinishedIntroProcess(new FireEventProcess(pFinishedIntroEvent, true));
    QueueDelayedProcess(pSpawnFinishedIntroProcess, clawFinishDialogTime);

    // Lo sfondo occupa tutto lo schermo:
    // da li' si ricava l'ingrandimento (quello solito qui non va bene)
    m_OriginalScale = g_pApp->GetScale();
    Point windowSize = g_pApp->GetWindowSize();
    g_ScreenScale.Set(windowSize.x / m_pBackground->GetWidth(), windowSize.y / m_pBackground->GetHeight());
    g_pApp->SetScale(g_ScreenScale);

    // Carica le righe
    for (TiXmlElement* pScoreRowElem = pScoreScreenRootElem->FirstChildElement("ScoreRow");
        pScoreRowElem != NULL;
        pScoreRowElem = pScoreRowElem->NextSiblingElement("ScoreRow"))
    {
        ScoreRowDef scoreRowDef;

        DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.scoreItemImagePath,
            pScoreRowElem->FirstChildElement("ScoreItemImagePath")));
        DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.scoreItemPickupSound,
            pScoreRowElem->FirstChildElement("ScoreItemPickupSound")));
        DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.rowStartPosition,
            pScoreRowElem->FirstChildElement("RowStartPosition"), "x", "y"));
        DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.scoreItemPointsWorth,
            pScoreRowElem->FirstChildElement("ScoreItemPointsWorth")));
        DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.countOfPickedUpScoreItems,
            pScoreRowElem->FirstChildElement("CountOfPickedUpScoreItems")));
        DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.countOfMapScoreItems,
            pScoreRowElem->FirstChildElement("CountOfTotalScoreItemsInLevel")));
        DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.collectedScoreItemSpawnPosition,
            pScoreRowElem->FirstChildElement("CollectedScoreItemSpawnPosition"), "x", "y"));

        if (TiXmlElement* pScoreItemAnimElem = pScoreRowElem->FirstChildElement("ScoreItemAnimation"))
        {
            DO_AND_CHECK(ParseValueFromXmlElem(&scoreRowDef.scoreItemAnimationDef.hasAnimation,
                pScoreItemAnimElem->FirstChildElement("HasAnimation")));

            ParseValueFromXmlElem(&scoreRowDef.scoreItemAnimationDef.isCycleAnimation,
                pScoreItemAnimElem->FirstChildElement("IsCycleAnimation"));
            ParseValueFromXmlElem(&scoreRowDef.scoreItemAnimationDef.cycleAnimationDuration,
                pScoreItemAnimElem->FirstChildElement("CycleDuration"));
            ParseValueFromXmlElem(&scoreRowDef.scoreItemAnimationDef.animationPath,
                pScoreItemAnimElem->FirstChildElement("AnimationPath"));
        }

        if (TiXmlElement* pAlternativeImagesElem = pScoreRowElem->FirstChildElement("AlternativeImages"))
        {
            for (TiXmlElement* pAltImageElem = pAlternativeImagesElem->FirstChildElement("AlternativeImage");
                pAltImageElem != NULL;
                pAltImageElem = pAltImageElem->NextSiblingElement("AlternativeImage"))
            {
                std::string alternativeImage;
                DO_AND_CHECK(ParseValueFromXmlElem(&alternativeImage, pAltImageElem));

                scoreRowDef.alternativeImagesList.push_back(alternativeImage);
            }
        }

        m_ScoreRowList.push_back(scoreRowDef);
    }

    // Dati del livello finito
    DO_AND_CHECK(ParseValueFromXmlElem(&m_NextLevelNumber, pScoreScreenRootElem,
        "FinishedLevelScreen.NextLevelNumber"));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_ScorePointsOnLevelStart, pScoreScreenRootElem,
        "FinishedLevelScreen.ScorePointsOnLevelStart"));
    DO_AND_CHECK(ParseValueFromXmlElem(&m_ScorePointsCollectedInLevel, pScoreScreenRootElem,
        "FinishedLevelScreen.ScorePointsCollectedInLevel"));

    return true;
};

void ScreenElementScoreScreen::QueueDelayedProcess(StrongProcessPtr pProcess, int delay)
{
    StrongProcessPtr pDelayProc = StrongProcessPtr(new DelayedProcess(delay));
    pDelayProc->AttachChild(pProcess);
    m_pProcessMgr->AttachProcess(pDelayProc);
}