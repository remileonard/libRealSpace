//
//  R4DebugGameFlow.h
//  libRealSpace
//
//  The debug game flow of Strike Commander in r4_debugger: the game flow of SCGameFlow, with the debug windows of R4DebugFlow, the same
//  for every game.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "R4DebugFlow.h"
#include "R4DebugView.h"

class R4DebugGameFlow : public SCGameFlow, public R4DebugView {
public:
    R4DebugGameFlow();
    ~R4DebugGameFlow() override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    R4DebugFlow debug_;
};
