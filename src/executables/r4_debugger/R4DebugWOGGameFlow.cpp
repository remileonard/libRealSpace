//
//  R4DebugWOGGameFlow.cpp
//  libRealSpace
//
#include "R4DebugWOGGameFlow.h"

R4DebugWOGGameFlow::R4DebugWOGGameFlow() : debug_(this) {
}

R4DebugWOGGameFlow::~R4DebugWOGGameFlow() {
}

void R4DebugWOGGameFlow::debugMenus(r4::ui::Context &gui) {
    this->debug_.debugMenus(gui);
}

std::string R4DebugWOGGameFlow::debugStatus() {
    return this->debug_.debugStatus();
}

void R4DebugWOGGameFlow::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->debug_.debugPanels(gui, windows, side);
}
