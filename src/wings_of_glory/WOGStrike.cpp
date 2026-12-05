//
//  WOGStrike.cpp
//  libRealSpace

#include "WOGStrike.h"

WOGStrike::WOGStrike() {
}

WOGStrike::~WOGStrike() {
}

SCMission *WOGStrike::createMission(char const *missionName) {
    return new WOGMission(missionName, &object_cache);
}
