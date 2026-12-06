//
//  WOGStrike.cpp
//  libRealSpace

#include "WOGStrike.h"
#include "WOGVirtualCockpit.h"
#include "WOGFlightOptions.h"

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

// panneau d'options du vol de Wings of Glory (OPTMENU.PAK) et son écran de sortie (RESTART.SHP)
SCFlightOptions *WOGStrike::createFlightOptions() {
    return new WOGFlightOptions();
}
