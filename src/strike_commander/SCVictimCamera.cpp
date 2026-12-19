#include "precomp.h"
#include "SCVictimCamera.h"

float SCVictimCamera::fov() const {
    return SCOrbitCamera::verticalFov(this->def->fov);
}

const char *SCVictimCamera::debugLabel() const {
    return "[VICTIM]";
}

bool SCVictimCamera::debugEnabled() const {
    return false;
}

bool SCVictimCamera::isFinished() const {
    return this->time_left <= 0.0f;
}

void SCVictimCamera::activate(SCMissionActors *subject, SCMissionActors *target) {
    (void)subject;
    (void)target;
}

void SCVictimCamera::start(SCMissionActors *victim, SCMissionActors *player, Vector3D direction) {
    const float big_object = 250.0f;
    this->subject = victim;
    this->player = player;
    this->anchor = SCOrbitCamera::actorPosition(victim);
    this->dist = SCOrbitCamera::actorRadius(victim);
    if (this->dist < big_object) {
        this->dist *= 4.0f;
    }
    this->max_distance = this->dist * 2.0f;
    this->time_left = this->def->params[PARAM_DURATION];
    this->closing_speed = (this->max_distance - this->dist) / this->time_left;
    if (direction.Length() < 0.001f) {
        direction = this->anchor - SCOrbitCamera::actorPosition(player);
    }
    direction.Normalize();
    this->look = direction;
    this->cam_pos = this->anchor - this->look * this->max_distance;
    if (victim->plane != nullptr) {
        this->time_left *= 2.0f;
    } else {
        this->dist = this->max_distance;
    }
    printf("CAMERA: victime %s, %.1f s, distance %.1f m\n", victim->actor_name.c_str(), this->time_left, this->dist);
}

void SCVictimCamera::followPlane(float frames) {
    Vector3D local(this->def->params[PARAM_OFFSET_RIGHT], this->def->params[PARAM_OFFSET_FORWARD], this->def->params[PARAM_OFFSET_UP]);
    Vector3D offset = SCOrbitCamera::alongDirection(SCOrbitCamera::actorForward(this->player), local * this->dist);
    offset = SCOrbitCamera::aboveGround(this->area, this->anchor, this->cam_pos, offset, this->def->nearClip * 2.0f);
    this->cam_pos = SCOrbitCamera::chasePoint(this->cam_pos, this->anchor + offset, this->max_distance, 0.25f, frames);
    Vector3D to_victim = this->anchor - this->cam_pos;
    to_victim.Normalize();
    this->look = this->look + to_victim * (0.1f * frames);
    this->look.Normalize();
}

void SCVictimCamera::approachWreck(float dt) {
    Vector3D direction = this->anchor - this->cam_pos;
    direction.Normalize();
    Vector3D offset = direction * -this->dist;
    offset = SCOrbitCamera::aboveGround(this->area, this->anchor, this->cam_pos, offset, this->def->nearClip * 2.0f);
    this->cam_pos = this->anchor + offset;
    this->look = this->anchor - this->cam_pos;
    this->look.Normalize();
    this->dist -= this->closing_speed * dt;
}

void SCVictimCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    this->time_left -= dt;
    if (this->subject->is_active || this->subject->plane == nullptr) {
        this->anchor = SCOrbitCamera::actorPosition(this->subject);
    }
    if (this->subject->plane != nullptr) {
        this->followPlane(SCOrbitCamera::originalFrames(dt));
    } else {
        this->approachWreck(dt);
    }
    out_pos = this->cam_pos;
    out_aim = this->cam_pos + this->look * 10000.0f;
    out_up = Vector3D(0.0f, 1.0f, 0.0f);
}
