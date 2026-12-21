#include "precomp.h"
#include "SCRotaCamera.h"

bool SCRotaCamera::s_debug = false;

void SCRotaCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    // TODO(entrée joueur) : tourner `this->orbit` selon la souris/joystick
    // (Matrix_BuildAxisZ/X sur dx/dy, bornées par les limites d'angle du
    // fichier) et faire varier `this->dist` selon le zoom, avant l'appel
    // ci-dessous — cf. le commentaire de classe. Rien de plus à changer
    // dans SCOrbitCamera::tick() une fois l'entrée branchée.
    SCOrbitCamera::tick(dt, out_pos, out_aim, out_up);
}

const char *SCRotaCamera::debugLabel() const {
    return "[ROTA]";
}

bool SCRotaCamera::debugEnabled() const {
    return SCRotaCamera::s_debug;
}

float SCExternalCamera::fov() const {
    return SCOrbitCamera::verticalFov(this->def->fov);
}

void SCExternalCamera::activate(SCMissionActors *subject, SCMissionActors *target) {
    (void)target;
    this->heading = 0.0f;
    this->pitch = 0.0f;
    this->follow(subject);
}

void SCExternalCamera::follow(SCMissionActors *actor) {
    const float big_object = 250.0f;
    this->subject = actor;
    float radius = SCOrbitCamera::actorRadius(actor);
    if (radius < big_object) {
        this->min_distance = radius * 1.5f;
        this->dist = this->min_distance * 4.0f;
    } else {
        this->min_distance = radius;
        this->dist = radius * 2.0f;
    }
    this->max_distance = this->dist * 2.0f;
    this->cam_pos = SCOrbitCamera::actorPosition(actor) - this->lookDirection() * this->dist;
    printf("CAMERA: vue externe de %s, rayon %.1f m, distance %.1f m\n", actor->actor_name.c_str(), radius, this->dist);
}

Vector3D SCExternalCamera::lookDirection() const {
    float h = degreeToRad(this->heading);
    float p = degreeToRad(this->pitch);
    return Vector3D(sinf(h) * cosf(p), sinf(p), -cosf(h) * cosf(p));
}

void SCExternalCamera::stayAboveGround() {
    const float min_pitch = 20.0f;
    const float min_sine = sinf(degreeToRad(min_pitch));
    float sine = sinf(degreeToRad(-this->pitch));
    float floor = this->area->getY(this->cam_pos.x, this->cam_pos.z) + this->def->nearClip * 4.0f - SCOrbitCamera::actorPosition(this->subject).y;
    if (floor <= this->dist * sine) {
        return;
    }
    if (this->dist <= floor) {
        this->pitch = -min_pitch;
        this->dist = floor / min_sine;
        return;
    }
    if (sine > min_sine) {
        this->dist = floor / sine;
        return;
    }
    this->pitch = -radToDegree(asinf(floor / this->dist));
}

void SCExternalCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    (void)dt;
    this->stayAboveGround();
    Vector3D look = this->lookDirection();
    this->cam_pos = SCOrbitCamera::actorPosition(this->subject) - look * this->dist;

    out_pos = this->cam_pos;
    out_aim = this->cam_pos + look * 10000.0f;
    out_up = Vector3D(0.0f, 1.0f, 0.0f);
}

void SCExternalCamera::changeDistance(float meters) {
    this->dist = (std::clamp)(this->dist + meters, this->min_distance, this->max_distance);
}

void SCExternalCamera::turn(float heading, float pitch) {
    const float max_pitch = 89.0f;
    this->heading = fmodf(this->heading + heading, 360.0f);
    this->pitch = (std::clamp)(this->pitch + pitch, -max_pitch, max_pitch);
}
