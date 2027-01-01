#include "PSMissionActors.h"
#include "PSBrain.h"
#include "PSEntity.h"
#include "PSMission.h"
#include "PSTurretShell.h"
#include "../engine/gametimer.h"

// Radio_SendMessage_EA0E forcé : envoyé même en silence radio
void PSMissionActors::forcedMessage(uint8_t message) {
    bool talkative = this->talkative;
    this->talkative = true;
    this->setMessage(message);
    this->talkative = talkative;
}

// AI_PlayerRadioCommand_E3CA : message_id = rang de l'ordre dans OPTS, lettre du chunk ASKS de PLAYER.IFF (d = 100 ... n = 110)
bool PSMissionActors::respondToRadioMessage(int message_id, SCMission *mission, SCMissionActors *sender) {
    if (message_id < 1 || message_id > (int)this->profile->radi.opts.size()) {
        return false;
    }
    char ask = this->profile->radi.opts[message_id - 1];
    PSBrain *brain = dynamic_cast<PSBrain *>(this->brain);
    printf("AI %s#%d ordre radio %d '%c'\n", this->actor_name.c_str(), this->actor_id, message_id, ask);
    if (brain == nullptr) {
        return false;
    }
    uint8_t status = brain->statusReply();
    bool unable = status == 4 || status == 29;
    switch (ask) {
    case 'd':
        this->forcedMessage(status);
        break;
    case 'g':
        if (brain->isFleeing()) {
            this->forcedMessage(8);
        } else if (!brain->enemiesActive()) {
            this->forcedMessage(1);
            brain->leaveFormation();
        } else if (unable) {
            this->forcedMessage(status);
        } else {
            brain->leaveFormation();
            this->forcedMessage(1);
        }
        break;
    case 'h':
        if (brain->isFleeing()) {
            this->forcedMessage(8);
        } else {
            this->forcedMessage(1);
            brain->joinFormation();
        }
        break;
    case 'i': {
        SCMissionActors *target = sender != nullptr ? sender->target : nullptr;
        if (brain->isFleeing()) {
            this->forcedMessage(8);
        } else if (unable) {
            this->forcedMessage(status);
        } else if (target != nullptr && target->plane == nullptr && target->team_id != this->team_id) {
            brain->ground_target = target;
            brain->designated_target = target;
            brain->objective_locked = true;
            brain->in_formation = false;
            this->forcedMessage(18);
            printf("AI %s#%d attaque la cible au sol %s#%d\n", this->actor_name.c_str(), this->actor_id, target->actor_name.c_str(), target->actor_id);
        } else if (target != nullptr && target->plane != nullptr && target->team_id != this->team_id) {
            brain->air_target = target;
            brain->designated_target = target;
            brain->objective_locked = true;
            brain->in_formation = false;
            this->forcedMessage(1);
            printf("AI %s#%d attaque l'avion %s#%d\n", this->actor_name.c_str(), this->actor_id, target->actor_name.c_str(), target->actor_id);
        } else {
            this->forcedMessage(0);
        }
        break;
    }
    case 'j':
        if (brain->lowFuel() || brain->seriouslyDamaged() || brain->unarmed()) {
            this->forcedMessage(8);
            brain->fleeHome();
        } else {
            this->forcedMessage(0);
        }
        break;
    case 'k':
        this->forcedMessage(14);
        break;
    case 'l':
        this->forcedMessage(1);
        this->talkative = false;
        break;
    case 'm':
        this->talkative = true;
        this->forcedMessage(1);
        break;
    default:
        this->forcedMessage(0);
        break;
    }
    return true;
}

// Goal_SetObjective_C2A8 : ordres refusés après un ordre radio ou en fuite ; OP_SET_OBJ_FOLLOW_ALLY ne change pas l'ordre
// en cours ; la réponse au script est celle de Goal_IsComplete_C73C sur l'ordre en cours
bool PSMissionActors::setObjective(prog_op command, uint8_t arg) {
    PSBrain *brain = dynamic_cast<PSBrain *>(this->brain);
    if (brain == nullptr) {
        return SCMissionActors::setObjective(command, arg);
    }
    if (brain->objective_locked) {
        brain->onObjectiveSet(false);
        return true;
    }
    if (command == OP_SET_OBJ_FLY_TO_AREA) {
        return false;
    }
    if (command != OP_SET_OBJ_FOLLOW_ALLY) {
        SCMissionActors::setObjective(command, arg);
    }
    bool in_progress = brain->orderInProgress();
    if (in_progress != this->last_in_progress) {
        printf("AI %s#%d ordre %d (%d) : %s\n", this->actor_name.c_str(), this->actor_id, (int)this->current_command, this->current_command_arg, in_progress ? "en cours" : "termine");
        this->last_in_progress = in_progress;
    }
    return in_progress;
}

// Swpn_TurretUpdate_403A8 : la tourelle se tait quand son porteur est détruit ou, pour un avion, que son pilote s'est
// éjecté.
bool PSMissionActorsTurret::parentActive() {
    SCMissionActors *owner = this->parent;
    bool active = owner->is_active || owner == this->mission->player;
    if (!active || owner->is_destroyed || !owner->object->alive) {
        return false;
    }
    if (owner->plane != nullptr) {
        return !owner->plane->ejected;
    }
    return true;
}

Vector3D PSMissionActorsTurret::parentPosition() {
    SCPlane *plane = this->parent->plane;
    if (plane != nullptr) {
        return Vector3D(plane->x, plane->y, plane->z);
    }
    return this->parent->object->position;
}

Vector3D PSMissionActorsTurret::parentVelocity() {
    if (this->parent->plane != nullptr) {
        return this->parent->plane->worldVelocity();
    }
    return Vector3D(0.0f, 0.0f, 0.0f);
}

static Vector3D turnAboutNose(Vector3D v, float angle) {
    return Vector3D(v.x, v.y * cosf(angle) - v.z * sinf(angle), v.y * sinf(angle) + v.z * cosf(angle));
}

static Vector3D turnAboutUp(Vector3D v, float angle) {
    return Vector3D(v.x * cosf(angle) + v.z * sinf(angle), v.y, -v.x * sinf(angle) + v.z * cosf(angle));
}

static Vector3D turnAboutRight(Vector3D v, float angle) {
    return Vector3D(v.x * cosf(angle) - v.y * sinf(angle), v.x * sinf(angle) + v.y * cosf(angle), v.z);
}

Vector3D PSMissionActorsTurret::parentToWorld(Vector3D model) {
    MISN_PART *part = this->parent->object;
    SCPlane *plane = this->parent->plane;
    float heading = degreeToRad(360.0f - (float)part->azymuth + 90.0f);
    float pitch = degreeToRad((float)(int16_t)part->pitch);
    float roll = -degreeToRad((float)(int16_t)part->roll);
    if (plane != nullptr) {
        heading = tenthOfDegreeToRad(plane->yaw + 900);
        pitch = tenthOfDegreeToRad(plane->pitch);
        roll = -tenthOfDegreeToRad(plane->roll);
    }
    return turnAboutUp(turnAboutRight(turnAboutNose(model, roll), pitch), heading);
}

Vector3D PSMissionActorsTurret::mountToWorld(Vector3D local) {
    Vector3D turned = turnAboutUp(local, degreeToRad(this->mount->yaw));
    turned = turnAboutNose(turned, degreeToRad(this->mount->roll));
    turned = turnAboutRight(turned, degreeToRad(this->mount->pitch));
    return this->parentToWorld(turned);
}

Vector3D PSMissionActorsTurret::barrelToWorld(Vector3D local) {
    Vector3D raised = turnAboutRight(local, degreeToRad(this->elevation));
    return this->mountToWorld(turnAboutUp(raised, degreeToRad(this->azimuth)));
}

void PSMissionActorsTurret::onMissionUpdate(const MissionUpdateEvent &event) {
    bool active = this->parentActive();
    if (active != this->is_active) {
        printf("TURRET %s de %s#%d : %s\n", this->actor_name.c_str(), this->parent->actor_name.c_str(), this->parent->actor_id, active ? "active" : "inactive");
        this->is_active = active;
        if (!active) {
            this->target = nullptr;
        }
    }
    if (active) {
        this->object->position = this->gunPosition();
        this->team_id = this->parent->team_id;
    }
    SCMissionActorsSwpn::onMissionUpdate(event);
    this->giveShotsToParent();
}

// Les tirs de la tourelle sont ceux de son porteur : c'est lui qui les simule et les dessine, l'avion dans weaps_object,
// un autre objet dans weapons_shooted. La tourelle reste le tireur (camp, coups portés).
void PSMissionActorsTurret::giveShotsToParent() {
    for (auto shot : this->weapons_shooted) {
        if (this->parent->plane != nullptr) {
            this->parent->plane->weaps_object.push_back(shot);
        } else {
            this->parent->weapons_shooted.push_back(shot);
        }
    }
    this->weapons_shooted.clear();
}

Vector3D PSMissionActorsTurret::gunPosition() {
    return this->parentPosition() + this->parentToWorld(Vector3D(this->mount->z, this->mount->y, this->mount->x));
}

void PSMissionActorsTurret::steer(float new_azimuth, float new_elevation) {
    PSEntity *entity = static_cast<PSEntity *>(this->object->entity);
    this->azimuth = (std::clamp)(new_azimuth, entity->arc_azimuth_min, entity->arc_azimuth_max);
    this->elevation = (std::clamp)(new_elevation, entity->arc_elevation_min, entity->arc_elevation_max);
}

void PSMissionActorsTurret::manualFire(bool unlimited) {
    auto *data = this->object->entity->swpn_data;
    if (this->fire_wait > 0.0f || data->weapons_round <= 0 || data->weapon_entity == nullptr || data->weapon_entity->tracer_info == nullptr) {
        return;
    }
    float late = this->fire_wait;
    this->fire(0.0f, SoundEffectIds::GUN_FIRE);
    this->gun_sounding = true;
    this->fire_wait = late + ORIGINAL_FRAME_SECONDS;
    if (unlimited) {
        data->weapons_round++;
    }
}

bool PSMissionActorsTurret::targetLost() {
    SCMissionActors *wanted = this->target;
    bool active = wanted->is_active || wanted == this->mission->player;
    return wanted->plane == nullptr || !active || wanted->is_destroyed || !wanted->object->alive || wanted->plane->ejected;
}

Vector3D PSMissionActorsTurret::aimPoint(float lead) {
    const float gravity = 9.8f;
    SCPlane *plane = this->target->plane;
    Vector3D point(plane->x, plane->y, plane->z);
    if (this->team_id == 255 && this->mission->difficulty == SCMission::ENEMY_ROOKIE) {
        return point;
    }
    float whole_seconds = floorf(lead);
    point = point + (plane->worldVelocity() - this->parentVelocity()) * lead;
    point.y += gravity * whole_seconds * (whole_seconds + 1.0f) / 2.0f;
    return point;
}

static float shortestTurn(float angle) {
    angle = fmodf(angle + 180.0f, 360.0f);
    if (angle < 0.0f) {
        angle += 360.0f;
    }
    return angle - 180.0f;
}

bool PSMissionActorsTurret::turnTowards(Vector3D to_target, float dt) {
    const float rate_unit = 10.0f;
    PSEntity *entity = static_cast<PSEntity *>(this->object->entity);
    Vector3D nose = this->mountToWorld(Vector3D(1.0f, 0.0f, 0.0f));
    Vector3D up = this->mountToWorld(Vector3D(0.0f, 1.0f, 0.0f));
    Vector3D right = this->mountToWorld(Vector3D(0.0f, 0.0f, 1.0f));
    float ahead = to_target.DotProduct(&nose);
    float above = to_target.DotProduct(&up);
    float beside = to_target.DotProduct(&right);
    float azimuth_turn = radToDegree(atan2f(-beside, ahead)) - this->azimuth;
    float elevation_turn = radToDegree(atan2f(above, sqrtf(ahead * ahead + beside * beside))) - this->elevation;
    bool azimuth_free = entity->arc_azimuth_max >= 180.0f || entity->arc_azimuth_min <= -180.0f;
    bool elevation_free = entity->arc_elevation_max >= 180.0f || entity->arc_elevation_min <= -180.0f;
    if (azimuth_free) {
        azimuth_turn = shortestTurn(azimuth_turn);
    }
    float turn = sqrtf(azimuth_turn * azimuth_turn + elevation_turn * elevation_turn);
    float most = (float)entity->swpn_data->dispersion * rate_unit * dt;
    bool aligned = turn <= most;
    if (!aligned) {
        azimuth_turn *= most / turn;
        elevation_turn *= most / turn;
    }
    this->azimuth += azimuth_turn;
    this->elevation += elevation_turn;
    if (azimuth_free) {
        this->azimuth = shortestTurn(this->azimuth);
    } else if (this->azimuth > entity->arc_azimuth_max || this->azimuth < entity->arc_azimuth_min) {
        this->azimuth = (std::clamp)(this->azimuth, entity->arc_azimuth_min, entity->arc_azimuth_max);
        aligned = false;
    }
    if (!elevation_free && (this->elevation > entity->arc_elevation_max || this->elevation < entity->arc_elevation_min)) {
        this->elevation = (std::clamp)(this->elevation, entity->arc_elevation_min, entity->arc_elevation_max);
        aligned = false;
    }
    return aligned;
}

void PSMissionActorsTurret::fireBarrel(Vector3D barrel, float lead) {
    RSEntity *weapon = this->object->entity->swpn_data->weapon_entity;
    auto *tracer = weapon->tracer_info;
    Vector3D position = this->gunPosition();
    if (!this->manned) {
        position = position + this->barrelToWorld(barrel);
    }
    Vector3D velocity = this->barrelToWorld(Vector3D(1.0f, 0.0f, 0.0f)) * tracer->muzzle_speed;
    velocity = velocity + this->parentToWorld(Vector3D(1.0f, 0.0f, 0.0f)) + this->parentVelocity();
    velocity = velocity - this->barrelToWorld(Vector3D(0.0f, 0.0f, 1.0f)) * floorf(barrel.z);
    if (tracer->start_jitter > 0.0f) {
        velocity.x += tracer->start_jitter * (2.0f * (float)std::rand() / (float)RAND_MAX - 1.0f);
        velocity.y += tracer->start_jitter * (2.0f * (float)std::rand() / (float)RAND_MAX - 1.0f);
        velocity.z += tracer->start_jitter * (2.0f * (float)std::rand() / (float)RAND_MAX - 1.0f);
    }
    PSTurretShell *shell = new PSTurretShell();
    shell->obj = weapon;
    shell->shooter = this->parent;
    shell->mission = this->mission;
    shell->x = position.x;
    shell->y = position.y;
    shell->z = position.z;
    shell->vx = velocity.x;
    shell->vy = velocity.y;
    shell->vz = velocity.z;
    shell->bursts = tracer->lifetime <= 0.0f;
    shell->life = shell->bursts ? lead : tracer->lifetime;
    this->weapons_shooted.push_back(shell);
    this->mission->onWeaponSpawned(shell);
}

void PSMissionActorsTurret::fire(float lead, SoundEffectIds sound) {
    PSEntity *entity = static_cast<PSEntity *>(this->object->entity);
    auto *data = entity->swpn_data;
    this->fireBarrel(Vector3D((float)data->launch_offset, 0.0f, 0.0f), lead);
    for (const Vector3D &barrel : entity->extra_barrels) {
        this->fireBarrel(barrel, lead);
    }
    data->weapons_round--;
    this->fire_wait = data->fire_interval;
    this->mission->playOrUpdateEffect(sound, this, this->object->position);
}

void PSMissionActorsTurret::updateFire() {
    const int longest_pause = 5;
    const float widest_error = 0.25f;
    auto *data = this->object->entity->swpn_data;
    bool enemy = this->team_id == 255;
    float dt = GameTimer::getInstance().getDeltaTime();
    if (this->manned) {
        this->target = nullptr;
        this->fire_wait = (std::max)(this->fire_wait - dt, -ORIGINAL_FRAME_SECONDS);
    }
    if (this->gun_sounding && (!this->manned || this->fire_wait <= -ORIGINAL_FRAME_SECONDS)) {
        this->gun_sounding = false;
        this->mission->stopEffect(SoundEffectIds::GUN_FIRE, this);
    }
    if (this->manned) {
        return;
    }
    if (data->weapons_round <= 0 || data->weapon_entity == nullptr || data->weapon_entity->tracer_info == nullptr) {
        this->target = nullptr;
        return;
    }
    if (enemy) {
        this->mission->radio_events.enemy_ground_active = true;
    }
    this->fire_wait -= this->mission->difficulty == SCMission::ENEMY_ACE ? 2.0f * dt : dt;
    if (this->target != nullptr && this->targetLost()) {
        this->target = nullptr;
    }
    if (this->fire_wait > 0.0f) {
        return;
    }
    this->fire_wait = 0.0f;
    if (this->target == nullptr) {
        this->target = this->findTarget();
        if (this->target == nullptr) {
            this->fire_wait = (float)(std::rand() % longest_pause + 1);
            return;
        }
        printf("TURRET %s de %s#%d : vise %s, munitions %d\n", this->actor_name.c_str(), this->parent->actor_name.c_str(), this->parent->actor_id, this->target->actor_name.c_str(), data->weapons_round);
    }
    SCPlane *plane = this->target->plane;
    Vector3D to_target = Vector3D(plane->x, plane->y, plane->z) - this->object->position;
    this->aiming_vector = to_target;
    if (to_target.Length() >= (float)data->effective_range) {
        this->target = nullptr;
        return;
    }
    float error = widest_error * (2.0f * (float)std::rand() / (float)RAND_MAX - 1.0f);
    if (enemy) {
        error *= 1.0f + (float)this->mission->difficulty;
    }
    float lead = to_target.Length() / data->weapon_entity->tracer_info->muzzle_speed + error;
    if (this->turnTowards(this->aimPoint(lead) - this->object->position, dt)) {
        this->fire(lead, SoundEffectIds::TURRET_FIRE);
    }
}

static const std::vector<std::pair<std::string, std::string>> HULL_SYSTEMS = {
    {"HRSID1", "HRSIDE1"},
    {"HRSID2", "HRSIDE2"},
    {"HRSID3", "HRSIDE3"},
    {"HLSID1", "HLSIDE1"},
    {"HLSID2", "HLSIDE2"},
    {"HLSID3", "HLSIDE3"}
};

void PSMissionActorsShip::initSystems() {
    if (this->systems_ready) {
        return;
    }
    this->systems_ready = true;
    PSEntity *entity = static_cast<PSEntity *>(this->object->entity);
    for (auto &zone : entity->sysm) {
        for (auto &system : zone.second) {
            this->systems[zone.first][system.first] = system.second;
        }
    }
    this->ship = entity->ship_data;
    this->surface = this->object->position.y;
}

bool PSMissionActorsShip::systemLost(const std::string &zone, const std::string &name) {
    auto found = this->systems.find(zone);
    if (found == this->systems.end()) {
        return false;
    }
    auto system = found->second.find(name);
    return system != found->second.end() && system->second == 0;
}

void PSMissionActorsShip::burnAt(const std::string &zone) {
    const std::string bridge = "SBRIDGE";
    RSEntity *entity = this->object->entity;
    float center[3] = {
        0.0f,
        0.0f,
        0.0f
    };
    bool has_bridge = false;
    for (auto &box : entity->hit_boxes) {
        if (box.zone == zone) {
            center[0] = (box.minimum[0] + box.maximum[0]) / 2.0f;
            center[1] = (box.minimum[1] + box.maximum[1]) / 2.0f;
        }
        if (box.zone == bridge && !has_bridge) {
            center[2] = box.minimum[2];
            has_bridge = true;
        }
    }
    if (!has_bridge) {
        return;
    }
    Vector3D origin;
    Vector3D right;
    Vector3D up;
    Vector3D back;
    SCSimulatedObject::modelFrame(this, origin, right, up, back);
    Vector3D position = origin + right * center[0] - back * center[1] + up * center[2];
    if (entity->explos != nullptr && entity->explos->objct != nullptr) {
        this->mission->explosions.push_back(new SCExplosion(entity->explos->objct, position));
    }
    dynamic_cast<PSMission *>(this->mission)->addSmoke(position, this->object->azymuth);
    printf("NAVIRE: %s#%d brule sur %s, fumee en (%.0f, %.0f, %.0f)\n", this->actor_name.c_str(), this->actor_id, zone.c_str(), position.x, position.y, position.z);
}

void PSMissionActorsShip::checkSystems() {
    std::string burning;
    for (const auto &hull : HULL_SYSTEMS) {
        if (!this->systemLost(hull.first, hull.second)) {
            continue;
        }
        if (std::find(this->lost_systems.begin(), this->lost_systems.end(), hull.second) != this->lost_systems.end()) {
            continue;
        }
        this->lost_systems.push_back(hull.second);
        burning = hull.first;
        float side = hull.first[1] == 'R' ? 1.0f : -1.0f;
        this->list += side * this->ship.list_step;
        this->depth += this->ship.depth_step;
        printf("NAVIRE: %s#%d perd le flanc %s, gite %.0f degres, enfoncement %.0f m\n", this->actor_name.c_str(), this->actor_id, hull.second.c_str(), this->list, this->depth);
    }
    if (!burning.empty()) {
        this->burnAt(burning);
    }
    if (!this->ship.present || this->state != SHIP_AFLOAT) {
        return;
    }
    if (!this->lost_systems.empty() && this->depth >= this->ship.sink_level) {
        this->state = SHIP_SINKING;
        printf("NAVIRE: %s#%d coule, %zu flancs perdus\n", this->actor_name.c_str(), this->actor_id, this->lost_systems.size());
    } else if (fabsf(this->list) >= this->ship.list_limit) {
        this->state = SHIP_CAPSIZING;
        printf("NAVIRE: %s#%d chavire, gite %.0f degres\n", this->actor_name.c_str(), this->actor_id, this->list);
    }
}

bool PSMissionActorsShip::takeZoneDamage(SCSimulatedObject *weapon, int points) {
    this->initSystems();
    if (points > 0) {
        PSDamage::apply(this->object->entity, this->systems, weapon->hit_zone, points);
    }
    this->health = PSDamage::total(this->systems);
    printf("DEGATS: %s#%d recoit %d points de %s sur %s, reste %d\n", this->actor_name.c_str(), this->actor_id, points, weapon->obj->name.c_str(), weapon->hit_zone.c_str(), this->health);
    this->checkSystems();
    this->placeHull();
    if (!this->ship.present) {
        return this->health <= 0;
    }
    return this->state != SHIP_AFLOAT;
}

void PSMissionActorsShip::placeHull() {
    this->object->position.y = this->surface - this->depth;
    this->object->roll = (uint16_t)(((int)lroundf(-this->list) % 360 + 360) % 360);
    this->object->pitch = (uint16_t)(((int)lroundf(this->nose_up) % 360 + 360) % 360);
}

PSMissionActorsShip::~PSMissionActorsShip() {
    delete this->officer;
}

// Carrier_UpdateRadio_43A8B : état, « Cleared for takeoff », « Cleared for landing » ; lettres du chunk ASKS de PLAYER.IFF
bool PSMissionActorsShip::respondToRadioMessage(int message_id, SCMission *mission, SCMissionActors *sender) {
    if (message_id < 1 || message_id > (int)this->profile->radi.opts.size()) {
        return false;
    }
    char ask = this->profile->radi.opts[message_id - 1];
    printf("NAVIRE: %s#%d ordre radio %d '%c'\n", this->actor_name.c_str(), this->actor_id, message_id, ask);
    switch (ask) {
    case 'd':
        this->forcedMessage(this->state == SHIP_AFLOAT ? 2 : 4);
        break;
    case 'e':
        this->forcedMessage(29);
        break;
    case 'f':
        this->forcedMessage(30);
        this->callOfficer(sender);
        break;
    default:
        return false;
    }
    return true;
}

void PSMissionActorsShip::callOfficer(SCMissionActors *pilot) {
    if (this->officer != nullptr) {
        return;
    }
    PSEntity *entity = dynamic_cast<PSEntity *>(this->mission->LoadEntity("LSO"));
    if (entity == nullptr) {
        printf("OFFICIER: LSO.IFF introuvable\n");
        return;
    }
    this->officer = new PSLandingOfficer(entity, this, pilot);
    printf("OFFICIER: %s#%d, officier d'appontage sur le pont, %zu images\n", this->actor_name.c_str(), this->actor_id, entity->animations.size());
}

void PSMissionActorsShip::onMissionUpdate(const MissionUpdateEvent &event) {
    PSMissionActors::onMissionUpdate(event);
    if (this->officer != nullptr) {
        this->officer->update();
    }
    if (this->state != SHIP_SINKING && this->state != SHIP_CAPSIZING) {
        return;
    }
    const float sink_factor = 40.0f;
    const float capsize_factor = 10.0f;
    const float original_frames = 25.0f;
    const float overturned = 180.0f;
    float seconds = event.delta_time;
    if (this->state == SHIP_SINKING) {
        this->depth += this->ship.sink_rate * sink_factor * seconds;
        this->nose_up = (std::min)(this->nose_up + this->ship.pitch_step * original_frames * seconds, this->ship.pitch_limit);
        if (this->depth >= this->ship.sink_depth) {
            this->state = SHIP_GONE;
        }
    } else {
        if (this->depth < this->ship.capsize_depth) {
            this->depth += this->ship.capsize_depth_rate * capsize_factor * seconds;
        }
        this->list += copysignf(this->ship.capsize_list_rate * capsize_factor * seconds, this->list);
        if (fabsf(this->list) >= overturned) {
            this->state = SHIP_GONE;
        }
    }
    this->placeHull();
    if (this->state == SHIP_GONE) {
        this->is_hidden = true;
        printf("NAVIRE: %s#%d a disparu sous l'eau\n", this->actor_name.c_str(), this->actor_id);
    }
}
