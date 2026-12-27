// Il programma esterno per la musica MIDI esiste solo con il compilatore di Microsoft.
// Con MinGW suona la SDL_mixer, che usa gli strumenti di Windows
#if defined(_WIN32) && defined(_MSC_VER)
#define MIDI_RPC
#endif

#include <SDL2/SDL.h>
#include <fstream>
#include <vector>

#include "Audio.h"
#include "VitaMusic.h"
#include "../Events/EventMgr.h"
#include "../Events/Events.h"

#include <iostream>

#ifdef MIDI_RPC
#include <windows.h>
#include "../../../MidiProc/midiproc.h"
#endif

#ifdef PlaySound
#undef PlaySound
#endif

using namespace std;

const uint32_t MIDI_RPC_MAX_HANDSHAKE_TRIES = 250;

//############################################
//############## FUNZIONI ####################
//############################################

Audio::Audio()
    :
    m_bIsServerInitialized(false),
    m_bIsClientInitialized(false),
    m_bIsMidiRpcInitialized(false),
    m_bIsAudioInitialized(false),
    m_RpcBindingString(NULL),
    m_SoundVolume(0),
    m_MusicVolume(0),
    m_bSoundOn(true),
    m_bMusicOn(true)
{

}

Audio::~Audio()
{
    Terminate();
}

bool Audio::Initialize(const GameOptions& config)
{
    if (!SDL_WasInit(SDL_INIT_AUDIO))
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Attempted to initialize Audio subsystem before SDL2 was initialized");
        return false;
    }

    // Prepara il tipo di audio
    if (Mix_OpenAudio(config.frequency, MIX_DEFAULT_FORMAT, config.soundChannels, config.chunkSize) != 0)
    {
        LOG_ERROR(std::string(Mix_GetError()));
        return false;
    }

    Mix_AllocateChannels(config.mixingChannels);

    int reservedChannels = Mix_ReserveChannels(16);
#ifndef __EMSCRIPTEN__
    if (reservedChannels != 16)
    {
        LOG_ERROR(std::string(Mix_GetError()));
        return false;
    }

    Mix_GroupChannels(0, 15, 1);
#else
    // Mix_ReserveChannels non restituisce niente.
    if (reservedChannels != 0)
    {
        LOG_ERROR(std::string(Mix_GetError()));
        return false;
    }
    // TODO: [EMSCRIPTEN] provare a rifare le funzioni Mix_Group*
#endif

    m_SoundVolume = config.soundVolume;
    m_MusicVolume = config.musicVolume;
    m_bSoundOn = config.soundOn;
    m_bMusicOn = config.musicOn;

#ifdef MIDI_RPC
    m_bIsMidiRpcInitialized = InitializeMidiRPC(config.midiRpcServerPath);
    if (!m_bIsMidiRpcInitialized)
    {
        return false;
    }
#elif defined(VITA)
    // La musica parte dopo, in BaseGameApp::Initialize
#elif !defined(__EMSCRIPTEN__)
    // FluidSynth, dentro SDL_mixer, non suona niente senza un SoundFont.
    // Usa quello scritto in SDL_SOUNDFONTS, altrimenti quello del CD del gioco (cartella MUSIC).
    if (SDL_getenv("SDL_SOUNDFONTS") == NULL)
    {
        const char* soundFonts[] = { "CLAW4.SF2", "CLAW.SF2" };
        for (const char* soundFont : soundFonts)
        {
            if (std::ifstream(soundFont).good())
            {
                Mix_SetSoundFonts(soundFont);
                break;
            }
        }
    }
#endif //MIDI_RPC

    SetSoundVolume(m_SoundVolume);
    SetMusicVolume(m_MusicVolume);

    SetSoundActive(m_bSoundOn);
    SetMusicActive(m_bMusicOn);

    m_bIsAudioInitialized = true;

    return true;
}

void Audio::Terminate()
{
#ifdef MIDI_RPC
    TerminateMidiRPC();
#elif defined(VITA)
    VitaMusic::Close();
    Mix_CloseAudio();
#endif //MIDI_RPC
}

// Dati della musica da far partire
struct _MusicInfo
{
    _MusicInfo(const char* pData, size_t size, bool isLooping, int volume)
    {
        pMusicData = pData;
        musicSize = size;
        looping = isLooping;
        musicVolume = volume;
    }

    const char* pMusicData;
    size_t musicSize;
    bool looping;
    int musicVolume;
};

static int SetupPlayMusicThread(void* pData)
{
    _MusicInfo* pMusicInfo = (_MusicInfo*)pData;

#ifdef MIDI_RPC
    RpcTryExcept
    {
        MidiRPC_PrepareNewSong();
        MidiRPC_AddChunk(pMusicInfo->musicSize, (byte*)pMusicInfo->pMusicData);
        MidiRPC_PlaySong(pMusicInfo->looping);

        if (pMusicInfo->musicVolume == -1)
        {
            MidiRPC_PauseSong();
        }
        else
        {
            MidiRPC_ResumeSong();
            MidiRPC_ChangeVolume(pMusicInfo->musicVolume);
        }
    }
        RpcExcept(1)
    {
        //__LOG_ERROR("Audio::SetMusicVolume: Failed due to RPC exception");
    }
    RpcEndExcept;
#elif defined(VITA)
    VitaMusic::Play(pMusicInfo->pMusicData, pMusicInfo->musicSize, pMusicInfo->looping);
    VitaMusic::SetPaused(pMusicInfo->musicVolume == -1);
#else
    SDL_RWops* pRWops = SDL_RWFromMem((void*)pMusicInfo->pMusicData, pMusicInfo->musicSize);
    Mix_Music* pMusic = Mix_LoadMUS_RW(pRWops, 0);
    if (!pMusic) {
        LOG_ERROR("Mix_LoadMUS_RW: " + std::string(Mix_GetError()));
    }
    Mix_PlayMusic(pMusic, pMusicInfo->looping ? -1 : 0);

    if (pMusicInfo->musicVolume == -1)
    {
        Mix_PauseMusic();
    }
    else
    {
        Mix_ResumeMusic();
    }
#endif //MIDI_RPC

    SAFE_DELETE(pMusicInfo);

    return 0;
}

void Audio::PlayMusic(const char* musicData, size_t musicSize, bool looping)
{
    _MusicInfo* pMusicInfo = new _MusicInfo(musicData, musicSize, looping, m_bMusicOn ? m_MusicVolume : -1);

#ifdef VITA
    // Lascia solo la richiesta al filo della musica, dura un attimo
    SetupPlayMusicThread(pMusicInfo);
    return;
#endif

    // Far partire una musica e' molto lento, quindi lo fa un altro thread
    SDL_Thread* pThread = SDL_CreateThread(SetupPlayMusicThread, "SetupPlayMusicThread", (void*)pMusicInfo);
    SDL_DetachThread(pThread);
}

void Audio::PauseMusic()
{
#ifdef MIDI_RPC
    RpcTryExcept
    {
        MidiRPC_PauseSong();
    }
        RpcExcept(1)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Audio::PauseMusic: Failed due to RPC exception");
    }
    RpcEndExcept
#elif defined(VITA)
    VitaMusic::SetPaused(true);
#else
    Mix_PauseMusic();
#endif //MIDI_RPC
}

void Audio::ResumeMusic()
{
#ifdef MIDI_RPC
    RpcTryExcept
    {
        MidiRPC_ResumeSong();
        MidiRPC_ChangeVolume(m_MusicVolume);
    }
        RpcExcept(1)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Audio::ResumeMusic: Failed due to RPC exception");
    }
    RpcEndExcept
#elif defined(VITA)
    VitaMusic::SetPaused(false);
#else
    Mix_ResumeMusic();
#endif //MIDI_RPC
}

void Audio::StopMusic()
{
#ifdef MIDI_RPC
    RpcTryExcept
    {
        MidiRPC_StopSong();
    }
        RpcExcept(1)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "AudioMgr::StopMusic: Failed due to RPC exception");
    }
    RpcEndExcept
#elif defined(VITA)
    VitaMusic::Stop();
#else
    Mix_HaltMusic();
#endif //MIDI_RPC
}

void Audio::SetMusicVolume(int volumePercentage)
{
    // La musica e' circa 5 volte piu' forte dei suoni: il massimo e' 20 invece di 100
    volumePercentage = min(volumePercentage, 20);
    if (volumePercentage < 0)
    {
        volumePercentage = 0;
    }
    m_MusicVolume = (int)((((float)volumePercentage) / 100.0f) * (float)MIX_MAX_VOLUME);

#ifdef MIDI_RPC
    RpcTryExcept
    {
        MidiRPC_ChangeVolume(m_MusicVolume);
    }
        RpcExcept(1)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "AudioMgr::SetMusicVolume: Failed due to RPC exception");
    }
    RpcEndExcept
#elif defined(VITA)
    VitaMusic::SetVolume(m_MusicVolume);
#else
    Mix_VolumeMusic(m_MusicVolume);
#endif //MIDI_RPC
}

int Audio::GetMusicVolume()
{
    return ceil(((float)m_MusicVolume / (float)MIX_MAX_VOLUME) * 100.0f);
}

// Fa sentire un suono WAV che sta in memoria
bool Audio::PlaySound(const char* soundData, size_t soundSize, const SoundProperties& soundProperties)
{
    SDL_RWops* soundRwOps = SDL_RWFromMem((void*)soundData, soundSize);
    Mix_Chunk* soundChunk = Mix_LoadWAV_RW(soundRwOps, 1);

    return PlaySound(soundChunk, soundProperties);
}

bool Audio::PlaySound(Mix_Chunk* sound, const SoundProperties& soundProperties)
{
#ifndef __EMSCRIPTEN__
    // A suoni spenti quelli brevi si perdono: non devono partire quando si riaccendono
    if (!m_bSoundOn && soundProperties.loops == 0)
    {
        return true;
    }

    int chunkVolume = (int)(PercentToGain(GetSoundVolume() * soundProperties.volume / 100) * MIX_MAX_VOLUME);

    Mix_VolumeChunk(sound, chunkVolume);

    int loops = soundProperties.loops;
#else
    // TODO: [EMSCRIPTEN] provare a rifare Mix_VolumeChunk

    int loops = soundProperties.loops;
    // La versione per browser sa ripetere solo all'infinito
    if (loops != -1) {
        loops = 0;
    }
#endif
    int channel = Mix_PlayChannel(-1, sound, loops);
    if (channel == -1)
    {
        LOG_ERROR("Failed to play chunk: " + std::string(Mix_GetError()));
        return false;
    }

#ifndef __EMSCRIPTEN__
    SetChannelPan(channel, soundProperties.pan);
#endif

    if (!m_bSoundOn)
    {
        Mix_Pause(channel);
    }

    return true;
}

// Dal volume in percentuale a quanto e' forte davvero: l'orecchio non sente a passi uguali
float Audio::PercentToGain(int percent)
{
    if (percent <= 0)
    {
        return 0.0f;
    }
    return percent >= 100 ? 1.0f : (float)pow(percent / 100.0, 0.5 * log2(10.0));
}

// Sposta il suono verso sinistra o verso destra
void Audio::SetChannelPan(int channel, int pan)
{
#ifndef __EMSCRIPTEN__
    const float left = PercentToGain(pan > 0 ? 100 - pan : 100);
    const float right = PercentToGain(pan < 0 ? 100 + pan : 100);
    if (!Mix_SetPanning(channel, (Uint8)(left * 255), (Uint8)(right * 255)))
    {
        LOG_ERROR("Mix_SetPanning: " + std::string(Mix_GetError()));
    }
#endif
}

// Volume dei suoni, da 0 a 100
void Audio::SetSoundVolume(int volumePercentage)
{
    volumePercentage = min(volumePercentage, 100);
    if (volumePercentage < 0)
    {
        volumePercentage = 0;
    }
    m_SoundVolume = (int)((((float)volumePercentage) / 100.0f) * (float)MIX_MAX_VOLUME);

    if (m_bSoundOn)
    {
        Mix_Volume(-1, m_SoundVolume);
    }
}

int Audio::GetSoundVolume()
{
    return ceil(((float)m_SoundVolume / (float)MIX_MAX_VOLUME) * 100.0f);
}

// Ferma suoni e musica, subito o abbassandoli
void Audio::StopAllSounds(int fadeTime)
{
    if (fadeTime > 0)
    {
        Mix_FadeOutChannel(-1, fadeTime);
    }
    else
    {
        Mix_HaltChannel(-1);
    }
    StopMusic();
}

// Ferma un suono dovunque si stia sentendo
void Audio::StopSound(Mix_Chunk* pSound)
{
    for (int i = 0; pSound != NULL && i < Mix_AllocateChannels(-1); i++)
    {
        if (Mix_Playing(i) && Mix_GetChunk(i) == pSound)
        {
            Mix_HaltChannel(i);
        }
    }
}

void Audio::PauseAllSounds()
{
    Mix_Pause(-1);
#ifdef MIDI_RPC
    MidiRPC_PauseSong();
#endif //MIDI_RPC
}

void Audio::ResumeAllSounds()
{
    Mix_Resume(-1);
#ifdef MIDI_RPC
    MidiRPC_ResumeSong();
#endif //MIDI_RPC
}

// Accende o spegne i suoni
void Audio::SetSoundActive(bool active)
{ 
    if (m_bSoundOn == active)
    {
        return;
    }

    if (active)
    {
        Mix_Resume(-1);
        Mix_Volume(-1, m_SoundVolume);
    }
    else
    {
        Mix_Pause(-1);
    }

    m_bSoundOn = active; 
}

// Accende o spegne la musica
void Audio::SetMusicActive(bool active)
{ 
    if (m_bMusicOn == active)
    {
        return;
    }

    if (active)
    {
        ResumeMusic();
    }
    else
    {
        PauseMusic();
    }

    m_bMusicOn = active; 
}

#ifdef MIDI_RPC
//############################################
//############## MIDI RPC ####################
//############################################

bool Audio::InitializeMidiRPC(const std::string& midiRpcServerPath)
{
    if (!InitializeMidiRPCServer(midiRpcServerPath))
    {
        return false;
    }

    if (!InitializeMidiRPCClient())
    {
        return false;
    }

    return true;
}

// Solo su Windows: avvia il programma che suona la musica
bool Audio::InitializeMidiRPCServer(const std::string& midiRpcServerPath)
{
    STARTUPINFO si = { sizeof(si) };
    PROCESS_INFORMATION pi;

    BOOL doneCreateProc = CreateProcess(midiRpcServerPath.c_str(), NULL, NULL, NULL, FALSE,
                                           0, NULL, NULL, &si, &pi);
    if (doneCreateProc)
    {
        m_bIsServerInitialized = true;
        LOG("MIDI RPC Server started. [" + std::string(midiRpcServerPath) + "]");
    }
    else
    {
        LOG_ERROR("FAILED to start RPC MIDI Server. [" + std::string(midiRpcServerPath) + "]");
    }

    return (doneCreateProc != 0);
}

// Solo su Windows: si collega al programma che suona la musica
bool Audio::InitializeMidiRPCClient()
{
    RPC_STATUS rpcStatus;

    if (!m_bIsServerInitialized)
    {
        LOG_ERROR("Failed to initialize RPC MIDI Client - server was was not initialized");
        return false;
    }

    rpcStatus = RpcStringBindingCompose(NULL,
                                       (RPC_CSTR)("ncalrpc"),
                                       NULL,
                                       (RPC_CSTR)("2d4dc2f9-ce90-4080-8a00-1cb819086970"),
                                       NULL,
                                       &m_RpcBindingString);

    if (rpcStatus != 0)
    {
        LOG_ERROR("Failed to initialize RPC MIDI Client - RPC binding composition failed");
        return false;
    }

    rpcStatus = RpcBindingFromStringBinding(m_RpcBindingString, &hMidiRPCBinding);

    if (rpcStatus != 0)
    {
        LOG_ERROR("Failed to initialize RPC MIDI Client - RPC client binding failed");
        return false;
    }

    LOG("RPC Client successfully initialized");

    m_bIsClientInitialized = true;

    bool isServerListening = IsRPCServerListening();
    if (!isServerListening)
    {
        LOG_ERROR("Handshake between RPC Server and Client failed");
        return false;
    }
    else
    {
        LOG("RPC Server and Client successfully handshaked");
    }

    return true;
}

// Aspetta che il programma della musica risponda
bool Audio::IsRPCServerListening()
{
    if (!m_bIsClientInitialized || !m_bIsServerInitialized)
    {
        return false;
    }

    uint16_t tries = 0;
    while (RpcMgmtIsServerListening(hMidiRPCBinding) != RPC_S_OK)
    {
        SDL_Delay(10);
        if (tries++ >= MIDI_RPC_MAX_HANDSHAKE_TRIES)
        {
            return false;
        }
    }

    return true;
}

// Solo su Windows: chiude il programma della musica
void Audio::TerminateMidiRPC()
{
    RpcTryExcept
    {
        MidiRPC_StopServer();
    }
    RpcExcept(1)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Audio::TerminateMidiRPC: Failed due to RPC exception");
    }
    RpcEndExcept;
}
#endif //MIDI_RPC
