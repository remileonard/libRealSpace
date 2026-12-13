//
//  R4DebugWOGStrike.h
//  libRealSpace
//
//  The debug flight of Wings of Glory in r4_debugger: the flight of R4WOGStrike, with the debug windows of R4DebugFlight, the same for
//  every game.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "../../r4game/R4WOGStrike.h"
#include "R4DebugFlight.h"
#include "R4DebugView.h"

class R4DebugWOGStrike : public R4WOGStrike, public R4DebugView {
public:
    R4DebugWOGStrike();
    ~R4DebugWOGStrike() override;
    void setMission(char const *missionName) override;
    void runFrame() override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    R4DebugFlight debug_;
};
