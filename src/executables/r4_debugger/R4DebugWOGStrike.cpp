//
//  R4DebugWOGStrike.cpp
//  libRealSpace
//
#include "R4DebugWOGStrike.h"

R4DebugWOGStrike::R4DebugWOGStrike() : debug_(this) {
}

R4DebugWOGStrike::~R4DebugWOGStrike() {
}

void R4DebugWOGStrike::setMission(char const *missionName) {
    const bool reload = this->debug_.prepareMission(missionName);
    R4WOGStrike::setMission(missionName);
    this->debug_.missionStarted(reload);
}

void R4DebugWOGStrike::runFrame() {
    this->debug_.beforeFrame();
    R4WOGStrike::runFrame();
    this->debug_.afterFrame();
}

void R4DebugWOGStrike::debugMenus(r4::ui::Context &gui) {
    this->debug_.debugMenus(gui);
}

std::string R4DebugWOGStrike::debugStatus() {
    return this->debug_.debugStatus();
}

void R4DebugWOGStrike::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->debug_.debugPanels(gui, windows, side);
}
