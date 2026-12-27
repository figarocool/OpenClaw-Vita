#include "Captions.h"

#include "../GameApp/BaseGameApp.h"
#include "../Graphics2D/Image.h"
#include "../Resource/ResourceCache.h"
#include "../Resource/ResourceMgr.h"
#include "../Util/Util.h"

#include <SDL2/SDL_image.h>

static const char* const CAPTIONS_FOLDER = "/STATES/MENU/IMAGES/MAIN/";

// Altezza delle maiuscole, posto dei piedi e altezza dell'immagine per ogni grandezza
struct FontMetrics
{
    int letterHeight;
    int bottom;
    int height;
    int space;
    int lineHeight;
    int margin;
};
static const FontMetrics FONT_METRICS[CaptionFont_Count] =
{
    { 30, 30, 40, 14, 40, 3 },
    { 23, 26, 36, 12, 33, 6 },
    { 18, 21, 30, 8,  26, 6 }
};

// La riga sotto la lettera (o sotto tutto il titolo): si allunga ripetendo la colonna di mezzo
struct FontUnderline
{
    const char* pImage;
    int x1;
    int x2;
    int bottom;             // piedi delle lettere in quell'immagine
    int first;              // prima riga, contando dai piedi
    int height;
};
static const FontUnderline FONT_UNDERLINES[CaptionFont_Count] =
{
    { "MULTIPLAYER/010_TITLE", 1, 336, 31, 4, 4 },
    { "005_REPLAYMOVIES", 6, 30, 27, 1, 4 },
    { "SINGLEPLAYER/LEVELS/001_LEVELONE", 77, 96, 21, 1, 3 }
};

//=================================================================================================
// Disegno in memoria
//=================================================================================================

struct Color
{
    uint8 r, g, b, a;
};

// Un disegno in memoria, con i colori punto per punto
struct Picture
{
    int width = 0;
    int height = 0;
    std::vector<Color> pixels;

    Picture() { }
    Picture(int w, int h) : width(w), height(h), pixels(w * h, Color { 0, 0, 0, 0 }) { }

    bool IsInside(int x, int y) const { return x >= 0 && y >= 0 && x < width && y < height; }
    const Color& At(int x, int y) const { return pixels[y * width + x]; }
    Color& At(int x, int y) { return pixels[y * width + x]; }

    void Set(int x, int y, const Color& color)
    {
        if (color.a != 0 && IsInside(x, y))
        {
            At(x, y) = color;
        }
    }

    void Draw(const Picture& other, int left, int top)
    {
        for (int y = 0; y < other.height; y++)
        {
            for (int x = 0; x < other.width; x++)
            {
                Set(left + x, top + y, other.At(x, y));
            }
        }
    }
};

// Il fondo e' il colore numero zero, l'ombra un altro nero: con bShadow il primo resta trasparente
static Picture LoadPicture(const std::string& path, bool bShadow = false)
{
    Resource resource(path.c_str());
    shared_ptr<ResourceHandle> pHandle = g_pApp->GetResourceMgr()->VGetHandle(&resource, ORIGINAL_RESOURCE);
    if (!pHandle)
    {
        LOG_ERROR("Manca l'immagine per le scritte: " + path);
        return Picture();
    }
    SDL_Surface* pLoaded = IMG_LoadPCX_RW(SDL_RWFromConstMem(pHandle->GetDataBuffer(), pHandle->GetSize()));
    if (pLoaded == NULL)
    {
        LOG_ERROR("Immagine non valida: " + path);
        return Picture();
    }
    // Colori nell'ordine rosso, verde, blu e trasparenza, come nella struttura Color
    SDL_Surface* pSurface = Util::CreateRGBSurface(0, pLoaded->w, pLoaded->h, 32);
    if (bShadow)
    {
        SDL_SetColorKey(pLoaded, SDL_TRUE, 0);
    }
    if (pSurface)
    {
        SDL_BlitSurface(pLoaded, NULL, pSurface, NULL);
    }
    SDL_FreeSurface(pLoaded);
    if (pSurface == NULL)
    {
        return Picture();
    }

    Picture picture(pSurface->w, pSurface->h);
    for (int y = 0; y < picture.height; y++)
    {
        memcpy(&picture.At(0, y), (const uint8*)pSurface->pixels + y * pSurface->pitch, picture.width * sizeof(Color));
    }
    SDL_FreeSurface(pSurface);
    return picture;
}

// Nelle scritte il fondo e' nero (rosa in quelle con il disegno a colori)
static const Picture& GetCaptionPicture(const std::string& name, bool bShadow = false)
{
    static std::map<std::string, Picture> s_AllPictures[2];
    std::map<std::string, Picture>& s_Pictures = s_AllPictures[bShadow];
    auto findIt = s_Pictures.find(name);
    if (findIt == s_Pictures.end())
    {
        Picture picture = LoadPicture(CAPTIONS_FOLDER + name + ".PCX", bShadow);
        if (!picture.pixels.empty())
        {
            const Color back = picture.pixels[0];
            for (Color& pixel : picture.pixels)
            {
                if ((pixel.a == back.a && pixel.r == back.r && pixel.g == back.g && pixel.b == back.b) ||
                    (!bShadow && pixel.r + pixel.g + pixel.b == 0))
                {
                    pixel = Color { 0, 0, 0, 0 };
                }
            }
        }
        findIt = s_Pictures.insert(std::make_pair(name, picture)).first;
    }
    return findIt->second;
}

// Dal disegno all'immagine da mostrare
static shared_ptr<Image> ToImage(const Picture& picture)
{
    if (picture.pixels.empty())
    {
        return nullptr;
    }
    SDL_Surface* pSurface = Util::CreateRGBSurface(0, picture.width, picture.height, 32);
    for (int y = 0; pSurface && y < picture.height; y++)
    {
        memcpy((uint8*)pSurface->pixels + y * pSurface->pitch, &picture.At(0, y), picture.width * sizeof(Color));
    }
    SDL_Texture* pTexture = pSurface ? SDL_CreateTextureFromSurface(g_pApp->GetRenderer(), pSurface) : NULL;
    SDL_FreeSurface(pSurface);
    if (pTexture == NULL)
    {
        LOG_ERROR("Scritta non creata: " + std::string(SDL_GetError()));
        return nullptr;
    }
    return shared_ptr<Image>(new Image(pTexture));
}

//=================================================================================================
// Lettere
//=================================================================================================

struct Glyph
{
    Picture picture;        // alta letterHeight + DESCENT, con i piedi alla riga letterHeight
    double left = 1.0;
    double right = 1.0;
};

static const int DESCENT = 8;

// Toglie dal ritaglio i pezzi delle lettere accanto, che escono dai lati
static void RemoveNeighbours(Picture& cut)
{
    const int margin = 1;
    std::vector<int> pieces(cut.pixels.size(), 0);
    int count = 0;
    std::vector<int> stack;
    for (int start = 0; start < (int)cut.pixels.size(); start++)
    {
        if (cut.pixels[start].a == 0 || pieces[start] != 0)
        {
            continue;
        }
        count++;
        bool bNeighbour = false;
        std::vector<int> piece;
        stack.push_back(start);
        pieces[start] = count;
        while (!stack.empty())
        {
            const int index = stack.back();
            stack.pop_back();
            piece.push_back(index);
            const int x = index % cut.width;
            const int y = index / cut.width;
            bNeighbour |= x < margin || x >= cut.width - margin;
            for (int dy = -1; dy <= 1; dy++)
            {
                for (int dx = -1; dx <= 1; dx++)
                {
                    const int next = (y + dy) * cut.width + x + dx;
                    if (cut.IsInside(x + dx, y + dy) && cut.pixels[next].a != 0 && pieces[next] == 0)
                    {
                        pieces[next] = count;
                        stack.push_back(next);
                    }
                }
            }
        }
        if (bNeighbour)
        {
            for (int index : piece)
            {
                cut.pixels[index] = Color { 0, 0, 0, 0 };
            }
        }
    }
}

static Glyph CutGlyph(const CaptionLetter& letter)
{
    const Picture& source = GetCaptionPicture(letter.pImage);
    const int letterHeight = FONT_METRICS[letter.font].letterHeight;
    // Sotto i piedi scendono solo la virgola e la coda della Q
    const bool bDescends = letter.character == ',' || letter.character == 'Q';
    const int rows = letterHeight + (bDescends ? 7 : (letter.font == CaptionFont_Big ? 2 : 0));
    const int margin = letter.bTouching ? 0 : 1;

    Picture cut(letter.width + 2 * margin, letterHeight + DESCENT);
    for (int y = 0; y < rows; y++)
    {
        for (int x = 0; x < cut.width; x++)
        {
            const int sourceX = letter.x - margin + x;
            const int sourceY = letter.bottom - letterHeight + y;
            if (source.IsInside(sourceX, sourceY))
            {
                cut.At(x, y) = source.At(sourceX, sourceY);
            }
        }
    }
    if (!letter.bTouching)
    {
        RemoveNeighbours(cut);
    }

    Glyph glyph;
    glyph.picture = Picture(letter.width, cut.height);
    glyph.picture.Draw(cut, -margin, 0);
    glyph.left = letter.left / 10.0;
    glyph.right = letter.right / 10.0;
    return glyph;
}

static const Glyph* GetGlyph(CaptionFont font, char character);

// La J non c'e' in nessuna scritta: e' una U girata allo specchio, senza il primo braccio
static Glyph MakeJ(const Glyph& letterU, int letterHeight)
{
    Glyph glyph = letterU;
    const Picture& source = letterU.picture;
    const int cut = source.width * 2 / 5;
    glyph.picture = Picture(source.width, source.height);
    for (int y = 0; y < source.height; y++)
    {
        for (int x = 0; x < source.width; x++)
        {
            if (x >= cut || y >= letterHeight * 13 / 20)
            {
                glyph.picture.At(x, y) = source.At(source.width - 1 - x, y);
            }
        }
    }
    return glyph;
}

// Disegnata: due barre con le grazie e un tratto obliquo, con i colori e l'altezza della N
static Glyph MakeZ(const Glyph& letterN, int letterHeight)
{
    int top = letterHeight;
    std::vector<Color> colors;
    for (int y = 0; y < letterHeight; y++)
    {
        for (int x = 0; x < letterN.picture.width; x++)
        {
            if (letterN.picture.At(x, y).a == 255)
            {
                top = (std::min)(top, y);
                colors.push_back(letterN.picture.At(x, y));
            }
        }
    }
    Glyph glyph;
    const int height = letterHeight - top;
    const int width = height * 4 / 5;
    glyph.picture = Picture(width, letterHeight + DESCENT);
    if (colors.empty())
    {
        return glyph;
    }
    std::sort(colors.begin(), colors.end(), [](const Color& a, const Color& b)
    {
        return a.r + a.g + a.b < b.r + b.g + b.b;
    });
    const Color light = colors[colors.size() * 93 / 100];
    const Color middle = colors[colors.size() * 65 / 100];
    const Color dark = colors[colors.size() * 12 / 100];

    const int bar = (std::max)(2, height / 7);
    const int serif = height / 3;
    const int stroke = height / 4 + 1;
    auto isInside = [&](int x, int y)
    {
        if (x < 0 || x >= width || y < 0 || y >= height)
        {
            return false;
        }
        if (y < bar)
        {
            return x < width - 1;
        }
        if (y >= height - bar)
        {
            return x >= 0;
        }
        // Le grazie: in alto a sinistra e in basso a destra
        if ((x < bar && y < serif && x < serif - y + 1) || (x >= width - bar && y >= height - serif && width - x <= y - height + serif + 2))
        {
            return true;
        }
        const int left = (width - stroke - 1) * (height - 1 - y) / (height - 1);
        return x >= left && x < left + stroke;
    };
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            if (isInside(x, y))
            {
                // Luce da in alto a sinistra
                const bool bLight = !isInside(x - 1, y) || !isInside(x, y - 1);
                const bool bDark = !isInside(x + 1, y) || !isInside(x, y + 1);
                glyph.picture.At(x, top + y) = bDark ? dark : bLight ? light : middle;
            }
        }
    }
    return glyph;
}

// Il punto di domanda rovesciato dello spagnolo
static Glyph MakeUpsideDown(const Glyph& letter, int letterHeight)
{
    Glyph glyph = letter;
    for (int y = 0; y < glyph.picture.height; y++)
    {
        for (int x = 0; x < glyph.picture.width; x++)
        {
            const int sourceY = letterHeight - 1 - y + 3;
            glyph.picture.At(x, y) = letter.picture.IsInside(0, sourceY) ?
                letter.picture.At(letter.picture.width - 1 - x, sourceY) : Color { 0, 0, 0, 0 };
        }
    }
    return glyph;
}

// L'apostrofo e' una virgola tirata su
static Glyph MakeApostrophe(const Glyph& comma, int letterHeight)
{
    Glyph glyph = comma;
    glyph.picture = Picture(comma.picture.width, comma.picture.height);
    glyph.picture.Draw(comma.picture, 0, -(letterHeight - 8));
    return glyph;
}

static const char UPSIDE_DOWN_QUESTION = '\x01';

// Nelle altre grandezze mancano i segni meno usati: si rimpiccioliscono quelli delle voci
static Glyph MakeScaled(const Glyph& letter, int oldHeight, int newHeight)
{
    Glyph glyph;
    glyph.picture = Picture((std::max)(1, letter.picture.width * newHeight / oldHeight), newHeight + DESCENT);
    for (int y = 0; y < glyph.picture.height; y++)
    {
        for (int x = 0; x < glyph.picture.width; x++)
        {
            const int sourceX = x * letter.picture.width / glyph.picture.width;
            const int sourceY = y * oldHeight / newHeight;
            if (letter.picture.IsInside(sourceX, sourceY))
            {
                glyph.picture.At(x, y) = letter.picture.At(sourceX, sourceY);
            }
        }
    }
    return glyph;
}

// Una V schiacciata con sotto la stessa rovesciata
static Glyph MakeX(const Glyph& letterV, int letterHeight)
{
    Glyph glyph = letterV;
    const Picture& source = letterV.picture;
    int top = 0;
    while (top < letterHeight - 1 && std::none_of(source.pixels.begin() + top * source.width,
        source.pixels.begin() + (top + 1) * source.width, [](const Color& pixel) { return pixel.a != 0; }))
    {
        top++;
    }
    const int half = (letterHeight - top + 1) / 2;
    glyph.picture = Picture(source.width, source.height);
    for (int y = 0; y < half; y++)
    {
        for (int x = 0; x < source.width; x++)
        {
            // I tratti in alto e in basso restano spessi come nella V
            const int sourceY = y < 4 ? top + y : top + 4 + (y - 4) * (letterHeight - top - 7) / (half - 4);
            const Color& pixel = source.At(x, sourceY);
            glyph.picture.At(x, top + y) = pixel;
            glyph.picture.At(x, letterHeight - 1 - y) = pixel;
        }
    }
    return glyph;
}

// Segni che nelle scritte originali non ci sono: il piu' e le parentesi
static Glyph MakeSign(char character, int letterHeight)
{
    Glyph glyph;
    glyph.picture = Picture(character == '+' ? 13 : 7, letterHeight + DESCENT);
    for (int y = 1; y < letterHeight; y++)
    {
        const double height = (y - letterHeight / 2.0) / (letterHeight / 2.0);     // da -1 a 1
        const uint8 shade = (uint8)(30 * fabs(height));
        const Color color = { (uint8)(247 - shade), (uint8)(222 - shade), (uint8)(99 - shade), 255 };
        for (int x = 0; x < glyph.picture.width; x++)
        {
            const double curve = character == '(' ? 4 * height * height : 4 - 4 * height * height;
            const bool bInside = character == '+' ?
                (abs(x - 6) <= 1 && abs(y - letterHeight / 2) <= 6) || abs(y - letterHeight / 2) <= 1 :
                x >= (int)curve && x < (int)curve + 3;
            if (bInside)
            {
                glyph.picture.At(x, y) = color;
            }
        }
    }
    return glyph;
}

// Il disegno di una lettera. Quasi tutte si ritagliano dalle immagini del menu; quelle che li' non ci sono
// si ricavano da un'altra: la X da due V, la J dalla U, la Z dalla N, l'apostrofo dalla virgola
static const Glyph* GetGlyph(CaptionFont font, char character)
{
    static std::map<std::pair<int, char>, Glyph> s_Glyphs;
    const std::pair<int, char> key(font, character);
    auto findIt = s_Glyphs.find(key);
    if (findIt != s_Glyphs.end())
    {
        return &findIt->second;
    }

    const int letterHeight = FONT_METRICS[font].letterHeight;
    for (const CaptionLetter& letter : CAPTION_LETTERS)
    {
        if (letter.font == font && letter.character == character)
        {
            return &(s_Glyphs[key] = CutGlyph(letter));
        }
    }

    if (character == '+' || character == '(' || character == ')')
    {
        return &(s_Glyphs[key] = MakeSign(character, letterHeight));
    }
    if (character == 'X')
    {
        const Glyph* pV = GetGlyph(font, 'V');
        return pV ? &(s_Glyphs[key] = MakeX(*pV, letterHeight)) : NULL;
    }
    // I caratteri che mancano in una misura si prendono dall'altra, ingranditi o rimpiccioliti
    if (font == CaptionFont_Normal && character >= '3' && character <= '9')
    {
        const Glyph* pBig = GetGlyph(CaptionFont_Big, character);
        return pBig ? &(s_Glyphs[key] = MakeScaled(*pBig, FONT_METRICS[CaptionFont_Big].letterHeight, letterHeight)) : NULL;
    }
    if (font != CaptionFont_Normal && (character == 'Q' || character == ',' || character == '.' || character == ':'))
    {
        const Glyph* pNormal = GetGlyph(CaptionFont_Normal, character);
        return pNormal ? &(s_Glyphs[key] = MakeScaled(*pNormal, FONT_METRICS[CaptionFont_Normal].letterHeight, letterHeight)) : NULL;
    }

    const char source = character == 'J' ? 'U' : character == 'Z' ? 'N' : character == '\'' ? ',' :
        character == UPSIDE_DOWN_QUESTION ? '?' : 0;
    const Glyph* pSource = source ? GetGlyph(font, source) : NULL;
    if (pSource == NULL)
    {
        LOG_WARNING("Lettera che manca nelle scritte: " + std::string(1, character));
        return NULL;
    }
    switch (character)
    {
        case 'J':  s_Glyphs[key] = MakeJ(*pSource, letterHeight); break;
        case 'Z':  s_Glyphs[key] = MakeZ(*pSource, letterHeight); break;
        case '\'': s_Glyphs[key] = MakeApostrophe(*pSource, letterHeight); break;
        default:   s_Glyphs[key] = MakeUpsideDown(*pSource, letterHeight); break;
    }
    return &s_Glyphs[key];
}

//=================================================================================================
// Accenti
//=================================================================================================

enum Accent
{
    Accent_None,
    Accent_Grave,
    Accent_Acute,
    Accent_Circumflex,
    Accent_Tilde,
    Accent_Diaeresis
};

// Una lettera della scritta
struct TextLetter
{
    char character;
    Accent accent;
    bool bUnderlined;
};

// Dal testo UTF-8 alle lettere con il loro accento
static std::vector<TextLetter> ParseText(const std::string& text)
{
    static const struct { const char* pText; char character; Accent accent; } s_Accented[] =
    {
        { "À", 'A', Accent_Grave }, { "Á", 'A', Accent_Acute }, { "Â", 'A', Accent_Circumflex },
        { "È", 'E', Accent_Grave }, { "É", 'E', Accent_Acute }, { "Ê", 'E', Accent_Circumflex },
        { "Ì", 'I', Accent_Grave }, { "Í", 'I', Accent_Acute }, { "Î", 'I', Accent_Circumflex },
        { "Ò", 'O', Accent_Grave }, { "Ó", 'O', Accent_Acute }, { "Ô", 'O', Accent_Circumflex },
        { "Ù", 'U', Accent_Grave }, { "Ú", 'U', Accent_Acute }, { "Û", 'U', Accent_Circumflex },
        { "Ü", 'U', Accent_Diaeresis }, { "Ñ", 'N', Accent_Tilde }, { "¿", UPSIDE_DOWN_QUESTION, Accent_None },
    };

    std::vector<TextLetter> letters;
    bool bUnderlined = false;
    for (size_t i = 0; i < text.size(); )
    {
        if (text[i] == '_')
        {
            bUnderlined = true;
            i++;
            continue;
        }
        TextLetter letter = { text[i], Accent_None, bUnderlined };
        size_t length = 1;
        if ((uint8)text[i] >= 0x80)
        {
            length = 2;
            letter.character = '?';
            for (const auto& accented : s_Accented)
            {
                if (text.compare(i, 2, accented.pText) == 0)
                {
                    letter.character = accented.character;
                    letter.accent = accented.accent;
                }
            }
        }
        letters.push_back(letter);
        bUnderlined = false;
        i += length;
    }
    return letters;
}

static void DrawAccent(Picture& picture, Accent accent, int centerX, int bottom, CaptionFont font)
{
    // Ogni accento e' alto quattro righe: qui le colonne da riempire, contando dal centro
    static const char* const s_Shapes[][4] =
    {
        { "",          "",          "",          ""          },
        { "##.....",   ".###...",   "..###..",   "...##.."   },
        { ".....##",   "...###.",   "..###..",   "..##..."   },
        { "...#...",   "..###..",   ".##.##.",   "##...##"   },
        { ".##...#",   "####.##",   "##.####",   "#...##."   },
        { ".......",   "##...##",   "##...##",   "......."   },
    };
    static const Color s_Rows[4] =
    {
        { 255, 247, 181, 255 }, { 247, 222, 99, 255 }, { 222, 206, 90, 255 }, { 165, 148, 57, 255 }
    };

    const int scale = font == CaptionFont_Big ? 5 : 4;      // in quarti
    const int height = scale;
    const int width = 7 * scale / 4;
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            const int row = y * 4 / height;
            if (s_Shapes[accent][row][x * 4 / scale] == '#')
            {
                picture.Set(centerX - width / 2 + x, bottom - height + y, s_Rows[row]);
            }
        }
    }
}

//=================================================================================================
// Scritte
//=================================================================================================

static double GetAdvance(const TextLetter& letter, CaptionFont font)
{
    const Glyph* pGlyph = letter.character == ' ' ? NULL : GetGlyph(font, letter.character);
    return pGlyph ? pGlyph->left + pGlyph->picture.width + pGlyph->right : FONT_METRICS[font].space;
}

// Larghezza di una riga di testo
static int GetTextWidth(const std::vector<TextLetter>& letters, CaptionFont font)
{
    double width = 0;
    for (const TextLetter& letter : letters)
    {
        width += GetAdvance(letter, font);
    }
    return (int)(width + 0.5);
}

// Riga sotto le lettere, copiata da quella dei disegni originali.
// Le estremita' restano intere e la parte in mezzo si allunga
static void DrawUnderline(Picture& picture, CaptionFont font, int x1, int x2, int bottom)
{
    const FontUnderline& underline = FONT_UNDERLINES[font];
    const Picture& source = GetCaptionPicture(underline.pImage);
    const int EDGE = 6;
    for (int y = 0; y < underline.height; y++)
    {
        for (int x = x1; x < x2; x++)
        {
            const int sourceX = x - x1 < EDGE ? underline.x1 + x - x1 :
                (x2 - x <= EDGE ? underline.x2 - (x2 - x) : (underline.x1 + underline.x2) / 2);
            const int sourceY = underline.bottom + underline.first + y;
            if (source.IsInside(sourceX, sourceY))
            {
                picture.Set(x, bottom + underline.first + y, source.At(sourceX, sourceY));
            }
        }
    }
}

// Scrive una riga di testo con le lettere del gioco
static void DrawText(Picture& picture, const std::vector<TextLetter>& letters, CaptionFont font, double left, int bottom,
    double squeeze = 0)
{
    const int letterHeight = FONT_METRICS[font].letterHeight;
    double x = left;
    for (const TextLetter& letter : letters)
    {
        const Glyph* pGlyph = letter.character == ' ' ? NULL : GetGlyph(font, letter.character);
        if (pGlyph)
        {
            const int glyphX = (int)floor(x + pGlyph->left + 0.5);
            picture.Draw(pGlyph->picture, glyphX, bottom - letterHeight);
            if (letter.accent != Accent_None)
            {
                DrawAccent(picture, letter.accent, glyphX + pGlyph->picture.width / 2, bottom - letterHeight, font);
            }
            if (letter.bUnderlined)
            {
                DrawUnderline(picture, font, glyphX, glyphX + pGlyph->picture.width, bottom);
            }
        }
        x += GetAdvance(letter, font) - squeeze;
    }
}

// L'alone dipende solo dalla distanza dalla lettera: questi sono i suoi colori
static void AddGlow(Picture& picture)
{
    static const struct { int distance2; Color color; } s_Glow[] =
    {
        { 1,  { 246, 240, 234, 255 } }, { 2,  { 239, 230, 214, 255 } }, { 4,  { 225, 204, 187, 255 } },
        { 5,  { 211, 200, 143, 255 } }, { 8,  { 189, 145, 107, 255 } }, { 9,  { 182, 132, 89, 255 } },
        { 10, { 178, 126, 80, 255 } },  { 13, { 164, 112, 56, 255 } },  { 17, { 156, 89, 31, 255 } },
        { 18, { 154, 85, 26, 255 } },   { 20, { 151, 84, 18, 255 } }
    };
    const int RADIUS = 4;

    const Picture letters = picture;
    for (int y = 0; y < picture.height; y++)
    {
        for (int x = 0; x < picture.width; x++)
        {
            if (letters.At(x, y).a != 0)
            {
                continue;
            }
            int nearest = 100;
            for (int dy = -RADIUS; dy <= RADIUS; dy++)
            {
                for (int dx = -RADIUS; dx <= RADIUS; dx++)
                {
                    if (dx * dx + dy * dy < nearest && letters.IsInside(x + dx, y + dy) && letters.At(x + dx, y + dy).a != 0)
                    {
                        nearest = dx * dx + dy * dy;
                    }
                }
            }
            for (const auto& glow : s_Glow)
            {
                if (nearest <= glow.distance2)
                {
                    picture.At(x, y) = glow.color;
                    break;
                }
            }
        }
    }
}

// Le voci che non si possono scegliere sono marroni
// L'ombra nera, due punti piu' in basso e a destra
static void AddShadow(Picture& picture)
{
    const Picture letters = picture;
    for (int y = 2; y < picture.height; y++)
    {
        for (int x = 2; x < picture.width; x++)
        {
            if (letters.At(x - 2, y - 2).a != 0 && letters.At(x, y).a == 0)
            {
                picture.At(x, y) = Color { 0, 0, 0, 255 };
            }
        }
    }
}

// Scurisce la scritta, per le voci che non si possono scegliere
static void MakeDisabled(Picture& picture)
{
    for (Color& pixel : picture.pixels)
    {
        if (pixel.a != 0)
        {
            const int light = (std::max)((std::max)(pixel.r, pixel.g), pixel.b);
            pixel.r = (uint8)(20 + light * 48 / 255);
            pixel.g = (uint8)(12 + light * 34 / 255);
            pixel.b = (uint8)(9 + light * 26 / 255);
        }
    }
}

// Divide il testo dove c'e' una barra verticale
static std::vector<std::string> SplitLines(const std::string& text)
{
    std::vector<std::string> lines(1);
    for (char character : text)
    {
        if (character == '|')
        {
            lines.push_back("");
        }
        else
        {
            lines.back() += character;
        }
    }
    return lines;
}

shared_ptr<Image> Captions::Create(const CaptionRequest& request)
{
    const CaptionFont font = request.font;
    const FontMetrics& metrics = FONT_METRICS[font];
    const std::vector<std::string> lines = SplitLines(request.text);

    // Nei titoli sopra le lettere non c'e' posto: gli accenti allungano l'immagine verso l'alto
    int above = 0;
    int textWidth = 0;
    for (const std::vector<std::string>* pTexts : { &lines, &request.groupTexts })
    {
        for (const std::string& text : *pTexts)
        {
            const std::vector<TextLetter> letters = ParseText(text);
            textWidth = (std::max)(textWidth, GetTextWidth(letters, font));
            if (font == CaptionFont_Big && std::any_of(letters.begin(), letters.end(),
                [](const TextLetter& letter) { return letter.accent != Accent_None; }))
            {
                above = 7;
            }
        }
    }

    const Picture* pKept = request.keepImage.empty() ? NULL : &GetCaptionPicture(request.keepImage, true);
    const int grow = request.bCanGrow ? (std::max)(0, metrics.margin + textWidth + metrics.space - request.keepX) : 0;
    Picture picture(pKept ? pKept->width + grow : textWidth + 2 * metrics.margin,
        pKept ? pKept->height : above + metrics.height + ((int)lines.size() - 1) * metrics.lineHeight);

    for (size_t i = 0; i < lines.size(); i++)
    {
        const std::vector<TextLetter> letters = ParseText(lines[i]);
        // Su piu' righe si sta in mezzo; le voci che cambiano valore restano a sinistra
        const double left = lines.size() == 1 ? metrics.margin : (picture.width - GetTextWidth(letters, font)) / 2.0;
        const int bottom = above + metrics.bottom + (int)i * metrics.lineHeight + (pKept ? pKept->height - metrics.height : 0) / 2;
        // Se la parte tenuta non si puo' spostare le lettere si stringono
        const int excess = pKept && !request.bCanGrow ? metrics.margin + GetTextWidth(letters, font) + 4 - request.keepX : 0;
        DrawText(picture, letters, font, left, bottom, excess > 0 ? (double)excess / letters.size() : 0);
    }
    if (font == CaptionFont_Big)
    {
        DrawUnderline(picture, font, 1, picture.width - 1, above + metrics.bottom);
    }

    if (request.style == CaptionStyle_Active)
    {
        AddGlow(picture);
    }
    else if (request.style == CaptionStyle_Disabled)
    {
        MakeDisabled(picture);
    }
    else
    {
        AddShadow(picture);
    }

    if (pKept)
    {
        for (int y = 0; y < picture.height; y++)
        {
            for (int x = request.keepX; x < pKept->width; x++)
            {
                picture.At(x + grow, y) = pKept->At(x, y);
            }
        }
    }
    shared_ptr<Image> pImage = ToImage(picture);
    if (pImage)
    {
        pImage->SetOffset(0, -above);
    }
    return pImage;
}

//=================================================================================================
// Pagina di aiuto
//=================================================================================================

// Scritta rimpicciolita con l'ombra nera, come quelle della pagina di aiuto
static void DrawHelpText(Picture& page, const std::string& text, int x, int bottom, bool bAlignRight, bool bGray)
{
    const CaptionFont font = CaptionFont_Small;
    const FontMetrics& metrics = FONT_METRICS[font];
    const std::vector<TextLetter> letters = ParseText(text);
    Picture big(GetTextWidth(letters, font) + 4, metrics.height);
    DrawText(big, letters, font, 2, metrics.bottom);

    const double SHRINK = 1.55;
    Picture small((int)(big.width / SHRINK) + 1, (int)(big.height / SHRINK) + 1);
    for (int y = 0; y < small.height; y++)
    {
        for (int x2 = 0; x2 < small.width; x2++)
        {
            // Media dei punti coperti
            double sum[3] = { 0, 0, 0 };
            double covered = 0;
            double all = 0;
            for (int sy = (int)(y * SHRINK); sy < (y + 1) * SHRINK; sy++)
            {
                for (int sx = (int)(x2 * SHRINK); sx < (x2 + 1) * SHRINK; sx++)
                {
                    const double part = ((std::min)(sy + 1.0, (y + 1) * SHRINK) - (std::max)((double)sy, y * SHRINK)) *
                        ((std::min)(sx + 1.0, (x2 + 1) * SHRINK) - (std::max)((double)sx, x2 * SHRINK));
                    all += part;
                    if (big.IsInside(sx, sy) && big.At(sx, sy).a != 0)
                    {
                        const Color& pixel = big.At(sx, sy);
                        covered += part;
                        sum[0] += pixel.r * part;
                        sum[1] += pixel.g * part;
                        sum[2] += pixel.b * part;
                    }
                }
            }
            if (covered > 0)
            {
                Color color = { (uint8)(sum[0] / covered), (uint8)(sum[1] / covered), (uint8)(sum[2] / covered),
                    (uint8)((std::min)(255.0, 330 * covered / all)) };
                if (bGray)
                {
                    const uint8 light = (uint8)((color.r + color.g) * 0.42);
                    color.r = color.g = color.b = light;
                }
                small.At(x2, y) = color;
            }
        }
    }

    const int left = bAlignRight ? x - small.width : x;
    const int top = bottom - (int)(metrics.bottom / SHRINK);
    for (int pass = 0; pass < 2; pass++)
    {
        const int shift = pass == 0 ? 2 : 0;    // prima l'ombra
        for (int y = 0; y < small.height; y++)
        {
            for (int x2 = 0; x2 < small.width; x2++)
            {
                const Color& pixel = small.At(x2, y);
                const int pageX = left + x2 + shift;
                const int pageY = top + y + shift;
                if (pixel.a == 0 || !page.IsInside(pageX, pageY))
                {
                    continue;
                }
                Color& under = page.At(pageX, pageY);
                const int alpha = pixel.a;
                under.r = (uint8)((under.r * (255 - alpha) + (pass ? pixel.r : 0) * alpha) / 255);
                under.g = (uint8)((under.g * (255 - alpha) + (pass ? pixel.g : 0) * alpha) / 255);
                under.b = (uint8)((under.b * (255 - alpha) + (pass ? pixel.b : 0) * alpha) / 255);
            }
        }
    }
}

shared_ptr<Image> Captions::CreateHelp(const std::string& background, const std::string& title,
    const std::vector<std::pair<std::string, std::string>>& rows)
{
    Picture page = LoadPicture(background);
    if (page.pixels.empty())
    {
        return nullptr;
    }

    const std::vector<TextLetter> letters = ParseText(title);
    const int width = GetTextWidth(letters, CaptionFont_Normal);
    const int left = (page.width - width) / 2;
    Picture titlePicture(page.width, FONT_METRICS[CaptionFont_Normal].height);
    DrawText(titlePicture, letters, CaptionFont_Normal, left, FONT_METRICS[CaptionFont_Normal].bottom);
    DrawUnderline(titlePicture, CaptionFont_Normal, left, left + width, FONT_METRICS[CaptionFont_Normal].bottom);
    Picture shadow = titlePicture;
    for (Color& pixel : shadow.pixels)
    {
        pixel = Color { 0, 0, 0, pixel.a };
    }
    const int TITLE_Y = 143;
    page.Draw(shadow, 2, TITLE_Y + 2);
    page.Draw(titlePicture, 0, TITLE_Y);

    // Le stesse righe dell'immagine inglese
    int bottom = 219;
    for (const auto& row : rows)
    {
        DrawHelpText(page, row.first, 240, bottom, true, false);
        DrawHelpText(page, row.second, 252, bottom, false, true);
        bottom += 20;
    }
    return ToImage(page);
}
