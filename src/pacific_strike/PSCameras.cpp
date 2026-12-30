#include "PSCameras.h"
#include "PSMissionActors.h"
#include "PSTorpedo.h"

static const float BIG_OBJECT_RADIUS = 350.0f;

void PSPursuitCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    float max_lag = SCOrbitCamera::actorRadius(this->subject) * 4.0f;
    Vector3D subject_pos = SCOrbitCamera::actorPosition(this->subject);
    Vector3D wanted = subject_pos + this->offsetBehind(this->dist);
    Vector3D lag = wanted - this->cam_pos;
    if (lag.Length() > max_lag) {
        this->cam_pos = wanted - lag * (max_lag / lag.Length());
    } else {
        this->cam_pos = wanted;
    }
    Vector3D to_subject = subject_pos - this->cam_pos;
    to_subject.Normalize();
    float turn = SCOrbitCamera::catchUp(0.5f, SCOrbitCamera::originalFrames(dt));
    this->look = this->look * (1.0f - turn) + to_subject * turn;
    this->look.Normalize();
    out_pos = this->cam_pos;
    out_aim = this->cam_pos + this->look * 10000.0f;
    out_up = Vector3D(0.0f, 1.0f, 0.0f);
}

void PSExternalCamera::follow(SCMissionActors *actor) {
    const float min_factor = 281.0f / 256.0f;
    this->subject = actor;
    float radius = SCOrbitCamera::actorRadius(actor);
    if (radius < BIG_OBJECT_RADIUS) {
        this->dist = radius * 2.0f;
        this->min_distance = radius * min_factor;
    } else {
        this->dist = radius;
        this->min_distance = radius;
    }
    this->max_distance = this->dist * 2.0f;
    this->cam_pos = SCOrbitCamera::actorPosition(actor) - this->lookDirection() * this->dist;
    printf("CAMERA: vue externe de %s, rayon %.1f m, distance %.1f m, de %.1f a %.1f m\n", actor->actor_name.c_str(), radius, this->dist, this->min_distance, this->max_distance);
}

void PSExternalCamera::changeDistance(float meters) {
    const float steps = 23.0f;
    float step = (this->max_distance - this->min_distance) / steps;
    this->dist = (std::clamp)(this->dist + meters * step, this->min_distance, this->max_distance);
}

void PSExternalCamera::stayAboveGround() {
    const float min_pitch = 20.0f;
    const float min_sine = sinf(degreeToRad(min_pitch));
    float sine = sinf(degreeToRad(-this->pitch));
    float floor = this->area->getY(this->cam_pos.x, this->cam_pos.z) + this->def->nearClip * 2.0f - SCOrbitCamera::actorPosition(this->subject).y;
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

void PSVictimCamera::start(SCMissionActors *victim, SCMissionActors *player, Vector3D direction) {
    this->subject = victim;
    this->player = player;
    this->anchor = SCOrbitCamera::actorPosition(victim);
    this->dist = SCOrbitCamera::actorRadius(victim);
    if (this->dist < BIG_OBJECT_RADIUS) {
        this->dist *= 2.0f;
    }
    this->max_distance = this->dist;
    this->closing_speed = 0.0f;
    this->time_left = this->def->params[PARAM_DURATION];
    if (victim->plane != nullptr || dynamic_cast<PSMissionActorsShip *>(victim) != nullptr) {
        this->time_left *= 2.0f;
    }
    if (direction.Length() <= 0.5f) {
        direction = this->anchor - SCOrbitCamera::actorPosition(player);
    }
    direction.Normalize();
    this->look = direction;
    this->cam_pos = this->anchor - this->look * this->max_distance;
    printf("CAMERA: victime %s, %.1f s, distance %.1f m\n", victim->actor_name.c_str(), this->time_left, this->dist);
}

void PSWeaponCamera::prepare(SCSimulatedObject *weapon, SCMissionActors *player) {
    SCWeaponCamera::prepare(weapon, player);
    this->is_torpedo = dynamic_cast<PSTorpedo *>(weapon) != nullptr;
    if (this->is_torpedo) {
        this->is_bomb = true;
    }
}

void PSWeaponCamera::trackBomb(float frames) {
    if (!this->is_torpedo) {
        SCWeaponCamera::trackBomb(frames);
        return;
    }
    Vector3D direction(this->weapon_velocity.x, 0.0f, this->weapon_velocity.z);
    direction.Normalize();
    Vector3D above = SCOrbitCamera::alongDirection(direction, this->param(PARAM_BOMB_OFFSET));
    above.Normalize();
    Vector3D wanted = (direction - above) * (this->near_distance * 0.5f);
    this->relative = this->relative + (wanted - this->relative) * SCOrbitCamera::catchUp(1.0f / this->def->params[PARAM_BOMB_LAG], frames);
    this->look = this->relative;
    this->look.Normalize();
    this->cam_pos = this->weapon_position - this->relative;
    if (this->weapon_velocity.y >= 0.0f) {
        return;
    }
    float height = this->weapon_position.y - this->area->getY(this->cam_pos.x, this->cam_pos.z);
    if (height / -this->weapon_velocity.y <= this->def->params[PARAM_IMPACT_TIME] * 0.5f) {
        this->setState(STATE_BOMB_IMPACT);
    }
}

void PSWeaponCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    if (this->is_torpedo && this->weapon != nullptr && this->weapon->alive && this->state != STATE_TRACK) {
        if (static_cast<PSTorpedo *>(this->weapon)->isRunning()) {
            this->setState(STATE_TRACK);
        }
    }
    SCWeaponCamera::tick(dt, out_pos, out_aim, out_up);
}
