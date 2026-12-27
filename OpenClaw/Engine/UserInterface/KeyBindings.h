#ifndef __KEYBINDINGS_H__
#define __KEYBINDINGS_H__

#include <SDL2/SDL.h>
#include <string>

// Azioni a cui si puo' assegnare un tasto
enum KeyBindingAction
{
    KeyBindingAction_MoveLeft,
    KeyBindingAction_MoveRight,
    KeyBindingAction_Up,
    KeyBindingAction_Down,
    KeyBindingAction_Jump,
    KeyBindingAction_Attack,
    KeyBindingAction_Fire,
    KeyBindingAction_ChangeAmmo,
    KeyBindingAction_Lift,
    // Scelgono l'arma e la usano subito
    KeyBindingAction_Pistol,
    KeyBindingAction_Magic,
    KeyBindingAction_Dynamite,

    KeyBindingAction_Count,
    KeyBindingAction_None = KeyBindingAction_Count
};

// Quale tasto fa cosa. Si cambia da Opzioni, Comandi
class KeyBindings
{
public:
    KeyBindings() { SetDefaults(false); }

    // Di solito frecce, Ctrl, Alt, Spazio e Maiusc; quelli alternativi sono WASD e mouse
    void SetDefaults(bool useAlternateControls);

    SDL_Scancode GetKey(KeyBindingAction action) const { return m_Keys[action]; }

    // Assegna il tasto all'azione. Se era gia' di un'altra azione, questa prende il tasto
    // vecchio: cosi' nessuna resta senza.
    void SetKey(KeyBindingAction action, SDL_Scancode key);

    // KeyBindingAction_None se il tasto non e' assegnato
    KeyBindingAction GetAction(SDL_Scancode key) const;

    // Joypad: ogni pulsante (numerazione della SDL) ha una sola azione, un'azione puo' averne piu' d'uno
    KeyBindingAction GetPadAction(int button) const;
    // Il pulsante passa a questa azione; chi lo aveva prende quello che l'azione lascia
    void SetPadButton(KeyBindingAction action, int button);
    // I comandi per muoversi stanno sempre sulla croce e sulla levetta
    static bool IsPadBindable(KeyBindingAction action, int button);
    std::string GetPadCaption(KeyBindingAction action) const;
    static const int PAD_BUTTONS_COUNT = 15;

    // Nome dell'azione in config.xml, per esempio "MoveLeft"
    static const char* GetActionConfigName(KeyBindingAction action);
    static KeyBindingAction ConfigNameToAction(const std::string& name);

    // Nome del tasto in config.xml. Quelli di SDL cambiano da un sistema all'altro (per esempio
    // "Left Alt" su macOS e' "Left Option") e non sempre si rileggono: questi sono fissi.
    static std::string KeyToConfigName(SDL_Scancode key);
    static SDL_Scancode ConfigNameToKey(const std::string& name);

    // Scritta nel menu dei comandi, nella lingua dei dati del gioco
    static std::string GetActionCaption(KeyBindingAction action);
    static std::string GetKeyCaption(SDL_Scancode key);

    // Tasti riservati, che non si possono assegnare (menu, console)
    static bool IsKeyBindable(SDL_Scancode key);

private:
    SDL_Scancode m_Keys[KeyBindingAction_Count];
    KeyBindingAction m_PadActions[PAD_BUTTONS_COUNT];
};

#endif
