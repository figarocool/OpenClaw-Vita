#ifndef SOUNDCONVERTER_H_
#define SOUNDCONVERTER_H_

#include <SDL2/SDL_mixer.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

// Quasi tutti i suoni del gioco sono a un canale e a 22050 o 11025 campioni al secondo, l'uscita e' a 44100:
// basta raddoppiarli. SDL lo fa con un filtro per rapporti qualsiasi, che sulla Vita teneva fermo il
// caricamento per sette secondi e faceva scattare il gioco al primo ascolto di ogni suono.
namespace SoundConverter
{
    // Suono in memoria, prima di convertirlo
    struct Wav
    {
        int frequency = 0;
        std::vector<int16_t> samples;
    };

    inline uint32_t Number(const uint8_t* bytes, int count)
    {
        uint32_t value = 0;
        for (int i = 0; i < count; i++)
        {
            value |= (uint32_t)bytes[i] << (8 * i);
        }
        return value;
    }

    // Falso se non e' un suono semplice a un canale da 8 o 16 bit
    inline bool Read(const uint8_t* file, uint32_t size, Wav& wav)
    {
        if (file == NULL || size < 12 || memcmp(file, "RIFF", 4) != 0 || memcmp(file + 8, "WAVE", 4) != 0)
        {
            return false;
        }
        int bits = 0;
        for (uint32_t place = 12; place + 8 <= size;)
        {
            const uint8_t* body = file + place + 8;
            const uint32_t room = size - place - 8;
            const uint32_t length = Number(file + place + 4, 4);
            if (memcmp(file + place, "fmt ", 4) == 0 && length >= 16 && room >= 16)
            {
                const bool simple = Number(body, 2) == 1 && Number(body + 2, 2) == 1;
                wav.frequency = (int)Number(body + 4, 4);
                bits = (int)Number(body + 14, 2);
                if (!simple || (bits != 8 && bits != 16))
                {
                    return false;
                }
            }
            else if (memcmp(file + place, "data", 4) == 0)
            {
                if (bits == 0 || length > room)
                {
                    return false;
                }
                wav.samples.resize(length / (bits / 8));
                for (size_t i = 0; i < wav.samples.size(); i++)
                {
                    wav.samples[i] = bits == 8 ? (int16_t)((body[i] - 128) * 256) : (int16_t)Number(body + i * 2, 2);
                }
                return !wav.samples.empty();
            }
            if (length > room)
            {
                return false;
            }
            place += 8 + length + (length & 1);
        }
        return false;
    }

    // Tiene i campioni che ci sono e ne calcola uno in mezzo a ogni coppia, guardando quattro vicini per lato
    inline std::vector<int16_t> Double(const std::vector<int16_t>& in)
    {
        static const int WEIGHTS[4] = { 10048, -2432, 704, -128 };      // Sommati due volte fanno 16384

        const int count = (int)in.size();
        std::vector<int16_t> padded(count + 8, 0);
        std::copy(in.begin(), in.end(), padded.begin() + 3);
        std::vector<int16_t> out((size_t)count * 2);
        for (int i = 0; i < count; i++)
        {
            const int16_t* near = &padded[i + 3];
            int sum = 8192;
            for (int k = 0; k < 4; k++)
            {
                sum += (near[-k] + near[k + 1]) * WEIGHTS[k];
            }
            out[i * 2] = near[0];
            out[i * 2 + 1] = (int16_t)(std::min)(32767, (std::max)(-32768, sum >> 14));
        }
        return out;
    }

    // Il suono pronto per SDL_mixer, o NULL se deve pensarci SDL
    inline Mix_Chunk* Convert(const uint8_t* file, uint32_t size)
    {
        int frequency = 0;
        int channels = 0;
        Uint16 format = 0;
        Wav wav;
        if (Mix_QuerySpec(&frequency, &format, &channels) == 0 || format != AUDIO_S16SYS || channels < 1 || channels > 2 ||
            !Read(file, size, wav) ||
            (wav.frequency != frequency && wav.frequency * 2 != frequency && wav.frequency * 4 != frequency))
        {
            return NULL;
        }
        for (int rate = wav.frequency; rate < frequency; rate *= 2)
        {
            wav.samples = Double(wav.samples);
        }

        const size_t bytes = wav.samples.size() * channels * sizeof(int16_t);
        Mix_Chunk* chunk = (Mix_Chunk*)SDL_malloc(sizeof(Mix_Chunk));
        int16_t* out = (int16_t*)SDL_malloc(bytes);
        if (chunk == NULL || out == NULL)
        {
            SDL_free(chunk);
            SDL_free(out);
            return NULL;
        }
        for (size_t i = 0; i < wav.samples.size(); i++)
        {
            for (int channel = 0; channel < channels; channel++)
            {
                *out++ = wav.samples[i];
            }
        }
        chunk->allocated = 1;       // Lo libera Mix_FreeChunk
        chunk->abuf = (Uint8*)(out - wav.samples.size() * channels);
        chunk->alen = (Uint32)bytes;
        chunk->volume = MIX_MAX_VOLUME;
        return chunk;
    }
}

#endif
