#include <fstream>
#include <vector>
#include <stdint.h>

#include "libwap.h"
#include "IO.h"

#include <iostream>
using namespace std;
WapPid* WAP_PidLoadFromData(char* data, size_t size, WapPal* palette)
{
    uint32_t x, y;
    uint8_t byte;
    WapPid* wapPid = NULL;

    if ((data == NULL) || (size == 0))
    {
        return NULL;
    }

    /********************** INTESTAZIONE DEL FILE PID **********************/

    wapPid = new WapPid;

    // Set default values;
    (*wapPid) = { 0 };

    InputStream pidFileStream(data, size);

    pidFileStream.read(wapPid->fileDesc,
        wapPid->flags,
        wapPid->width,
        wapPid->height,
        wapPid->offsetX,
        wapPid->offsetY,
        wapPid->unk0,
        wapPid->unk1);

    /********************** COLORI DEL FILE PID **********************/

    WapPal* imagePalette = NULL;

    // Se l'immagine ha i suoi colori, li prende
    if (wapPid->flags & WAP_PID_FLAG_EMBEDDED_PALETTE)
    {
        uint32_t paletteOffset = size - WAP_PALETTE_SIZE_BYTES;
        char* paletteData = &(data[paletteOffset]);
        imagePalette = WAP_PalLoadFromData(paletteData, WAP_PALETTE_SIZE_BYTES);
    }
    else
    {
        imagePalette = palette;
    }

    // I colori ci devono essere
    if (imagePalette == NULL)
    {
        return NULL;
    }

    /********************** PUNTI DELL'IMMAGINE **********************/

    wapPid->colorsCount = wapPid->width * wapPid->height;
    wapPid->colors = new WAP_ColorRGBA[wapPid->colorsCount];

    if (wapPid->colors == NULL)
    {
        delete wapPid;
        return NULL;
    }

    x = 0;
    y = 0;
    // Il file PID e' compresso (RLE)
    try {
        if (wapPid->flags & WAP_PID_FLAG_COMPRESSION)
        {
            while (y < wapPid->height)
            {
                pidFileStream.read(byte);

                if (byte > 128)
                {
                    int32_t i = byte - 128;
                    while ((i > 0) && (y < wapPid->height))
                    {
                        wapPid->colors[y * wapPid->width + x] = WAP_ColorRGBA{ 0, 0, 0, 1 };
                        x++;
                        if (x == wapPid->width)
                        {
                            x = 0;
                            y++;
                        }
                        i--;
                    }
                }
                else
                {
                    int32_t i = byte;
                    while ((i > 0) && (y < wapPid->height))
                    {
                        pidFileStream.read(byte);

                        wapPid->colors[y * wapPid->width + x] = WAP_ColorRGBA{ imagePalette->colors[byte].r,
                            imagePalette->colors[byte].g,
                            imagePalette->colors[byte].b,
                            imagePalette->colors[byte].a };

                        x++;
                        if (x == wapPid->width)
                        {
                            x = 0;
                            y++;
                        }
                        i--;
                    }
                }
            }
        }
        else
        {
            while (y < wapPid->height)
            {
                int32_t i = 1;
                pidFileStream.read(byte);

                // Dice quanti punti uguali ci sono di seguito.
                // Per esempio 220 vuol dire 220-192=28 punti uguali
                if (byte > 192)
                {
                    i = byte - 192;
                    pidFileStream.read(byte);
                }

                while ((i > 0) && (y < wapPid->height))
                {
                    wapPid->colors[y * wapPid->width + x] = WAP_ColorRGBA{ imagePalette->colors[byte].r,
                        imagePalette->colors[byte].g,
                        imagePalette->colors[byte].b,
                        imagePalette->colors[byte].a };

                    x++;
                    if (x == wapPid->width)
                    {
                        x = 0;
                        y++;
                    }
                    i--;
                }
            }
        }
    }
    catch (...)
    {
        // Se i colori li abbiamo creati qui, li liberiamo
        if (wapPid->flags & WAP_PID_FLAG_EMBEDDED_PALETTE)
        {
            WAP_PalDestroy(imagePalette);
        }
        
        WAP_PidDestroy(wapPid);

        return NULL;
    }

    // Se i colori li abbiamo creati qui, li liberiamo
    if (wapPid->flags & WAP_PID_FLAG_EMBEDDED_PALETTE)
    {
        WAP_PalDestroy(imagePalette);
    }

    return wapPid;
}

WapPid* WAP_PidLoadFromFile(const char* pidFilePath, WapPal* palette)
{
    std::ifstream pidFileStream(pidFilePath, std::ios::binary);
    if (!pidFileStream.is_open())
    {
        return NULL;
    }

    // Legge tutto il file
    std::vector<char> pidFileContents((std::istreambuf_iterator<char>(pidFileStream)), std::istreambuf_iterator<char>());
    if (!pidFileStream.good())
    {
        return NULL;
    }

    return WAP_PidLoadFromData(pidFileContents.data(), pidFileContents.size(), palette);
}

WapPid* WAP_PidLoadFromRezFile(RezFile* rezFile, WapPal* palette)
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

    return WAP_PidLoadFromData(data, rezFile->size, palette);
}

WapPid* WAP_PidLoadFromRezArchive(RezArchive* rezArchive, const char* pidRezPath, WapPal* palette)
{
    // Controlla i dati ricevuti
    if ((rezArchive == NULL) || (pidRezPath == NULL))
    {
        return NULL;
    }

    RezFile* pidRezFile = WAP_GetRezFileFromRezArchive(rezArchive, pidRezPath);
    if (pidRezFile == NULL)
    {
        return NULL;
    }

    return WAP_PidLoadFromRezFile(pidRezFile, palette);
}

// Libera l'immagine
void WAP_PidDestroy(WapPid* wapPid)
{
    if (wapPid == NULL)
    {
        return;
    }

    delete[] wapPid->colors;
    delete wapPid;
    wapPid = NULL;  
}