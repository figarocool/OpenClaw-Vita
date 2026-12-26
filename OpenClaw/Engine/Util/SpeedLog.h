#ifndef SPEED_LOG_H_
#define SPEED_LOG_H_

#include <SDL2/SDL.h>
#include <algorithm>
#include <cstdio>

// Quanto dura ogni pezzo di un giro del gioco. Serve a misurare la velocita' sulla Vita vera:
// si accende mettendo il file misura.txt nella cartella del gioco e scrive tempi.txt.
class SpeedLog
{
public:
    enum Part { Part_Events, Part_Logic, Part_Drawing, Part_Screen, Part_Count };

    static SpeedLog& Get()
    {
        static SpeedLog instance;
        return instance;
    }

    void StartFrame()
    {
        if (m_pFile == NULL)
        {
            return;
        }
        const Uint64 now = SDL_GetPerformanceCounter();
        if (m_Last != 0)
        {
            AddFrame(ToMicroseconds(now - m_Last));
        }
        m_Last = now;
    }

    // Misura il pezzo di codice in cui vive.
    class Timer
    {
    public:
        explicit Timer(Part part) : m_Part(part), m_Start(Get().m_pFile ? SDL_GetPerformanceCounter() : 0) { }
        ~Timer()
        {
            if (Get().m_pFile)
            {
                Get().m_Parts[m_Part] += Get().ToMicroseconds(SDL_GetPerformanceCounter() - m_Start);
            }
        }

    private:
        Part m_Part;
        Uint64 m_Start;
    };

private:
    SpeedLog()
    {
#ifdef VITA
        if (FILE* pWanted = fopen("ux0:data/openclaw/misura.txt", "r"))
        {
            fclose(pWanted);
            m_pFile = fopen("ux0:data/openclaw/tempi.txt", "w");
        }
#endif
    }

    double ToMicroseconds(Uint64 ticks) const { return ticks * 1000000.0 / SDL_GetPerformanceFrequency(); }

    void AddFrame(double duration)
    {
        const int kFrames = 200;
        const double kJolt = 40000;

        m_Total += duration;
        m_Longest = std::max(m_Longest, duration);
        if (duration > kJolt)
        {
            fprintf(m_pFile, "  scatto a %.1f s: %.0f ms (logica %.0f, disegno %.0f, schermo %.0f)\n", SDL_GetTicks() / 1000.0,
                duration / 1000, (m_Parts[Part_Logic] - m_Before[Part_Logic]) / 1000, (m_Parts[Part_Drawing] - m_Before[Part_Drawing]) / 1000,
                (m_Parts[Part_Screen] - m_Before[Part_Screen]) / 1000);
        }
        std::copy(m_Parts, m_Parts + Part_Count, m_Before);
        if (++m_Frames < kFrames)
        {
            return;
        }

        fprintf(m_pFile, "a %.0f s: %.1f al secondo, giro %.1f ms, il piu' lungo %.0f; logica %.1f, disegno %.1f, schermo %.1f, tasti %.1f\n",
            SDL_GetTicks() / 1000.0, m_Frames * 1000000.0 / m_Total, m_Total / m_Frames / 1000, m_Longest / 1000, m_Parts[Part_Logic] / m_Frames / 1000,
            (m_Parts[Part_Drawing] - m_Parts[Part_Screen]) / m_Frames / 1000, m_Parts[Part_Screen] / m_Frames / 1000, m_Parts[Part_Events] / m_Frames / 1000);
        fflush(m_pFile);
        m_Total = m_Longest = 0;
        m_Frames = 0;
        std::fill(m_Parts, m_Parts + Part_Count, 0.0);
        std::fill(m_Before, m_Before + Part_Count, 0.0);
    }

    FILE* m_pFile = NULL;
    Uint64 m_Last = 0;
    int m_Frames = 0;
    double m_Total = 0, m_Longest = 0;
    double m_Parts[Part_Count] = {}, m_Before[Part_Count] = {};
};

#endif
