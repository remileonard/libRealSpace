//
//  R4WOGStrike.cpp
//  libRealSpace
//
#include "R4WOGStrike.h"

// SCMission(): WOGMission loads the mission, then R4Mission makes its graph
R4WOGMission::R4WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache) : SCMission(), WOGMission(missionName, objCache), R4Mission(missionName, objCache) {
}

SCMission *R4WOGStrike::createMission(char const *missionName) {
    return new R4WOGMission(missionName, &object_cache);
}
