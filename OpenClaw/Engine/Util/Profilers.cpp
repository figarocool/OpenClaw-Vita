#include "Profilers.h"
#include "../SharedDefines.h"

// Per controllare la memoria
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

#include <string>
#include <stdint.h>
#include <iostream>
#include <SDL2/SDL.h>

CPU_PROFILER::CPU_PROFILER(std::string tag)
{
    m_Tag = tag;

    m_StartingTime = SDL_GetPerformanceCounter();
}

// Scrive quanto tempo e' passato
CPU_PROFILER::~CPU_PROFILER()
{
    uint64_t now = SDL_GetPerformanceCounter();

    if (!m_Tag.empty())
    {
        std::string s("[" + m_Tag + "]: Elapsed microseconds: " + ToStr((unsigned long)(((now - m_StartingTime) * 1000000) / SDL_GetPerformanceFrequency())));
        std::cout << s << std::endl;
    }
    else
    {
        std::string s("Elapsed microseconds: " + ToStr((unsigned long)(((now - m_StartingTime) * 1000000) / SDL_GetPerformanceFrequency())));
        std::cout << s << std::endl;
    }
}


// Ricorda quanta memoria e' usata adesso, solo su Windows
MEMORY_PROFILER::MEMORY_PROFILER(std::string tag)
{
    m_Tag = tag;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    m_StartingMemory = pmc.WorkingSetSize;
#else
    LOG_ERROR("Memory profiler not supported on this platform !");
#endif
}

// Scrive quanta memoria si e' usata in piu'
MEMORY_PROFILER::~MEMORY_PROFILER()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    SIZE_T currentMemory = pmc.WorkingSetSize;

    int32_t memoryDiff = currentMemory - m_StartingMemory;

    if (!m_Tag.empty())
    {
        std::string s("[" + m_Tag + "]: Memory difference: " + ToStr(memoryDiff));
        std::cout << s << std::endl;
    }
    else
    {
        std::string s("Memory difference: " + ToStr(memoryDiff));
        std::cout << s << std::endl;
    }
#endif
}