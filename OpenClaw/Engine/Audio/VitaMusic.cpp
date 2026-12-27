#ifdef VITA

#include "VitaMusic.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include <malloc.h>
#include <cstdlib>
#include <cstring>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <fluidsynth/fluidsynth.h>

#include "../Logger/Logger.h"
#include "../Util/SpeedLog.h"

// Memoria a parte per la FluidSynth (vedi CMakeLists.txt). Legge un brano a pezzetti, con migliaia di richieste,
// e lo rilegge ogni volta che ricomincia: con la memoria di tutti il gioco aspettava il suo turno e perdeva
// anche 10 millesimi a ogni cambio di musica
namespace
{
    const size_t MUSIC_MEMORY = 8 * 1024 * 1024;
    const size_t SMALL_REQUEST = 32 * 1024;         // I suoni degli strumenti sono grandi e restano con gli altri
    char* s_pMusicMemory = NULL;
    SceClibMspace s_MusicSpace = NULL;
    std::atomic_flag s_MusicMemoryBusy = ATOMIC_FLAG_INIT;

    // Sulla Vita la musica usa sempre lo stesso blocco di memoria, un brano alla volta
    struct MusicMemoryLock
    {
        MusicMemoryLock()
        {
            while (s_MusicMemoryBusy.test_and_set(std::memory_order_acquire))
            {
                sceKernelDelayThread(50);
            }
            if (s_pMusicMemory == NULL)
            {
                s_pMusicMemory = (char*)memalign(16, MUSIC_MEMORY);
                s_MusicSpace = s_pMusicMemory ? sceClibMspaceCreate(s_pMusicMemory, MUSIC_MEMORY) : NULL;
            }
        }
        ~MusicMemoryLock() { s_MusicMemoryBusy.clear(std::memory_order_release); }
    };

    bool IsMusicMemory(const void* p)
    {
        return s_pMusicMemory != NULL && (const char*)p >= s_pMusicMemory && (const char*)p < s_pMusicMemory + MUSIC_MEMORY;
    }
}

extern "C"
{
    void* VitaMusicMalloc(size_t size)
    {
        void* p = NULL;
        if (size <= SMALL_REQUEST)
        {
            MusicMemoryLock lock;
            p = s_MusicSpace ? sceClibMspaceMalloc(s_MusicSpace, size) : NULL;
        }
        return p ? p : malloc(size);
    }

    void* VitaMusicCalloc(size_t count, size_t size)
    {
        void* p = VitaMusicMalloc(count * size);
        if (p)
        {
            memset(p, 0, count * size);
        }
        return p;
    }

    void VitaMusicFree(void* p)
    {
        if (IsMusicMemory(p))
        {
            MusicMemoryLock lock;
            sceClibMspaceFree(s_MusicSpace, p);
        }
        else
        {
            free(p);
        }
    }

    void* VitaMusicRealloc(void* p, size_t size)
    {
        if (!IsMusicMemory(p))
        {
            return p ? realloc(p, size) : VitaMusicMalloc(size);
        }
        void* pNew = VitaMusicMalloc(size);
        if (pNew)
        {
            memcpy(pNew, p, (std::min)(size, (size_t)sceClibMspaceMallocUsableSize(p)));
            VitaMusicFree(p);
        }
        return pNew;
    }
}

namespace
{
    fluid_settings_t* s_pSettings = NULL;
    fluid_synth_t* s_pSynth = NULL;
    fluid_player_t* s_pPlayer = NULL;
    SDL_mutex* s_pMutex = NULL;
    std::string s_SoundFont;
    std::vector<char> s_Song;
    int s_Channels = 2;
    int s_Frequency = 44100;
    std::atomic<int> s_Volume(MIX_MAX_VOLUME);
    std::atomic<bool> s_bPaused(false);
    bool s_bHeard = true;

    // La musica gia' pronta: la prepara un filo a parte e la SDL la copia soltanto. Calcolarla mentre la SDL
    // aspettava durava 27 millesimi ogni 46, e per tutto quel tempo ogni suono che partiva fermava il gioco
    const int BLOCK = 512;                          // Campioni calcolati per volta
    const unsigned int READY = 16 * BLOCK;          // Quasi due decimi di secondo di scorta
    Sint16 s_Ready[READY * 2];
    std::atomic<unsigned int> s_Written(0), s_Read(0);
    std::atomic<unsigned int> s_Skip(0);            // Fin qui e' il brano vecchio: non si suona

    // Cambiare brano e' lungo: il gioco lascia qui la richiesta e la esegue il filo della musica
    enum Request { Request_None, Request_Play, Request_Stop };
    SDL_mutex* s_pRequestMutex = NULL;              // Si tiene solo per il tempo di una copia
    std::atomic<int> s_Request(Request_None);
    std::vector<char> s_NextSong;
    bool s_bNextLooping = false;

    std::atomic<bool> s_bClosing(false);
    SDL_Thread* s_pLoadThread = NULL;
    SDL_Thread* s_pPrepareThread = NULL;

    void DoRequest();

    int PrepareMusic(void*)
    {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH);
        // Un processore tutto suo: dopo un cambio di brano rifa' la scorta per decine di millesimi di fila,
        // e sullo stesso processore del gioco lo fermava
        sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_2);
        Sint16 block[BLOCK * 2];
        while (!s_bClosing)
        {
            if (s_Request != Request_None)
            {
                DoRequest();
            }
            const unsigned int written = s_Written;
            if (s_bPaused || written - s_Read > READY - BLOCK)
            {
                SDL_Delay(5);
                continue;
            }
            SDL_LockMutex(s_pMutex);
            const bool bPlaying = s_pPlayer != NULL;
            if (bPlaying)
            {
                fluid_synth_write_s16(s_pSynth, BLOCK, block, 0, 2, block, 1, 2);
                // Se intanto il gioco ha chiesto altro, questo pezzo e' del brano vecchio: si butta
                SDL_LockMutex(s_pRequestMutex);
                if (s_Request == Request_None)
                {
                    std::copy(block, block + BLOCK * 2, s_Ready + (written % READY) * 2);
                    s_Written = written + BLOCK;
                }
                SDL_UnlockMutex(s_pRequestMutex);
            }
            SDL_UnlockMutex(s_pMutex);
            if (!bPlaying)
            {
                SDL_Delay(5);
                continue;
            }
            for (int i = 0; i < BLOCK && !s_bHeard; i++)
            {
                if (abs(block[i * 2]) > 500)
                {
                    s_bHeard = true;
                    SceClibMspaceStats stats;
                    sceClibMspaceMallocStats(s_MusicSpace, &stats);
                    LOG("Musica: il brano suona, memoria " + std::to_string(stats.current_in_use >> 10) + " KB, al massimo " + std::to_string(stats.peak_in_use >> 10));
                }
            }
        }
        return 0;
    }

    // Chiamata dalla SDL quando servono altri suoni. Non deve mai aspettare
    void Fill(void*, Uint8* pStream, int length)
    {
        Sint16* pOut = (Sint16*)pStream;
        const int frames = length / (int)sizeof(Sint16) / s_Channels;
        SpeedLog::Get().StartSoundBlock(frames * 1000000.0 / s_Frequency);
        if (s_bPaused)
        {
            return;
        }

        unsigned int read = s_Read;
        const unsigned int skip = s_Skip;
        if ((int)(skip - read) > 0)
        {
            read = skip;
        }
        const int ready = (std::min)(frames, (int)(s_Written - read));
        if (ready < frames)
        {
            SpeedLog::Get().MissSoundBlock();
        }
        const int volume = s_Volume;
        for (int i = 0; i < ready; i++, read++)
        {
            const Sint16* pReady = s_Ready + (read % READY) * 2;
            const int left = pReady[0] * volume / MIX_MAX_VOLUME;
            const int right = pReady[1] * volume / MIX_MAX_VOLUME;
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
        s_Read = read;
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

    void DoRequest()
    {
        // Se gli strumenti si stanno ancora leggendo si aspetta qui, non nel gioco
        SDL_LockMutex(s_pMutex);
        SDL_LockMutex(s_pRequestMutex);
        const int request = s_Request;
        const bool bLooping = s_bNextLooping;
        std::vector<char> song;
        song.swap(s_NextSong);
        s_Request = Request_None;
        SDL_UnlockMutex(s_pRequestMutex);

        if (s_pSynth != NULL)
        {
            StopLocked();
            if (request == Request_Play)
            {
                s_bHeard = false;
                s_Song.swap(song);
                s_pPlayer = new_fluid_player(s_pSynth);
                fluid_player_add_mem(s_pPlayer, &s_Song[0], s_Song.size());
                fluid_player_set_loop(s_pPlayer, bLooping ? -1 : 1);
                if (fluid_player_play(s_pPlayer) != FLUID_OK)
                {
                    LOG_ERROR("Musica: brano non leggibile");
                }
            }
        }
        SDL_UnlockMutex(s_pMutex);
    }

    // Il brano di adesso tace subito, il resto lo fa il filo della musica
    void Ask(Request request, const char* pData, size_t size, bool bLooping)
    {
        SDL_LockMutex(s_pRequestMutex);
        s_NextSong.assign(pData, pData + size);
        s_bNextLooping = bLooping;
        s_Skip = (unsigned int)s_Written;
        s_Request = request;
        SDL_UnlockMutex(s_pRequestMutex);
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

    s_Frequency = frequency;
    // Chiamata dopo aver mescolato tutto il blocco
    if (SpeedLog::Get().IsActive())
    {
        Mix_SetPostMix([](void*, Uint8*, int) { SpeedLog::Get().EndSoundBlock(); }, NULL);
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

    s_pRequestMutex = SDL_CreateMutex();
    s_pMutex = SDL_CreateMutex();
    SDL_sem* pStarted = SDL_CreateSemaphore(0);
    s_pLoadThread = SDL_CreateThread(LoadInstruments, "LoadInstruments", pStarted);
    if (s_pLoadThread == NULL)
    {
        LoadInstruments(pStarted);
    }
    else
    {
        SDL_SemWait(pStarted);
    }
    SDL_DestroySemaphore(pStarted);
    s_pPrepareThread = SDL_CreateThread(PrepareMusic, "PrepareMusic", NULL);
    Connect();
    return true;
}

// Attacca la musica all'uscita del suono
void VitaMusic::Connect()
{
    if (s_pMutex != NULL)
    {
        Mix_HookMusic(Fill, NULL);
    }
}

// Uscendo, il programma restituisce tutta la memoria. Se un filo dell'audio la sta ancora usando
// il gioco si chiude con un errore: qui si aspetta che abbiano finito
void VitaMusic::Close()
{
    s_bClosing = true;
    SDL_WaitThread(s_pPrepareThread, NULL);
    SDL_WaitThread(s_pLoadThread, NULL);
    s_pPrepareThread = NULL;
    s_pLoadThread = NULL;
}

// Fa partire un brano
void VitaMusic::Play(const char* pData, size_t size, bool bLooping)
{
    if (s_pMutex != NULL && size > 0)
    {
        Ask(Request_Play, pData, size, bLooping);
    }
}

// Ferma il brano
void VitaMusic::Stop()
{
    if (s_pMutex != NULL)
    {
        Ask(Request_Stop, NULL, 0, false);
    }
}

void VitaMusic::SetPaused(bool bPaused) { s_bPaused = bPaused; }
void VitaMusic::SetVolume(int volume) { s_Volume = (std::max)(0, (std::min)(MIX_MAX_VOLUME, volume)); }

#endif
