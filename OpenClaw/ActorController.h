#ifndef __ACTORCONTROLLER_H__
#define __ACTORCONTROLLER_H__

#include "Engine/Interfaces.h"
#include "Engine/SharedDefines.h"
#include "Engine/UserInterface/KeyBindings.h"

class SceneNode;
// Trasforma tasti, mouse, joypad e tocchi in comandi per Claw
class ActorController : public IKeyboardHandler, public IPointerHandler, public ITouchHandler
{
public:
    ActorController(shared_ptr<SceneNode> controlledObject, float speed = 0.36f);

    void SetControlledObject(shared_ptr<SceneNode> controlledObject) { m_pControlledObject = controlledObject; }
    void OnUpdate(uint32 msDiff);
    void HandleAction(ActionType actionType);

    // Funzioni pubbliche
    bool VOnKeyDown(SDL_Keycode key);
    bool VOnKeyUp(SDL_Keycode key);

    bool VOnPointerMove(SDL_MouseMotionEvent& mouseEvent);
    bool VOnPointerButtonDown(SDL_MouseButtonEvent& mouseEvent);
    bool VOnPointerButtonUp(SDL_MouseButtonEvent& mouseEvent);

    std::vector<std::shared_ptr<AbstractRecognizer>> VRegisterRecognizers() override;
    bool VOnTouch(const Touch_Event &evt) override;

private:
    void ReleaseAllActions();
    bool OnActionDown(KeyBindingAction action);
    bool OnActionUp(KeyBindingAction action);
    // I tasti 1, 2 e 3: scelgono l'arma e la usano
    void FireWith(AmmoType ammoType);
    void SetThrowButtonDown(KeyBindingAction action, bool bDown);

    bool OnTap(int id, const Touch_TapEvent &evt);
    bool OnJoystick(int id, const Touch_JoystickEvent &evt);
    bool OnSwipe(int id, const Touch_SwipeEvent &evt, bool start);
    bool OnPress(int id, const Touch_PressEvent &evt, bool start);

    shared_ptr<SceneNode> m_pControlledObject;
    float m_Speed;

    // Movimento e salto tenuti premuti
    bool m_ActionPressed[KeyBindingAction_Count];

    // Stato di ogni tasto, secondo il suo SDL_Scancode
    const uint8* m_pKeyStates;

    bool m_MouseLeftButtonDown;
    bool m_MouseRightButtonDown;
};

#endif //__ACTORCONTROLLER_H__
