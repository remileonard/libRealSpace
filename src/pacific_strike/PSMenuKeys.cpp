//
//  PSMenuKeys.cpp
//  libRealSpace
//

#include "PSMenuKeys.h"
#include <unordered_set>

InputAction psMenuKeyAction(SDL_Scancode key) {
    static std::unordered_set<int> bound;
    InputAction action = CreateAction(InputAction::CUSTOM_ACTION_START, static_cast<int>(key));
    if (bound.find(static_cast<int>(key)) == bound.end()) {
        Keyboard *keyboard = GameEngine::instance().getKeyboard();
        if (keyboard != nullptr) {
            keyboard->registerAction(action);
            keyboard->bindKeyToAction(action, key);
            bound.insert(static_cast<int>(key));
        }
    }
    return action;
}

bool psMenuKeyPressed(SDL_Scancode key) {
    Keyboard *keyboard = GameEngine::instance().getKeyboard();
    if (keyboard == nullptr) {
        return false;
    }
    return keyboard->isActionJustPressed(psMenuKeyAction(key));
}
