#ifndef SPEED_LOG_H_
#define SPEED_LOG_H_

#include <SDL2/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <string>

// Quanto dura ogni pezzo di un giro del gioco, in quale punto del livello e per colpa di che cosa.
// Sulla Vita si accende mettendo misura.txt nella cartella del gioco, su PC con la variabile
// OPENCLAW_MISURA=1. Scrive tempi.txt; lo scrive a blocchi, perche' anche scrivere fa scattare il gioco.
class SpeedLog
{
public:
    enum Part { Part_Events, Part_Logic, Part_Drawing, Part_Screen, Part_Wait, Part_Physics, Part_Actors, Part_Count };
    // Lavori che capitano solo ogni tanto: sono i primi sospettati di uno scatto
    enum Work { Work_File, Work_Image, Work_Sound, Work_Actor, Work_Log, Work_Count };

    static SpeedLog& Get()
    {
        static SpeedLog instance;
        return instance;
    }

    bool IsActive() const { return m_pFile != NULL; }
    // bInWall: il giocatore automatico sta attraversando un muro, e li' la fisica fatica piu' che in una vera partita
    void SetPlace(int level, double x, double y, bool bInWall) { m_Level = level; m_X = (int)x; m_Y = (int)y; m_bInWall = bInWall; }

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
        m_Last = SDL_GetPerformanceCounter();
    }

    void Write()
    {
        if (m_pFile)
        {
            fwrite(m_Text.data(), 1, m_Text.size(), m_pFile);
            fflush(m_pFile);
            m_Text.clear();
        }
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

    // Come sopra, ma ricorda anche su che cosa si lavorava. Solo dal filo principale
    class WorkTimer
    {
    public:
        WorkTimer(Work work, const std::string& name) : m_Work(work), m_Start(0)
        {
            if (Get().m_pFile)
            {
                m_Name = name;
                m_Start = SDL_GetPerformanceCounter();
            }
        }
        ~WorkTimer()
        {
            if (Get().m_pFile)
            {
                Get().AddWork(m_Work, m_Name, Get().ToMicroseconds(SDL_GetPerformanceCounter() - m_Start));
            }
        }

    private:
        Work m_Work;
        std::string m_Name;
        Uint64 m_Start;
    };

    // Per gli eventi: scrive il nome solo di quelli che durano piu' di mezzo millesimo
    class SlowTimer
    {
    public:
        SlowTimer(const char* pName) : m_pName(pName), m_Start(Get().m_pFile ? SDL_GetPerformanceCounter() : 0) { }
        ~SlowTimer()
        {
            if (Get().m_pFile)
            {
                const double time = Get().ToMicroseconds(SDL_GetPerformanceCounter() - m_Start);
                if (time > 500)
                {
                    char text[100];
                    Get().m_SlowNames.append(text, snprintf(text, sizeof(text), " %s=%.1f", m_pName, time / 1000));
                }
            }
        }

    private:
        const char* m_pName;
        Uint64 m_Start;
    };

    // Dal filo dell'audio: inizio e fine di ogni blocco di suono, che dura blockTime microsecondi
    void StartSoundBlock(double blockTime)
    {
        if (m_pFile == NULL)
        {
            return;
        }
        const Uint64 now = SDL_GetPerformanceCounter();
        // Chi arriva con piu' di un blocco di ritardo ha lasciato le casse senza suono
        if (m_SoundStart != 0 && ToMicroseconds(now - m_SoundStart) > blockTime * 1.9)
        {
            m_SoundHoles++;
        }
        m_SoundStart = now;
        m_SoundBlocks++;
    }
    void EndSoundBlock()
    {
        if (m_pFile)
        {
            const int time = (int)ToMicroseconds(SDL_GetPerformanceCounter() - m_SoundStart);
            m_SoundTime += time;
            m_SoundLongest = (std::max)((int)m_SoundLongest, time);
        }
    }
    void MissSoundBlock() { m_SoundMissed++; }

    // Dettaglio della fisica, sommato su tutti i passi del fotogramma
    enum Detail { Detail_Collide, Detail_Solve, Detail_Impact, Detail_Broad, Detail_Searches, Detail_Avoided, Detail_Impacts, Detail_Count };
    void AddDetail(Detail detail, double value) { m_Details[detail] += value; }

    // Lo schermo ha mostrato due volte la stessa immagine: e' questo lo scatto che si vede
    void AddRepeatedFrame() { m_Repeated++; }

private:
    SpeedLog()
    {
#ifdef VITA
        if (FILE* pWanted = fopen("ux0:data/openclaw/misura.txt", "r"))
        {
            fclose(pWanted);
            m_pFile = fopen("ux0:data/openclaw/tempi.txt", "w");
        }
#else
        if (SDL_getenv("OPENCLAW_MISURA"))
        {
            m_pFile = fopen("tempi.txt", "w");
        }
#endif
        m_Text.reserve(256 * 1024);
        if (m_pFile)
        {
            // Anche ogni riga del registro costa: sulla Vita finisce subito sulla scheda
            SDL_LogGetOutputFunction(&OldLog(), NULL);
            SDL_LogSetOutputFunction([](void* pData, int category, SDL_LogPriority priority, const char* pMessage)
            {
                static const SDL_threadID s_Main = SDL_ThreadID();
                if (SDL_ThreadID() != s_Main)
                {
                    OldLog()(pData, category, priority, pMessage);
                    return;
                }
                WorkTimer timer(Work_Log, pMessage);
                OldLog()(pData, category, priority, pMessage);
            }, NULL);
        }
    }

    static SDL_LogOutputFunction& OldLog()
    {
        static SDL_LogOutputFunction s_pOld = NULL;
        return s_pOld;
    }

    double ToMicroseconds(Uint64 ticks) const { return ticks * 1000000.0 / SDL_GetPerformanceFrequency(); }

    void AddWork(Work work, const std::string& name, double time)
    {
        m_WorkCount[work]++;
        m_WorkTime[work] += time;
        if (time > m_WorkLongest[work])
        {
            m_WorkLongest[work] = time;
            m_WorkName[work] = name.substr(0, 90);
            std::replace(m_WorkName[work].begin(), m_WorkName[work].end(), '\n', ' ');
        }
    }

    void AddFrame(double duration)
    {
        static const char* const s_Works[] = { "file", "immagini", "suoni", "personaggi", "registro" };
        const int kFrames = 200;
        const double kJolt = 20000;     // Oltre un giro di schermo: si vede
        const double kLong = 13000;     // Quasi un giro di schermo di lavoro: un candidato allo scatto

        char line[512];
        m_Total += duration;
        m_Longest = (std::max)(m_Longest, duration);
        // Su PC leggere un file non si nota, sulla scheda della Vita si': si scrive comunque
#ifdef VITA
        const int repeated = m_Repeated.exchange(0);
        const bool bJolt = repeated > 0;
        m_Covered += duration > kJolt && !bJolt;
#else
        const bool bJolt = duration > kJolt;
#endif
        const bool bLong = m_Parts[Part_Events] + m_Parts[Part_Logic] + m_Parts[Part_Drawing] - m_Parts[Part_Screen] - m_Parts[Part_Wait] > kLong;
        if (bJolt || bLong || m_WorkCount[Work_File] > 0)
        {
            m_Jolts += bJolt;
            int length = snprintf(line, sizeof(line), "%s %.1f L%d %d,%d %s%.0f ms: logica %.1f (fisica %.1f, personaggi %.1f) disegno %.1f schermo %.1f+%.1f",
                bJolt ? "SCATTO" : bLong ? "LUNGO" : "LETTURA", SDL_GetTicks() / 1000.0, m_Level, m_X, m_Y, m_bInWall ? "(nel muro) " : "", duration / 1000, m_Parts[Part_Logic] / 1000, m_Parts[Part_Physics] / 1000,
                m_Parts[Part_Actors] / 1000, (m_Parts[Part_Drawing] - m_Parts[Part_Screen] - m_Parts[Part_Wait]) / 1000,
                m_Parts[Part_Screen] / 1000, m_Parts[Part_Wait] / 1000);
            m_Text.append(line, length);
            length = snprintf(line, sizeof(line), " [contatti %.1f moto %.1f urti %.1f nuovi %.1f; cercati %.0f evitati %.0f trovati %.0f]", m_Details[Detail_Collide], m_Details[Detail_Solve],
                m_Details[Detail_Impact], m_Details[Detail_Broad], m_Details[Detail_Searches], m_Details[Detail_Avoided], m_Details[Detail_Impacts]);
            m_Text.append(line, length);
            for (int i = 0; i < Work_Count; i++)
            {
                if (m_WorkCount[i] > 0)
                {
                    length = snprintf(line, sizeof(line), " | %s %d %.1f ms", s_Works[i], m_WorkCount[i], m_WorkTime[i] / 1000);
                    m_Text.append(line, length);
                    m_Text += " " + m_WorkName[i];
                }
            }
            if (!m_SlowNames.empty())
            {
                m_Text += " | eventi" + m_SlowNames;
            }
            m_Text += "\n";
        }
        m_SlowNames.clear();
        for (int i = 0; i < Part_Count; i++)
        {
            m_Sums[i] += m_Parts[i];
            m_Peaks[i] = (std::max)(m_Peaks[i], m_Parts[i]);
            m_Parts[i] = 0;
        }
        std::fill(m_Details, m_Details + Detail_Count, 0.0);
        for (int i = 0; i < Work_Count; i++)
        {
            m_WorkCount[i] = 0;
            m_WorkTime[i] = m_WorkLongest[i] = 0;
        }
        if (++m_Frames < kFrames)
        {
            return;
        }

        const int blocks = (std::max)(1, (int)m_SoundBlocks);
        const int length = snprintf(line, sizeof(line), "MEDIA %.0f L%d %d,%d %.1f fps, scatti %d, il piu' lungo %.0f; logica %.1f (fisica %.1f, al massimo %.1f, personaggi %.1f) disegno %.1f schermo %.1f+%.1f; "
            "audio %.1f ms a blocco, il piu' lungo %.1f, buchi %d, saltati %d; lunghi ma coperti %d\n",
            SDL_GetTicks() / 1000.0, m_Level, m_X, m_Y, m_Frames * 1000000.0 / m_Total, m_Jolts, m_Longest / 1000, m_Sums[Part_Logic] / m_Frames / 1000,
            m_Sums[Part_Physics] / m_Frames / 1000, m_Peaks[Part_Physics] / 1000, m_Sums[Part_Actors] / m_Frames / 1000,
            (m_Sums[Part_Drawing] - m_Sums[Part_Screen] - m_Sums[Part_Wait]) / m_Frames / 1000, m_Sums[Part_Screen] / m_Frames / 1000,
            m_Sums[Part_Wait] / m_Frames / 1000, (int)m_SoundTime / 1000.0 / blocks, (int)m_SoundLongest / 1000.0, (int)m_SoundHoles, (int)m_SoundMissed, m_Covered);
        m_Covered = 0;
        m_Text.append(line, length);
        m_SoundTime = m_SoundLongest = m_SoundHoles = m_SoundMissed = m_SoundBlocks = 0;
        m_Total = m_Longest = 0;
        m_Frames = m_Jolts = 0;
        std::fill(m_Sums, m_Sums + Part_Count, 0.0);
        std::fill(m_Peaks, m_Peaks + Part_Count, 0.0);
        if (m_Text.size() > 200 * 1024)
        {
            Write();
        }
    }

    FILE* m_pFile = NULL;
    std::string m_Text;
    std::string m_SlowNames;
    Uint64 m_Last = 0;
    bool m_bInWall = false;
    int m_Level = 0, m_X = 0, m_Y = 0;
    int m_Frames = 0, m_Jolts = 0;
    double m_Total = 0, m_Longest = 0;
    double m_Parts[Part_Count] = {}, m_Sums[Part_Count] = {}, m_Peaks[Part_Count] = {};
    double m_Details[Detail_Count] = {};
    int m_WorkCount[Work_Count] = {};
    double m_WorkTime[Work_Count] = {}, m_WorkLongest[Work_Count] = {};
    std::string m_WorkName[Work_Count];
    std::atomic<int> m_Repeated{0};
    int m_Covered = 0;
    Uint64 m_SoundStart = 0;
    std::atomic<int> m_SoundTime{0}, m_SoundLongest{0}, m_SoundHoles{0}, m_SoundMissed{0}, m_SoundBlocks{0};
};

#endif
