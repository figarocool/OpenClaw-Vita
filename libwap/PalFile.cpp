#include <fstream>
#include <stdint.h>

#include "libwap.h"
#include "IO.h"

WapPal* WAP_PalLoadFromData(char* data, size_t size)
{
    uint32_t i;
    WapPal* wapPal = NULL;

    if ((data == NULL) || (size == 0) || (size != WAP_PALETTE_SIZE_BYTES))
    {
        return NULL;
    }

    wapPal = new WapPal;

    InputStream palFileStream(data, size);

    // Legge tutti i colori: non c'e' intestazione
    for (i = 0; i < WAP_PALETTE_SIZE_BYTES / 3; i++)
    {
        palFileStream.read(wapPal->colors[i].r,
            wapPal->colors[i].g,
            wapPal->colors[i].b);

        // Il primo colore e' trasparente
        if (i == 0)
        {
            wapPal->colors[i].a = 1;
        }
        else
        {
            wapPal->colors[i].a = 255;
        }
    }

    return wapPal;
}

WapPal* WAP_PalLoadFromFile(const char* palFilePath)
{
    std::ifstream palFileStream(palFilePath, std::ios::binary);
    if (!palFileStream.is_open())
    {
        return NULL;
    }

    // Legge tutto il file
    std::vector<char> palFileContents((std::istreambuf_iterator<char>(palFileStream)), std::istreambuf_iterator<char>());
    if (!palFileStream.good())
    {
        return NULL;
    }

    return WAP_PalLoadFromData(palFileContents.data(), palFileContents.size());
}

WapPal* WAP_PalLoadFromRezFile(RezFile* rezFile)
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

    return WAP_PalLoadFromData(data, rezFile->size);
}

WapPal* WAP_PalLoadFromRezArchive(RezArchive* rezArchive, const char* palRezPath)
{
    // Controlla i dati ricevuti
    if ((rezArchive == NULL) || (palRezPath == NULL))
    {
        return NULL;
    }

    RezFile* palRezFile = WAP_GetRezFileFromRezArchive(rezArchive, palRezPath);
    if (palRezFile == NULL)
    {
        return NULL;
    }

    return WAP_PalLoadFromRezFile(palRezFile);
}

// Libera i colori
void WAP_PalDestroy(WapPal* wapPal)
{
    if (wapPal == NULL)
    {
        return;
    }

    delete wapPal;
    wapPal = NULL;  
}