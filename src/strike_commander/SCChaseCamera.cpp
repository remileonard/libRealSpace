#include "precomp.h"
#include "SCChaseCamera.h"

bool SCChaseCamera::s_debug = false;

const char *SCChaseCamera::debugLabel() const {
    return "[CHASE]";
}

bool SCChaseCamera::debugEnabled() const {
    return SCChaseCamera::s_debug;
}

float SCPursuitCamera::fov() const {
    return SCOrbitCamera::verticalFov(this->def->fov);
}

Vector3D SCPursuitCamera::offsetBehind(float distance) const {
    Vector3D subject_pos = SCOrbitCamera::actorPosition(this->subject);
    Vector3D offset = SCOrbitCamera::actorForward(this->subject) * -distance;
    return SCOrbitCamera::aboveGround(this->area, subject_pos, this->cam_pos, offset, this->def->nearClip * 2.0f);
}

void SCPursuitCamera::activate(SCMissionActors *subject, SCMissionActors *target) {
    (void)target;
    this->subject = subject;
    float radius = SCOrbitCamera::actorRadius(subject);
    this->dist = radius * 2.0f;
    this->look = SCOrbitCamera::actorForward(subject);
    this->cam_pos = SCOrbitCamera::actorPosition(subject);
    this->cam_pos = this->cam_pos + this->offsetBehind(radius * 4.0f);
    printf("CAMERA: poursuite, rayon %.1f m, distance %.1f m, angle vertical %.1f\n", radius, this->dist, this->fov());
}

void SCPursuitCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    const float original_rate = 25.0f;
    float max_lag = SCOrbitCamera::actorRadius(this->subject) * 4.0f;
    Vector3D subject_pos = SCOrbitCamera::actorPosition(this->subject);
    Vector3D wanted = subject_pos + this->offsetBehind(this->dist);
    Vector3D lag = wanted - this->cam_pos;
    if (lag.Length() > max_lag) {
        lag = lag * (max_lag / lag.Length());
    } else {
        lag = lag * powf(0.75f, dt * original_rate);
    }
    this->cam_pos = wanted - lag;

    Vector3D to_subject = subject_pos - this->cam_pos;
    to_subject.Normalize();
    this->look = this->look + to_subject * (0.1f * dt * original_rate);
    this->look.Normalize();

    out_pos = this->cam_pos;
    out_aim = this->cam_pos + this->look * 10000.0f;
    out_up = Vector3D(0.0f, 1.0f, 0.0f);
}

void SCPursuitCamera::changeDistance(float meters) {
    float radius = SCOrbitCamera::actorRadius(this->subject);
    this->dist = (std::clamp)(this->dist + meters, radius, radius * 4.0f);
}
