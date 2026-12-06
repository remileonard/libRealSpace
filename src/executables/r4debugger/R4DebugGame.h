//
//  R4DebugGame.h
//  libRealSpace
//
//  The engine of r4debugger, as DebugGame for the legacy debugger: it starts on R4DebugHome, and the menu File asks it for an
//  activity. The activity is started at the start of the next frame, out of the drawing of the menu: the activities over
//  R4DebugHome are closed, the map of the renderer is reset, then the new one is put on the stack.
//
#pragma once

#include "../../strike_commander/precomp.h"

class R4DebugGame : public GameEngine {
public:
    enum class Launch {
        NONE,
        MISSION_SC,
        OBJECT_VIEWER,
        SOUND_PLAYER,
        HOME
    };

    R4DebugGame();
    ~R4DebugGame();
    void run(void) override;
    // the activity started at the next frame
    void request(Launch launch);
    // R4DebugGame when the engine of the program is one, else null
    static R4DebugGame *current();

private:
    void launchPending();
    void closeActivities();

    Launch pending_{ Launch::NONE };
};
