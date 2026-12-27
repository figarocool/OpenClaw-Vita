#ifndef __CUTSCENE_H__
#define __CUTSCENE_H__

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include "../SharedDefines.h"
#include "../Events/EventMgr.h"
#include "../Video/SmackerDecoder.h"

// I filmati in CLAW.FEC, nell'ordine in cui si vedono
enum Movie
{
    Movie_Logo = 0,
    Movie_Intro,
    Movie_Escape,           // Dopo il livello 2
    Movie_OutOfTheWoods,    // Dopo il livello 4
    Movie_Tavern,           // Dopo il livello 6
    Movie_Chase,            // Dopo il livello 8
    Movie_Reunited,         // Dopo il livello 10
    Movie_TigerIsland,      // Dopo il livello 12
    Movie_WeMeetAgain,      // Dopo il livello 13
    Movie_Ceremony          // Dopo il livello 14 (finale)
};

namespace Cutscenes
{
    // I filmati sono accesi e il loro file c'e'
    bool AreAvailable();
    // Logo e introduzione, all'avvio del gioco
    std::vector<int> GetStartupMovies();
    // Il filmato dopo quel livello, -1 se non c'e'
    int GetMovieAfterLevel(int levelNumber);
    // Introduzione e filmati sbloccati, uno dopo l'altro: si ferma al primo ancora da vedere
    std::vector<int> GetUnlockedMovies();
}

// Mostra i filmati a tutto schermo. Un tasto o un clic salta quello in corso, Esc li salta tutti.
// Alla fine manda l'evento di chiusura.
class ScreenElementCutscene : public IScreenElement
{
public:
    ScreenElementCutscene(SDL_Renderer* pRenderer, const std::vector<int>& movies, IEventDataPtr pFinishedEvent);
    virtual ~ScreenElementCutscene();

    // Funzioni di IScreenElement
    virtual void VOnLostDevice() override { }
    virtual void VOnUpdate(uint32 msDiff) override;
    virtual void VOnRender(uint32 msDiff) override;

    virtual int32 VGetZOrder() const override { return 30000; }
    virtual void VSetZOrder(int32 const zOrder) override { }
    virtual bool VIsVisible() override { return true; }
    virtual void VSetVisible(bool visible) override { }

    virtual bool VOnEvent(SDL_Event& evt) override;

private:
    // Passa al prossimo filmato, falso se sono finiti
    bool StartNextMovie();
    bool StartMovie(int movieIdx);
    void StopMovie();
    void StartAudio();
    void StopAudio();
    // Tiene pronto l'audio delle prossime immagini
    void FeedAudio();
    // Chiamata dal thread dell'audio
    static void AudioCallback(void* pUserData, Uint8* pStream, int length);
    void UpdateTexture();
    void Finish();

    SDL_Renderer* m_pRenderer;
    std::vector<int> m_Movies;
    int m_NextMovieListIdx;
    IEventDataPtr m_pFinishedEvent;
    bool m_bFinished;
    bool m_bSkipCurrent;
    bool m_bSkipAll;

    SmackerDecoder m_Decoder;
    SDL_Texture* m_pTexture;
    uint32 m_MovieStartTime;

    // L'audio passa dal posto della musica di SDL_mixer (durante i filmati non c'e' altra musica)
    bool m_bAudioHooked;
    SDL_mutex* m_pAudioMutex;
    SDL_AudioCVT m_AudioCvt;
    Uint16 m_MixerFormat;
    int m_MixerBytesPerSecond;
    int m_NextAudioFrame;
    std::vector<uint8_t> m_DecodedAudio;
    std::vector<uint8_t> m_ConvertedAudio;
    // In comune con il thread dell'audio
    std::vector<uint8_t> m_AudioQueue;
    size_t m_AudioQueueReadPos;
    int m_AudioVolume;
};

#endif
