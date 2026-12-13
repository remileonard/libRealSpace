//
//  R4DebugStrike.h
//  libRealSpace
//
//  The debug flight of Strike Commander and Tactical Operations in r4_debugger: the flight of R4Strike, with the debug windows of R4DebugFlight, the same for
//  every game.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "../../r4game/R4Strike.h"
#include "R4DebugFlight.h"
#include "R4DebugView.h"

class R4DebugStrike : public R4Strike, public R4DebugView {
public:
    R4DebugStrike();
    ~R4DebugStrike() override;
    void setMission(char const *missionName) override;
    void runFrame() override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    R4DebugFlight debug_;
};
