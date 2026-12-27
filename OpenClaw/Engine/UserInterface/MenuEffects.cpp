#include "MenuEffects.h"

#include <cmath>
#include <cstdlib>
#include <algorithm>

#include "../Audio/Audio.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/Players.h"
#include "Dialogs.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"
#include "../Graphics2D/Image.h"
#include "../Resource/ResourceMgr.h"
#include "../Resource/Loaders/PcxLoader.h"
#include "../Resource/Loaders/PidLoader.h"
#include "../Resource/Loaders/WavLoader.h"

static const int PAGE_WIDTH = 640;
static const int PAGE_HEIGHT = 480;

// Due rotoli larghi 80 si allontanano dal centro in 240 passi
static const int ROLL_RADIUS = 40;
static const int ROLL_WIDTH = ROLL_RADIUS * 2;
static const int ROLL_STEPS = (PAGE_WIDTH - ROLL_WIDTH * 2) / 2;
static const int ROLL_EDGE = (int)(M_PI * ROLL_RADIUS) - ROLL_RADIUS;
static const uint32 ROLL_TIME = 700;
static const uint32 TITLE_FADE_TIME = 500;

// La musica del menu sale in due secondi a meta' del volume degli altri suoni
static const int MUSIC_VOLUME = 50;
static const int MUSIC_FADE_TIME = 2000;

// Posti fra cui passeggia Claw, e la sua velocita' in punti al millesimo di secondo
static const int CLAW_PLACES[] = { -60, 110, 530, 700 };
static const int CLAW_Y = 100;
static const double CLAW_SPEED = 0.2;

static const int SPARKLE_PLACES[][2] =
{
    { 286, 49 }, { 290, 10 }, { 289, 80 }, { 316, 23 }, { 327, 60 }, { 329, 23 }, { 375, 80 }, { 391, 23 },
    { 407, 15 }, { 415, 12 }, { 421, 108 }, { 443, 129 }, { 347, 81 }, { 210, 43 }, { 232, 96 }
};

// Le due scritte in basso, punto per punto
static const char* const PLAYER_TEXT[] =
{
    "#######  ##",
    "##    ## ##",
    "##    ## ##",
    "##    ## ##   ####  ##    ##  ####   ####",
    "##    ## ##  ##  ## ##    ## ##  ##  ###",
    "#######  ##      ##  ##  ##  ##  ##  ##",
    "##       ##   #####  ##  ##  #####   ##",
    "##       ##  ##  ##   ####   ##      ##",
    "##       ##  ##  ##   ####   ##  ##  ##",
    "##       ##   #####    ##     ####   ##",
    "                       ##",
    "                      ##",
    "                     ##"
};
static const char* const VERSION_TEXT[] =
{
    "           ##         ####",
    "         ####        ##  ##",
    "           ##        ##  ##",
    "##    ##   ##        ##  ##",
    "##    ##   ##        ##  ##",
    " ##  ##    ##        ##  ##",
    " ##  ##    ##        ##  ##",
    "  ####     ##        ##  ##",
    "   ##      ##    ##  ##  ##",
    "   ##      ##    ##   ####"
};

static shared_ptr<ResourceHandle> LoadResource(const std::string& path)
{
    Resource resource(path);
    return g_pApp->GetResourceCache()->GetHandle(&resource);
}

// Numero dell'immagine con lo zero davanti: 1 -> 01 oppure 001
static std::string NumberedPath(const char* pFormat, int number)
{
    char path[100];
    snprintf(path, sizeof(path), pFormat, number);
    return path;
}

// Passa al prossimo fotogramma quando e' ora, vero se e' cambiato
bool MenuEffects::Animation::Advance(uint32 msDiff)
{
    m_Time += msDiff;
    if (m_Time < (uint32)(m_Index == 0 && m_FirstDuration > 0 ? m_FirstDuration : m_Duration))
    {
        return false;
    }
    m_Time = 0;
    m_Index = (m_Index + 1) % m_Count;
    return true;
}

MenuEffects::MenuEffects(SDL_Renderer* pRenderer, bool bInGame)
    :
    m_bInGame(bInGame),
    m_pRenderer(pRenderer),
    m_Phase(Phase_Menu),
    m_PhaseTime(0),
    m_ClawState(Claw_Waits),
    m_ClawTime(5000),
    m_ClawX(CLAW_PLACES[0]),
    m_ClawPlace(0),
    m_bClawMirrored(false),
    m_TitleLength(0),
    m_MusicTime(0),
    m_DrawnStep(-1)
{
    m_pRolls[0] = m_pRolls[1] = NULL;

    if (m_bInGame)
    {
        // Nella pausa le immagini hanno i colori del livello
        WapPal* pLevelPalette = g_pApp->GetCurrentPalette();
        for (int i = 1; i <= 19; i++)
        {
            m_Cursor.push_back(PidResourceLoader::LoadAndReturnImage(NumberedPath("/GAME/IMAGES/CURSOR/CURSOR%02d.PID", i).c_str(), pLevelPalette));
        }
        for (int i = 1; i <= 9; i++)
        {
            m_Coins.push_back(PidResourceLoader::LoadAndReturnImage(NumberedPath("/GAME/IMAGES/TREASURE/COINS/FRAME%03d.PID", i).c_str(), pLevelPalette));
        }
    }
    else
    {
        WapPal* pPalette = GetMenuPalette();
        const SDL_Color noColor = { 0, 0, 0, 0 };
        for (int i = 1; i <= 19; i++)
        {
            m_Cursor.push_back(PcxResourceLoader::LoadAndReturnImage(NumberedPath("/STATES/MENU/IMAGES/CURSOR/CURSOR%02d.PCX", i).c_str(), true, noColor));
        }
        for (int i = 1; i <= 9; i++)
        {
            m_Coins.push_back(PidResourceLoader::LoadAndReturnImage(NumberedPath("/STATES/MENU/IMAGES/COINS/FRAME%03d.PID", i).c_str(), pPalette));
        }
        for (int i = 1; i <= 18; i++)
        {
            m_Claw.push_back(PidResourceLoader::LoadAndReturnImage(NumberedPath("/STATES/MENU/IMAGES/CLAW/FRAME%03d.PID", i).c_str(), pPalette));
        }
        for (int i = 1; i <= 8; i++)
        {
            m_Sparkle.push_back(PidResourceLoader::LoadAndReturnImage(NumberedPath("/STATES/MENU/IMAGES/SPARKLE/FRAME%03d.PID", i).c_str(), pPalette));
        }
    }

    // La sciabola resta ferma un po' prima di luccicare di nuovo
    m_CursorAnimation.Start(0, (int)m_Cursor.size(), 100);
    m_CursorAnimation.m_FirstDuration = 800;
    m_CoinAnimation.Start(0, (int)m_Coins.size(), 100);
    m_ClawAnimation.Start(0, 10, 80);
    for (size_t i = 0; i < sizeof(SPARKLE_PLACES) / sizeof(SPARKLE_PLACES[0]); i++)
    {
        Sparkle sparkle;
        sparkle.m_Wait = 1000 + rand() % 4001;
        sparkle.m_Animation.Start(0, (int)m_Sparkle.size(), 100);
        m_Sparkles.push_back(sparkle);
    }
}

WapPal* MenuEffects::GetMenuPalette()
{
    static WapPal s_Palette;
    static bool s_bLoaded = false;
    if (!s_bLoaded)
    {
        s_bLoaded = true;
        shared_ptr<ResourceHandle> pMenu = LoadResource("/STATES/MENU/SCREENS/MENU.PCX");
        const uint8* pColors = (const uint8*)pMenu->GetDataBuffer() + pMenu->GetSize() - 768;
        for (int i = 0; i < 256; i++)
        {
            s_Palette.colors[i].r = pColors[i * 3];
            s_Palette.colors[i].g = pColors[i * 3 + 1];
            s_Palette.colors[i].b = pColors[i * 3 + 2];
            s_Palette.colors[i].a = i == 0 ? 0 : 255;   // il primo colore e' trasparente
        }
    }
    return &s_Palette;
}

// Libera le immagini
MenuEffects::~MenuEffects()
{
    for (int i = 0; i < 2; i++)
    {
        if (m_pRolls[i])
        {
            SDL_DestroyTexture(m_pRolls[i]);
        }
    }
}

// La prima volta mostra il titolo, poi solo la pergamena che si apre
void MenuEffects::Enter(bool bNew)
{
    static bool s_bTitleShown = false;

    if (!bNew)
    {
        SetPhase(Phase_Menu);
        return;
    }

    LoadParchment();
    if (!s_bTitleShown)
    {
        s_bTitleShown = true;
        m_pTitle = PcxResourceLoader::LoadAndReturnImage("/STATES/ATTRACT/SCREENS/TITLE.PCX");
        m_pTitleSound = WavResourceLoader::LoadAndReturnSound("/STATES/ATTRACT/SOUNDS/TITLE.WAV");
        SetPhase(Phase_TitleOpens);
    }
    else
    {
        SetPhase(Phase_MenuOpens);
    }
}

// Un tasto fa sparire subito il titolo
void MenuEffects::Skip()
{
    if (m_Phase == Phase_Title)
    {
        SetPhase(Phase_TitleFades);
    }
}

// Arrotola la pergamena, cambia pagina e la riapre
void MenuEffects::ChangePage(const std::string& from, const std::string& to, std::function<void()> onClosed, std::function<void()> onOpened)
{
    LoadParchment();
    m_FromPage = from;
    m_ToPage = to;
    m_OnClosed = onClosed;
    m_OnOpened = onOpened;
    if (m_pMusic)
    {
        g_pApp->GetAudio()->StopSound(m_pMusic.get());
        m_pMusic.reset();
    }
    SetPhase(Phase_PageCloses);
}

void MenuEffects::SetPhase(Phase phase)
{
    m_Phase = phase;
    m_PhaseTime = 0;

    switch (phase)
    {
        case Phase_TitleOpens:
            PlayMenuSound("/STATES/ATTRACT/SOUNDS/DELAYUNROLL.WAV");
            break;
        case Phase_Title:
        {
            // Un po' piu' forte degli altri
            SoundInfo titleSound("/STATES/ATTRACT/SOUNDS/TITLE.WAV");
            titleSound.soundVolume = 125;
            IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(titleSound)));
            // Il titolo resta finche' dura il suo suono
            int frequency = 44100, channels = 2;
            Uint16 format = AUDIO_S16SYS;
            Mix_QuerySpec(&frequency, &format, &channels);
            const int bytesPerSecond = frequency * channels * SDL_AUDIO_BITSIZE(format) / 8;
            m_TitleLength = m_pTitleSound && bytesPerSecond > 0 ?
                (uint32)(m_pTitleSound->alen * 1000.0 / bytesPerSecond) : 3000;
            break;
        }
        case Phase_TitleCloses:
            g_pApp->GetAudio()->StopSound(m_pTitleSound.get());
            PlayMenuSound("/STATES/ATTRACT/SOUNDS/ROLLUP.WAV");
            break;
        case Phase_MenuOpens:
            m_pTitle.reset();
            m_pTitleSound.reset();
            PlayMenuSound("/STATES/MENU/SOUNDS/UNROLL.WAV");
            break;
        case Phase_PageCloses:
            PlayMenuSound(("/STATES/" + m_FromPage + "/SOUNDS/ROLLUP.WAV").c_str());
            break;
        case Phase_PageOpens:
            PlayMenuSound(("/STATES/" + m_ToPage + "/SOUNDS/UNROLL.WAV").c_str());
            break;
        case Phase_Menu:
            // Le altre pagine hanno la loro musica, o nessuna
            if (m_ToPage.empty() || m_ToPage == "MENU")
            {
                StartMusic();
            }
            break;
        default:
            break;
    }
}

void MenuEffects::PlayMenuSound(const char* pSound)
{
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(SoundInfo(pSound))));
}

// Fa partire la musica del menu. La prima volta c'e' anche il suono d'inizio
void MenuEffects::StartMusic()
{
    static bool s_bIntroPlayed = false;
    if (!s_bIntroPlayed)
    {
        s_bIntroPlayed = true;
        PlayMenuSound("/STATES/MENU/SOUNDS/INTRO.WAV");
    }

    const char* const pMusic = "/STATES/MENU/SOUNDS/MENUBED.WAV";
    SoundInfo soundInfo(pMusic);
    soundInfo.loops = -1;
    soundInfo.soundVolume = 0;
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(soundInfo)));
    m_pMusic = WavResourceLoader::LoadAndReturnSound(pMusic);
    m_MusicTime = 0;
}

// Alza piano la musica del menu
void MenuEffects::UpdateMusic(uint32 msDiff)
{
    if (!m_pMusic || m_MusicTime >= MUSIC_FADE_TIME)
    {
        return;
    }
    m_MusicTime = (std::min)(MUSIC_FADE_TIME, m_MusicTime + (int)msDiff);
    const int percent = MUSIC_VOLUME * m_MusicTime / MUSIC_FADE_TIME;
    const int volume = g_pApp->GetAudio()->GetSoundVolume() * percent / 100;
    Mix_VolumeChunk(m_pMusic.get(), (int)(Audio::PercentToGain(volume) * MIX_MAX_VOLUME));
}

void MenuEffects::Update(uint32 msDiff)
{
    m_PhaseTime += msDiff;
    switch (m_Phase)
    {
        case Phase_TitleOpens:
            if (m_PhaseTime >= ROLL_TIME) SetPhase(Phase_Title);
            return;
        case Phase_Title:
            if (m_PhaseTime >= m_TitleLength) SetPhase(Phase_TitleCloses);
            return;
        case Phase_TitleFades:
            if (m_pTitleSound)
            {
                const int percent = 100 - (std::min)(100, (int)(m_PhaseTime * 100 / TITLE_FADE_TIME));
                const int volume = g_pApp->GetAudio()->GetSoundVolume() * 125 / 100 * percent / 100;
                Mix_VolumeChunk(m_pTitleSound.get(), (int)(Audio::PercentToGain(volume) * MIX_MAX_VOLUME));
            }
            if (m_PhaseTime >= TITLE_FADE_TIME) SetPhase(Phase_TitleCloses);
            return;
        case Phase_TitleCloses:
            if (m_PhaseTime >= ROLL_TIME) SetPhase(Phase_MenuOpens);
            return;
        case Phase_MenuOpens:
            if (m_PhaseTime >= ROLL_TIME) SetPhase(Phase_Menu);
            return;
        case Phase_PageCloses:
            if (m_PhaseTime >= ROLL_TIME)
            {
                m_OnClosed();
                SetPhase(Phase_PageOpens);
            }
            return;
        case Phase_PageOpens:
            if (m_PhaseTime >= ROLL_TIME)
            {
                SetPhase(Phase_Menu);
                m_OnOpened();
            }
            return;
        case Phase_Menu:
            break;
    }

    // Durante l'aiuto e i titoli il resto del menu non c'e'
    if (!m_ToPage.empty() && m_ToPage != "MENU")
    {
        return;
    }

    m_CursorAnimation.Advance(msDiff);
    m_CoinAnimation.Advance(msDiff);
    if (m_bInGame)
    {
        return;
    }

    UpdateMusic(msDiff);
    for (Sparkle& sparkle : m_Sparkles)
    {
        if (sparkle.m_Wait > (int)msDiff)
        {
            sparkle.m_Wait -= msDiff;
        }
        else
        {
            sparkle.m_Wait = 0;
            sparkle.m_Animation.Advance(msDiff);
        }
    }
    UpdateClaw(msDiff);
}

void MenuEffects::UpdateClaw(uint32 msDiff)
{
    if (m_ClawState != Claw_Chooses)
    {
        m_ClawTime = max(0, m_ClawTime - (int)msDiff);
    }

    switch (m_ClawState)
    {
        case Claw_Waits:
            if (m_ClawTime == 0)
            {
                m_ClawState = Claw_Chooses;
            }
            return;

        case Claw_Chooses:
        {
            int place = rand() & 3;
            if (place == m_ClawPlace)
            {
                place = place < 3 ? place + 1 : place - 1;
            }
            const int distance = CLAW_PLACES[place] - CLAW_PLACES[m_ClawPlace];
            m_bClawMirrored = distance <= 0;
            m_ClawTime = abs(distance) * 5;
            m_ClawPlace = place;
            m_ClawState = Claw_Walks;
            return;
        }

        case Claw_Walks:
        {
            const int target = CLAW_PLACES[m_ClawPlace];
            const int step = (int)ceil(msDiff * CLAW_SPEED);
            m_ClawX = m_bClawMirrored ? max(target, m_ClawX - step) : (std::min)(target, m_ClawX + step);
            if (m_ClawX == target || m_ClawTime == 0)
            {
                m_ClawTime = 10000 + rand() % 15001;
                // Da fermo guarda verso il centro
                if (m_ClawPlace == 1)
                {
                    m_bClawMirrored = false;
                }
                else if (m_ClawPlace == 2)
                {
                    m_bClawMirrored = true;
                }
                m_ClawAnimation.Start(10, 8, 110);
                m_ClawState = Claw_Stands;
            }
            break;
        }

        case Claw_Stands:
            if (m_ClawTime == 0)
            {
                m_ClawAnimation.Start(0, 10, 80);
                m_ClawState = Claw_Chooses;
            }
            break;
    }

    // Un passo ogni cinque immagini
    if (m_ClawAnimation.Advance(msDiff))
    {
        if (m_ClawAnimation.GetImage() == 4)
        {
            PlayMenuSound("/STATES/MENU/SOUNDS/CLAW/LEFTFOOT1.WAV");
        }
        else if (m_ClawAnimation.GetImage() == 9)
        {
            PlayMenuSound("/STATES/MENU/SOUNDS/CLAW/RIGHTFOOT1.WAV");
        }
    }
}

//-----------------------------------------------------------------------------
// Pergamena
//-----------------------------------------------------------------------------

void MenuEffects::LoadParchment()
{
    if (!m_Paper.empty())
    {
        return;
    }

    // Servono i numeri dei colori, non i colori: la luce sui rotoli si legge da una tabella
    shared_ptr<ResourceHandle> pPaper = LoadResource("/STATES/ROLLER/SCREENS/PAPER.PCX");
    const uint8* pData = (const uint8*)pPaper->GetDataBuffer();
    const uint32 dataEnd = pPaper->GetSize() - 768;
    m_Paper.reserve(PAGE_WIDTH * (PAGE_HEIGHT + 1));
    for (uint32 pos = 128; pos < dataEnd && m_Paper.size() < (size_t)PAGE_WIDTH * PAGE_HEIGHT;)
    {
        const uint8 value = pData[pos++];
        if ((value & 0xC0) == 0xC0 && pos < dataEnd)
        {
            m_Paper.insert(m_Paper.end(), value & 0x3F, pData[pos++]);
        }
        else
        {
            m_Paper.push_back(value);
        }
    }
    // Una riga in piu': vicino al bordo destro il rotolo legge oltre la fine della riga
    m_Paper.resize(PAGE_WIDTH * (PAGE_HEIGHT + 1), 0);

    for (int i = 0; i < 256; i++)
    {
        const uint8* pColor = pData + dataEnd + i * 3;
        m_PaperColors[i] = 0xFF000000u | (pColor[0] << 16) | (pColor[1] << 8) | pColor[2];
    }

    shared_ptr<ResourceHandle> pLights = LoadResource("/STATES/ROLLER/PALETTES/ROLLER.CLT");
    const uint8* pTable = (const uint8*)pLights->GetDataBuffer() + 4;
    m_Lights.assign(pTable, pTable + 256 * 64);

    for (int i = 0; i < ROLL_WIDTH; i++)
    {
        m_RollColumns.push_back((int)(acos((double)(i - ROLL_RADIUS) / ROLL_RADIUS) * ROLL_RADIUS));
        m_RollLights.push_back(16 - (int)(sin((double)i / ROLL_WIDTH * 3.14) * -32.0));
    }

    for (int i = 0; i < 2; i++)
    {
        m_pRolls[i] = SDL_CreateTexture(m_pRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, ROLL_WIDTH, PAGE_HEIGHT);
        if (m_pRolls[i])
        {
            SDL_SetTextureBlendMode(m_pRolls[i], SDL_BLENDMODE_BLEND);
        }
    }
}

bool MenuEffects::IsRolling() const
{
    return m_Phase != Phase_Menu && m_Phase != Phase_Title && m_Phase != Phase_TitleFades;
}

// Quanto sono lontani dal centro i due rotoli
int MenuEffects::GetParchmentStep() const
{
    const int step = (int)(std::min)(m_PhaseTime, ROLL_TIME) * ROLL_STEPS / ROLL_TIME;
    return m_Phase == Phase_TitleCloses || m_Phase == Phase_PageCloses ? ROLL_STEPS - step : step;
}

bool MenuEffects::GetVisiblePart(int& left, int& right) const
{
    left = 0;
    right = PAGE_WIDTH;
    if (IsRolling())
    {
        const int step = GetParchmentStep();
        left = PAGE_WIDTH / 2 - step;
        right = PAGE_WIDTH / 2 + step;
        // Agli orli la pagina si vede gia' sotto il rotolo che finisce
        if (ROLL_STEPS - step <= ROLL_EDGE)
        {
            left -= ROLL_WIDTH;
            right += ROLL_WIDTH;
        }
    }
    return right > left;
}

void MenuEffects::RenderParchment(const Point& scale)
{
    const int step = GetParchmentStep();
    const int places[2] = { PAGE_WIDTH / 2 - step - ROLL_WIDTH, PAGE_WIDTH / 2 + step };
    const int toEdge = ROLL_STEPS - step;

    for (int roll = 0; roll < 2; roll++)
    {
        if (m_pRolls[roll] == NULL)
        {
            continue;
        }

        if (step != m_DrawnStep)
        {
            // Colonne coperte dalla carta: vicino all'orlo il rotolo si consuma
            int first = 0;
            int last = ROLL_WIDTH;
            if (toEdge <= ROLL_EDGE)
            {
                const int part = toEdge * ROLL_WIDTH / ROLL_EDGE;
                (roll == 0 ? last : first) = roll == 0 ? part : ROLL_WIDTH - part;
            }

            void* pPixels;
            int pitch;
            if (SDL_LockTexture(m_pRolls[roll], NULL, &pPixels, &pitch) != 0)
            {
                continue;
            }
            for (int y = 0; y < PAGE_HEIGHT; y++)
            {
                uint32* pRow = (uint32*)((uint8*)pPixels + y * pitch);
                const uint8* pPaper = &m_Paper[y * PAGE_WIDTH + places[roll]];
                for (int i = 0; i < ROLL_WIDTH; i++)
                {
                    pRow[i] = i >= first && i < last ?
                        m_PaperColors[m_Lights[pPaper[m_RollColumns[i]] * 64 + m_RollLights[i]]] : 0;
                }
            }
            SDL_UnlockTexture(m_pRolls[roll]);
        }

        SDL_Rect rect;
        rect.x = (int)(places[roll] * scale.x);
        rect.y = 0;
        rect.w = (int)((places[roll] + ROLL_WIDTH) * scale.x) - rect.x;
        rect.h = (int)(PAGE_HEIGHT * scale.y);
        SDL_RenderCopy(m_pRenderer, m_pRolls[roll], NULL, &rect);
    }
    m_DrawnStep = step;
}

//-----------------------------------------------------------------------------
// Disegno
//-----------------------------------------------------------------------------

void MenuEffects::RenderImage(const Point& scale, Image* pImage, int x, int y, bool bMirrored)
{
    if (pImage == NULL)
    {
        return;
    }
    const int width = pImage->GetWidth();
    const int height = pImage->GetHeight();
    const int offsetX = bMirrored ? -pImage->GetOffsetX() : pImage->GetOffsetX();
    SDL_Rect rect;
    rect.x = (int)((x - width / 2 + offsetX) * scale.x);
    rect.y = (int)((y - height / 2 + pImage->GetOffsetY()) * scale.y);
    rect.w = (int)(width * scale.x);
    rect.h = (int)(height * scale.y);
    SDL_RenderCopyEx(m_pRenderer, pImage->GetTexture(), NULL, &rect, 0, NULL, bMirrored ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void MenuEffects::RenderSmallText(const Point& scale)
{
    struct Text { const char* const* m_pRows; int m_RowsCount; int m_X; int m_Y; };
    static const Text s_Texts[] =
    {
        { PLAYER_TEXT, (int)(sizeof(PLAYER_TEXT) / sizeof(PLAYER_TEXT[0])), 6, 456 },
        { VERSION_TEXT, (int)(sizeof(VERSION_TEXT) / sizeof(VERSION_TEXT[0])), 607, 456 }
    };

    // Il nome di chi gioca. Quello di partenza e' disegnato punto per punto
    const std::string& name = Players::GetCurrent().name;
    const bool bOtherName = name != Players::DEFAULT_NAME;
    if (bOtherName)
    {
        DialogText::Render(m_pRenderer, scale, name, 7, 455, SDL_Color{ 0, 0, 0, 255 }, true);
        DialogText::Render(m_pRenderer, scale, name, 6, 454, SDL_Color{ 255, 255, 255, 255 }, true);
    }

    // Prima l'ombra, un punto piu' in la'
    for (int shadow = 1; shadow >= 0; shadow--)
    {
        const Uint8 light = shadow ? 0 : 255;
        SDL_SetRenderDrawColor(m_pRenderer, light, light, light, 255);
        for (const Text& text : s_Texts)
        {
            if (bOtherName && &text == &s_Texts[0])
            {
                continue;
            }
            for (int row = 0; row < text.m_RowsCount; row++)
            {
                const char* pRow = text.m_pRows[row];
                for (int column = 0; pRow[column] != '\0';)
                {
                    if (pRow[column] == ' ')
                    {
                        column++;
                        continue;
                    }
                    int end = column;
                    while (pRow[end] == '#')
                    {
                        end++;
                    }
                    const int y = text.m_Y + row + shadow;
                    SDL_Rect rect;
                    rect.x = (int)((text.m_X + column + shadow) * scale.x);
                    rect.y = (int)(y * scale.y);
                    rect.w = (int)((text.m_X + end + shadow) * scale.x) - rect.x;
                    rect.h = (int)((y + 1) * scale.y) - rect.y;
                    SDL_RenderFillRect(m_pRenderer, &rect);
                    column = end;
                }
            }
        }
    }
    SDL_SetRenderDrawColor(m_pRenderer, 0, 0, 0, 255);
}

// Disegna quello che si muove. In pausa restano solo le monete accanto alla voce scelta
void MenuEffects::Render(const Point& scale, const SDL_Rect& items, const SDL_Rect& chosen, bool bNarrow)
{
    if (IsRolling())
    {
        RenderParchment(scale);
        return;
    }
    if (m_Phase != Phase_Menu)
    {
        return;
    }

    if (!m_bInGame)
    {
        RenderSmallText(scale);
    }

    for (size_t i = 0; !m_bInGame && i < m_Sparkles.size(); i++)
    {
        RenderImage(scale, m_Sparkle[m_Sparkles[i].m_Animation.GetImage()].get(), SPARKLE_PLACES[i][0], SPARKLE_PLACES[i][1]);
    }

    if (chosen.w > 0)
    {
        const SDL_Rect& around = bNarrow ? chosen : items;
        const int distance = bNarrow ? 18 : 30;
        const int y = chosen.y + (bNarrow ? 14 : 17);
        Image* pCoin = m_Coins[m_CoinAnimation.GetImage()].get();
        RenderImage(scale, pCoin, around.x - distance, y);
        RenderImage(scale, pCoin, around.x + around.w + distance, y);
    }

    if (!m_bInGame)
    {
        RenderImage(scale, m_Claw[m_ClawAnimation.GetImage()].get(), m_ClawX, CLAW_Y, m_bClawMirrored);
    }

}

void MenuEffects::RenderCursor(const Point& scale)
{
#ifndef VITA
    if (m_Phase != Phase_Menu)
    {
        return;
    }
    // La punta della sciabola e' il punto che clicca
    int x, y;
    SDL_GetMouseState(&x, &y);
    g_pApp->MapWindowPointToFrame(&x, &y);
    Image* pCursor = m_Cursor[m_CursorAnimation.GetImage()].get();
    if (pCursor)
    {
        const int offsetX = m_bInGame ? (int)scale.x : 0;
        SDL_Rect rect = { x + offsetX, y, (int)(pCursor->GetWidth() * scale.x), (int)(pCursor->GetHeight() * scale.y) };
        SDL_RenderCopy(m_pRenderer, pCursor->GetTexture(), NULL, &rect);
    }
#endif
}
