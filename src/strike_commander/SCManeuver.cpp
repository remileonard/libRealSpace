//
//  SCManeuver.cpp
//  libRealSpace
//
#include "precomp.h"
#include "SCAIBrain.h"
#include "SCManeuver.h"

SCManeuver::SCManeuver(SCAIBrain *brain, int id) {
    this->brain = brain;
    this->id = id;
}

int SCManeuver::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    return 0;
}

void SCManeuver::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
}

bool SCManeuver::update() {
    this->brain->beginManeuverTick();
    this->end_reason = "manoeuvre sans tick";
    return this->brain->finishManeuverTick(false);
}

std::string SCManeuver::describe() {
    return "";
}
