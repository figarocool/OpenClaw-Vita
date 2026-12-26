#include "Logger.h"

#include <cstdio>

namespace
{
    std::string s_Waiting;
    FILE* s_pFile = NULL;
    SDL_mutex* s_pMutex = NULL;
    SDL_sem* s_pReady = NULL;

    void AddLine(void*, int, SDL_LogPriority priority, const char* pMessage)
    {
        const char* pKind = priority >= SDL_LOG_PRIORITY_ERROR ? "ERROR: " : priority == SDL_LOG_PRIORITY_WARN ? "WARN: " : "INFO: ";
        SDL_LockMutex(s_pMutex);
        s_Waiting += std::string(pKind) + pMessage + "\n";
        SDL_UnlockMutex(s_pMutex);
        SDL_SemPost(s_pReady);
    }

    int WriteLines(void*)
    {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
        std::string lines;
        while (SDL_SemWait(s_pReady) == 0)
        {
            SDL_LockMutex(s_pMutex);
            lines.swap(s_Waiting);
            SDL_UnlockMutex(s_pMutex);
            if (!lines.empty())
            {
                fwrite(lines.data(), 1, lines.size(), s_pFile);
                fflush(s_pFile);
                lines.clear();
            }
        }
        return 0;
    }
}

namespace Logger
{
    void WriteInBackground(const char* fileName)
    {
        s_pFile = fopen(fileName, "w");     // Uno nuovo a ogni avvio, se no cresce per sempre
        s_pMutex = SDL_CreateMutex();
        s_pReady = SDL_CreateSemaphore(0);
        SDL_Thread* pThread = s_pFile && s_pMutex && s_pReady ? SDL_CreateThread(WriteLines, "WriteLines", NULL) : NULL;
        if (pThread)
        {
            SDL_DetachThread(pThread);
            SDL_LogSetOutputFunction(AddLine, NULL);
        }
    }

    void GetOutputString(std::string& outOutputBuffer, const std::string& tag, const std::string& message, const char* funcName, const char* sourceFile, unsigned int lineNum)
    {
        if (funcName != NULL && sourceFile != NULL)
        {
            outOutputBuffer = "[" + std::string(sourceFile) + ", " + funcName + "] ";
        }
        else if (funcName != NULL)
        {
            outOutputBuffer = "[" + std::string(funcName) + "] ";
        }
        else if (sourceFile != NULL)
        {
            outOutputBuffer = "[" + std::string(sourceFile) + "] ";
        }

#ifdef VITA
        // Sulla console il registro serve anche a capire dove va il tempo
        char seconds[24];
        snprintf(seconds, sizeof(seconds), "%.1f s: ", SDL_GetTicks() / 1000.0);
        outOutputBuffer = seconds + outOutputBuffer;
#endif
        outOutputBuffer += message;

        /*if (lineNum != 0)
        {
            outOutputBuffer += "\nLine: ";
            char lineNumBuffer[11];
            memset(lineNumBuffer, 0, sizeof(char));
            outOutputBuffer += _itoa_s(lineNum, lineNumBuffer, 10);
        }*/

        outOutputBuffer += "\n";
    }
}