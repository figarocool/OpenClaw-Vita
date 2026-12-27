#ifndef CREDITS_H_
#define CREDITS_H_

#include <SDL2/SDL.h>
#include <map>
#include <vector>

#include "../SharedDefines.h"

class Image;

// I titoli che salgono: prima il testo del gioco del 1997, poi i ringraziamenti a chi lo ha riscritto.
// Le misure sono in punti dello schermo da 640x480.
class Credits
{
public:
    explicit Credits(SDL_Renderer* pRenderer);
    ~Credits();

    // La pagina e' tutta aperta: parte la musica e il testo comincia a salire
    void Start();
    void Stop();
    void Update(uint32 msDiff);
    void Render(const Point& scale);
    // Con giu' e su si va avanti e indietro in fretta. true se il tasto o il clic serviva qui
    bool OnEvent(const SDL_Event& evt, const Point& scale);

private:
    // Una riga dei titoli: testo o immagine
    struct Row
    {
        int y;                      // dall'inizio dei titoli
        int x;
        std::string text;
        shared_ptr<Image> pImage;   // al posto del testo
        int height;
    };

    void AddOriginalText();
    void AddThanks();
    void AddCentered(const std::string& text);
    void AddTitle(const std::string& text, bool bBig);
    void AddPhotos();

    SDL_Texture* GetRowTexture(size_t row);
    void FreeTextures();
    void DrawText(const std::string& text, int x, int y, const Point& scale);
    void ToggleDance();

    SDL_Renderer* m_pRenderer;
    std::vector<Row> m_Rows;
    std::map<size_t, SDL_Texture*> m_Textures;  // solo le righe che si vedono
    int m_Height;           // di tutti i titoli
    int m_NameMiddle;       // l'ultimo nome dei ringraziamenti, che si ferma in mezzo allo schermo
    bool m_bRunning;
    double m_Position;      // quanto e' salito il testo
    int m_Direction;        // 1 giu' tenuto, -1 su tenuto
    int m_WaitTime;         // fermo sull'ultimo nome

    // La sorpresa nascosta: un clic nell'angolo in alto a sinistra
    bool m_bDance;
    int m_DanceTime;
    int m_ColorTime;
    SDL_Color m_Color;
};

#endif
