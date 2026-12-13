//
//  R4DebugPSStrike.h
//  libRealSpace
//
//  The debug flight of Pacific Strike in r4_debugger: the flight of R4PSStrike, with the debug windows of R4DebugFlight, the same for
//  every game.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "../../r4game/R4PSStrike.h"
#include "R4DebugFlight.h"
#include "R4DebugView.h"

class R4DebugPSStrike : public R4PSStrike, public R4DebugView {
public:
    R4DebugPSStrike();
    ~R4DebugPSStrike() override;
    void setMission(char const *missionName) override;
    void runFrame() override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    R4DebugFlight debug_;
};
