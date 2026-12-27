#ifndef RACE_DIALOGS_H_
#define RACE_DIALOGS_H_

#include <string>

// Le finestre della gara fra piu' giocatori
namespace RaceDialogs
{
    // LevelRacing, EditMacros. Falso se il nome non e' uno di questi
    bool Open(const std::string& name);

    // Dal menu: apre i risultati quando la gara e' finita e gli avvisi quando qualcosa va storto
    void Update();

    // true se c'e' qualcosa da mostrare subito, senza aspettare il titolo del menu
    bool IsWaitingToShow();
}

#endif
