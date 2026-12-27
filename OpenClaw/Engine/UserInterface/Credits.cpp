#include "Credits.h"
#include "SystemFont.h"

#include "../GameApp/BaseGameApp.h"
#include "../Audio/Audio.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"
#include "../Graphics2D/Image.h"
#include "../Language/Captions.h"
#include "../Language/Language.h"
#include "../Resource/ResourceCache.h"
#include "../Resource/ResourceMgr.h"
#include "../Resource/Loaders/PngLoader.h"
#include "../Util/Util.h"

static const char* const TEXT_FILE = "/STATES/CREDITS/CREDITS.TXT";
static const char* const MUSIC = "/STATES/CREDITS/MUSIC/PLAY.XMI";
static const char* const DANCE_MUSIC = "/GAME/MUSIC/MONOLITH.XMI";
static const char* const DANCE_TEXT = "Now is the time at Monolith when we dance";

static const int PAGE_WIDTH = 640;
static const int PAGE_HEIGHT = 480;
static const int TEXT_LEFT = 50;
static const int TEXT_RIGHT = 590;
static const int ROW_HEIGHT = 16;
static const double SPEED = 0.025;          // punti al millesimo: uno schermo in 19,2 secondi
static const int FAST = 12;                 // con giu' o su tenuti
static const int NAME_TIME = 8000;          // quanto resta fermo l'ultimo nome
static const int LONG_GAP_ROWS = 24;

static const int DANCE_CORNER = 100;
static const int DANCE_LENGTH = 85300;      // quanto dura la sua musica
static const int DANCE_TEXT_TIME = 3000;
static const int DANCE_COLOR_TIME = 300;

//=================================================================================================
// Carattere "System"
//=================================================================================================

static const SystemLetter& GetLetter(unsigned int code)
{
    for (const SystemLetter& letter : SYSTEM_LETTERS)
    {
        if (letter.code == code)
        {
            return letter;
        }
    }
    return SYSTEM_LETTERS['?' - ' '];
}

// Le lettere di un testo in UTF-8. Nel carattere ci sono quelle fino al numero 255
static std::vector<const SystemLetter*> GetLetters(const std::string& text)
{
    std::vector<const SystemLetter*> letters;
    for (size_t i = 0; i < text.size(); i++)
    {
        unsigned int code = (unsigned char)text[i];
        if ((code & 0xE0) == 0xC0 && i + 1 < text.size())
        {
            code = ((code & 0x1F) << 6) | ((unsigned char)text[++i] & 0x3F);
        }
        letters.push_back(&GetLetter(code));
    }
    return letters;
}

// Larghezza del testo
static int GetTextWidth(const std::string& text)
{
    int width = 0;
    for (const SystemLetter* pLetter : GetLetters(text))
    {
        width += pLetter->width;
    }
    return width;
}

static SDL_Texture* CreateTextTexture(SDL_Renderer* pRenderer, const std::string& text)
{
    // Una lettera puo' sporgere un poco dalla sua larghezza
    SDL_Surface* pSurface = Util::CreateRGBSurface(0, GetTextWidth(text) + 16, ROW_HEIGHT, 32);
    if (pSurface == NULL)
    {
        return NULL;
    }
    int left = 0;
    for (const SystemLetter* pLetter : GetLetters(text))
    {
        for (int y = 0; y < ROW_HEIGHT; y++)
        {
            uint32* pRow = (uint32*)((uint8*)pSurface->pixels + y * pSurface->pitch);
            for (int x = 0; x < 16; x++)
            {
                if (pLetter->rows[y] & (0x8000 >> x))
                {
                    pRow[left + x] = 0xFFFFFFFF;
                }
            }
        }
        left += pLetter->width;
    }
    SDL_Texture* pTexture = SDL_CreateTextureFromSurface(pRenderer, pSurface);
    SDL_FreeSurface(pSurface);
    return pTexture;
}

//=================================================================================================
// Preparazione
//=================================================================================================

Credits::Credits(SDL_Renderer* pRenderer)
    :
    m_pRenderer(pRenderer),
    m_Height(0),
    m_NameMiddle(0),
    m_bRunning(false),
    m_Position(0),
    m_Direction(0),
    m_WaitTime(0),
    m_bDance(false),
    m_DanceTime(0),
    m_ColorTime(0),
    m_Color(COLOR_WHITE)
{
    AddOriginalText();
}

Credits::~Credits()
{
    FreeTextures();
}

void Credits::AddOriginalText()
{
    Resource resource(TEXT_FILE);
    shared_ptr<ResourceHandle> pHandle = g_pApp->GetResourceMgr()->VGetHandle(&resource, ORIGINAL_RESOURCE);
    if (!pHandle)
    {
        LOG_ERROR("Mancano i titoli del gioco");
        return;
    }
    const std::string text(pHandle->GetDataBuffer(), pHandle->GetSize());

    int emptyRows = 0;
    int longGaps = 0;
    size_t start = 0;
    while (start < text.size())
    {
        // Il testo del gioco ha un lungo vuoto prima di "More Special Thanx" e un altro dopo, seguito da frasi
        // nascoste: i ringraziamenti vanno in questo secondo vuoto
        if (emptyRows == LONG_GAP_ROWS && ++longGaps == 2)
        {
            AddThanks();
        }
        size_t end = (std::min)(text.find('\n', start), text.size());
        std::string line = text.substr(start, end - start);
        start = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\0'))
        {
            line.pop_back();
        }
        emptyRows = line.empty() ? emptyRows + 1 : 0;
        // Le righe lunghe vanno a capo fra due parole
        do
        {
            std::string part = line;
            while (GetTextWidth(part) > TEXT_RIGHT - TEXT_LEFT && part.find(' ') != std::string::npos)
            {
                part.erase(part.rfind(' '));
            }
            line.erase(0, (std::min)(line.size(), part.size() + 1));
            if (!part.empty())
            {
                m_Rows.push_back({ m_Height, TEXT_LEFT, part, nullptr, ROW_HEIGHT });
            }
            m_Height += ROW_HEIGHT;
        } while (!line.empty());
    }
    if (m_NameMiddle == 0)
    {
        AddThanks();
    }
}

void Credits::AddCentered(const std::string& text)
{
    m_Rows.push_back({ m_Height, (PAGE_WIDTH - GetTextWidth(text)) / 2, text, nullptr, ROW_HEIGHT });
    m_Height += ROW_HEIGHT;
}

// Con le lettere dorate del menu
void Credits::AddTitle(const std::string& text, bool bBig)
{
    CaptionRequest request;
    request.font = bBig ? CaptionFont_Big : CaptionFont_Normal;
    request.text = text;
    // In un'edizione tradotta le immagini hanno altre lettere: si scrive semplice
    shared_ptr<Image> pImage = Language::CanTranslate() ? Captions::Create(request) : nullptr;
    if (!pImage)
    {
        AddCentered(text);
        return;
    }
    m_Rows.push_back({ m_Height + pImage->GetOffsetY(), (PAGE_WIDTH - pImage->GetWidth()) / 2, "", pImage, pImage->GetHeight() });
    m_Height += pImage->GetHeight();
}

// Le foto che gli autori di OpenClaw hanno messo nel loro progetto
void Credits::AddPhotos()
{
    static const struct { const char* pImage; const char* pName; int x; } PHOTOS[] =
    {
        { "/CREDITS/CREDITS_JA.PNG", "Petr Jasicek", 60 },
        { "/CREDITS/CREDITS_PAVEL.PNG", "Pavel L\xC3\xB6" "bl", 330 }
    };
    int height = 0;
    for (const auto& photo : PHOTOS)
    {
        shared_ptr<Image> pImage = PngResourceLoader::LoadAndReturnImage(photo.pImage);
        if (!pImage)
        {
            continue;
        }
        const int center = photo.x + pImage->GetWidth() / 2;
        m_Rows.push_back({ m_Height, photo.x, "", pImage, pImage->GetHeight() });
        m_Rows.push_back({ m_Height + pImage->GetHeight() + 8, center - GetTextWidth(photo.pName) / 2, photo.pName, nullptr, ROW_HEIGHT });
        height = (std::max)(height, pImage->GetHeight() + 8 + ROW_HEIGHT);
    }
    m_Height += height;
}

void Credits::AddThanks()
{
    static const int SPACE = 24;
    // Chi ha lavorato al progetto madre, e chi alle copie da cui abbiamo preso altre parti
    static const char* const OPENCLAW[] = { "RicoRodriges", "Denis Papec", "BakasuraRCE", "valpackett", "krzema12" };
    static const char* const FORKS[] = { "Adrian Ratiu", "Mateusz Skowron", "synaps33" };

    m_Height += SPACE * 2;
    AddTitle(Tr("THANKS TO"), true);
    AddTitle(Tr("THE PROGRAMMERS"), true);
    m_Height += SPACE;
    AddCentered(Tr("OpenClaw, Captain Claw written again from scratch"));
    AddCentered("github.com/pjasicek/OpenClaw");
    m_Height += SPACE;
    AddPhotos();
    m_Height += SPACE;
    for (const char* pName : OPENCLAW)
    {
        AddCentered(pName);
    }
    m_Height += SPACE * 2;
    AddCentered(Tr("Further improvements"));
    m_Height += SPACE / 2;
    for (const char* pName : FORKS)
    {
        AddCentered(pName);
    }
    m_Height += SPACE * 2;
    AddCentered(Tr("The first version for PlayStation Vita"));
    m_Height += SPACE / 2;
    AddCentered("theheroGAC");
    m_Height += SPACE * 2;
    AddCentered(Tr("Free software under the GNU GPL 3 license"));
    AddCentered("github.com/figarocool/OpenClaw-Vita");
    m_Height += PAGE_HEIGHT / 2;

    AddTitle(Tr("PORTING COMPLETED BY"), false);
    m_Height += SPACE / 2;
    AddTitle("STEFANO BASILE", true);
    m_NameMiddle = m_Height - m_Rows.back().height / 2;
    m_Height += PAGE_HEIGHT;
}

//=================================================================================================
// Movimento
//=================================================================================================

static void PlayMusic(const char* pMusic, bool bLoop)
{
    SoundInfo music(pMusic);
    music.isMusic = true;
    music.loops = bLoop ? -1 : 0;
    IEventMgr::Get()->VTriggerEvent(IEventDataPtr(new EventData_Request_Play_Sound(music)));
}

// Fa partire i titoli di coda con la loro musica
void Credits::Start()
{
    m_bRunning = true;
    m_bDance = false;
    m_Position = 0;
    m_Direction = 0;
    m_WaitTime = 0;
    m_Color = COLOR_WHITE;
    PlayMusic(MUSIC, true);
}

// Ferma titoli e musica
void Credits::Stop()
{
    if (m_bRunning)
    {
        m_bRunning = false;
        g_pApp->GetAudio()->StopMusic();
    }
}

// Accende o spegne il balletto, con la sua musica
void Credits::ToggleDance()
{
    m_bDance = !m_bDance;
    m_DanceTime = 0;
    m_ColorTime = 0;
    m_Color = COLOR_WHITE;
    PlayMusic(m_bDance ? DANCE_MUSIC : MUSIC, !m_bDance);
}

void Credits::Update(uint32 msDiff)
{
    if (!m_bRunning)
    {
        return;
    }

    if (m_bDance)
    {
        m_DanceTime += msDiff;
        m_ColorTime -= msDiff;
        if (m_DanceTime >= DANCE_LENGTH)
        {
            ToggleDance();
        }
        else if (m_ColorTime <= 0)
        {
            m_ColorTime = DANCE_COLOR_TIME;
            m_Color = { (Uint8)(rand() & 0xFF), (Uint8)(rand() & 0xFF), (Uint8)(rand() & 0xFF), 255 };
        }
    }

    const double namePosition = PAGE_HEIGHT / 2 + m_NameMiddle;
    if (m_Position == namePosition && m_Direction >= 0 && m_WaitTime < NAME_TIME)
    {
        m_WaitTime += msDiff;
        return;
    }
    const double step = msDiff * SPEED * (m_Direction == 0 ? 1 : m_Direction * FAST);
    const bool bBefore = m_Position < namePosition;
    m_Position = (std::max)(0.0, m_Position + step);
    if (bBefore && m_Position >= namePosition)
    {
        m_Position = namePosition;
        m_WaitTime = 0;
    }
    // Finiti i titoli si ricomincia
    if (m_Position >= PAGE_HEIGHT + m_Height)
    {
        m_Position = 0;
    }
}

// Su e giu' fanno scorrere i titoli. Un clic nell'angolo accende il balletto
bool Credits::OnEvent(const SDL_Event& evt, const Point& scale)
{
    if (evt.type == SDL_KEYDOWN || evt.type == SDL_KEYUP)
    {
        const int direction = evt.key.keysym.sym == SDLK_DOWN ? 1 : evt.key.keysym.sym == SDLK_UP ? -1 : 0;
        if (direction == 0)
        {
            return false;
        }
        if (evt.type == SDL_KEYDOWN)
        {
            m_Direction = direction;
        }
        else if (m_Direction == direction)
        {
            m_Direction = 0;
        }
        return true;
    }
    if (evt.type == SDL_MOUSEBUTTONDOWN && m_bRunning &&
        evt.button.x < DANCE_CORNER * scale.x && evt.button.y < DANCE_CORNER * scale.y)
    {
        ToggleDance();
        return true;
    }
    return false;
}

//=================================================================================================
// Disegno
//=================================================================================================

SDL_Texture* Credits::GetRowTexture(size_t row)
{
    auto findIt = m_Textures.find(row);
    if (findIt == m_Textures.end())
    {
        findIt = m_Textures.insert(std::make_pair(row, CreateTextTexture(m_pRenderer, m_Rows[row].text))).first;
    }
    return findIt->second;
}

// Libera le immagini dei titoli
void Credits::FreeTextures()
{
    for (auto& texture : m_Textures)
    {
        SDL_DestroyTexture(texture.second);
    }
    m_Textures.clear();
}

// Scrive una riga nel punto dato
void Credits::DrawText(const std::string& text, int x, int y, const Point& scale)
{
    SDL_Texture* pTexture = CreateTextTexture(m_pRenderer, text);
    if (pTexture)
    {
        const SDL_Rect rect = { (int)(x * scale.x), (int)(y * scale.y), (int)((GetTextWidth(text) + 16) * scale.x), (int)(ROW_HEIGHT * scale.y) };
        SDL_RenderCopy(m_pRenderer, pTexture, NULL, &rect);
        SDL_DestroyTexture(pTexture);
    }
}

// Disegna solo le righe che si vedono. Quelle uscite dallo schermo liberano la memoria
void Credits::Render(const Point& scale)
{
    if (!m_bRunning)
    {
        return;
    }

    for (size_t i = 0; i < m_Rows.size(); i++)
    {
        const Row& row = m_Rows[i];
        const double y = PAGE_HEIGHT + row.y - m_Position;
        if (y <= -row.height || y >= PAGE_HEIGHT)
        {
            auto oldIt = m_Textures.find(i);
            if (oldIt != m_Textures.end())
            {
                SDL_DestroyTexture(oldIt->second);
                m_Textures.erase(oldIt);
            }
            continue;
        }

        SDL_Texture* pTexture = row.pImage ? row.pImage->GetTexture() : GetRowTexture(i);
        if (pTexture == NULL)
        {
            continue;
        }
        const int width = row.pImage ? row.pImage->GetWidth() : GetTextWidth(row.text) + 16;
        if (!row.pImage)
        {
            SDL_SetTextureColorMod(pTexture, m_Color.r, m_Color.g, m_Color.b);
        }
        const SDL_Rect rect = { (int)(row.x * scale.x), (int)floor(y * scale.y), (int)(width * scale.x), (int)(row.height * scale.y) };
        SDL_RenderCopy(m_pRenderer, pTexture, NULL, &rect);
    }

    if (m_bDance && m_DanceTime < DANCE_TEXT_TIME)
    {
        DrawText(DANCE_TEXT, (PAGE_WIDTH - GetTextWidth(DANCE_TEXT)) / 2, (PAGE_HEIGHT - ROW_HEIGHT) / 2, scale);
    }
}
