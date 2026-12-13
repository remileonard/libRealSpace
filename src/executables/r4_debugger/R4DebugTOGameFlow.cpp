//
//  R4DebugTOGameFlow.cpp
//  libRealSpace
//
#include "R4DebugTOGameFlow.h"

R4DebugTOGameFlow::R4DebugTOGameFlow() : debug_(this) {
}

R4DebugTOGameFlow::~R4DebugTOGameFlow() {
}

void R4DebugTOGameFlow::debugMenus(r4::ui::Context &gui) {
    this->debug_.debugMenus(gui);
}

std::string R4DebugTOGameFlow::debugStatus() {
    return this->debug_.debugStatus();
}

void R4DebugTOGameFlow::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->debug_.debugPanels(gui, windows, side);
}
