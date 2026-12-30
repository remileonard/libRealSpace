#include "precomp.h"
#include "SCWeaponCamera.h"
#include "SCSimulatedObject.h"

float SCWeaponCamera::fov() const {
    return SCOrbitCamera::verticalFov(this->def->fov);
}

const char *SCWeaponCamera::debugLabel() const {
    return "[WEAPON]";
}

bool SCWeaponCamera::debugEnabled() const {
    return false;
}

bool SCWeaponCamera::isFinished() const {
    return this->weapon == nullptr && this->after_time <= 0.0f;
}

bool SCWeaponCamera::isSlowMotion() const {
    return this->slow_motion;
}

void SCWeaponCamera::activate(SCMissionActors *subject, SCMissionActors *target) {
    (void)subject;
    (void)target;
}

Vector3D SCWeaponCamera::param(WeaponParam first) const {
    return Vector3D(this->def->params[first], this->def->params[first + 1], this->def->params[first + 2]);
}

Vector3D SCWeaponCamera::playerToWorld(const Vector3D &local) const {
    const Matrix &axes = this->player->plane->ptw;
    Vector3D right(axes.v[0][0], axes.v[0][1], axes.v[0][2]);
    Vector3D up(axes.v[1][0], axes.v[1][1], axes.v[1][2]);
    Vector3D nose(-axes.v[2][0], -axes.v[2][1], -axes.v[2][2]);
    return right * local.x + nose * local.y + up * local.z;
}

void SCWeaponCamera::setState(State state) {
    static const char *const names[] = {
        "depart",
        "poursuite du missile",
        "suivi de la bombe",
        "impact proche",
        "bombe pres du sol",
        "suivi de la cible",
        "vue de l'explosion"
    };
    this->state = state;
    printf("CAMERA: arme, %s\n", names[state]);
}

void SCWeaponCamera::prepare(SCSimulatedObject *weapon, SCMissionActors *player) {
    this->weapon = weapon;
    this->player = player;
    this->subject = player;
    this->weapon_target = weapon->target;
    this->is_bomb = weapon->obj->entity_type == EntityType::bomb;
    this->weapon_position = Vector3D(weapon->x, weapon->y, weapon->z);
    this->weapon_velocity = player->plane->worldVelocity();
    this->near_distance = weapon->obj->model_radius * this->def->params[PARAM_NEAR_RATE];
    this->far_distance = weapon->obj->model_radius * this->def->params[PARAM_FAR_RATE];
    this->watch_time = this->def->params[PARAM_WATCH_TIME];
    this->after_time = this->def->params[PARAM_AFTER_TIME];
    this->slow_motion = false;
    this->rising = false;
    printf("CAMERA: arme %s, cible %s\n", weapon->obj->name.c_str(), this->weapon_target != nullptr ? this->weapon_target->actor_name.c_str() : "aucune");
    this->setState(STATE_WATCH);
}

void SCWeaponCamera::start(SCSimulatedObject *weapon, SCMissionActors *player) {
    this->prepare(weapon, player);
    this->player_offset = this->param(this->is_bomb ? PARAM_BOMB_START : PARAM_MISSILE_START);
    Vector3D offset = this->playerToWorld(this->player_offset);
    this->cam_pos = SCOrbitCamera::actorPosition(player) + offset;
    this->look = offset * -1.0f;
    this->look.Normalize();
}

void SCWeaponCamera::startFrom(SCSimulatedObject *weapon, SCMissionActors *player, Vector3D position, Vector3D look) {
    this->prepare(weapon, player);
    const Matrix &axes = player->plane->ptw;
    Vector3D offset = position - SCOrbitCamera::actorPosition(player);
    Vector3D right(axes.v[0][0], axes.v[0][1], axes.v[0][2]);
    Vector3D up(axes.v[1][0], axes.v[1][1], axes.v[1][2]);
    Vector3D nose(-axes.v[2][0], -axes.v[2][1], -axes.v[2][2]);
    this->player_offset = Vector3D(offset.DotProduct(&right), offset.DotProduct(&nose), offset.DotProduct(&up));
    this->cam_pos = position;
    this->look = look;
    this->look.Normalize();
}

void SCWeaponCamera::turnTowards(const Vector3D &point, float lag, float frames) {
    Vector3D direction = point - this->cam_pos;
    direction.Normalize();
    this->look = this->look + direction * (frames / lag);
    this->look.Normalize();
}

void SCWeaponCamera::watchLaunch(float dt) {
    this->cam_pos = SCOrbitCamera::actorPosition(this->player) + this->playerToWorld(this->player_offset);
    Vector3D to_weapon = this->weapon_position - this->cam_pos;
    if (this->watch_time > 0.0f) {
        this->look = to_weapon;
        this->look.Normalize();
        this->watch_time -= dt;
        return;
    }
    if (this->is_bomb) {
        const float bomb_rate = 8.0f;
        this->near_distance = this->weapon->obj->model_radius * bomb_rate;
        this->relative = to_weapon;
        this->setState(STATE_BOMB);
        return;
    }
    this->setState(STATE_TRACK);
}

void SCWeaponCamera::trackMissile(float frames) {
    Vector3D direction = this->weapon_velocity;
    direction.Normalize();
    Vector3D offset = SCOrbitCamera::alongDirection(direction, this->param(PARAM_MISSILE_OFFSET) * this->near_distance);
    offset = SCOrbitCamera::aboveGround(this->area, this->weapon_position, this->cam_pos, offset, this->def->nearClip * 2.0f);
    Vector3D wanted = this->weapon_position + offset;
    this->cam_pos = this->cam_pos + (wanted - this->cam_pos) * SCOrbitCamera::catchUp(1.0f / this->def->params[PARAM_POSITION_LAG], frames);

    Vector3D ahead = this->weapon_position + this->weapon_velocity;
    this->turnTowards(ahead, this->def->params[PARAM_LOOK_LAG], frames);
    Vector3D to_ahead = ahead - this->cam_pos;
    to_ahead.Normalize();
    float cone = degreeToRad(this->def->params[PARAM_CONE] * this->def->fov);
    if (this->look.DotProduct(&to_ahead) < cosf(cone)) {
        Vector3D side = this->look - to_ahead * this->look.DotProduct(&to_ahead);
        side.Normalize();
        this->look = to_ahead + side * tanf(cone);
        this->look.Normalize();
    }
    this->checkImpact();
}

void SCWeaponCamera::checkImpact() {
    if (this->weapon_target == nullptr) {
        return;
    }
    Vector3D target_position = SCOrbitCamera::actorPosition(this->weapon_target);
    Vector3D target_velocity(0.0f, 0.0f, 0.0f);
    if (this->weapon_target->plane != nullptr) {
        target_velocity = this->weapon_target->plane->worldVelocity();
    }
    Vector3D from_target = this->weapon_position - target_position;
    float distance = from_target.Length();
    from_target.Normalize();
    Vector3D relative_velocity = target_velocity - this->weapon_velocity;
    float closing = relative_velocity.DotProduct(&from_target);
    float radius = SCOrbitCamera::actorRadius(this->weapon_target);
    float close_distance = radius * this->def->params[PARAM_FAR_RATE];
    if (closing <= 0.0f) {
        return;
    }
    if (distance > closing * this->def->params[PARAM_IMPACT_TIME] && distance >= close_distance) {
        return;
    }
    this->near_distance = radius * this->def->params[PARAM_NEAR_RATE];
    this->far_distance = close_distance;
    Vector3D right(-this->look.z, 0.0f, this->look.x);
    right.Normalize();
    Vector3D up = right.CrossProduct(&this->look);
    this->relative = this->cam_pos - target_position + up * this->near_distance - right * this->near_distance;
    this->slow_motion = true;
    this->setState(STATE_IMPACT);
}

void SCWeaponCamera::waitForImpact(float frames) {
    if (this->weapon_target == nullptr) {
        this->near_distance = this->weapon->obj->model_radius * this->def->params[PARAM_NEAR_RATE];
        this->far_distance = this->weapon->obj->model_radius * this->def->params[PARAM_FAR_RATE];
        this->setState(STATE_TRACK);
        return;
    }
    const float position_lag = this->def->params[PARAM_POSITION_LAG];
    Vector3D offset = SCOrbitCamera::aboveGround(this->area, this->weapon_position, this->cam_pos, this->relative, this->def->nearClip * 2.0f);
    Vector3D wanted = SCOrbitCamera::actorPosition(this->weapon_target) + offset;
    float max_lag = this->far_distance * position_lag * 2.0f;
    Vector3D lag = wanted - this->cam_pos;
    if (lag.Length() > max_lag) {
        this->cam_pos = wanted - lag * (this->far_distance / lag.Length());
    } else {
        this->cam_pos = this->cam_pos + lag * SCOrbitCamera::catchUp(1.0f / (position_lag * position_lag * 2.0f), frames);
    }
    this->turnTowards(this->weapon_position, this->def->params[PARAM_LOOK_LAG], frames);
}

void SCWeaponCamera::trackBomb(float frames) {
    Vector3D direction = this->weapon_velocity;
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

void SCWeaponCamera::watchBombImpact(float dt) {
    this->cam_pos.x += this->weapon_velocity.x * dt;
    this->cam_pos.z += this->weapon_velocity.z * dt;
    this->look = this->weapon_position - this->cam_pos;
    this->far_distance = this->look.Length();
    this->look.Normalize();
}

void SCWeaponCamera::followTarget(float dt, float frames) {
    const float look_lag = 10.0f;
    Vector3D target_position = SCOrbitCamera::actorPosition(this->weapon_target);
    Vector3D offset = SCOrbitCamera::alongDirection(SCOrbitCamera::actorForward(this->weapon_target), this->param(PARAM_TARGET_OFFSET) * this->near_distance);
    offset = SCOrbitCamera::aboveGround(this->area, target_position, this->cam_pos, offset, this->def->nearClip * 2.0f);
    this->cam_pos = SCOrbitCamera::chasePoint(this->cam_pos, target_position + offset, this->far_distance, 0.25f, frames);
    this->turnTowards(target_position, look_lag, frames);
    this->after_time -= dt;
}

void SCWeaponCamera::rise(float dt) {
    const float rise_speed = 120.0f;
    const float min_height = 20.0f;
    this->after_time -= dt;
    if (!this->rising) {
        this->rising = true;
        this->rise_side = Vector3D(-this->weapon_velocity.z, 0.0f, -this->weapon_velocity.x);
        this->rise_side.Normalize();
        this->weapon_velocity.y = rise_speed;
        this->rise_position = this->cam_pos;
        return;
    }
    this->weapon_velocity = this->weapon_velocity * expf(-0.5f * dt);
    this->rise_position = this->rise_position + this->weapon_velocity * dt;
    this->cam_pos = this->rise_position;
    Vector3D from_impact = this->rise_position - this->weapon_position;
    float distance = from_impact.Length();
    if (distance < this->far_distance) {
        this->cam_pos = this->cam_pos + this->rise_side * (this->far_distance * cosf(distance / this->far_distance * (float)M_PI_2));
    }
    float floor = this->area->getY(this->cam_pos.x, this->cam_pos.z) + min_height;
    if (this->cam_pos.y < floor) {
        this->cam_pos.y = floor;
        this->rise_position.y = floor;
    }
    this->look = this->weapon_position - this->cam_pos;
    this->look.Normalize();
}

void SCWeaponCamera::tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) {
    float frames = SCOrbitCamera::originalFrames(dt);
    if (this->weapon != nullptr && !this->weapon->alive) {
        this->weapon = nullptr;
        bool plane_hit = this->weapon_target != nullptr && this->weapon_target->plane != nullptr && this->weapon_target->is_active;
        if (plane_hit) {
            this->near_distance = SCOrbitCamera::actorRadius(this->weapon_target) * this->def->params[PARAM_NEAR_RATE];
            this->far_distance = SCOrbitCamera::actorRadius(this->weapon_target) * this->def->params[PARAM_FAR_RATE];
        }
        this->setState(plane_hit ? STATE_FOLLOW_TARGET : STATE_RISE);
    }
    if (this->weapon != nullptr) {
        Vector3D position(this->weapon->x, this->weapon->y, this->weapon->z);
        if (dt > 0.0f) {
            this->weapon_velocity = (position - this->weapon_position) * (1.0f / dt);
        }
        this->weapon_position = position;
        this->weapon_target = this->weapon->target;
    }
    switch (this->state) {
    case STATE_WATCH:
        this->watchLaunch(dt);
        break;
    case STATE_TRACK:
        this->trackMissile(frames);
        break;
    case STATE_BOMB:
        this->trackBomb(frames);
        break;
    case STATE_IMPACT:
        this->waitForImpact(frames);
        break;
    case STATE_BOMB_IMPACT:
        this->watchBombImpact(dt);
        break;
    case STATE_FOLLOW_TARGET:
        if (this->weapon_target->is_active) {
            this->followTarget(dt, frames);
        } else {
            this->setState(STATE_RISE);
        }
        break;
    case STATE_RISE:
        this->rise(dt);
        break;
    }
    out_pos = this->cam_pos;
    out_aim = this->cam_pos + this->look * 10000.0f;
    out_up = Vector3D(0.0f, 1.0f, 0.0f);
}
