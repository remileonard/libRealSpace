//
//  R4DebugHome.h
//  libRealSpace
//
//  The first activity of r4_debugger, under the others: a screen that tells to choose an activity in the menu File, as
//  DebugEmptyActivity of the legacy debugger.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "R4DebugView.h"

class R4DebugHome : public IActivity, public R4DebugView {
public:
    R4DebugHome();
    ~R4DebugHome() override;
    void init(void) override;
    void runFrame(void) override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;
};
