//
//  R4DebugPSGameFlow.cpp
//  libRealSpace
//
#include "R4DebugPSGameFlow.h"

R4DebugPSGameFlow::R4DebugPSGameFlow() : debug_(this) {
}

R4DebugPSGameFlow::~R4DebugPSGameFlow() {
}

void R4DebugPSGameFlow::debugMenus(r4::ui::Context &gui) {
    this->debug_.debugMenus(gui);
}

std::string R4DebugPSGameFlow::debugStatus() {
    return this->debug_.debugStatus();
}

void R4DebugPSGameFlow::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->debug_.debugPanels(gui, windows, side);
}
