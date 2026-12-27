#ifndef CAPTION_LETTERS_H_
#define CAPTION_LETTERS_H_

// Dove si trova ogni lettera nelle scritte dei menu originali. Qui ci sono solo le posizioni:
// i disegni si prendono dai dati del gioco

// Le tre misure di lettere usate nei menu
enum CaptionFont
{
    CaptionFont_Big,        // i titoli delle pagine
    CaptionFont_Normal,     // le voci
    CaptionFont_Small,      // livelli e filmati

    CaptionFont_Count
};

// Il pezzo di immagine in cui sta una lettera
struct CaptionLetter
{
    CaptionFont font;
    char character;
    const char* pImage;     // dentro /STATES/MENU/IMAGES/MAIN/
    int x;
    int width;
    int bottom;             // la riga subito sotto i piedi della lettera
    int left;               // spazio da lasciare prima e dopo, in decimi di punto
    int right;
    bool bTouching;         // tocca le vicine: si ritaglia per colonne
};

static const CaptionLetter CAPTION_LETTERS[] =
{
    { CaptionFont_Big, '\'', "SINGLEPLAYER/LOAD/CHECKPOINTS/019_TITLE", 213, 5, 30, 19, 30, false },
    { CaptionFont_Big, '-', "MULTIPLAYER/010_TITLE", 146, 11, 31, 20, 21, false },
    { CaptionFont_Big, '0', "SINGLEPLAYER/LOAD/CHECKPOINTS/020_TITLE", 30, 26, 29, 10, 10, false },
    { CaptionFont_Big, '1', "SINGLEPLAYER/LOAD/CHECKPOINTS/011_TITLE", 7, 17, 29, 59, 50, false },
    { CaptionFont_Big, '2', "SINGLEPLAYER/LOAD/CHECKPOINTS/022_TITLE", 31, 24, 29, 20, 20, false },
    { CaptionFont_Big, '3', "SINGLEPLAYER/LOAD/CHECKPOINTS/013_TITLE", 2, 24, 30, 20, 20, false },
    { CaptionFont_Big, '4', "SINGLEPLAYER/LOAD/CHECKPOINTS/014_TITLE", 1, 26, 29, 10, 10, false },
    { CaptionFont_Big, '5', "SINGLEPLAYER/LOAD/CHECKPOINTS/015_TITLE", 3, 23, 30, 5, 30, false },
    { CaptionFont_Big, '6', "SINGLEPLAYER/LOAD/CHECKPOINTS/016_TITLE", 2, 25, 30, 5, 20, false },
    { CaptionFont_Big, '7', "SINGLEPLAYER/LOAD/CHECKPOINTS/017_TITLE", 3, 25, 29, 5, 10, false },
    { CaptionFont_Big, '8', "SINGLEPLAYER/LOAD/CHECKPOINTS/018_TITLE", 3, 24, 29, 5, 20, false },
    { CaptionFont_Big, '9', "SINGLEPLAYER/LOAD/CHECKPOINTS/019_TITLE", 2, 25, 30, 5, 20, false },
    { CaptionFont_Big, 'A', "MULTIPLAYER/010_TITLE", 214, 30, 31, -1, 1, false },
    { CaptionFont_Big, 'B', "SINGLEPLAYER/LOAD/CHECKPOINTS/016_TITLE", 306, 27, 30, 19, 10, false },
    { CaptionFont_Big, 'C', "SINGLEPLAYER/LOAD/CHECKPOINTS/011_TITLE", 183, 29, 29, 9, 11, false },
    { CaptionFont_Big, 'D', "OPTIONS/AUDIO/019_TITLE", 64, 29, 29, 19, 20, false },
    { CaptionFont_Big, 'E', "MULTIPLAYER/010_TITLE", 274, 29, 31, 9, 1, false },
    { CaptionFont_Big, 'F', "SINGLEPLAYER/LOAD/CHECKPOINTS/013_TITLE", 45, 27, 30, 19, 1, false },
    { CaptionFont_Big, 'G', "SINGLEPLAYER/014_TITLE", 77, 31, 29, 10, 11, false },
    { CaptionFont_Big, 'H', "SINGLEPLAYER/LOAD/CHECKPOINTS/013_TITLE", 258, 31, 30, 19, 11, false },
    { CaptionFont_Big, 'I', "MULTIPLAYER/010_TITLE", 129, 13, 31, 19, 20, false },
    { CaptionFont_Big, 'K', "SINGLEPLAYER/LOAD/CHECKPOINTS/014_TITLE", 141, 32, 29, 19, 1, false },
    { CaptionFont_Big, 'L', "MULTIPLAYER/010_TITLE", 73, 25, 31, 19, 1, false },
    { CaptionFont_Big, 'M', "MULTIPLAYER/010_TITLE", 3, 36, 31, 19, 11, false },
    { CaptionFont_Big, 'N', "OPTIONS/014_TITLE", 146, 27, 30, 19, 20, false },
    { CaptionFont_Big, 'O', "OPTIONS/014_TITLE", 3, 31, 30, 9, 21, false },
    { CaptionFont_Big, 'P', "MULTIPLAYER/010_TITLE", 161, 25, 31, 19, 11, false },
    { CaptionFont_Big, 'R', "MULTIPLAYER/010_TITLE", 305, 30, 31, 19, 11, false },
    { CaptionFont_Big, 'S', "OPTIONS/014_TITLE", 176, 26, 30, 10, 11, false },
    { CaptionFont_Big, 'T', "MULTIPLAYER/010_TITLE", 98, 29, 31, -1, 1, false },
    { CaptionFont_Big, 'U', "MULTIPLAYER/010_TITLE", 41, 28, 31, 9, 20, false },
    { CaptionFont_Big, 'V', "REPLAYMOVIES/033_TITLE", 265, 30, 29, -1, 1, false },
    { CaptionFont_Big, 'W', "SINGLEPLAYER/NEW/001_TITLE", 61, 39, 29, -1, 1, false },
    { CaptionFont_Big, 'Y', "MULTIPLAYER/010_TITLE", 244, 29, 31, -1, 1, false },
    { CaptionFont_Normal, ',', "OPTIONS/DIFFICULTY/003_TITLE", 189, 6, 89, 5, 5, true },
    { CaptionFont_Normal, '.', "OPTIONS/DIFFICULTY/003_TITLE", 579, 6, 89, 5, 5, true },
    { CaptionFont_Normal, '1', "SINGLEPLAYER/LOAD/CHECKPOINTS/003_SAVEONE", 233, 13, 27, 5, 5, false },
    { CaptionFont_Normal, '2', "SINGLEPLAYER/LOAD/CHECKPOINTS/006_SAVETWO", 228, 19, 27, 5, 5, false },
    { CaptionFont_Normal, ':', "OPTIONS/DISPLAY/015_MOVIES", 145, 6, 26, 20, 5, false },
    { CaptionFont_Normal, '?', "QUIT/005_AREYOUSURE", 267, 16, 55, 5, 5, true },
    { CaptionFont_Normal, 'A', "005_REPLAYMOVIES", 98, 24, 27, 0, 0, false },
    { CaptionFont_Normal, 'B', "MULTIPLAYER/008_PREVIOUSMENU", 5, 21, 26, 5, 20, false },
    { CaptionFont_Normal, 'C', "015_CREDITS", 4, 23, 26, 10, 0, false },
    { CaptionFont_Normal, 'D', "015_CREDITS", 78, 23, 26, 10, 20, false },
    { CaptionFont_Normal, 'E', "005_REPLAYMOVIES", 32, 23, 27, 10, 0, false },
    { CaptionFont_Normal, 'F', "OPTIONS/AUDIO/006_VOICDOFF", 165, 21, 26, 10, 0, false },
    { CaptionFont_Normal, 'G', "MULTIPLAYER/001_LEVELRACING", 241, 25, 26, 10, 0, false },
    { CaptionFont_Normal, 'H', "010_HELP", 4, 25, 26, 10, 10, false },
    { CaptionFont_Normal, 'I', "005_REPLAYMOVIES", 238, 11, 27, 10, 10, false },
    { CaptionFont_Normal, 'K', "MULTIPLAYER/008_PREVIOUSMENU", 77, 25, 26, 10, 5, false },
    { CaptionFont_Normal, 'L', "005_REPLAYMOVIES", 78, 20, 27, 10, 0, false },
    { CaptionFont_Normal, 'M', "005_REPLAYMOVIES", 157, 28, 27, 10, 20, false },
    { CaptionFont_Normal, 'N', "008_OPTIONS", 115, 23, 26, 10, 0, false },
    { CaptionFont_Normal, 'O', "005_REPLAYMOVIES", 188, 24, 27, 10, 10, false },
    { CaptionFont_Normal, 'P', "005_REPLAYMOVIES", 56, 20, 27, 10, 10, false },
    { CaptionFont_Normal, 'Q', "QUIT/005_AREYOUSURE", 190, 22, 55, 5, 5, true },
    { CaptionFont_Normal, 'R', "005_REPLAYMOVIES", 6, 24, 27, 10, 10, false },
    { CaptionFont_Normal, 'S', "005_REPLAYMOVIES", 275, 19, 27, 10, 20, false },
    { CaptionFont_Normal, 'T', "008_OPTIONS", 52, 23, 26, 0, 0, false },
    { CaptionFont_Normal, 'U', "SINGLEPLAYER/005_LOADCUSTOM", 136, 23, 26, 0, 10, false },
    { CaptionFont_Normal, 'V', "005_REPLAYMOVIES", 212, 25, 27, -10, 0, false },
    { CaptionFont_Normal, 'W', "OPTIONS/DISPLAY/005_DETAIL", 203, 31, 26, 0, 5, false },
    { CaptionFont_Normal, 'Y', "005_REPLAYMOVIES", 122, 24, 27, 0, 5, false },
    { CaptionFont_Small, '-', "SINGLEPLAYER/LEVELS/001_LEVELONE", 18, 7, 22, 9, 11, false },
    { CaptionFont_Small, '0', "SINGLEPLAYER/LEVELS/028_LEVELTEN", 18, 15, 22, 9, 1, false },
    { CaptionFont_Small, '1', "SINGLEPLAYER/LEVELS/001_LEVELONE", 5, 10, 22, 5, 21, false },
    { CaptionFont_Small, '2', "SINGLEPLAYER/LEVELS/004_LEVELTWO", 5, 14, 22, 5, 5, true },
    { CaptionFont_Small, '3', "SINGLEPLAYER/LEVELS/007_LEVELTHREE", 5, 14, 22, 5, 5, true },
    { CaptionFont_Small, '4', "SINGLEPLAYER/LEVELS/010_LEVELFOUR", 5, 15, 22, 5, 5, true },
    { CaptionFont_Small, '5', "SINGLEPLAYER/LEVELS/013_LEVELFIVE", 5, 14, 22, 5, 5, true },
    { CaptionFont_Small, '6', "SINGLEPLAYER/LEVELS/016_LEVELSIX", 5, 14, 22, 5, 5, true },
    { CaptionFont_Small, '7', "SINGLEPLAYER/LEVELS/019_LEVELSEVEN", 5, 15, 22, 5, 1, false },
    { CaptionFont_Small, '8', "SINGLEPLAYER/LEVELS/022_LEVELEIGHT", 5, 14, 22, 5, 5, true },
    { CaptionFont_Small, '9', "SINGLEPLAYER/LEVELS/025_LEVELNINE", 5, 14, 22, 5, 5, true },
    { CaptionFont_Small, 'A', "SINGLEPLAYER/LEVELS/001_LEVELONE", 50, 18, 22, -2, 5, false },
    { CaptionFont_Small, 'B', "SINGLEPLAYER/LEVELS/004_LEVELTWO", 30, 16, 22, 5, 5, true },
    { CaptionFont_Small, 'C', "SINGLEPLAYER/LEVELS/001_LEVELONE", 115, 18, 22, -1, 2, false },
    { CaptionFont_Small, 'D', "SINGLEPLAYER/LEVELS/019_LEVELSEVEN", 30, 17, 22, 9, 11, false },
    { CaptionFont_Small, 'E', "REPLAYMOVIES/010_MOVIEFOUR", 150, 17, 21, 5, 5, false },
    { CaptionFont_Small, 'F', "SINGLEPLAYER/LEVELS/028_LEVELTEN", 87, 16, 22, 9, 1, false },
    { CaptionFont_Small, 'G', "SINGLEPLAYER/LEVELS/037_LEVELTHIRTEEN", 69, 19, 22, 5, 5, true },
    { CaptionFont_Small, 'H', "REPLAYMOVIES/010_MOVIEFOUR", 131, 18, 21, 7, 5, false },
    { CaptionFont_Small, 'I', "SINGLEPLAYER/LEVELS/028_LEVELTEN", 77, 8, 22, 8, 11, false },
    { CaptionFont_Small, 'K', "SINGLEPLAYER/LEVELS/019_LEVELSEVEN", 87, 19, 22, 8, 1, false },
    { CaptionFont_Small, 'L', "SINGLEPLAYER/LEVELS/001_LEVELONE", 35, 15, 22, 8, 2, false },
    { CaptionFont_Small, 'M', "REPLAYMOVIES/001_MOVIEONE", 44, 21, 21, 5, 5, true },
    { CaptionFont_Small, 'N', "REPLAYMOVIES/004_MOVIETWO", 14, 17, 21, -1, 11, false },
    { CaptionFont_Small, 'O', "SINGLEPLAYER/LEVELS/001_LEVELONE", 95, 19, 22, -1, 11, false },
    { CaptionFont_Small, 'P', "SINGLEPLAYER/LEVELS/025_LEVELNINE", 29, 15, 22, 5, 5, true },
    { CaptionFont_Small, 'R', "SINGLEPLAYER/LEVELS/001_LEVELONE", 77, 19, 22, 7, -8, false },
    { CaptionFont_Small, 'S', "SINGLEPLAYER/LEVELS/019_LEVELSEVEN", 107, 15, 22, 9, 5, false },
    { CaptionFont_Small, 'T', "REPLAYMOVIES/004_MOVIETWO", 32, 18, 21, -2, -7, false },
    { CaptionFont_Small, 'U', "REPLAYMOVIES/004_MOVIETWO", 107, 17, 21, -1, 11, false },
    { CaptionFont_Small, 'V', "SINGLEPLAYER/LEVELS/025_LEVELNINE", 189, 18, 22, 5, 5, true },
    { CaptionFont_Small, 'W', "REPLAYMOVIES/010_MOVIEFOUR", 176, 24, 21, 5, -8, false },
    { CaptionFont_Small, 'Y', "SINGLEPLAYER/LEVELS/022_LEVELEIGHT", 91, 18, 22, 5, 5, true },
};

#endif
