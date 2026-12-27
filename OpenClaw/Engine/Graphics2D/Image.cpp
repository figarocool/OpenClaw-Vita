#include <assert.h>
#include <algorithm>
#include <SDL2/SDL_image.h>
#include "Image.h"
#include "../SharedDefines.h"

size_t Image::s_TexturesSize = 0;

void Image::CountTexture()
{
    // 4 byte per punto, righe arrotondate a 8 punti come sulla Vita
    s_TexturesSize -= m_TextureSize;
    m_TextureSize = m_pTexture ? (size_t)((m_Width + 7) & ~7) * m_Height * 4 : 0;
    s_TexturesSize += m_TextureSize;
}

Image::Image()
    :
    m_Width(0),
    m_Height(0),
    m_OffsetX(0),
    m_OffsetY(0),
    m_pTexture(NULL)
{
    
}

Image::Image(SDL_Texture* pSDLTexture)
    :
    m_pTexture(pSDLTexture),
    m_OffsetX(0),
    m_OffsetY(0)
{
    assert(pSDLTexture != NULL);
    SDL_QueryTexture(pSDLTexture, NULL, NULL, &m_Width, &m_Height);
    CountTexture();
}

// Libera la texture
Image::~Image()
{
    if (m_pTexture) {
        SDL_DestroyTexture(m_pTexture);
        m_pTexture = NULL;
        CountTexture();
    }
}

// Il riquadro dell'immagine, con il centro nel punto dato
SDL_Rect Image::GetPositonRect(int32_t x, int32_t y)
{
    int positionX = x - m_Width / 2 + m_OffsetX;
    int positionY = y - m_Height / 2 + m_OffsetY;

    SDL_Rect rect = { positionX, positionY, m_Width, m_Height };

    return rect;
}

SDL_Texture* Image::GetTextureFromPid(WapPid* pid, SDL_Renderer* renderer)
{
    assert(pid != NULL);
    assert(renderer != NULL);
    
    uint32_t width = pid->width;
    uint32_t height = pid->height;

    SDL_Surface* surface = Util::CreateRGBSurface(0, width, height, 32);
    assert(surface != NULL);

    // Copia riga per riga: la superficie tiene i colori come R, G, B, A in quest'ordine
    const uint32_t pixelsCount = std::min<uint32_t>(pid->colorsCount, width * height);
    for (uint32_t firstPixel = 0; firstPixel < pixelsCount; firstPixel += width)
    {
        const WAP_ColorRGBA* pColor = &pid->colors[firstPixel];
        const uint32_t rowPixels = std::min(width, pixelsCount - firstPixel);
        Uint8* pOut = (Uint8*)surface->pixels + (firstPixel / width) * surface->pitch;
        for (uint32_t x = 0; x < rowPixels; x++, pColor++, pOut += 4)
        {
            pOut[0] = pColor->r;
            pOut[1] = pColor->g;
            pOut[2] = pColor->b;
            pOut[3] = pColor->a;
        }
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    assert(texture != NULL);

    SDL_FreeSurface(surface);

    return texture;
}

// Immagine da un file PID del gioco
Image* Image::CreateImage(WapPid* pid, SDL_Renderer* renderer)
{
    Image* image = new Image();
    if (!image->Initialize(pid, renderer))
    {
        delete image;
        return NULL;
    }

    return image;
}

Image* Image::CreatePcxImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer, bool useColorKey, SDL_Color colorKey)
{
    Image* pImage = new Image();
    SDL_RWops* pRWops = SDL_RWFromMem((void*)rawBuffer, size);
    SDL_Surface* pSurface = IMG_LoadPCX_RW(pRWops);
    if (pSurface == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (useColorKey)
    {
        // Nelle immagini PCX e' trasparente il colore numero 0, che cambia
        // da un'edizione all'altra (nero in alcune, magenta per esempio in quella polacca)
        if (pSurface->format->palette != NULL)
        {
            SDL_SetColorKey(pSurface, SDL_TRUE, 0);
        }
        else
        {
            SDL_SetColorKey(pSurface, SDL_TRUE, SDL_MapRGB(pSurface->format, colorKey.r, colorKey.g, colorKey.b));
        }
    }

    SDL_Texture* pTexture = SDL_CreateTextureFromSurface(renderer, pSurface);
    SDL_FreeSurface(pSurface);

    if (pTexture == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (!pImage->Initialize(pTexture))
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        SDL_DestroyTexture(pTexture);
        return NULL;
    }

    return pImage;
}

// Immagine da un file PNG
Image* Image::CreatePngImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer)
{
    Image* pImage = new Image();
    SDL_RWops* pRWops = SDL_RWFromMem((void*)rawBuffer, size);
    SDL_Surface* pSurface = IMG_LoadPNG_RW(pRWops);
    if (pSurface == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    SDL_Texture* pTexture = SDL_CreateTextureFromSurface(renderer, pSurface);
    SDL_FreeSurface(pSurface);

    if (pTexture == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (!pImage->Initialize(pTexture))
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        SDL_DestroyTexture(pTexture);
        return NULL;
    }

    return pImage;
}

// Rettangolo di un solo colore
Image* Image::CreateImageFromColor(SDL_Color color, int w, int h, SDL_Renderer* pRenderer)
{
    Image* pImage = new Image();

    SDL_Surface* pSurface = SDL_CreateRGBSurface(0, w, h, 32, 0, 0, 0, 0);
    SDL_FillRect(pSurface, NULL, SDL_MapRGB(pSurface->format, color.r, color.g, color.b));
    SDL_Texture* pTextureRect = SDL_CreateTextureFromSurface(pRenderer, pSurface);

    SDL_FreeSurface(pSurface);

    if (pTextureRect == NULL)
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        return NULL;
    }

    if (!pImage->Initialize(pTextureRect))
    {
        LOG_ERROR(IMG_GetError());
        delete pImage;
        SDL_DestroyTexture(pTextureRect);
        return NULL;
    }

    return pImage;
}

// Disegna il PID e ricorda misure e spostamento
bool Image::Initialize(WapPid* pid, SDL_Renderer* renderer)
{
    if (pid == NULL || renderer == NULL)
    {
        return false;
    }

    m_Width = pid->width;
    m_Height = pid->height;
    m_OffsetX = pid->offsetX;
    m_OffsetY = pid->offsetY;

    m_pTexture = GetTextureFromPid(pid, renderer);
    if (m_pTexture == NULL)
    {
        return false;
    }

    CountTexture();
    return true;
}

// Prende le misure dalla texture
bool Image::Initialize(SDL_Texture* pTexture)
{
    if (pTexture == NULL)
    {
        return false;
    }

    SDL_QueryTexture(pTexture, NULL, NULL, &m_Width, &m_Height);
    m_OffsetX = m_OffsetY = 0;
    m_pTexture = pTexture;

    CountTexture();
    return true;
}