#ifndef CUSTOM_LEVELS_H_
#define CUSTOM_LEVELS_H_

#include <string>
#include <vector>
#include <libwap.h>

#include "../SharedDefines.h"

// Livelli personalizzati: i file .WWD messi nella cartella CUSTOM accanto ai dati del gioco
namespace CustomLevels
{
    // Quello che si sa di un livello personalizzato
    struct Info
    {
        std::string name;       // nome del file senza .WWD
        std::string path;
        std::string title;
        std::string author;
        std::string created;
        int baseLevel = 0;      // livello di cui usa immagini e suoni, 0 se il file non e' valido
        uint32 checksum = 0;    // per sapere se due giocatori hanno lo stesso livello
    };

    // In ordine alfabetico
    std::vector<Info> GetAll();
    bool Find(const std::string& name, Info& info);

    // Chi lo riceve lo distrugge con WAP_WwdDestroy. NULL se il file manca o non e' valido
    WapWwd* Load(const std::string& path);

    void Start(const Info& info);
}

#endif
