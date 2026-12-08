//
//  R4DebugGameFlow.cpp
//  libRealSpace
//
#include "R4DebugGameFlow.h"

R4DebugGameFlow::R4DebugGameFlow() : debug_(this) {
}

R4DebugGameFlow::~R4DebugGameFlow() {
}

void R4DebugGameFlow::debugMenus(r4::ui::Context &gui) {
    this->debug_.debugMenus(gui);
}

std::string R4DebugGameFlow::debugStatus() {
    return this->debug_.debugStatus();
}

void R4DebugGameFlow::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->debug_.debugPanels(gui, windows, side);
}
