#ifndef LANGUAGE_H_
#define LANGUAGE_H_

#include "../SharedDefines.h"

class Image;

// Le lingue del gioco. I dati originali sono in inglese: le altre stanno in LANGUAGES.XML
enum LanguageId
{
    Language_System = 0,    // quella del computer o della console
    Language_English,
    Language_Italian,
    Language_French,
    Language_Spanish,

    Language_Count
};

namespace Language
{
    // Legge le traduzioni. Con i dati di un'edizione gia' tradotta (quella polacca) resta tutto com'e'
    void Load(bool bCanTranslate);
    void Set(int languageId);

    // "en", "it", "fr" oppure "es"
    const std::string& GetCode();
    bool IsEnglish();
    // Si possono comporre scritte dorate con le lettere del gioco
    bool CanTranslate();

    // La frase tradotta, o la stessa se manca la traduzione
    const std::string& Translate(const std::string& text);

    // L'immagine con la scritta tradotta, fatta con le lettere di quelle originali.
    // Vuota se va bene l'immagine originale
    shared_ptr<Image> GetCaption(const std::string& imagePath);
    // La lettera sottolineata nella scritta tradotta, zero se non c'e'
    char GetCaptionHotkey(const std::string& imagePath);
    // Larghezza dell'immagine originale sostituita, zero se la voce e' nuova. -1 se non e' una scritta tradotta
    int GetOriginalWidth(const std::string& imagePath);

    int GetId();
}

inline std::string Tr(const std::string& text) { return Language::Translate(text); }

#endif
