#ifndef VITA_MUSIC_H_
#define VITA_MUSIC_H_

#ifdef VITA

#include <cstddef>

// Musica MIDI sulla Vita. La SDL_mixer della console non sa usare gli strumenti del gioco
// (CLAW4.SF2 o CLAW.SF2, cartella MUSIC del CD): qui li suona FluidSynth, come su PC.
namespace VitaMusic
{
    // Va chiamata dopo Mix_OpenAudio. Senza file degli strumenti torna false e il gioco resta senza musica
    bool Init();
    // Fa suonare a noi la musica. Da richiamare dopo un filmato, che la prende per la sua voce
    void Connect();
    void Play(const char* pData, size_t size, bool bLooping);
    void Stop();
    void Close();                   // Prima di Mix_CloseAudio, all'uscita dal gioco
    void SetPaused(bool bPaused);
    void SetVolume(int volume);     // da 0 a MIX_MAX_VOLUME
}

#endif

#endif
