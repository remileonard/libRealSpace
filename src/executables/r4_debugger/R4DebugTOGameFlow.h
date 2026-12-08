//
//  R4DebugTOGameFlow.h
//  libRealSpace
//
//  The debug game flow of Tactical Operations in r4_debugger: the game flow of TOGameFlow, with the debug windows of R4DebugFlow, the same
//  for every game.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "../../tactical_operation/TOGameflow.h"
#include "R4DebugFlow.h"
#include "R4DebugView.h"

class R4DebugTOGameFlow : public TOGameFlow, public R4DebugView {
public:
    R4DebugTOGameFlow();
    ~R4DebugTOGameFlow() override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    R4DebugFlow debug_;
};
