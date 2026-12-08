//
//  R4DebugPSStrike.cpp
//  libRealSpace
//
#include "R4DebugPSStrike.h"

R4DebugPSStrike::R4DebugPSStrike() : debug_(this) {
}

R4DebugPSStrike::~R4DebugPSStrike() {
}

void R4DebugPSStrike::setMission(char const *missionName) {
    const bool reload = this->debug_.prepareMission(missionName);
    R4PSStrike::setMission(missionName);
    this->debug_.missionStarted(reload);
}

void R4DebugPSStrike::runFrame() {
    this->debug_.beforeFrame();
    R4PSStrike::runFrame();
    this->debug_.afterFrame();
}

void R4DebugPSStrike::debugMenus(r4::ui::Context &gui) {
    this->debug_.debugMenus(gui);
}

std::string R4DebugPSStrike::debugStatus() {
    return this->debug_.debugStatus();
}

void R4DebugPSStrike::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->debug_.debugPanels(gui, windows, side);
}
