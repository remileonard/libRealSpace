//
//  WOGStrike.cpp
//  libRealSpace

#include "WOGStrike.h"
#include "WOGVirtualCockpit.h"

WOGStrike::WOGStrike() {
}

WOGStrike::~WOGStrike() {
}

SCMission *WOGStrike::createMission(char const *missionName) {
    return new WOGMission(missionName, &object_cache);
}

SCCockpit *WOGStrike::createCockpit() {
    return new WOGCockpit();
}

// WOGStrike::createCockpit rend toujours un WOGCockpit
SCVirtualCockpit *WOGStrike::createVirtualCockpit(SCCockpit *cockpit) {
    return new WOGVirtualCockpit(static_cast<WOGCockpit *>(cockpit));
}
