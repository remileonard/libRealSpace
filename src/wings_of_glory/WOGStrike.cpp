//
//  WOGStrike.cpp
//  libRealSpace
//
//  Le vol de Wings of Glory (strike_commander_re/analysis/wings/IMPL_WOG_VOL.md).
//
#include "WOGStrike.h"

WOGStrike::WOGStrike() {
}

WOGStrike::~WOGStrike() {
}

SCMission *WOGStrike::createMission(char const *missionName) {
    return new WOGMission(missionName, &object_cache);
}
