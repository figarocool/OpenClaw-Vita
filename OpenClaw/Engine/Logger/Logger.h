#ifndef LOGGER_H_
#define LOGGER_H_

#include <SDL2/SDL.h>
#include <string>
#include <memory.h>

namespace Logger
{
    // Il registro lo scrive un filo a parte: sulla Vita ogni riga teneva fermo il gioco per 9 millesimi
    void WriteInBackground(const char* fileName);
    void GetOutputString(std::string& outOutputBuffer, const std::string& tag, const std::string& message, const char* funcName, const char* sourceFile, unsigned int lineNum);
}


// Errori gravi. Si apre una finestra con Interrompi, Riprova e Ignora: il primo ferma tutto
// per cercare il problema, il secondo continua, il terzo continua e non mostra piu' questo errore.
// Nella versione finale non fanno niente.
#define LOG_ERROR(str) \
do \
{ \
    std::string s((str)); \
    std::string out; \
    Logger::GetOutputString(out, "", s, __FUNCTION__, NULL, __LINE__); \
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", out.c_str()); \
} \
while (0); \

#define LOG_ASSERT(str) \
do \
{ \
    std::string s((str)); \
    std::string out; \
    Logger::GetOutputString(out, "", s, __FUNCTION__, NULL, __LINE__); \
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", out.c_str()); \
    assert(false); \
} \
while (0); \

// Avvisi da cui ci si riprende: solo una riga "WARNING" con il punto del programma.
// All'inizio vale WARNINGFLAG_DEFAULT, ma si puo' cambiare.
#define LOG_WARNING(str) \
do \
{ \
    std::string s((str)); \
    std::string out; \
    Logger::GetOutputString(out, std::string(""), s, __FUNCTION__, NULL, __LINE__); \
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", out.c_str()); \
} \
while (0);\

#define LOG_TAG(tag, str) \
do \
{ \
    std::string s((str)); \
    std::string out; \
    Logger::GetOutputString(out, tag, s, NULL, NULL, 0); \
    SDL_Log("%s", out.c_str()); \
} \
    while (0);\

#define LOG(str) \
do \
{ \
    std::string s((str)); \
    std::string out; \
    Logger::GetOutputString(out, "", s, NULL, NULL, 0); \
    SDL_Log("%s", out.c_str()); \
} \
while (0);\

#define LOG_TRACE(str) \
do \
{ \
    std::string s((str)); \
    std::string out; \
    Logger::GetOutputString(out, "", s, __FUNCTION__, NULL, __LINE__); \
    SDL_Log("%s", out.c_str()); \
} \
while (0); \

#endif