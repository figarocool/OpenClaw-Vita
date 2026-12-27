#ifndef CAPTIONS_H_
#define CAPTIONS_H_

#include "../SharedDefines.h"
#include "CaptionLetters.h"

class Image;

// Come si vede una voce: normale, scelta o spenta
enum CaptionStyle
{
    CaptionStyle_Normal,
    CaptionStyle_Active,    // con l'alone attorno
    CaptionStyle_Disabled
};

// Tutto quello che serve per comporre una scritta
struct CaptionRequest
{
    CaptionFont font = CaptionFont_Normal;
    CaptionStyle style = CaptionStyle_Normal;
    std::string text;           // in UTF-8; "_" prima della lettera sottolineata, "|" per andare a capo
    std::vector<std::string> groupTexts;    // l'immagine e' larga almeno quanto queste scritte
    std::string keepImage;      // immagine di cui tenere la parte destra (le barre del volume)
    int keepX = 0;
    bool bCanGrow = false;      // se la scritta e' lunga la parte tenuta si sposta a destra
};

// Scrive con le lettere dorate del menu
namespace Captions
{
    shared_ptr<Image> Create(const CaptionRequest& request);
    // Una pagina intera: sfondo, titolo e righe con il comando a sinistra e la spiegazione a destra
    shared_ptr<Image> CreateHelp(const std::string& background, const std::string& title,
        const std::vector<std::pair<std::string, std::string>>& rows);
}

#endif
