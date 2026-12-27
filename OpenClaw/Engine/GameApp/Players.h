#ifndef PLAYERS_H_
#define PLAYERS_H_

#include <string>
#include <vector>

#include "../SharedDefines.h"

class GameSaveMgr;

// Chi gioca: ogni giocatore ha le sue partite salvate e i suoi record
namespace Players
{
    // Il primo giocatore c'e' sempre e non si puo' togliere
    extern const char* const DEFAULT_NAME;

    // Un giocatore dell'elenco
    struct Info
    {
        std::string name;
        std::string location;
        std::string email;
        std::string savesFile;
    };

    // Legge l'elenco e le partite di chi ha giocato per ultimo
    bool Initialize();

    const std::vector<Info>& GetAll();
    const Info& GetCurrent();
    int GetCurrentIndex();

    // Da qui in poi gioca lui
    void Select(int index);
    // Aggiunge un giocatore e lo sceglie. Falso se il nome e' vuoto o c'e' gia'
    bool Add(const std::string& name, const std::string& location, const std::string& email);
    // Toglie il giocatore con le sue partite salvate
    void Remove(int index);

    // Scrive le partite salvate di chi sta giocando
    void SaveProgress();
}

#endif
