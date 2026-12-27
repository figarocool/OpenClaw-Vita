#include "Dialogs.h"

#include <numeric>
#include "MenuEffects.h"

#include <algorithm>
#include <list>

#include "../GameApp/BaseGameApp.h"
#include "../Graphics2D/Image.h"
#include "../Resource/ResourceMgr.h"
#include "../Resource/Loaders/PcxLoader.h"
#include "../Resource/Loaders/PidLoader.h"

// Unita' delle finestre di Windows con il carattere del gioco
static const double UNIT_X = 1.5;
static const double UNIT_Y = 1.625;

static const int BORDER = 2;
static const int ROW_HEIGHT = 13;
static const int FONT_SIZE = 11;
static const int COMBO_HEIGHT = 20;
static const int SCROLL_WIDTH = 17;
static const char* const STONE_IMAGE = "/STATES/DIALOGS/IMAGES/EDITPLAYERS/001_BACK.PID";
static const char* const FONT_FILE = "/FONTS/DIALOG.TTF";

static const SDL_Color COLOR_TEXT = { 0, 0, 0, 255 };
static const SDL_Color COLOR_LIGHT = { 255, 255, 255, 255 };
static const SDL_Color COLOR_EDGE = { 160, 160, 160, 255 };
static const SDL_Color COLOR_DARK = { 105, 105, 105, 255 };
static const SDL_Color COLOR_BLACK_EDGE = { 0, 0, 0, 255 };
static const SDL_Color COLOR_DISABLED = { 109, 109, 109, 255 };
static const SDL_Color COLOR_SELECTED = { 13, 163, 232, 255 };
static const SDL_Color COLOR_PLAIN = { 212, 208, 200, 255 };

//=================================================================================================
// Scritte
//=================================================================================================

namespace DialogText
{
    // Le scritte gia' disegnate restano pronte: rifarle a ogni fotogramma costerebbe troppo sulla Vita
    struct CachedText
    {
        std::string m_Text;
        int m_Size;
        bool m_bBold;
        SDL_Texture* m_pTexture;
        int m_Width;
        int m_Height;
    };
    static std::list<CachedText> s_Cache;
    static const size_t CACHE_SIZE = 120;

    static TTF_Font* GetFont(int size)
    {
        static std::map<int, TTF_Font*> s_Fonts;
        auto findIt = s_Fonts.find(size);
        if (findIt != s_Fonts.end())
        {
            return findIt->second;
        }

        // Il file del carattere deve restare in memoria finche' lo si usa
        static shared_ptr<ResourceHandle> s_pFile;
        if (!s_pFile)
        {
            Resource resource(FONT_FILE);
            s_pFile = g_pApp->GetResourceMgr()->VGetHandle(&resource, CUSTOM_RESOURCE);
        }
        TTF_Font* pFont = NULL;
        if (s_pFile)
        {
            pFont = TTF_OpenFontRW(SDL_RWFromConstMem(s_pFile->GetDataBuffer(), s_pFile->GetSize()), 1, size);
        }
        if (pFont == NULL)
        {
            LOG_ERROR("Manca il carattere delle finestre: " + std::string(TTF_GetError()));
            pFont = g_pApp->GetConsoleFont();
        }
        s_Fonts[size] = pFont;
        return pFont;
    }

    static const CachedText* GetTexture(SDL_Renderer* pRenderer, const std::string& text, int size, bool bBold)
    {
        for (auto it = s_Cache.begin(); it != s_Cache.end(); ++it)
        {
            if (it->m_Size == size && it->m_bBold == bBold && it->m_Text == text)
            {
                s_Cache.splice(s_Cache.begin(), s_Cache, it);
                return &s_Cache.front();
            }
        }

        TTF_Font* pFont = GetFont(size);
        TTF_SetFontStyle(pFont, bBold ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
        SDL_Surface* pSurface = TTF_RenderUTF8_Blended(pFont, text.c_str(), COLOR_LIGHT);
        TTF_SetFontStyle(pFont, TTF_STYLE_NORMAL);
        if (pSurface == NULL)
        {
            return NULL;
        }
        CachedText cached = { text, size, bBold, SDL_CreateTextureFromSurface(pRenderer, pSurface), pSurface->w, pSurface->h };
        SDL_FreeSurface(pSurface);

        s_Cache.push_front(cached);
        if (s_Cache.size() > CACHE_SIZE)
        {
            SDL_DestroyTexture(s_Cache.back().m_pTexture);
            s_Cache.pop_back();
        }
        return &s_Cache.front();
    }

    static int GetSize(const Point& scale)
    {
        return max(8, (int)(FONT_SIZE * scale.y + 0.5));
    }

    int GetHeight()
    {
        return ROW_HEIGHT;
    }

    int GetWidth(const std::string& text, const Point& scale)
    {
        int width = 0;
        TTF_SizeUTF8(GetFont(GetSize(scale)), text.c_str(), &width, NULL);
        return (int)(width / scale.x + 0.5);
    }

    void Render(SDL_Renderer* pRenderer, const Point& scale, const std::string& text, int x, int y, SDL_Color color, bool bBold)
    {
        if (text.empty())
        {
            return;
        }
        const CachedText* pText = GetTexture(pRenderer, text, GetSize(scale), bBold);
        if (pText == NULL || pText->m_pTexture == NULL)
        {
            return;
        }
        SDL_SetTextureColorMod(pText->m_pTexture, color.r, color.g, color.b);
        const SDL_Rect rect = { (int)(x * scale.x), (int)(y * scale.y), pText->m_Width, pText->m_Height };
        SDL_RenderCopy(pRenderer, pText->m_pTexture, NULL, &rect);
    }
}

//=================================================================================================
// Pezzi del disegno
//=================================================================================================

// Da punti da 640x480 a punti dello schermo, senza lasciare fessure fra rettangoli vicini
static SDL_Rect ToScreen(const SDL_Rect& rect, const Point& scale)
{
    SDL_Rect result;
    result.x = (int)(rect.x * scale.x);
    result.y = (int)(rect.y * scale.y);
    result.w = (int)((rect.x + rect.w) * scale.x) - result.x;
    result.h = (int)((rect.y + rect.h) * scale.y) - result.y;
    return result;
}

static void Fill(SDL_Renderer* pRenderer, const Point& scale, const SDL_Rect& rect, SDL_Color color)
{
    const SDL_Rect target = ToScreen(rect, scale);
    SDL_SetRenderDrawColor(pRenderer, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(pRenderer, &target);
}

// Cornice spessa un punto: un colore in alto a sinistra e uno in basso a destra
static void Frame(SDL_Renderer* pRenderer, const Point& scale, const SDL_Rect& rect, SDL_Color topLeft, SDL_Color bottomRight)
{
    Fill(pRenderer, scale, { rect.x, rect.y, rect.w, 1 }, topLeft);
    Fill(pRenderer, scale, { rect.x, rect.y, 1, rect.h }, topLeft);
    Fill(pRenderer, scale, { rect.x, rect.y + rect.h - 1, rect.w, 1 }, bottomRight);
    Fill(pRenderer, scale, { rect.x + rect.w - 1, rect.y, 1, rect.h }, bottomRight);
}

static SDL_Rect Inside(const SDL_Rect& rect, int border)
{
    return { rect.x + border, rect.y + border, rect.w - border * 2, rect.h - border * 2 };
}

// Riempie un riquadro di pietra. Se manca l'immagine usa un colore
static void FillStone(SDL_Renderer* pRenderer, const Point& scale, const SDL_Rect& rect, int light)
{
    shared_ptr<Image> pStone = PidResourceLoader::LoadAndReturnImage(STONE_IMAGE, MenuEffects::GetMenuPalette());
    if (!pStone)
    {
        Fill(pRenderer, scale, rect, COLOR_PLAIN);
        return;
    }
    SDL_SetTextureColorMod(pStone->GetTexture(), light, light, light);
    const int width = pStone->GetWidth();
    const int height = pStone->GetHeight();
    for (int y = 0; y < rect.h; y += height)
    {
        for (int x = 0; x < rect.w; x += width)
        {
            const SDL_Rect source = { 0, 0, (std::min)(width, rect.w - x), (std::min)(height, rect.h - y) };
            const SDL_Rect target = ToScreen({ rect.x + x, rect.y + y, source.w, source.h }, scale);
            SDL_RenderCopy(pRenderer, pStone->GetTexture(), &source, &target);
        }
    }
    SDL_SetTextureColorMod(pStone->GetTexture(), 255, 255, 255);
}

// Casella bianca incavata, per elenchi e testi
static void FillSunken(SDL_Renderer* pRenderer, const Point& scale, const SDL_Rect& rect)
{
    Fill(pRenderer, scale, rect, COLOR_LIGHT);
    Frame(pRenderer, scale, rect, COLOR_EDGE, COLOR_LIGHT);
    Frame(pRenderer, scale, Inside(rect, 1), COLOR_DARK, COLOR_PLAIN);
}

static void FillRaised(SDL_Renderer* pRenderer, const Point& scale, const SDL_Rect& rect)
{
    Fill(pRenderer, scale, rect, COLOR_PLAIN);
    Frame(pRenderer, scale, rect, COLOR_LIGHT, COLOR_DARK);
}

// Triangolino delle frecce, in giu' o in su
static void RenderArrow(SDL_Renderer* pRenderer, const Point& scale, int centerX, int y, bool bDown)
{
    for (int row = 0; row < 4; row++)
    {
        const int half = bDown ? 3 - row : row;
        Fill(pRenderer, scale, { centerX - half, y + row, half * 2 + 1, 1 }, COLOR_TEXT);
    }
}

// Accorcia il testo finche' ci sta; bFromEnd tiene la fine (caselle dove si scrive)
static std::string FitText(const std::string& text, int width, const Point& scale, bool bFromEnd)
{
    std::string result = text;
    while (!result.empty() && DialogText::GetWidth(result, scale) > width)
    {
        // Le lettere accentate prendono piu' byte: si tolgono intere
        if (bFromEnd)
        {
            size_t next = 1;
            while (next < result.size() && ((unsigned char)result[next] & 0xC0) == 0x80) next++;
            result.erase(0, next);
        }
        else
        {
            while (result.size() > 1 && ((unsigned char)result.back() & 0xC0) == 0x80) result.pop_back();
            result.pop_back();
        }
    }
    return result;
}

//=================================================================================================
// Finestra
//=================================================================================================

Dialog::Dialog(Style style, int width, int height)
    :
    m_Style(style),
    m_Focus(-1),
    m_DefaultButton(-1),
    m_CancelButton(-1),
    m_bClosed(false),
    m_bReplaceText(false),
    m_Time(0)
{
    m_Rect.w = (int)(width * UNIT_X + 0.5) + BORDER * 2 + 1;
    m_Rect.h = (int)(height * UNIT_Y + 0.5) + BORDER * 2 + 1;
    m_Rect.x = (640 - m_Rect.w + 1) / 2;
    m_Rect.y = (480 - m_Rect.h + 1) / 2;
}

// Aggiunge un elemento alla finestra e ne restituisce il numero
int Dialog::Add(Type type, const std::string& text, int x, int y, int width, int height)
{
    Control control;
    control.m_Type = type;
    control.m_Text = text;
    control.m_Rect.x = m_Rect.x + BORDER + 1 + (int)(x * UNIT_X + 0.5);
    control.m_Rect.y = m_Rect.y + BORDER + 1 + (int)(y * UNIT_Y + 0.5);
    control.m_Rect.w = (int)(width * UNIT_X + 0.5);
    control.m_Rect.h = (int)(height * UNIT_Y + 0.5);
    m_Controls.push_back(control);

    const int id = (int)m_Controls.size() - 1;
    if (m_Focus < 0 && CanFocus(id))
    {
        m_Focus = id;
    }
    return id;
}

int Dialog::AddTitle(const std::string& text, int x, int y, int width, int height)
{
    return Add(Type_Title, text, x, y, width, height);
}

int Dialog::AddLabel(const std::string& text, int x, int y, int width, Align align)
{
    const int id = Add(Type_Label, text, x, y, width, 8);
    m_Controls[id].m_Align = align;
    return id;
}

int Dialog::AddGroup(const std::string& text, int x, int y, int width, int height)
{
    return Add(Type_Group, text, x, y, width, height);
}

int Dialog::AddIcon(const IconFrames& frames, int x, int y)
{
    const int id = Add(Type_Icon, "", x, y, 0, 0);
    for (const std::pair<std::string, int>& frame : frames)
    {
        // I colori sono quelli del menu, scritti in fondo al suo sfondo
        m_Controls[id].m_Frames.push_back(PidResourceLoader::LoadAndReturnImage(frame.first.c_str(), MenuEffects::GetMenuPalette()));
        m_Controls[id].m_FrameTimes.push_back(frame.second);
    }
    return id;
}

int Dialog::AddButton(const std::string& text, int x, int y, int width, int height)
{
    return Add(Type_Button, text, x, y, width, height);
}

int Dialog::AddList(int x, int y, int width, int height)
{
    return Add(Type_List, "", x, y, width, height);
}

int Dialog::AddEdit(const std::string& text, int x, int y, int width, int height, size_t maxLength)
{
    const int id = Add(Type_Edit, text, x, y, width, height);
    m_Controls[id].m_MaxLength = maxLength;
    return id;
}

// Aggiunge un elenco che si apre
int Dialog::AddCombo(const std::vector<std::string>& items, int x, int y, int width)
{
    const int id = Add(Type_Combo, "", x, y, width, 0);
    m_Controls[id].m_Rect.h = COMBO_HEIGHT;
    m_Controls[id].m_Items = items;
    return id;
}

int Dialog::AddRadio(const std::string& text, bool bChecked, int x, int y, int width)
{
    const int id = AddCheckBox(text, bChecked, x, y, width);
    m_Controls[id].m_bRadio = true;
    return id;
}

int Dialog::AddCheckBox(const std::string& text, bool bChecked, int x, int y, int width)
{
    const int id = Add(Type_CheckBox, text, x, y, width, 8);
    m_Controls[id].m_bChecked = bChecked;
    return id;
}

void Dialog::SetText(int id, const std::string& text)
{
    m_Controls[id].m_Text = text;
}

void Dialog::SetItems(int id, const std::vector<std::string>& items, int selected)
{
    m_Controls[id].m_Items = items;
    Select(id, selected);
}

// Aggiunge una riga in fondo all'elenco e la sceglie. Ne tiene al massimo 200
void Dialog::AppendItem(int id, const std::string& item)
{
    Control& control = m_Controls[id];
    control.m_Items.push_back(item);
    if (control.m_Items.size() > 200)
    {
        control.m_Items.erase(control.m_Items.begin());
    }
    Select(id, (int)control.m_Items.size() - 1);
}

void Dialog::Select(int id, int item)
{
    Control& control = m_Controls[id];
    control.m_Selected = max(0, (std::min)(item, (int)control.m_Items.size() - 1));
    ShowSelected(control);
}

// Accende o spegne un elemento. Se era scelto si passa al prossimo
void Dialog::SetEnabled(int id, bool bEnabled)
{
    m_Controls[id].m_bEnabled = bEnabled;
    if (!bEnabled && m_Focus == id)
    {
        MoveFocus(1);
    }
}

// Mostra o nasconde un elemento. Se era scelto si passa al prossimo
void Dialog::SetVisible(int id, bool bVisible)
{
    m_Controls[id].m_bVisible = bVisible;
    if (!bVisible && m_Focus == id)
    {
        MoveFocus(1);
    }
}

// Sceglie un elemento, se si puo'
void Dialog::SetFocus(int id)
{
    if (CanFocus(id))
    {
        m_Focus = id;
    }
}

bool Dialog::CanFocus(int id) const
{
    const Control& control = m_Controls[id];
    return control.m_Type >= Type_Button && control.m_bEnabled && control.m_bVisible;
}

// Passa all'elemento seguente che si puo' usare
void Dialog::MoveFocus(int direction)
{
    const int count = (int)m_Controls.size();
    for (int i = 1; i <= count && m_Focus >= 0; i++)
    {
        const int id = ((m_Focus + direction * i) % count + count) % count;
        if (CanFocus(id))
        {
            m_Focus = id;
            return;
        }
    }
}

int Dialog::GetRowsCount(const Control& control) const
{
    return max(1, (control.m_Rect.h - 4) / ROW_HEIGHT);
}

// Fa scorrere l'elenco finche' si vede la riga scelta
void Dialog::ShowSelected(Control& control)
{
    if (control.m_Type != Type_List)
    {
        return;
    }
    const int rows = GetRowsCount(control);
    control.m_Top = (std::min)(control.m_Top, control.m_Selected);
    control.m_Top = max(control.m_Top, control.m_Selected - rows + 1);
}

// Cambia riga nell'elenco e avvisa solo se e' cambiata davvero
void Dialog::MoveSelection(Control& control, int id, int step)
{
    const int old = control.m_Selected;
    Select(id, old + step);
    if (control.m_Selected != old)
    {
        OnChanged(id);
    }
}

// Mette o toglie la spunta. Tra le scelte a cerchietto ne resta una sola
void Dialog::Toggle(int id)
{
    Control& control = m_Controls[id];
    if (control.m_bRadio)
    {
        for (Control& other : m_Controls)
        {
            other.m_bChecked = other.m_bRadio ? &other == &control : other.m_bChecked;
        }
    }
    else
    {
        control.m_bChecked = !control.m_bChecked;
    }
    OnChanged(id);
}

// Preme un bottone, se e' acceso e si vede
void Dialog::Press(int id)
{
    if (id >= 0 && m_Controls[id].m_bEnabled && m_Controls[id].m_bVisible)
    {
        OnPressed(id);
    }
}

void Dialog::Update(uint32 msDiff)
{
    m_Time += msDiff;
    OnUpdate(msDiff);
}

void Dialog::OnKey(SDL_Keycode key)
{
    Control* pFocus = m_Focus >= 0 ? &m_Controls[m_Focus] : NULL;
    const bool bEdit = pFocus && pFocus->m_Type == Type_Edit;

    switch (key)
    {
        case SDLK_ESCAPE:
            Press(m_CancelButton >= 0 ? m_CancelButton : m_DefaultButton);
            break;
        case SDLK_TAB:
            MoveFocus((SDL_GetModState() & KMOD_SHIFT) ? -1 : 1);
            break;
        case SDLK_UP:
        case SDLK_DOWN:
        {
            const int step = key == SDLK_UP ? -1 : 1;
            // Agli estremi dell'elenco si passa a quello che c'e' prima o dopo: serve al joypad
            if (pFocus && pFocus->m_Type == Type_List && !pFocus->m_Items.empty() &&
                pFocus->m_Selected + step >= 0 && pFocus->m_Selected + step < (int)pFocus->m_Items.size())
            {
                MoveSelection(*pFocus, m_Focus, step);
            }
            else
            {
                MoveFocus(step);
            }
            break;
        }
        case SDLK_LEFT:
        case SDLK_RIGHT:
        {
            const int step = key == SDLK_LEFT ? -1 : 1;
            if (pFocus && pFocus->m_Type == Type_Combo)
            {
                MoveSelection(*pFocus, m_Focus, step);
            }
            else if (!bEdit)
            {
                MoveFocus(step);
            }
            break;
        }
        case SDLK_PAGEUP:
        case SDLK_PAGEDOWN:
            if (pFocus && pFocus->m_Type == Type_List)
            {
                MoveSelection(*pFocus, m_Focus, (key == SDLK_PAGEUP ? -1 : 1) * GetRowsCount(*pFocus));
            }
            break;
        case SDLK_BACKSPACE:
            if (bEdit && !pFocus->m_Text.empty())
            {
                std::string& text = pFocus->m_Text;
                while (text.size() > 1 && ((unsigned char)text.back() & 0xC0) == 0x80) text.pop_back();
                text.pop_back();
                OnChanged(m_Focus);
            }
            break;
        case SDLK_SPACE:
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (pFocus == NULL)
            {
                Press(m_DefaultButton);
            }
            else if (pFocus->m_Type == Type_Button)
            {
                Press(m_Focus);
            }
            else if (pFocus->m_Type == Type_CheckBox)
            {
                Toggle(m_Focus);
            }
            else if (bEdit)
            {
#ifdef VITA
                // Il tasto di conferma apre la tastiera sullo schermo
                if (key == SDLK_SPACE)
                {
                    m_bReplaceText = true;
                    SDL_StartTextInput();
                    break;
                }
#endif
                if (key != SDLK_SPACE && !OnEnterInEdit(m_Focus))
                {
#ifdef VITA
                    // Chiudendo la tastiera arriva anche un Invio: si passa alla casella dopo
                    MoveFocus(1);
#else
                    Press(m_DefaultButton);
#endif
                }
            }
            else
            {
                Press(m_DefaultButton);
            }
            break;
        default:
            break;
    }
}

void Dialog::OnClick(int x, int y)
{
    const SDL_Point point = { x, y };
    for (int id = 0; id < (int)m_Controls.size(); id++)
    {
        Control& control = m_Controls[id];
        if (!CanFocus(id) || !SDL_PointInRect(&point, &control.m_Rect))
        {
            continue;
        }

        m_Focus = id;
        switch (control.m_Type)
        {
            case Type_Button:
                Press(id);
                break;
            case Type_CheckBox:
                Toggle(id);
                break;
            case Type_Combo:
            {
                // Sulla freccia si va avanti, sul resto anche: dopo l'ultima si riparte
                const int count = (int)control.m_Items.size();
                if (count > 1)
                {
                    Select(id, (control.m_Selected + 1) % count);
                    OnChanged(id);
                }
                break;
            }
            case Type_List:
            {
                const bool bScroll = (int)control.m_Items.size() > GetRowsCount(control) &&
                    x >= control.m_Rect.x + control.m_Rect.w - SCROLL_WIDTH - 2;
                if (bScroll)
                {
                    const bool bUp = y < control.m_Rect.y + control.m_Rect.h / 2;
                    const bool bArrow = y < control.m_Rect.y + SCROLL_WIDTH || y >= control.m_Rect.y + control.m_Rect.h - SCROLL_WIDTH;
                    MoveSelection(control, id, (bUp ? -1 : 1) * (bArrow ? 1 : GetRowsCount(control)));
                }
                else
                {
                    const int row = control.m_Top + (y - control.m_Rect.y - 2) / ROW_HEIGHT;
                    if (row < (int)control.m_Items.size())
                    {
                        MoveSelection(control, id, row - control.m_Selected);
                    }
                }
                break;
            }
#ifdef VITA
            case Type_Edit:
                m_bReplaceText = true;
                SDL_StartTextInput();
                break;
#endif
            default:
                break;
        }
        return;
    }
}

void Dialog::OnEvent(SDL_Event& evt, const Point& scale)
{
    switch (evt.type)
    {
        case SDL_KEYDOWN:
            // I tasti tenuti premuti servono solo a scorrere e a cancellare
            if (evt.key.repeat == 0 || (evt.key.keysym.sym != SDLK_RETURN && evt.key.keysym.sym != SDLK_SPACE && evt.key.keysym.sym != SDLK_ESCAPE))
            {
                OnKey(evt.key.keysym.sym);
            }
            break;
        case SDL_TEXTINPUT:
            if (m_Focus >= 0 && m_Controls[m_Focus].m_Type == Type_Edit)
            {
                Control& control = m_Controls[m_Focus];
                if (m_bReplaceText)
                {
                    m_bReplaceText = false;
                    control.m_Text.clear();
                }
                if (control.m_Text.size() + strlen(evt.text.text) <= control.m_MaxLength)
                {
                    control.m_Text += evt.text.text;
                    OnChanged(m_Focus);
                }
            }
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (evt.button.button == SDL_BUTTON_LEFT)
            {
                OnClick((int)(evt.button.x / scale.x), (int)(evt.button.y / scale.y));
            }
            break;
        case SDL_MOUSEWHEEL:
            if (m_Focus >= 0 && m_Controls[m_Focus].m_Type == Type_List && evt.wheel.y != 0)
            {
                MoveSelection(m_Controls[m_Focus], m_Focus, evt.wheel.y > 0 ? -1 : 1);
            }
            break;
        default:
            break;
    }
}

void Dialog::Render(SDL_Renderer* pRenderer, const Point& scale)
{
    // Gli effetti del gioco possono aver lasciato i colori che si sommano
    SDL_SetRenderDrawBlendMode(pRenderer, SDL_BLENDMODE_NONE);

    if (!m_FullScreenImage.empty())
    {
        if (shared_ptr<Image> pImage = PcxResourceLoader::LoadAndReturnImage(m_FullScreenImage.c_str()))
        {
            const SDL_Rect screen = ToScreen({ 0, 0, 640, 480 }, scale);
            SDL_RenderCopy(pRenderer, pImage->GetTexture(), NULL, &screen);
        }
    }

    if (m_Style == Style_Stone)
    {
        FillStone(pRenderer, scale, m_Rect, 255);
    }
    else
    {
        Fill(pRenderer, scale, m_Rect, COLOR_PLAIN);
    }
    Frame(pRenderer, scale, m_Rect, COLOR_EDGE, COLOR_BLACK_EDGE);
    Frame(pRenderer, scale, Inside(m_Rect, 1), COLOR_LIGHT, COLOR_EDGE);

    for (int id = 0; id < (int)m_Controls.size(); id++)
    {
        if (m_Controls[id].m_bVisible)
        {
            RenderControl(pRenderer, scale, id);
        }
    }
    SDL_SetRenderDrawColor(pRenderer, 0, 0, 0, 255);
}

void Dialog::RenderControl(SDL_Renderer* pRenderer, const Point& scale, int id)
{
    const Control& control = m_Controls[id];
    const SDL_Rect& rect = control.m_Rect;
    const bool bFocus = id == m_Focus;
    const int textY = rect.y + (rect.h - ROW_HEIGHT) / 2;

    switch (control.m_Type)
    {
        case Type_Title:
        {
            Frame(pRenderer, scale, rect, COLOR_EDGE, COLOR_LIGHT);
            const int width = DialogText::GetWidth(control.m_Text, scale);
            DialogText::Render(pRenderer, scale, control.m_Text, rect.x + (rect.w - width) / 2, textY, COLOR_TEXT);
            break;
        }
        case Type_Label:
        {
            // Allineate a destra le scritte possono sporgere
            const std::string text = control.m_Align == Align_Right ? control.m_Text : FitText(control.m_Text, rect.w, scale, false);
            int x = rect.x;
            if (control.m_Align != Align_Left)
            {
                const int space = rect.w - DialogText::GetWidth(text, scale);
                x += control.m_Align == Align_Right ? space : space / 2;
            }
            DialogText::Render(pRenderer, scale, text, x, rect.y, COLOR_TEXT);
            break;
        }
        case Type_Group:
        {
            // La cornice parte a meta' della scritta e si interrompe per lasciarla leggere
            const SDL_Rect frame = { rect.x, rect.y + 6, rect.w, rect.h - 6 };
            const int gap = 7;
            const int textWidth = DialogText::GetWidth(control.m_Text, scale) + 2;
            for (int i = 0; i < 2; i++)
            {
                const SDL_Color color = i == 0 ? COLOR_EDGE : COLOR_LIGHT;
                const SDL_Rect line = { frame.x + i, frame.y + i, frame.w - 1, frame.h - 1 };
                Fill(pRenderer, scale, { line.x, line.y, gap - i, 1 }, color);
                Fill(pRenderer, scale, { line.x + gap + textWidth, line.y, line.w - gap - textWidth, 1 }, color);
                Fill(pRenderer, scale, { line.x, line.y, 1, line.h }, color);
                Fill(pRenderer, scale, { line.x + line.w - 1, line.y, 1, line.h }, color);
                Fill(pRenderer, scale, { line.x, line.y + line.h - 1, line.w, 1 }, color);
            }
            DialogText::Render(pRenderer, scale, control.m_Text, rect.x + gap + 1, rect.y, COLOR_TEXT);
            break;
        }
        case Type_Icon:
        {
            if (control.m_Frames.empty())
            {
                break;
            }
            int time = (int)(m_Time % std::accumulate(control.m_FrameTimes.begin(), control.m_FrameTimes.end(), 0));
            size_t frame = 0;
            while (time >= control.m_FrameTimes[frame])
            {
                time -= control.m_FrameTimes[frame];
                frame++;
            }
            if (Image* pImage = control.m_Frames[frame].get())
            {
                const SDL_Rect target = ToScreen({ rect.x - pImage->GetWidth() / 2 + pImage->GetOffsetX(),
                    rect.y - pImage->GetHeight() / 2 + pImage->GetOffsetY(), pImage->GetWidth(), pImage->GetHeight() }, scale);
                SDL_RenderCopy(pRenderer, pImage->GetTexture(), NULL, &target);
            }
            break;
        }
        case Type_Button:
        {
            if (m_Style == Style_Stone)
            {
                FillStone(pRenderer, scale, rect, 255);
                Frame(pRenderer, scale, rect, COLOR_LIGHT, COLOR_BLACK_EDGE);
            }
            else
            {
                FillRaised(pRenderer, scale, rect);
                Frame(pRenderer, scale, rect, COLOR_LIGHT, COLOR_BLACK_EDGE);
            }
            // Il riquadro nero e' del pulsante scelto, o di quello che scatta con Invio
            const bool bButtonChosen = m_Focus >= 0 && m_Controls[m_Focus].m_Type == Type_Button;
            if (bFocus || (!bButtonChosen && id == m_DefaultButton))
            {
                Frame(pRenderer, scale, Inside(rect, 3), COLOR_BLACK_EDGE, COLOR_BLACK_EDGE);
            }
            const int width = DialogText::GetWidth(control.m_Text, scale);
            DialogText::Render(pRenderer, scale, control.m_Text, rect.x + (rect.w - width) / 2, textY,
                control.m_bEnabled ? COLOR_TEXT : COLOR_DISABLED);
            break;
        }
        case Type_List:
        {
            FillSunken(pRenderer, scale, rect);
            const int rows = GetRowsCount(control);
            const bool bScroll = (int)control.m_Items.size() > rows;
            const int width = rect.w - 4 - (bScroll ? SCROLL_WIDTH : 0);
            // L'ultima riga puo' vedersi a meta'
            const SDL_Rect clip = ToScreen(Inside(rect, 2), scale);
            SDL_RenderSetClipRect(pRenderer, &clip);
            for (int row = 0; row <= rows && control.m_Top + row < (int)control.m_Items.size(); row++)
            {
                const int item = control.m_Top + row;
                const int y = rect.y + 2 + row * ROW_HEIGHT;
                const bool bSelected = item == control.m_Selected;
                if (bSelected)
                {
                    Fill(pRenderer, scale, { rect.x + 2, y, width, ROW_HEIGHT }, bFocus ? COLOR_SELECTED : COLOR_EDGE);
                }
                DialogText::Render(pRenderer, scale, FitText(control.m_Items[item], width - 4, scale, false),
                    rect.x + 4, y, bSelected ? COLOR_LIGHT : COLOR_TEXT);
            }
            SDL_RenderSetClipRect(pRenderer, NULL);
            if (bScroll)
            {
                const int x = rect.x + rect.w - 2 - SCROLL_WIDTH;
                const int height = rect.h - 4;
                Fill(pRenderer, scale, { x, rect.y + 2, SCROLL_WIDTH, height }, { 233, 231, 227, 255 });
                FillRaised(pRenderer, scale, { x, rect.y + 2, SCROLL_WIDTH, SCROLL_WIDTH });
                FillRaised(pRenderer, scale, { x, rect.y + 2 + height - SCROLL_WIDTH, SCROLL_WIDTH, SCROLL_WIDTH });
                RenderArrow(pRenderer, scale, x + SCROLL_WIDTH / 2, rect.y + 2 + 6, false);
                RenderArrow(pRenderer, scale, x + SCROLL_WIDTH / 2, rect.y + 2 + height - SCROLL_WIDTH + 7, true);

                const int space = height - SCROLL_WIDTH * 2;
                const int count = (int)control.m_Items.size();
                const int barHeight = max(8, space * rows / count);
                const int barY = rect.y + 2 + SCROLL_WIDTH + (space - barHeight) * control.m_Top / (count - rows);
                FillRaised(pRenderer, scale, { x, barY, SCROLL_WIDTH, barHeight });
            }
            break;
        }
        case Type_Edit:
        {
            FillSunken(pRenderer, scale, rect);
            const std::string text = FitText(control.m_Text, rect.w - 10, scale, true);
            DialogText::Render(pRenderer, scale, text, rect.x + 4, textY, COLOR_TEXT);
            if (bFocus && (m_Time / 500) % 2 == 0)
            {
                Fill(pRenderer, scale, { rect.x + 4 + DialogText::GetWidth(text, scale), rect.y + 4, 1, rect.h - 8 }, COLOR_TEXT);
            }
            break;
        }
        case Type_Combo:
        {
            FillSunken(pRenderer, scale, rect);
            const int width = rect.w - 4 - SCROLL_WIDTH;
            if (bFocus)
            {
                Fill(pRenderer, scale, { rect.x + 3, rect.y + 3, width - 2, rect.h - 6 }, COLOR_SELECTED);
            }
            if (!control.m_Items.empty())
            {
                DialogText::Render(pRenderer, scale, FitText(control.m_Items[control.m_Selected], width - 4, scale, false),
                    rect.x + 5, textY, !control.m_bEnabled ? COLOR_DISABLED : bFocus ? COLOR_LIGHT : COLOR_TEXT);
            }
            FillRaised(pRenderer, scale, { rect.x + rect.w - 2 - SCROLL_WIDTH, rect.y + 2, SCROLL_WIDTH, rect.h - 4 });
            RenderArrow(pRenderer, scale, rect.x + rect.w - 2 - SCROLL_WIDTH / 2 - 1, rect.y + rect.h / 2 - 1, true);
            break;
        }
        case Type_CheckBox:
        {
            const SDL_Rect box = { rect.x, rect.y, 13, 13 };
            if (control.m_bRadio)
            {
                // Un cerchio di 12 punti: quanto rientra ogni riga
                static const int INDENTS[] = { 4, 2, 1, 1, 0, 0, 0, 0, 1, 1, 2, 4 };
                for (int i = 0; i < 12; i++)
                {
                    const int indent = INDENTS[i];
                    Fill(pRenderer, scale, { box.x + indent, box.y + i, 12 - 2 * indent, 1 }, i < 6 ? COLOR_DARK : COLOR_LIGHT);
                    if (i > 0 && i < 11)
                    {
                        const int inner = (std::max)(INDENTS[i] + 1, i == 1 || i == 10 ? 4 : 1);
                        Fill(pRenderer, scale, { box.x + inner, box.y + i, 12 - 2 * inner, 1 }, COLOR_LIGHT);
                    }
                }
                if (control.m_bChecked)
                {
                    Fill(pRenderer, scale, { box.x + 5, box.y + 4, 2, 4 }, COLOR_TEXT);
                    Fill(pRenderer, scale, { box.x + 4, box.y + 5, 4, 2 }, COLOR_TEXT);
                }
            }
            else
            {
                FillSunken(pRenderer, scale, box);
            }
            if (control.m_bChecked && !control.m_bRadio)
            {
                for (int i = 0; i < 7; i++)
                {
                    const int y = i < 3 ? 5 + i : 9 - i;
                    Fill(pRenderer, scale, { box.x + 3 + i, box.y + y, 1, 3 }, COLOR_TEXT);
                }
            }
            DialogText::Render(pRenderer, scale, control.m_Text, rect.x + 18, rect.y, control.m_bEnabled ? COLOR_TEXT : COLOR_DISABLED);
            if (bFocus)
            {
                Frame(pRenderer, scale, { rect.x + 16, rect.y, DialogText::GetWidth(control.m_Text, scale) + 4, 14 }, COLOR_DARK, COLOR_DARK);
            }
            break;
        }
    }
}

//=================================================================================================
// Finestre semplici
//=================================================================================================

MessageDialog::MessageDialog(const std::string& text, Style style)
    :
    Dialog(style, 220, 62)
{
    AddLabel(text, 7, 14, 206, Align_Center);
    SetDefaultButton(AddButton("OK", 88, 38, 44, 14));
}

// Finestra che chiede si' o no
QuestionDialog::QuestionDialog(const std::string& title, const std::string& text, std::function<void()> onYes)
    :
    Dialog(Style_Stone, 180, 75),
    m_OnYes(onYes)
{
    AddTitle(title, 7, 7, 166, 10);
    AddLabel(text, 7, 30, 166, Align_Center);
    m_Yes = AddButton("Yes", 32, 54, 50, 14);
    const int no = AddButton("No", 98, 54, 50, 14);
    SetDefaultButton(m_Yes);
    SetCancelButton(no);
}

// Si chiude e, se la risposta e' si', fa quello che deve
void QuestionDialog::OnPressed(int id)
{
    Close();
    if (id == m_Yes)
    {
        m_OnYes();
    }
}

//=================================================================================================
// Finestre aperte
//=================================================================================================

DialogStack& DialogStack::Get()
{
    static DialogStack s_Stack;
    return s_Stack;
}

void DialogStack::Open(shared_ptr<Dialog> pDialog)
{
    m_Dialogs.push_back(pDialog);
}

// Chiude tutte le finestre
void DialogStack::CloseAll()
{
    for (shared_ptr<Dialog>& pDialog : m_Dialogs)
    {
        pDialog->Close();
    }
}

void DialogStack::RemoveClosed()
{
    m_Dialogs.erase(std::remove_if(m_Dialogs.begin(), m_Dialogs.end(),
        [](const shared_ptr<Dialog>& pDialog) { return pDialog->IsClosed(); }), m_Dialogs.end());
}

void DialogStack::Update(uint32 msDiff)
{
    // Una finestra puo' aprirne un'altra mentre si aggiorna: si lavora su una copia
    const std::vector<shared_ptr<Dialog> > dialogs = m_Dialogs;
    for (const shared_ptr<Dialog>& pDialog : dialogs)
    {
        if (!pDialog->IsClosed())
        {
            pDialog->Update(msDiff);
        }
    }
    RemoveClosed();
}

// Disegna le finestre aperte, l'ultima sopra
void DialogStack::Render(SDL_Renderer* pRenderer, const Point& scale)
{
    for (shared_ptr<Dialog>& pDialog : m_Dialogs)
    {
        if (!pDialog->IsClosed())
        {
            pDialog->Render(pRenderer, scale);
        }
    }
}

// Tasti e mouse vanno solo alla finestra sopra le altre
bool DialogStack::OnEvent(SDL_Event& evt, const Point& scale)
{
    RemoveClosed();
    if (m_Dialogs.empty())
    {
        return false;
    }
    if (evt.type != SDL_KEYDOWN && evt.type != SDL_KEYUP && evt.type != SDL_TEXTINPUT &&
        evt.type != SDL_MOUSEBUTTONDOWN && evt.type != SDL_MOUSEBUTTONUP && evt.type != SDL_MOUSEWHEEL)
    {
        return false;
    }

    shared_ptr<Dialog> pTop = m_Dialogs.back();
    pTop->OnEvent(evt, scale);
    RemoveClosed();
    return true;
}
