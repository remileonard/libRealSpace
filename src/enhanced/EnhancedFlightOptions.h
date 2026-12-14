#pragma once
#include "../strike_commander/precomp.h"

namespace enhanced {

// Flight options of neosc_enhanced. The vertical EXIT element of the EXIT GAME screen (RESTART / ABORT / CONTINUE) has no action in
// the original game; with [Input] exit_button = 1 it ends the program.
class EnhancedFlightOptions : public SCFlightOptions {
public:
    // [Input] exit_button = 1: the EXIT element and ALT+X end the program, 0 = as the original game
    static bool exitButtonEnabled();
    // posts SDL_QUIT: the engine leaves its main loop like a click on the close button of the window
    static void quit();

protected:
    void onExitVertical() override;
};

} // namespace enhanced
