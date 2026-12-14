#include "../strike_commander/precomp.h"
#include "EnhancedFlightOptions.h"
#include <cstdio>

namespace enhanced {

bool EnhancedFlightOptions::exitButtonEnabled() {
    return Config::getInstance().getInt("Input", "exit_button", 0) != 0;
}

void EnhancedFlightOptions::quit() {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_QUIT;
    SDL_PushEvent(&event);
}

void EnhancedFlightOptions::onExitVertical() {
    if (!exitButtonEnabled()) {
        return;
    }
    printf("[enhanced] EXIT button: quit\n");
    quit();
}

} // namespace enhanced
