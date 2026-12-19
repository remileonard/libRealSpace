#include "precomp.h"
#include "SCProceduralCamera.h"

const std::string &SCProceduralCamera::name() const {
    static const std::string empty;
    return empty;
}

const std::string &SCProceduralCamera::subjectName() const {
    static const std::string empty;
    return empty;
}

float SCProceduralCamera::fov() const {
    return 45.0f;
}

void SCProceduralCamera::changeDistance(float meters) {
    (void)meters;
}

void SCProceduralCamera::turn(float heading, float pitch) {
    (void)heading;
    (void)pitch;
}

void SCProceduralCamera::follow(SCMissionActors *actor) {
    (void)actor;
}

bool SCProceduralCamera::isFinished() const {
    return false;
}

bool SCProceduralCamera::isSlowMotion() const {
    return false;
}
