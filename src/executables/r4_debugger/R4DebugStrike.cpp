//
//  R4DebugStrike.cpp
//  libRealSpace
//
#include "R4DebugStrike.h"

R4DebugStrike::R4DebugStrike() : debug_(this, true) {
}

R4DebugStrike::~R4DebugStrike() {
}

void R4DebugStrike::setMission(char const *missionName) {
    const bool reload = this->debug_.prepareMission(missionName);
    R4Strike::setMission(missionName);
    this->debug_.missionStarted(reload);
    this->debug_.ensureCountermeasures(this->player_plane);
}

void R4DebugStrike::runFrame() {
    this->debug_.beforeFrame();
    R4Strike::runFrame();
    this->debug_.afterFrame();
}

void R4DebugStrike::debugMenus(r4::ui::Context &gui) {
    this->debug_.debugMenus(gui);
}

std::string R4DebugStrike::debugStatus() {
    return this->debug_.debugStatus();
}

void R4DebugStrike::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->debug_.debugPanels(gui, windows, side);
}
