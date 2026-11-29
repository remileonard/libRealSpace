//
//  R4PSStrike.cpp
//  libRealSpace
//
#include "R4PSStrike.h"
#include "R4Renderer.h"

#include "pacific_strike/PSCockpitDef.h"

// SCMission(): PSMission loads the mission, then R4Mission makes its graph
R4PSMission::R4PSMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache) : SCMission(), PSMission(missionName, objCache), R4Mission(missionName, objCache) {
}

// the height of the game: its origin on the ground (getY, which gives the ground of R4nkine); the hulls of the ships and the
// foundations of the buildings of Pacific Strike go under their origin
void R4PSMission::placeOnGround(MISN_PART *part) {
}

SCMission *R4PSStrike::createMission(char const *missionName) {
    return new R4PSMission(missionName, &object_cache);
}

// the model of the 3D cockpit of Pacific Strike, about the eye: no shadow
void R4PSStrike::runFrame() {
    R4Renderer *r = R4Renderer::current();
    PSCockpit *cockpit = dynamic_cast<PSCockpit *>(this->cockpit);
    if (r && r->active() && cockpit && cockpit->definition()) {
        r->noShadows(cockpit->definition()->REAL.OBJS);
    }
    R4Strike::runFrame();
}
