#ifndef MENU_EFFECTS_H_
#define MENU_EFFECTS_H_

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <functional>
#include <vector>

#include <libwap.h>

#include "../SharedDefines.h"

class Image;

// Tutto quello che nel menu si muove: la sciabola del mouse, le monete accanto alla voce scelta,
// Claw che passeggia, le scintille sul logo, la schermata del titolo e la pergamena che si srotola.
// Le posizioni sono in punti dello schermo da 640x480.
class MenuEffects
{
public:
    // bInGame: nella pausa ci sono solo la sciabola e le monete
    MenuEffects(SDL_Renderer* pRenderer, bool bInGame);
    ~MenuEffects();

    // bNew: il menu e' stato appena creato, cioe' si arriva dall'avvio o da una partita.
    // Tornando da un filmato la pagina compare subito, senza pergamena.
    void Enter(bool bNew);
    void Update(uint32 msDiff);

    // Finche' ci sono il titolo o la pergamena il menu non ascolta i comandi
    bool IsBusy() const { return m_Phase != Phase_Menu; }
    void Skip();
    // La pergamena si chiude e si riapre su un'altra pagina. pFrom e pTo: cartelle dei suoni, come "MENU" o "HELP"
    void ChangePage(const std::string& from, const std::string& to, std::function<void()> onClosed, std::function<void()> onOpened);

    // Parte della pagina da disegnare, in punti da 640x480; false se la pagina non si vede
    bool GetVisiblePart(int& left, int& right) const;
    bool IsTitleVisible() const { return m_Phase == Phase_TitleOpens || m_Phase == Phase_Title || m_Phase == Phase_TitleFades || m_Phase == Phase_TitleCloses; }
    Image* GetTitle() const { return m_pTitle.get(); }

    // items: spazio preso dalle voci della pagina; chosen: la voce scelta; bNarrow: monete strette alla voce
    void Render(const Point& scale, const SDL_Rect& items, const SDL_Rect& chosen, bool bNarrow);
    // La sciabola va sopra a tutto, anche alle finestre
    void RenderCursor(const Point& scale);

    // I colori delle immagini del menu, che stanno in fondo al file del suo sfondo
    static WapPal* GetMenuPalette();

private:
    enum Phase { Phase_TitleOpens, Phase_Title, Phase_TitleFades, Phase_TitleCloses, Phase_MenuOpens, Phase_PageCloses, Phase_PageOpens, Phase_Menu };
    enum ClawState { Claw_Waits, Claw_Chooses, Claw_Walks, Claw_Stands };

    typedef std::vector<shared_ptr<Image> > Images;

    // Immagini a tempo: il conto riparte da zero a ogni immagine
    struct Animation
    {
        void Start(int first, int count, int duration) { m_First = first; m_Count = count; m_Duration = duration; m_Index = 0; m_Time = 0; }
        bool Advance(uint32 msDiff);    // true quando cambia immagine
        int GetImage() const { return m_First + m_Index; }

        int m_First = 0;
        int m_Count = 1;
        int m_Duration = 100;
        int m_FirstDuration = 0;    // se diversa da zero vale per la prima immagine
        int m_Index = 0;
        uint32 m_Time = 0;
    };

    // Un luccichio sul menu
    struct Sparkle
    {
        int m_Wait;
        Animation m_Animation;
    };

    void SetPhase(Phase phase);
    bool IsRolling() const;
    void StartMusic();
    void PlayMenuSound(const char* pSound);
    void UpdateMusic(uint32 msDiff);
    void UpdateClaw(uint32 msDiff);

    void LoadParchment();
    int GetParchmentStep() const;
    void RenderParchment(const Point& scale);
    void RenderImage(const Point& scale, Image* pImage, int x, int y, bool bMirrored = false);
    void RenderSmallText(const Point& scale);

    bool m_bInGame;
    SDL_Renderer* m_pRenderer;
    Phase m_Phase;
    std::string m_FromPage;
    std::string m_ToPage;
    std::function<void()> m_OnClosed;
    std::function<void()> m_OnOpened;
    uint32 m_PhaseTime;

    Images m_Cursor;
    Images m_Coins;
    Images m_Claw;
    Images m_Sparkle;
    shared_ptr<Image> m_pTitle;

    Animation m_CursorAnimation;
    Animation m_CoinAnimation;
    std::vector<Sparkle> m_Sparkles;

    ClawState m_ClawState;
    Animation m_ClawAnimation;
    int m_ClawTime;
    int m_ClawX;
    int m_ClawPlace;
    bool m_bClawMirrored;

    shared_ptr<Mix_Chunk> m_pTitleSound;
    uint32 m_TitleLength;
    shared_ptr<Mix_Chunk> m_pMusic;
    int m_MusicTime;

    // Pergamena: indici della carta, tabella delle luci e colori
    std::vector<uint8> m_Paper;
    std::vector<uint8> m_Lights;
    uint32 m_PaperColors[256];
    std::vector<int> m_RollColumns;
    std::vector<int> m_RollLights;
    SDL_Texture* m_pRolls[2];
    int m_DrawnStep;
};

#endif
