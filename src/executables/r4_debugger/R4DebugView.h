//
//  R4DebugView.h
//  libRealSpace
//
//  An activity of r4_debugger that has its own debug interface: R4DebugScreen calls it each frame with the GUI of R4nkine.
//
#pragma once

#include "r4/ui/ui.h"

#include <string>

class R4DebugView {
public:
    virtual ~R4DebugView() = default;
    // the menus of the activity, in the bar of menus
    virtual void debugMenus(r4::ui::Context &gui) = 0;
    // a line of state at the right of the bar
    virtual std::string debugStatus() = 0;
    // windows: the area of the windows opened by the menus; side: the panel at the right
    virtual void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) = 0;
};
