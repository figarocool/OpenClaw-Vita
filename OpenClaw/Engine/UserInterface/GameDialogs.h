#ifndef GAME_DIALOGS_H_
#define GAME_DIALOGS_H_

#include <functional>
#include <string>

#include "../GameApp/CustomLevels.h"

// Le finestre aperte dalle voci del menu
namespace GameDialogs
{
    // CustomLevel, EditPlayers, LevelRacing, EditMacros
    void Open(const std::string& name);

    // Fa scegliere un livello personalizzato senza avviarlo
    void ChooseCustomLevel(std::function<void(const CustomLevels::Info&)> onChosen);
}

#endif
