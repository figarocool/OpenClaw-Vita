#ifndef __CHEAT_CODES_H__
#define __CHEAT_CODES_H__

#include "../SharedDefines.h"

// I codici del gioco originale, da scrivere durante la partita (per esempio MPKFA)
class CheatCodes
{
public:
    CheatCodes();

    // Un tasto premuto durante il gioco
    void OnKey(SDL_Keycode key);

    // Ogni fotogramma: MPKFA tiene piene vita e armi
    void Update();

private:
    void Execute(const std::string& code);
    void GivePowerup(PowerupType type, int milliseconds, const char* pMessage);
    void Toggle(bool& value, const char* pName, bool bMajor);
    void Show(const std::string& text, bool bMajor);

    std::string m_Typed;
    uint32 m_LastKeyTime;
};

#endif
