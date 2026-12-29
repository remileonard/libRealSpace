//
//  R4WOGStrike.cpp
//  libRealSpace
//
#include "R4WOGStrike.h"
#include "R4Renderer.h"

#include <cstdio>

// SCMission(): WOGMission loads the mission, then R4Mission makes its graph
R4WOGMission::R4WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache) : SCMission(), WOGMission(missionName, objCache), R4Mission(missionName, objCache) {
}

SCMission *R4WOGStrike::createMission(char const *missionName) {
    R4Renderer *r = R4Renderer::current();
    if (r != nullptr) {
        r->setMapDecor(&this->decor);
    }
    if (r != nullptr && r->active()) {
        r->useArea(nullptr);
        printf("R4WOGStrike: carte du renderer remise a zero avant %s\n", missionName);
    }
    return new R4WOGMission(missionName, &object_cache);
}

// the model of the 3D cockpit of Wings of Glory, about the eye: no shadow
R4WOGStrike::~R4WOGStrike() {
    R4Renderer *r = R4Renderer::current();
    if (r != nullptr && r->mapDecor() == &this->decor) {
        r->setMapDecor(nullptr);
    }
}

// le décor est installé avant que la mission construise sa carte ; installé plus tard, la carte est refaite pour lui
void R4WOGStrike::runFrame() {
    R4Renderer *r = R4Renderer::current();
    if (r != nullptr && r->mapDecor() != &this->decor) {
        std::printf("[R4WOGStrike] decor installe en vol : carte refaite\n");
        r->setMapDecor(&this->decor);
        r->remakeArea();
    }
    WOGCockpit *cockpit = dynamic_cast<WOGCockpit *>(this->cockpit);
    if (r && r->active() && cockpit && cockpit->definition()) {
        r->noShadows(cockpit->definition()->REAL.OBJS);
    }
    R4Strike::runFrame();
}
