#ifndef IMAGE_H_
#define IMAGE_H_

#include <libwap.h>
#include <SDL2/SDL.h>
#include <stdint.h>

// Un'immagine pronta da disegnare
class Image
{
public:
    Image();
    Image(SDL_Texture* pSDLTexture);
    ~Image();

    static SDL_Texture* GetTextureFromPid(WapPid* pid, SDL_Renderer* renderer);
    static Image* CreateImage(WapPid* pid, SDL_Renderer* renderer);
    static Image* CreatePcxImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer, bool useColorKey = false, SDL_Color colorKey = { 0, 0, 0, 0 });
    static Image* CreatePngImage(char* rawBuffer, uint32_t size, SDL_Renderer* renderer);
    static Image* CreateImageFromColor(SDL_Color color, int w, int h, SDL_Renderer* pRenderer);

    inline SDL_Texture* GetTexture() { return m_pTexture; }
    inline int GetWidth() { return m_Width; }
    inline int GetHeight() { return m_Height; }
    inline int GetOffsetX() { return m_OffsetX; }
    inline int GetOffsetY() { return m_OffsetY; }

    void SetOffset(int x, int y) { m_OffsetX = x; m_OffsetY = y; }

    // MPDEVHEADS: quale testa disegnare al posto di questa immagine (-1 nessuna)
    int GetDevHead() const { return m_DevHead; }
    void SetDevHead(int head) { m_DevHead = head; }

    // Memoria video occupata da tutte le immagini: sulla Vita ce n'e' poca
    static size_t GetTexturesSize() { return s_TexturesSize; }

    SDL_Rect GetPositonRect(int32_t x, int32_t y);

private:
    bool Initialize(WapPid* pid, SDL_Renderer* renderer);
    bool Initialize(SDL_Texture* pTexture);

    void CountTexture();

    static size_t s_TexturesSize;

    SDL_Texture* m_pTexture;
    size_t m_TextureSize = 0;
    int m_Width;
    int m_Height;
    int m_OffsetX;
    int m_OffsetY;
    int m_DevHead = -1;
};

#endif
