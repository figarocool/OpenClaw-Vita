#include "KeyBindings.h"
#include "../Language/Language.h"
#include "../GameApp/BaseGameApp.h"

#include <map>

// Un comando: nome nel file, tasti di partenza e scritta nel menu
struct KeyBindingActionInfo
{
    const char* configName;
    SDL_Scancode classicKey;
    SDL_Scancode alternateKey;
    // Le scritte polacche sono senza accenti, che mancano nel carattere della console
    const char* captionEn;
    const char* captionPl;
};

// Stesso ordine di KeyBindingAction
static const KeyBindingActionInfo s_ActionInfo[KeyBindingAction_Count] =
{
    { "MoveLeft",   SDL_SCANCODE_LEFT,   SDL_SCANCODE_A,      "Move left",     "W lewo" },
    { "MoveRight",  SDL_SCANCODE_RIGHT,  SDL_SCANCODE_D,      "Move right",    "W prawo" },
    { "Up",         SDL_SCANCODE_UP,     SDL_SCANCODE_W,      "Look up/Climb", "W gore/Wspinaczka" },
    { "Down",       SDL_SCANCODE_DOWN,   SDL_SCANCODE_S,      "Duck/Climb",    "Kucanie/Schodzenie" },
    { "Jump",       SDL_SCANCODE_SPACE,  SDL_SCANCODE_SPACE,  "Jump",          "Skok" },
    { "Attack",     SDL_SCANCODE_LCTRL,  SDL_SCANCODE_J,      "Attack",        "Atak" },
    { "Fire",       SDL_SCANCODE_LALT,   SDL_SCANCODE_K,      "Fire weapon",   "Strzal" },
    { "ChangeAmmo", SDL_SCANCODE_LSHIFT, SDL_SCANCODE_E,      "Switch weapon", "Zmiana broni" },
    { "Lift",       SDL_SCANCODE_Z,      SDL_SCANCODE_Q,      "Lift/Throw",    "Podnies/Rzuc" },
    { "Pistol",     SDL_SCANCODE_1,      SDL_SCANCODE_1,      "Pistol attack", "Pistolet" },
    { "Magic",      SDL_SCANCODE_2,      SDL_SCANCODE_2,      "Magic attack",  "Magia" },
    { "Dynamite",   SDL_SCANCODE_3,      SDL_SCANCODE_3,      "Dynamite attack", "Dynamit" },
};

void KeyBindings::SetDefaults(bool useAlternateControls)
{
    for (int action = 0; action < KeyBindingAction_Count; action++)
    {
        m_Keys[action] = useAlternateControls ? s_ActionInfo[action].alternateKey : s_ActionInfo[action].classicKey;
    }

    for (KeyBindingAction& action : m_PadActions)
    {
        action = KeyBindingAction_None;
    }
#ifdef VITA
    // Sulla Vita la SDL chiama A la croce, B il cerchio, X il quadrato e Y il triangolo
    m_PadActions[SDL_CONTROLLER_BUTTON_A] = KeyBindingAction_Jump;
    m_PadActions[SDL_CONTROLLER_BUTTON_B] = KeyBindingAction_Attack;
    m_PadActions[SDL_CONTROLLER_BUTTON_X] = KeyBindingAction_Fire;
    m_PadActions[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = KeyBindingAction_Attack;
#else
    m_PadActions[SDL_CONTROLLER_BUTTON_A] = KeyBindingAction_Attack;
    m_PadActions[SDL_CONTROLLER_BUTTON_B] = KeyBindingAction_Jump;
    m_PadActions[SDL_CONTROLLER_BUTTON_X] = KeyBindingAction_Pistol;
    m_PadActions[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = KeyBindingAction_Fire;
#endif
    m_PadActions[SDL_CONTROLLER_BUTTON_Y] = KeyBindingAction_Lift;
    m_PadActions[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = KeyBindingAction_ChangeAmmo;
}

KeyBindingAction KeyBindings::GetPadAction(int button) const
{
    return button >= 0 && button < PAD_BUTTONS_COUNT ? m_PadActions[button] : KeyBindingAction_None;
}

// Assegna un bottone del joypad. Se era gia' usato i due comandi si scambiano
void KeyBindings::SetPadButton(KeyBindingAction action, int button)
{
    if (!IsPadBindable(action, button) || m_PadActions[button] == action)
    {
        return;
    }

    const KeyBindingAction previousOwner = m_PadActions[button];
    for (KeyBindingAction& owner : m_PadActions)
    {
        if (owner == action)
        {
            owner = previousOwner;
        }
    }
    m_PadActions[button] = action;
}

// Le direzioni restano sulla croce, il resto si puo' cambiare
bool KeyBindings::IsPadBindable(KeyBindingAction action, int button)
{
    if (action <= KeyBindingAction_Down || action >= KeyBindingAction_Count)
    {
        return false;
    }

    switch (button)
    {
        case SDL_CONTROLLER_BUTTON_A:
        case SDL_CONTROLLER_BUTTON_B:
        case SDL_CONTROLLER_BUTTON_X:
        case SDL_CONTROLLER_BUTTON_Y:
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
        case SDL_CONTROLLER_BUTTON_LEFTSTICK:
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
            return true;
        default:
            return false;
    }
}

// Nome del bottone da mostrare
static const char* GetPadButtonName(int button)
{
    switch (button)
    {
#ifdef VITA
        case SDL_CONTROLLER_BUTTON_A:             return "Cross";
        case SDL_CONTROLLER_BUTTON_B:             return "Circle";
        case SDL_CONTROLLER_BUTTON_X:             return "Square";
        case SDL_CONTROLLER_BUTTON_Y:             return "Triangle";
#else
        case SDL_CONTROLLER_BUTTON_A:             return "Pad A";
        case SDL_CONTROLLER_BUTTON_B:             return "Pad B";
        case SDL_CONTROLLER_BUTTON_X:             return "Pad X";
        case SDL_CONTROLLER_BUTTON_Y:             return "Pad Y";
#endif
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return "L";
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "R";
        case SDL_CONTROLLER_BUTTON_LEFTSTICK:     return "L3";
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK:    return "R3";
        default:                                  return "?";
    }
}

// I bottoni di un comando, scritti per il menu
std::string KeyBindings::GetPadCaption(KeyBindingAction action) const
{
    if (action <= KeyBindingAction_Down)
    {
        return "D-pad";
    }

    std::string caption;
    for (int button = 0; button < PAD_BUTTONS_COUNT; button++)
    {
        if (m_PadActions[button] == action)
        {
            caption += (caption.empty() ? "" : ", ") + std::string(GetPadButtonName(button));
        }
    }
    return caption.empty() ? "-" : caption;
}

// Assegna un tasto. Se era gia' usato i due comandi si scambiano
void KeyBindings::SetKey(KeyBindingAction action, SDL_Scancode key)
{
    if (action >= KeyBindingAction_Count)
    {
        return;
    }

    KeyBindingAction previousOwner = GetAction(key);
    if (previousOwner != KeyBindingAction_None && previousOwner != action)
    {
        m_Keys[previousOwner] = m_Keys[action];
    }

    m_Keys[action] = key;
}

// Il comando legato a un tasto
KeyBindingAction KeyBindings::GetAction(SDL_Scancode key) const
{
    if (key == SDL_SCANCODE_UNKNOWN)
    {
        return KeyBindingAction_None;
    }

    for (int action = 0; action < KeyBindingAction_Count; action++)
    {
        if (m_Keys[action] == key)
        {
            return (KeyBindingAction)action;
        }
    }

    return KeyBindingAction_None;
}

const char* KeyBindings::GetActionConfigName(KeyBindingAction action)
{
    return action < KeyBindingAction_Count ? s_ActionInfo[action].configName : "";
}

// Dal nome in config.xml al comando
KeyBindingAction KeyBindings::ConfigNameToAction(const std::string& name)
{
    for (int action = 0; action < KeyBindingAction_Count; action++)
    {
        if (name == s_ActionInfo[action].configName)
        {
            return (KeyBindingAction)action;
        }
    }

    return KeyBindingAction_None;
}

static const std::map<SDL_Scancode, const char*> s_KeyConfigNames =
{
    { SDL_SCANCODE_LALT, "Left Alt" },
    { SDL_SCANCODE_RALT, "Right Alt" },
    { SDL_SCANCODE_LGUI, "Left GUI" },
    { SDL_SCANCODE_RGUI, "Right GUI" },
};

// Dal tasto al nome da scrivere in config.xml
std::string KeyBindings::KeyToConfigName(SDL_Scancode key)
{
    auto findIt = s_KeyConfigNames.find(key);
    if (findIt != s_KeyConfigNames.end())
    {
        return findIt->second;
    }

    return SDL_GetScancodeName(key);
}

// Dal nome in config.xml al tasto
SDL_Scancode KeyBindings::ConfigNameToKey(const std::string& name)
{
    for (const auto& keyName : s_KeyConfigNames)
    {
        if (SDL_strcasecmp(name.c_str(), keyName.second) == 0)
        {
            return keyName.first;
        }
    }

    return SDL_GetScancodeFromName(name.c_str());
}

static bool IsPolish()
{
    return g_pApp != NULL && g_pApp->GetGameDataLanguage() == "pl";
}

// Nome del comando nella lingua scelta
std::string KeyBindings::GetActionCaption(KeyBindingAction action)
{
    if (action >= KeyBindingAction_Count)
    {
        return "";
    }

    return IsPolish() ? s_ActionInfo[action].captionPl : Tr(s_ActionInfo[action].captionEn);
}

// Il nome del tasto da mostrare nel menu, nella lingua scelta
std::string KeyBindings::GetKeyCaption(SDL_Scancode key)
{
    static const std::map<SDL_Scancode, std::pair<const char*, const char*>> s_KeyCaptions =
    {
        { SDL_SCANCODE_LEFT,   { "Left Arrow",  "Strzalka w lewo" } },
        { SDL_SCANCODE_RIGHT,  { "Right Arrow", "Strzalka w prawo" } },
        { SDL_SCANCODE_UP,     { "Up Arrow",    "Strzalka w gore" } },
        { SDL_SCANCODE_DOWN,   { "Down Arrow",  "Strzalka w dol" } },
        { SDL_SCANCODE_SPACE,  { "Space",       "Spacja" } },
        { SDL_SCANCODE_LCTRL,  { "Left Ctrl",   "Lewy Ctrl" } },
        { SDL_SCANCODE_RCTRL,  { "Right Ctrl",  "Prawy Ctrl" } },
        { SDL_SCANCODE_LALT,   { "Left Alt",    "Lewy Alt" } },
        { SDL_SCANCODE_RALT,   { "Right Alt",   "Prawy Alt" } },
        { SDL_SCANCODE_LSHIFT, { "Left Shift",  "Lewy Shift" } },
        { SDL_SCANCODE_RSHIFT, { "Right Shift", "Prawy Shift" } },
    };

    if (key == SDL_SCANCODE_UNKNOWN)
    {
        return "-";
    }

    auto findIt = s_KeyCaptions.find(key);
    if (findIt != s_KeyCaptions.end())
    {
        return IsPolish() ? findIt->second.second : Tr(findIt->second.first);
    }

    std::string name = SDL_GetScancodeName(key);
    return name.empty() ? "?" : name;
}

bool KeyBindings::IsKeyBindable(SDL_Scancode key)
{
    return key != SDL_SCANCODE_UNKNOWN &&
           key != SDL_SCANCODE_ESCAPE &&    // Menu durante il gioco
           key != SDL_SCANCODE_GRAVE;       // Console
}
