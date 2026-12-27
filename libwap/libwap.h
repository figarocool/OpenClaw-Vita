#ifndef LIBWAP_H_
#define LIBWAP_H_

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// da cambiare per usare una dll esterna
//#ifdef _WIN32
#if 0
#ifdef LIBWAP_EXPORTS
#define LIBWAP_API __declspec(dllexport)
#else
#define LIBWAP_API __declspec(dllimport)
#endif //LIBWAP_EXPORTS
#else
#define LIBWAP_API
#endif

#include <stdint.h>
#include <stdlib.h>

/***************************************************************/
/********************* FORMATO REZ ******************************/
/***************************************************************/

typedef struct RezArchive RezArchive;
typedef struct RezDirectory RezDirectory;

typedef struct
{
    char* fullPathAndName;
    char* name;
    char extension[4];
    uint32_t size;
    uint32_t offset;
    uint32_t dateAndTime;
    uint32_t fileId;

    RezDirectory* parent;
    RezArchive* owner;
} RezFile;

typedef struct RezDirectoryContents RezDirectoryContents;

typedef struct RezDirectory
{
    RezDirectoryContents* directoryContents;
    char* name;
    uint32_t dateAndTime;
    uint32_t size;
    uint32_t offset;

    RezDirectory* parent;
} RezDirectory;

typedef struct RezDirectoryContents
{
    RezDirectory** rezDirectories;
    uint16_t rezDirectoriesCount;

    RezFile** rezFiles;
    uint16_t rezFilesCount;
} RezDirectoryContents;

typedef struct RezArchive
{
    RezDirectory* rootDirectory;
    char header[127];
    uint32_t version;
} RezArchive;

/**
 * @brief Apre un archivio REZ e ne legge l'elenco dei file
 * @note Si chiude con WAP_DestroyRezArchive
 *
 * @param rezFilePath Percorso dell'archivio
 * @return L'archivio, NULL se non ci riesce
 */
LIBWAP_API RezArchive* WAP_LoadRezArchive(const char* rezFilePath);

/**
 * @brief Chiude l'archivio e libera la memoria
 *
 * @param rezArchive L'archivio da chiudere
 */
LIBWAP_API void WAP_DestroyRezArchive(RezArchive* rezArchive);

/**
 * @brief Sceglie il segno che separa le cartelle
 * @note Di solito e' '/'
 * @note Da cambiare solo se si sa che cosa si sta facendo
 *
 * @param separator Il segno da usare
 */
LIBWAP_API void WAP_SetDirectorySeparator(uint8_t separator);

/**
 * @brief Segno che separa le cartelle
 * @note Di solito e' '/'
 *
 * @return Il segno usato adesso
 */
LIBWAP_API uint8_t WAP_GetDirectorySeparator();

/**
 * @brief Contenuto di un file dell'archivio
 * @note Chiudendo l'archivio i contenuti si liberano da soli
 *
 * @param rezFile Il file
 * @return I dati, NULL se non ci riesce
 */
LIBWAP_API char* WAP_GetRezFileData(RezFile* rezFile);

/**
 * @brief Libera i dati presi con WAP_GetRezFileData
 * @note Chiudendo l'archivio si liberano comunque da soli
 *
 * @param rezFile Il file
 */
LIBWAP_API void WAP_FreeFileData(RezFile* rezFile);

/**
 * @brief Cerca un file nell'archivio
 * @note Senza percorso (NULL o "") restituisce la cartella principale
 * @usage RezFile* rezFile = WAP_GetRezFileFromRezArchive(rezArchive, "CLAW/IMAGES/001.PID");
 *
 * @param rezArchive L'archivio in cui cercare
 * @param rezFilepath Percorso completo, per esempio LEVEL1/WORLDS/WORLD.WWD
 * @return Il file, NULL se non c'e'
 */
LIBWAP_API RezFile* WAP_GetRezFileFromRezArchive(RezArchive* rezArchive, const char* rezFilePath);

/**
 * @brief Cerca un file partendo da una cartella
 * @usage RezFile* rezFile = WAP_GetRezFileFromRezDirectory(rezDirectory, "FOLDER/SUBFOLDER/FILE.EXT");
 *
 * @param rezDirectory La cartella da cui partire
 * @param rezFilepath Percorso da quella cartella, per esempio WORLDS/WORLD.WWD
 * @return Il file, NULL se non c'e'
 */
LIBWAP_API RezFile* WAP_GetRezFileFromRezDirectory(RezDirectory* rezDirectory, const char* rezFilePath);

/**
 * @brief Cerca una cartella nell'archivio
 * @usage RezDirectory* rezDirectory = WAP_GetRezFileFromRezArchive(rezArchive, "CLAW/IMAGES");
 *
 * @param rezArchive L'archivio in cui cercare
 * @param rezDirectoryPath Percorso completo della cartella
 * @return La cartella, NULL se non c'e'
 */
LIBWAP_API RezDirectory* WAP_GetRezDirectoryFromRezArchive(RezArchive* rezArchive, const char* rezDirectoryPath);

/**
 * @brief Cerca una cartella partendo da un'altra
 * @usage RezDirectory* rezDirectory = WAP_GetRezFileFromRezArchive(rezArchive, "FOLDER/SUBFOLDER");
 *
 * @param rezDirectory La cartella da cui partire
 * @param rezDirectoryPath Percorso da quella cartella
 * @return La cartella, NULL se non c'e'
 */
LIBWAP_API RezDirectory* WAP_GetRezDirectoryFromRezDirectory(RezDirectory* rezDirectory, const char* rezDirectoryPath);

LIBWAP_API RezFile* WAP_GetRezFileFromFileIdx(RezArchive* rezArchive, uint32_t rezFileIdx);
LIBWAP_API uint32_t WAP_GetRezFilesCount(RezArchive* rezArchive);

/***************************************************************/
/********************* FORMATO WWD ******************************/
/***************************************************************/

typedef enum 
{
    WAP_WWD_FLAG_USE_Z_COORDS = 1 << 0,
    WAP_WWD_FLAG_COMPRESS = 1 << 1,
} WwdFlags;

typedef enum 
{
    WAP_PLANE_FLAG_MAIN_PLANE = 1 << 0,
    WAP_PLANE_FLAG_NO_DRAW = 1 << 1,
    WAP_PLANE_FLAG_X_WRAPPING = 1 << 2,
    WAP_PLANE_FLAG_Y_WRAPPING = 1 << 3,
    WAP_PLANE_FLAG_AUTO_TILE_SIZE = 1 << 4,
} WwdPlaneFlags;

typedef enum 
{
    WAP_OBJECT_ADD_FLAG_DIFFICULT = 1 << 0,
    WAP_OBJECT_ADD_FLAG_EYE_CANDY = 1 << 1,
    WAP_OBJECT_ADD_FLAG_HIGH_DETAIL = 1 << 2,
    WAP_OBJECT_ADD_FLAG_MULTIPLAYER = 1 << 3,
    WAP_OBJECT_ADD_FLAG_EXTRA_MEMORY = 1 << 4,
    WAP_OBJECT_ADD_FLAG_FAST_CPU = 1 << 5,
} WwdObjectAddFlags;

typedef enum 
{
    WAP_OBJECT_DRAW_FLAG_NO_DRAW = 1 << 0,
    WAP_OBJECT_DRAW_FLAG_MIRROR = 1 << 1,
    WAP_OBJECT_DRAW_FLAG_INVERT = 1 << 2,
    WAP_OBJECT_DRAW_FLAG_FLASH = 1 << 3,
} WwdObjectDrawFlags;

typedef enum 
{
    WAP_OBJECT_DYNAMIC_FLAG_NO_HIT = 1 << 0,
    WAP_OBJECT_DYNAMIC_FLAG_ALWAYS_ACTIVE = 1 << 1,
    WAP_OBJECT_DYNAMIC_FLAG_SAFE = 1 << 2,
    WAP_OBJECT_DYNAMIC_FLAG_AUTO_HIT_DAMAGE = 1 << 3,
} WwdObjectDynamicFlags;

typedef enum 
{
    WAP_OBJECT_USER_FLAG_1 = 1 << 0,
    WAP_OBJECT_USER_FLAG_2 = 1 << 1,
    WAP_OBJECT_USER_FLAG_3 = 1 << 2,
    WAP_OBJECT_USER_FLAG_4 = 1 << 3,
    WAP_OBJECT_USER_FLAG_5 = 1 << 4,
    WAP_OBJECT_USER_FLAG_6 = 1 << 5,
    WAP_OBJECT_USER_FLAG_7 = 1 << 6,
    WAP_OBJECT_USER_FLAG_8 = 1 << 7,
    WAP_OBJECT_USER_FLAG_9 = 1 << 8,
    WAP_OBJECT_USER_FLAG_10 = 1 << 9,
    WAP_OBJECT_USER_FLAG_11 = 1 << 10,
    WAP_OBJECT_USER_FLAG_12 = 1 << 11,
} WwdObjectUserFlags;

typedef enum 
{
    WAP_OBJECT_TYPE_GENERIC = 1 << 0,
    WAP_OBJECT_TYPE_PLAYER = 1 << 1,
    WAP_OBJECT_TYPE_ENEMY = 1 << 2,
    WAP_OBJECT_TYPE_POWERUP = 1 << 3,
    WAP_OBJECT_TYPE_SHOT = 1 << 4,
    WAP_OBJECT_TYPE_PSHOT = 1 << 5,
    WAP_OBJECT_TYPE_ESHOT = 1 << 6,
    WAP_OBJECT_TYPE_SPECIAL = 1 << 7,
    WAP_OBJECT_TYPE_USER1 = 1 << 8,
    WAP_OBJECT_TYPE_USER2 = 1 << 9,
    WAP_OBJECT_TYPE_USER3 = 1 << 10,
    WAP_OBJECT_TYPE_USER4 = 1 << 11,
} WwdObjectTypeFlags;

typedef enum 
{
    WAP_TILE_TYPE_SINGLE = 1,
    WAP_TILE_TYPE_DOUBLE = 2,
} WwdTileTypeFlags;

typedef enum 
{
    WAP_TILE_ATTRIBUTE_CLEAR,
    WAP_TILE_ATTRIBUTE_SOLID = 1,
    WAP_TILE_ATTRIBUTE_GROUND = 2,
    WAP_TILE_ATTRIBUTE_CLIMB = 3,
    WAP_TILE_ATTRIBUTE_DEATH = 4,
} WwdTileAttributeFlags;

typedef struct 
{
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
} WwdRect;

typedef struct 
{
    uint32_t signature;
    uint32_t null0;
    uint32_t flags; /* valori WAP_PLANE_FLAG_ */
    uint32_t null1;
    char name[64]; /* Il testo deve finire con uno zero */
    uint32_t pixelWidth;
    uint32_t pixelHeight;
    uint32_t tilePixelWidth;  /* larghezza della casella in punti */
    uint32_t tilePixelHeight; /* altezza della casella in punti */
    uint32_t tilesOnAxisX;
    uint32_t tilesOnAxisY;
    uint32_t null2;
    uint32_t null3;
    int32_t movementPercentX;
    int32_t movementPercentY;
    uint32_t fillColor;
    uint32_t imageSetsCount;
    uint32_t objectsCount;
    uint32_t tilesOffset;
    uint32_t imageSetsOffset;
    uint32_t objectsOffset;
    int32_t coordZ;
    uint32_t null4;
    uint32_t null5;
    uint32_t null6;
} WwdPlaneProperties;

typedef struct 
{
    uint32_t type;          /* un solo valore WAP_TILE_TYPE_ */
    uint32_t unk0;          /* valore di cui non si conosce l'uso */
    uint32_t width;         /* in punti */
    uint32_t height;        /* in punti */
    uint32_t insideAttrib; /* WAP_TILE_ATTRIBUTE_ */
    /* outside_attrib e rect valgono solo se type == WAP_TILE_TYPE_DOUBLE */
    uint32_t outsideAttrib; /* WAP_TILE_ATTRIBUTE_ */
    WwdRect rect;
} WwdTileDescription;


typedef struct 
{
    int32_t id; /* Va bene qualunque valore, ma e' meglio che sia
                positivo e diverso dagli altri.
                */
    uint32_t nameLength;
    uint32_t logicLength;
    uint32_t imageSetLength;
    uint32_t soundLength;
    int32_t x;
    int32_t y;
    int32_t z;
    int32_t i;
    uint32_t addFlags;     /* valori WAP_OBJECT_ADD_FLAG_ */
    uint32_t dynamicFlags; /* valori WAP_OBJECT_DYNAMIC_FLAG_ */
    uint32_t drawFlags;    /* valori WAP_OBJECT_DRAW_FLAG_ */
    uint32_t userFlags;    /* valori WAP_OBJECT_USER_FLAG_ */
    int32_t score;
    int32_t points;
    int32_t powerup;
    int32_t damage;
    int32_t smarts;
    int32_t health;
    WwdRect moveRect;
    WwdRect hitRect;
    WwdRect attackRect;
    WwdRect clipRect;
    WwdRect userRect1;
    WwdRect userRect2;
    int32_t userValue1;
    int32_t userValue2;
    int32_t userValue3;
    int32_t userValue4;
    int32_t userValue5;
    int32_t userValue6;
    int32_t userValue7;
    int32_t userValue8;
    int32_t minX;
    int32_t minY;
    int32_t maxX;
    int32_t maxY;
    int32_t speedX;
    int32_t speedY;
    int32_t tweakX;
    int32_t tweakY;
    int32_t counter;
    int32_t speed;
    int32_t width;
    int32_t height;
    int32_t direction;
    int32_t faceDir;
    int32_t timeDelay;
    int32_t frameDelay;
    uint32_t objectType;    /* un solo valore WAP_OBJECT_TYPE_ */
    uint32_t hitTypeFlags; /* valori WAP_OBJECT_TYPE_ */
    int32_t moveResX;
    int32_t moveResY;
    char* name;
    char* logic;
    char* imageSet;
    char* sound;
} WwdObject;

typedef struct 
{
    uint32_t tilesWide;
    uint32_t tilesHigh;
    WwdPlaneProperties properties;

    int32_t* tiles;
    uint32_t tilesCount;

    char** imageSets;
    uint32_t imageSetsCount;

    WwdObject* objects;
    uint32_t objectsCount;
} WwdPlane;

typedef struct 
{
    uint32_t wwdSignature;
    uint32_t null0;
    uint32_t flags; /* valori WAP_WWD_FLAG_ */
    uint32_t null1;
    /* Tutti questi testi devono finire con uno zero */
    char levelName[64];
    char author[64];
    char birth[64];
    char rezFile[256];
    char imageDirectoryPath[128];
    char rezPalettePath[128];
    int32_t startX;
    int32_t startY;
    uint32_t null2;
    uint32_t numPlanes;
    uint32_t planesOffset;
    uint32_t tileDescriptionsOffset;
    uint32_t mainBlockLength;
    uint32_t checksum;
    uint32_t null3;
    char launchApp[128];
    char imageSet1[128];
    char imageSet2[128];
    char imageSet3[128];
    char imageSet4[128];
    char prefix1[32];
    char prefix2[32];
    char prefix3[32];
    char prefix4[32];
} WwdProperties;

typedef struct
{
    WwdProperties properties;

    WwdPlane* planes;
    uint32_t planesCount;

    WwdTileDescription* tileDescriptions;
    uint32_t tileDescriptionsCount;
} WapWwd;

/**
 * @brief Legge un livello (WWD) dalla memoria
 *
 * @param data I dati
 * @param length Quanti byte sono
 * @return Il livello, NULL se non ci riesce
 */
LIBWAP_API WapWwd* WAP_WwdLoadFromData(char* data, uint32_t length);

/**
 * @brief Legge un livello (WWD) da un file del disco
 *
 * @param wwdFilePath Percorso del file
 * @return Il livello, NULL se non ci riesce
 */
LIBWAP_API WapWwd* WAP_WwdLoadFromFile(char* wwdFilePath);

/**
 * @brief Legge un livello (WWD) da un file dell'archivio
 *
 * @param rezFile Il file dell'archivio
 * @return Il livello, NULL se non ci riesce
 */
LIBWAP_API WapWwd* WAP_WwdLoadFromRezFile(RezFile* rezFile);

/**
 * @brief Legge un livello (WWD) dall'archivio, dal suo percorso
 * @usage WapWwd* wapWwd = WAP_WwdLoadFromRezArchive(rezArchive, "LEVEL1/WORLDS/WORLD.WWD");
 *
 * @param rezArchive L'archivio
 * @param wwdFilePath Percorso completo del livello nell'archivio
 * @return Il livello, NULL se non ci riesce
 */
LIBWAP_API WapWwd* WAP_WwdLoadFromRezArchive(RezArchive* rezArchive, const char* wwdFilePath);

/**
 * @brief Libera un livello
 *
 * @param wapWwd Il livello
 */
LIBWAP_API void WAP_WwdDestroy(WapWwd* wapWwd);


/***************************************************************/
/********************* FORMATO ANI ******************************/
/***************************************************************/

typedef struct
{
    uint16_t triggeredEventFlag;
    uint16_t unk0;
    uint16_t command;       /* cosa fare alla fine del fotogramma */
    uint16_t unk2;
    uint16_t imageFileId;
    uint16_t duration;
    uint16_t signal;        /* colpo, sparo e altri segni */
    uint16_t unk4;
    uint16_t unk5;
    uint8_t unk6;
    uint8_t unk7;
    char* eventFilePath;
} AniAnimationFrame;

typedef struct
{
    uint32_t signature;
    uint32_t isMuted;       /* 1 = senza suoni */
    uint32_t unk1;
    uint32_t animationFramesCount;
    uint32_t imageSetPathLength;
    char* imageSetPath;
    uint32_t unk2;
    uint32_t unk3;
    uint32_t unk4;

    AniAnimationFrame* animationFrames;
} WapAni;


/**
 * @brief Legge un'animazione (ANI) dalla memoria
 *
 * @param data I dati
 * @param length Quanti byte sono
 * @return L'animazione, NULL se non ci riesce
 */
LIBWAP_API WapAni* WAP_AniLoadFromData(char* data, size_t size);

/**
 * @brief Legge un'animazione (ANI) da un file del disco
 *
 * @param aniFilePath Percorso del file
 * @return L'animazione, NULL se non ci riesce
 */
LIBWAP_API WapAni* WAP_AniLoadFromFile(char* aniFilePath);

/**
 * @brief Legge un'animazione (ANI) da un file dell'archivio
 *
 * @param rezFile Il file dell'archivio
 * @return L'animazione, NULL se non ci riesce
 */
LIBWAP_API WapAni* WAP_AniLoadFromRezFile(RezFile* rezFile);

/**
 * @brief Legge un'animazione (ANI) dall'archivio, dal suo percorso
 * @usage WapAni* wapAni = WAP_WwdLoadFromRezArchive(rezArchive, "CLAW/ANIS/DUCKPISTOL.ANI");
 *
 * @param rezArchive L'archivio
 * @param aniFilePath Percorso completo dell'animazione nell'archivio
 * @return L'animazione, NULL se non ci riesce
 */
LIBWAP_API WapAni* WAP_AniLoadFromRezArchive(RezArchive* rezArchive, const char* aniFilePath);

/**
 * @brief Libera un'animazione
 *
 * @param wapAni L'animazione
 */
LIBWAP_API void WAP_AniDestroy(WapAni* wapAni);


/***************************************************************/
/********************* FORMATO XMI ******************************/
/***************************************************************/

typedef struct
{
    char* data;
    size_t size;
} MidiFile;

/**
 * @brief Trasforma in MIDI una musica XMI presa dalla memoria
 *
 * @param xmiData I dati
 * @param xmiLength Quanti byte sono
 * @return La musica MIDI, NULL se non ci riesce
 */
LIBWAP_API MidiFile* WAP_XmiToMidiFromData(char* xmiData, size_t xmiLength);

/**
 * @brief Trasforma in MIDI una musica XMI presa da un file del disco
 *
 * @param xmiFilePath Percorso del file
 * @return La musica MIDI, NULL se non ci riesce
 */
LIBWAP_API MidiFile* WAP_XmiToMidiFromFile(const char* xmiFilePath);

/**
 * @brief Trasforma in MIDI una musica XMI presa da un file dell'archivio
 *
 * @param rezFile Il file dell'archivio
 * @return La musica MIDI, NULL se non ci riesce
 */
LIBWAP_API MidiFile* WAP_XmiToMidiFromRezFile(RezFile* rezFile);

/**
 * @brief Trasforma in MIDI una musica XMI dell'archivio, dal suo percorso
 *
 * @param rezArchive L'archivio
 * @param xmiFilePath Percorso della musica nell'archivio
 * @return La musica MIDI, NULL se non ci riesce
 */
LIBWAP_API MidiFile* WAP_XmiToMidiFromRezArchive(RezArchive* rezArchive, char* xmiFilePath);

/**
 * @brief Libera una musica MIDI
 *
 * @param midiFile La musica
 */
LIBWAP_API void WAP_MidiDestroy(MidiFile* midiFile);


/***************************************************************/
/********************* FORMATO PAL ******************************/
/***************************************************************/

const uint32_t WAP_PALETTE_SIZE_BYTES = 768;
// Nel file ci sono solo rosso, verde e blu, senza trasparenza
const uint32_t WAP_COLORS_IN_PALETTE = WAP_PALETTE_SIZE_BYTES / 3;

typedef struct
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} WAP_ColorRGBA;

// I colori sono sempre 256
typedef struct
{
    WAP_ColorRGBA colors[256];
} WapPal;

/**
 * @brief Legge i colori (PAL) dalla memoria
 *
 * @param data I dati
 * @param size Quanti byte sono
 * @return I colori
 */
LIBWAP_API WapPal* WAP_PalLoadFromData(char* data, size_t size);

/**
 * @brief Legge i colori (PAL) da un file del disco
 *
 * @param palFilePath Percorso del file
 * @return I colori
 */
LIBWAP_API WapPal* WAP_PalLoadFromFile(const char* palFilePath);

/**
 * @brief Legge i colori (PAL) da un file dell'archivio
 *
 * @param rezFile Il file dell'archivio
 * @return I colori
 */
LIBWAP_API WapPal* WAP_PalLoadFromRezFile(RezFile* rezFile);

/**
 * @brief Legge i colori (PAL) dall'archivio, dal loro percorso
 *
 * @param rezArchive L'archivio
 * @param palRezPath Percorso completo del file PAL nell'archivio
 * @return I colori
 */
LIBWAP_API WapPal* WAP_PalLoadFromRezArchive(RezArchive* rezArchive, const char* palRezPath);

/**
 * @brief Libera i colori
 *
 * @param wapPal I colori
 */
LIBWAP_API void WAP_PalDestroy(WapPal* wapPal);

/***************************************************************/
/********************* FORMATO PID ******************************/
/***************************************************************/

enum
{
    WAP_PID_FLAG_TRANSPARENCY = 1 << 0,
    WAP_PID_FLAG_VIDEO_MEMORY = 1 << 1,
    WAP_PID_FLAG_SYSTEM_MEMORY = 1 << 2,
    WAP_PID_FLAG_MIRROR = 1 << 3,
    WAP_PID_FLAG_INVERT = 1 << 4,
    WAP_PID_FLAG_COMPRESSION = 1 << 5,
    WAP_PID_FLAG_LIGHTS = 1 << 6,
    WAP_PID_FLAG_EMBEDDED_PALETTE = 1 << 7,
};

typedef struct
{
    uint32_t fileDesc;
    uint32_t flags;
    uint32_t width;
    uint32_t height;
    int32_t offsetX;
    int32_t offsetY;
    uint32_t unk0;
    uint32_t unk1;

    WAP_ColorRGBA* colors; 
    uint32_t colorsCount; // < Quanti colori: larghezza*altezza
} WapPid;

/**
 * @brief Legge un'immagine (PID) dalla memoria
 * @note Se l'immagine ha i suoi colori, valgono sempre quelli
 *
 * @param data I dati
 * @param size Quanti byte sono
 * @param palette Colori da usare, NULL per quelli dell'immagine
 * @return L'immagine, NULL se non ci riesce
 */
LIBWAP_API WapPid* WAP_PidLoadFromData(char* data, size_t size, WapPal* palette);

/**
 * @brief Legge un'immagine (PID) da un file del disco
 * @note Se l'immagine ha i suoi colori, valgono sempre quelli
 *
 * @param pidFilePath Percorso del file
 * @param palette Colori da usare, NULL per quelli dell'immagine
 * @return L'immagine, NULL se non ci riesce
 */
LIBWAP_API WapPid* WAP_PidLoadFromFile(const char* pidFilePath, WapPal* palette);

/**
 * @brief Legge un'immagine (PID) da un file dell'archivio
 * @note Se l'immagine ha i suoi colori, valgono sempre quelli
 *
 * @param rezFile Il file dell'archivio
 * @param palette Colori da usare, NULL per quelli dell'immagine
 * @return L'immagine, NULL se non ci riesce
 */
LIBWAP_API WapPid* WAP_PidLoadFromRezFile(RezFile* rezFile, WapPal* palette);

/**
 * @brief Legge un'immagine (PID) dall'archivio, dal suo percorso
 * @note Se l'immagine ha i suoi colori, valgono sempre quelli
 *
 * @param rezArchive L'archivio
 * @param pidRezPath Percorso completo dell'immagine nell'archivio
 * @param palette Colori da usare, NULL per quelli dell'immagine
 * @return L'immagine, NULL se non ci riesce
 */
LIBWAP_API WapPid* WAP_PidLoadFromRezArchive(RezArchive* rezArchive, const char* pidRezPath, WapPal* palette);

/**
 * @brief Libera un'immagine
 *
 * @param wapPid L'immagine
 */
LIBWAP_API void WAP_PidDestroy(WapPid* wapPid);


#ifdef __cplusplus
}
#endif

#endif //LIBWAP_H_
