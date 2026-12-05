//
//  R4WOGStrike.cpp
//  libRealSpace
//
#include "R4WOGStrike.h"
#include "R4Renderer.h"

// SCMission(): WOGMission loads the mission, then R4Mission makes its graph
R4WOGMission::R4WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache) : SCMission(), WOGMission(missionName, objCache), R4Mission(missionName, objCache) {
}

SCMission *R4WOGStrike::createMission(char const *missionName) {
    return new R4WOGMission(missionName, &object_cache);
}

// the model of the 3D cockpit of Wings of Glory, about the eye: no shadow
void R4WOGStrike::runFrame() {
    R4Renderer *r = R4Renderer::current();
    WOGCockpit *cockpit = dynamic_cast<WOGCockpit *>(this->cockpit);
    if (r && r->active() && cockpit && cockpit->definition()) {
        r->noShadows(cockpit->definition()->REAL.OBJS);
    }
    R4Strike::runFrame();
}
