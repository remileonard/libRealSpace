//
//  R4DebugWOGGameFlow.h
//  libRealSpace
//
//  The debug game flow of Wings of Glory in r4_debugger: the game flow of WOGGameFlow, with the debug windows of R4DebugFlow, the same
//  for every game.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "../../wings_of_glory/WOGGameFlow.h"
#include "R4DebugFlow.h"
#include "R4DebugView.h"

class R4DebugWOGGameFlow : public WOGGameFlow, public R4DebugView {
public:
    R4DebugWOGGameFlow();
    ~R4DebugWOGGameFlow() override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    R4DebugFlow debug_;
};
