#include <fstream>
#include <stdint.h>
#include <string.h>
#include <string.h>
#include <exception>

#include "libwap.h"
#include "IO.h"
#include "Util.h"

WapAni* WAP_AniLoadFromDataImpl(char* data, size_t size)
{
    uint32_t i;
    WapAni* wapAni = NULL;

    if ((data == NULL) || (size == 0))
    {
        return NULL;
    }

    /********************** INTESTAZIONE DEL FILE ANI **********************/

    wapAni = new WapAni;

    // Set default values;
    (*wapAni) = { 0 };

    InputStream aniFileStream(data, size);
    // Legge i primi 32 byte
    aniFileStream.read(wapAni->signature,
        wapAni->isMuted,
        wapAni->unk1,
        wapAni->animationFramesCount,
        wapAni->imageSetPathLength,
        wapAni->unk2,
        wapAni->unk3,
        wapAni->unk4);

    // Guarda se somiglia davvero a un file ANI, visto che non c'e' un controllo vero
    if ((wapAni->animationFramesCount == 0) ||
        ((wapAni->animationFramesCount * 20 + wapAni->imageSetPathLength) > size))
    {
        delete wapAni;
        return NULL;
    }

    // imageSetPathLength non conta lo zero finale
    wapAni->imageSetPath = ReadAndAllocateString(aniFileStream, wapAni->imageSetPathLength);

    /********************** IMMAGINI DELL'ANIMAZIONE **********************/

    wapAni->animationFrames = new AniAnimationFrame[wapAni->animationFramesCount];

    // Carica le immagini una per una
    for (i = 0; i < wapAni->animationFramesCount; i++)
    {
        AniAnimationFrame& animFrame = wapAni->animationFrames[i];

        // Mette i valori di partenza
        animFrame = { 0 };

        aniFileStream.read(animFrame.triggeredEventFlag,
            animFrame.unk0,
            animFrame.command,
            animFrame.unk2,
            animFrame.imageFileId,
            animFrame.duration,
            animFrame.signal,
            animFrame.unk4,
            animFrame.unk5,
            animFrame.unk6,
            animFrame.unk7);
    
        if (animFrame.triggeredEventFlag == 2)
        {
            animFrame.eventFilePath = ReadNullTerminatedString(aniFileStream);
        }
    }

    return wapAni;
}

// Legge un'animazione, NULL se i dati sono rovinati
WapAni* WAP_AniLoadFromData(char* data, size_t size)
{
    try
    {
        return WAP_AniLoadFromDataImpl(data, size);
    }
    catch (...)
    {
        return NULL;
    }
}

WapAni* WAP_AniLoadFromFile(char* aniFilePath)
{
    std::ifstream aniFileStream(aniFilePath, std::ios::binary);
    if (!aniFileStream.is_open())
    {
        return NULL;
    }

    // Legge tutto il file
    std::vector<char> aniFileContents((std::istreambuf_iterator<char>(aniFileStream)), std::istreambuf_iterator<char>());
    if (!aniFileStream.good())
    {
        return NULL;
    }

    return WAP_AniLoadFromData(aniFileContents.data(), aniFileContents.size());
}

WapAni* WAP_AniLoadFromRezFile(RezFile* rezFile)
{
    // Controlla i dati ricevuti
    if (rezFile == NULL)
    {
        return NULL;
    }

    char* data = WAP_GetRezFileData(rezFile);
    if (data == NULL)
    {
        return NULL;
    }

    return WAP_AniLoadFromData(data, rezFile->size);
}

WapAni* WAP_AniLoadFromRezArchive(RezArchive* rezArchive, const char* aniFilePath)
{
    // Controlla i dati ricevuti
    if ((rezArchive == NULL) || (aniFilePath == NULL))
    {
        return NULL;
    }

    RezFile* aniRezFile = WAP_GetRezFileFromRezArchive(rezArchive, aniFilePath);
    if (aniRezFile == NULL)
    {
        return NULL;
    }

    return WAP_AniLoadFromRezFile(aniRezFile);
}

void WAP_AniDestroy(WapAni* wapAni)
{
    uint32_t i;

    // Controlla che sia valido
    if (wapAni == NULL)
    {
        return;
    }

    // Libera i nomi dei suoni dell'immagine
    for (i = 0; i < wapAni->animationFramesCount; i++)
    {
        delete[] wapAni->animationFrames[i].eventFilePath;
    }

    delete[] wapAni->animationFrames;
    delete[] wapAni->imageSetPath;

    delete wapAni;
    wapAni = NULL;
}