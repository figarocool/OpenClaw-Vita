#ifdef VITA

#include "VitaMusic.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <fluidsynth/fluidsynth.h>

#include "../Logger/Logger.h"

namespace
{
    fluid_settings_t* s_pSettings = NULL;
    fluid_synth_t* s_pSynth = NULL;
    fluid_player_t* s_pPlayer = NULL;
    SDL_mutex* s_pMutex = NULL;
    std::string s_SoundFont;
    std::vector<char> s_Song;
    std::vector<Sint16> s_Stereo;
    int s_Channels = 2;
    volatile int s_Volume = MIX_MAX_VOLUME;
    volatile bool s_bPaused = false;
    bool s_bHeard = true;

    // Chiamata dalla SDL quando servono altri suoni
    void Fill(void*, Uint8* pStream, int length)
    {
        Sint16* pOut = (Sint16*)pStream;
        const int frames = length / (int)sizeof(Sint16) / s_Channels;

        // Mentre si leggono gli strumenti il lucchetto e' chiuso: silenzio, senza bloccare gli altri suoni
        if (SDL_TryLockMutex(s_pMutex) != 0)
        {
            return;
        }
        if (s_pPlayer != NULL && !s_bPaused)
        {
            s_Stereo.resize(frames * 2);
            fluid_synth_write_s16(s_pSynth, frames, &s_Stereo[0], 0, 2, &s_Stereo[0], 1, 2);
            for (int i = 0; i < frames && !s_bHeard; i++)
            {
                if (abs(s_Stereo[i * 2]) > 500)
                {
                    s_bHeard = true;
                    LOG("Musica: il brano suona");
                }
            }
            for (int i = 0; i < frames; i++)
            {
                const int left = s_Stereo[i * 2] * s_Volume / MIX_MAX_VOLUME;
                const int right = s_Stereo[i * 2 + 1] * s_Volume / MIX_MAX_VOLUME;
                if (s_Channels == 1)
                {
                    pOut[i] = (Sint16)((left + right) / 2);
                }
                else
                {
                    pOut[i * s_Channels] = (Sint16)left;
                    pOut[i * s_Channels + 1] = (Sint16)right;
                }
            }
        }
        SDL_UnlockMutex(s_pMutex);
    }

    // Da chiamare con il lucchetto gia' preso
    void StopLocked()
    {
        if (s_pPlayer != NULL)
        {
            fluid_player_stop(s_pPlayer);
            delete_fluid_player(s_pPlayer);
            s_pPlayer = NULL;
            fluid_synth_system_reset(s_pSynth);
        }
    }

    // Leggere gli strumenti dura un secondo e mezzo: si fa mentre il gioco carica il resto.
    // Il lucchetto resta chiuso fino alla fine, quindi chi vuole la musica aspetta
    int LoadInstruments(void* pStarted)
    {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);     // Prima viene il gioco
        SDL_LockMutex(s_pMutex);
        SDL_SemPost((SDL_sem*)pStarted);

        fluid_synth_t* pSynth = new_fluid_synth(s_pSettings);
        const bool bLoaded = pSynth != NULL && fluid_synth_sfload(pSynth, s_SoundFont.c_str(), 1) >= 0;
        if (bLoaded)
        {
            s_pSynth = pSynth;
        }
        SDL_UnlockMutex(s_pMutex);

        if (bLoaded)
        {
            LOG("Musica: strumenti letti da " + s_SoundFont);
        }
        else
        {
            LOG_ERROR("Musica: non riesco a leggere " + s_SoundFont);
        }
        return 0;
    }
}

bool VitaMusic::Init()
{
    int frequency = 0;
    Uint16 format = 0;
    if (Mix_QuerySpec(&frequency, &format, &s_Channels) == 0 || format != AUDIO_S16SYS)
    {
        LOG_ERROR("Musica: formato audio non adatto");
        return false;
    }

    const char* names[] = { "CLAW4.SF2", "CLAW.SF2" };
    for (const char* pName : names)
    {
        const std::string path = std::string("ux0:data/openclaw/") + pName;
        if (std::ifstream(path.c_str()).good())
        {
            s_SoundFont = path;
            break;
        }
    }
    if (s_SoundFont.empty())
    {
        LOG_ERROR("Musica: manca ux0:data/openclaw/CLAW4.SF2 (cartella MUSIC del CD)");
        return false;
    }

    s_pSettings = new_fluid_settings();
    fluid_settings_setnum(s_pSettings, "synth.sample-rate", frequency);
    // Meno lavoro per il processore: niente effetti e non troppe note insieme
    fluid_settings_setint(s_pSettings, "synth.polyphony", 48);
    fluid_settings_setstr(s_pSettings, "synth.reverb.active", "no");
    fluid_settings_setstr(s_pSettings, "synth.chorus.active", "no");

    s_pMutex = SDL_CreateMutex();
    SDL_sem* pStarted = SDL_CreateSemaphore(0);
    SDL_Thread* pThread = SDL_CreateThread(LoadInstruments, "LoadInstruments", pStarted);
    if (pThread == NULL)
    {
        LoadInstruments(pStarted);
    }
    else
    {
        SDL_SemWait(pStarted);
        SDL_DetachThread(pThread);
    }
    SDL_DestroySemaphore(pStarted);
    Connect();
    return true;
}

void VitaMusic::Connect()
{
    if (s_pMutex != NULL)
    {
        Mix_HookMusic(Fill, NULL);
    }
}

void VitaMusic::Play(const char* pData, size_t size, bool bLooping)
{
    if (s_pMutex == NULL)
    {
        return;
    }
    SDL_LockMutex(s_pMutex);
    if (s_pSynth == NULL)
    {
        SDL_UnlockMutex(s_pMutex);
        return;
    }
    StopLocked();
    s_bHeard = false;
    s_Song.assign(pData, pData + size);
    s_pPlayer = new_fluid_player(s_pSynth);
    fluid_player_add_mem(s_pPlayer, &s_Song[0], s_Song.size());
    fluid_player_set_loop(s_pPlayer, bLooping ? -1 : 1);
    if (fluid_player_play(s_pPlayer) != FLUID_OK)
    {
        LOG_ERROR("Musica: brano non leggibile");
    }
    SDL_UnlockMutex(s_pMutex);
}

void VitaMusic::Stop()
{
    if (s_pMutex != NULL)
    {
        SDL_LockMutex(s_pMutex);
        StopLocked();
        SDL_UnlockMutex(s_pMutex);
    }
}

void VitaMusic::SetPaused(bool bPaused) { s_bPaused = bPaused; }
void VitaMusic::SetVolume(int volume) { s_Volume = (std::max)(0, (std::min)(MIX_MAX_VOLUME, volume)); }

#endif
