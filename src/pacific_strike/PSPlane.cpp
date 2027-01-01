#include "PSPlane.h"
#include "PSArea.h"
#include "PSDamage.h"
#include "PSMission.h"
#include "PSTorpedo.h"

PSPlane::PSPlane(RSArea *area, MISN_PART *part) : SCJetpPlane(area, part) {
    this->gun_firing = true;
}


void PSPlane::setDifficulty(int player_flight_model, int enemy_intelligence) {
    this->flight_model = player_flight_model;
    this->enemy_ai = enemy_intelligence;
}

void PSPlane::updateEngineSound() {
    if (this->pilot == nullptr || this->pilot->mission == nullptr) {
        return;
    }
    PSMission *mission = dynamic_cast<PSMission *>(this->pilot->mission);
    if (mission == nullptr) {
        return;
    }
    bool is_player = this->pilot == mission->player;
    bool present = this->pilot->is_active || is_player;
    bool heard = present && mission->engine_on && mission->digital_fx && this->object->alive;
    if (mission->engine_nearest_only && mission->engine_plane != this) {
        heard = false;
    }
    int notch = std::clamp(this->GetThrottle() / 10, 0, 10);
    int next = -1;
    if (heard && notch > 0) {
        next = SoundEffectIds::ENGINE_OUTSIDE_NOTCH + notch;
        if (is_player && mission->pilot_seat_view) {
            next = SoundEffectIds::ENGINE_COCKPIT_NOTCH + notch;
        }
    }
    if (next != this->engine_sound) {
        if (this->engine_sound != -1) {
            mission->stopEffect((SoundEffectIds)this->engine_sound, this);
        }
        if (is_player) {
            printf("PSPlane: moteur du joueur, cran %d, vue du poste de pilotage %d, son %d\n", notch, mission->pilot_seat_view, next);
        }
        this->engine_sound = next;
    }
    if (this->engine_sound == -1) {
        return;
    }
    mission->playOrUpdateEffect((SoundEffectIds)this->engine_sound, this, this->position, true, mission->engine_gain);
}

float PSPlane::lowSpeedPowerFactor() {
    if (this->pilot == nullptr) {
        return 1.0f;
    }
    if (this->pilot->actor_name == "PLAYER") {
        if (this->flight_model == FLIGHT_MODEL_ACE) {
            return 1.047f;
        }
        if (this->flight_model == FLIGHT_MODEL_VETERAN) {
            return 1.074f;
        }
        return 1.098f;
    }
    if (this->pilot->team_id == 255) {
        if (this->enemy_ai == 0) {
            return 0.898f;
        }
        if (this->enemy_ai == 1) {
            return 0.949f;
        }
        return 1.0f;
    }
    return 1.0f;
}

void PSPlane::computeThrust() {
    int max_notch = (int)lroundf(10.0f * this->g_engine);
    if (this->thrust > max_notch * 10) {
        this->thrust = max_notch * 10;
    }
    int notch = this->thrust / 10;
    this->thrust_frame++;
    if (notch != this->thrust_notch_computed || (this->thrust_frame % 8) == 0) {
        PSEntity *entity = static_cast<PSEntity *>(this->object->entity);
        float power = entity->engine_power_hp;
        float speed = sqrtf(this->vx * this->vx + this->vy * this->vy + this->vz * this->vz);
        float reference_speed = entity->reference_speed_ms;
        if (speed < 0.65625f * reference_speed) {
            power = power * this->lowSpeedPowerFactor();
        }
        if (speed > reference_speed) {
            power = power / 2.0f;
        }
        float rated_altitude = entity->rated_altitude_m;
        float ceiling = entity->ceiling_m;
        if (this->y > rated_altitude && ceiling > rated_altitude) {
            power = power - power * (this->y - rated_altitude) / (ceiling - rated_altitude);
        }
        float floor_speed = entity->stall_speed_ms / 2.0f;
        float v = speed > floor_speed ? speed : floor_speed;
        float force = 0.0f;
        if (v > 0.0f) {
            force = 0.8477f * 550.0f * power / (v * 3.2773f) * 4.4453f * (float)notch / 10.0f;
        }
        if (force < 0.0f) {
            force = 0.0f;
        }
        this->thrust_force = force * this->g_engine;
        if (notch != this->thrust_notch_computed) {
            printf("PSPlane: %s cran %d, vitesse %.1f m/s, altitude %.0f m, puissance %.0f ch, poussee %.0f N\n", this->pilot != nullptr ? this->pilot->actor_name.c_str() : "?", notch, speed, this->y, power, this->thrust_force);
        }
        this->thrust_notch_computed = notch;
    }
    if (this->fuel_kg <= 0.0f || this->wrecked) {
        this->thrust_force = 0.0f;
    }
    this->thrust_vector = Vector3D(0.0f, 0.0f, -this->thrust_force);
}

PSPlane::PSWeaponMask PSPlane::weaponMask(RSEntity *weapon) {
    switch (PSEntity::weaponId(weapon)) {
    case PS_WEAPON_BOMB_100LB:
        return PS_MASK_BOMB_100LB;
    case PS_WEAPON_BOMB_500LB:
        return PS_MASK_BOMB_500LB;
    case PS_WEAPON_ROCKET:
        return PS_MASK_ROCKET;
    case PS_WEAPON_BOMB_1000LB:
        return PS_MASK_BOMB_1000LB;
    case PS_WEAPON_TORPEDO:
        return PS_MASK_TORPEDO;
    case PS_WEAPON_NAPALM:
        return PS_MASK_NAPALM;
    case PS_WEAPON_GUN:
        return PS_MASK_GUN;
    default:
        return PS_MASK_NONE;
    }
}

int PSPlane::gunHardpoint() {
    for (int i = 0; i < (int)this->weaps_load.size(); i++) {
        SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
        if (station != nullptr && station->nb_weap > 0 && weaponMask(station->objct) == PS_MASK_GUN) {
            return i;
        }
    }
    return -1;
}

// premier point d'emport chargé dont l'arme est dans le masque (sub_3F219) ; −1 sinon
int PSPlane::hardpointForMask(uint8_t mask) {
    for (int i = 0; i < (int)this->weaps_load.size(); i++) {
        SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
        if (station != nullptr && station->nb_weap > 0 && (weaponMask(station->objct) & mask) != 0) {
            return i;
        }
    }
    return -1;
}

uint8_t PSPlane::hardpointMask(int hardpoint) {
    if (hardpoint < 0 || hardpoint >= (int)this->weaps_load.size() || this->weaps_load[hardpoint] == nullptr) {
        return PS_MASK_NONE;
    }
    return weaponMask(this->weaps_load[hardpoint]->objct);
}

void PSPlane::Shoot(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) {
    this->firePacific(weapon_hard_point_id, target, mission);
}

void PSPlane::ShootDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) {
    this->firePacific(weapon_hard_point_id, target, mission);
}


void PSPlane::launchFromHardpoint(int hardpoint, SCMissionActors *target, SCMission *mission) {
    if (weaponMask(this->weaps_load[hardpoint]->objct) == PS_MASK_TORPEDO) {
        this->launchTorpedo(hardpoint, mission);
        return;
    }
    // SCPlane::launchDirect place deja le projectile au point d'emport (SCPlane::hardpointOffset)
    this->launchDirect(hardpoint, target, mission);
}

void PSPlane::updateWeaponTimers(float dt) {
    SCPlane::updateWeaponTimers(dt);
    this->gun_frame_timer = (std::max)(this->gun_frame_timer - dt, -ORIGINAL_FRAME_SECONDS);
    for (float &timer : this->station_timers) {
        timer = (std::max)(timer - dt, -ORIGINAL_FRAME_SECONDS);
    }
}

bool PSPlane::isGunStation(int hardpoint) {
    if (hardpoint < 0 || hardpoint >= (int)this->weaps_load.size()) {
        return false;
    }
    SCWeaponLoadoutHardPoint *station = this->weaps_load[hardpoint];
    return station != nullptr && weaponMask(station->objct) == PS_MASK_GUN;
}

int PSPlane::gunCount(HardpointType type) {
    int count = 0;
    for (int i = 0; i < (int)this->weaps_load.size(); i++) {
        if (this->isGunStation(i) && this->weaps_load[i]->hpts_type == type) {
            count++;
        }
    }
    return count;
}

int PSPlane::firstGun(HardpointType type) {
    for (int i = 0; i < (int)this->weaps_load.size(); i++) {
        if (this->isGunStation(i) && this->weaps_load[i]->hpts_type == type) {
            return i;
        }
    }
    return -1;
}

int PSPlane::nextGunStation(HardpointType type) {
    int total = (int)this->weaps_load.size();
    for (int i = 1; i <= total; i++) {
        int candidate = (this->last_gun_station + i) % total;
        if (this->isGunStation(candidate) && this->weaps_load[candidate]->hpts_type == type) {
            return candidate;
        }
    }
    return -1;
}

bool PSPlane::fireGunStation(int hardpoint, SCMission *mission) {
    SCWeaponLoadoutHardPoint *station = this->weaps_load[hardpoint];
    if (station->nb_weap <= 0 || this->station_timers[hardpoint] > 0.0f) {
        return false;
    }
    this->launchFromHardpoint(hardpoint, nullptr, mission);
    this->station_timers[hardpoint] += (std::max)(station->objct->wdat->fire_interval, ORIGINAL_FRAME_SECONDS);
    this->last_gun_station = hardpoint;
    return true;
}

void PSPlane::fireGuns(int hardpoint, SCMission *mission) {
    this->gun_firing = true;
    if (this->gun_frame_timer > 0.0f) {
        return;
    }
    if (this->all_guns) {
        this->gun_frame_timer += ORIGINAL_FRAME_SECONDS;
        for (int i = 0; i < (int)this->weaps_load.size(); i++) {
            if (this->isGunStation(i)) {
                this->fireGunStation(i, mission);
            }
        }
        return;
    }
    this->gun_frame_timer += (std::max)(this->weaps_load[hardpoint]->objct->wdat->fire_interval, ORIGINAL_FRAME_SECONDS);
    HardpointType type = (HardpointType)this->weaps_load[hardpoint]->hpts_type;
    int armed = type == HARDPOINT_NOSE_GUN ? this->armed_nose_guns : this->armed_wing_guns;
    for (int i = 0; i < armed; i++) {
        int station = this->nextGunStation(type);
        if (station < 0 || !this->fireGunStation(station, mission)) {
            return;
        }
    }
}

bool PSPlane::isGunSelected() {
    return this->isGunStation(this->selected_weapon);
}

bool PSPlane::nextGuns() {
    this->all_guns = false;
    if (this->gunCount(HARDPOINT_WING_GUN) == 0) {
        return false;
    }
    HardpointType type = HARDPOINT_WING_GUN;
    if (this->isGunSelected()) {
        type = (HardpointType)this->weaps_load[this->selected_weapon]->hpts_type;
    }
    bool over_limit = true;
    while (over_limit) {
        int &armed = type == HARDPOINT_NOSE_GUN ? this->armed_nose_guns : this->armed_wing_guns;
        switch (armed) {
        case 1:
            armed = 2;
            break;
        case 2:
            armed = 4;
            break;
        case 4:
            armed = 6;
            break;
        case 6:
            armed = 1;
            if (type == HARDPOINT_NOSE_GUN) {
                type = HARDPOINT_WING_GUN;
            } else if (this->gunCount(HARDPOINT_NOSE_GUN) > 0) {
                type = HARDPOINT_NOSE_GUN;
            }
            break;
        default:
            armed = 2;
            break;
        }
        int now_armed = type == HARDPOINT_NOSE_GUN ? this->armed_nose_guns : this->armed_wing_guns;
        over_limit = now_armed > this->gunCount(type);
    }
    this->selected_weapon = this->firstGun(type);
    return true;
}

bool PSPlane::selectAllGuns() {
    int first = this->firstGun(HARDPOINT_WING_GUN);
    if (first < 0) {
        return false;
    }
    this->all_guns = true;
    this->selected_weapon = first;
    return true;
}

bool PSPlane::nextOrdnance() {
    this->all_guns = false;
    std::vector<RSEntity *> ordnance;
    for (auto weapon : this->object->entity->weaps) {
        if (weapon->objct != nullptr && weaponMask(weapon->objct) != PS_MASK_GUN) {
            ordnance.push_back(weapon->objct);
        }
    }
    size_t first = 0;
    if (this->selected_weapon >= 0 && this->selected_weapon < (int)this->weaps_load.size() && this->weaps_load[this->selected_weapon] != nullptr) {
        auto current = std::find(ordnance.begin(), ordnance.end(), this->weaps_load[this->selected_weapon]->objct);
        if (current != ordnance.end()) {
            first = (size_t)(current - ordnance.begin()) + 1;
        }
    }
    for (size_t k = 0; k < ordnance.size(); k++) {
        RSEntity *wanted = ordnance[(first + k) % ordnance.size()];
        for (int i = 0; i < (int)this->weaps_load.size(); i++) {
            SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
            if (station != nullptr && station->objct == wanted && station->nb_weap > 0) {
                this->selected_weapon = i;
                return true;
            }
        }
    }
    return false;
}

int PSPlane::armedGuns() {
    if (this->all_guns) {
        return this->gunCount(HARDPOINT_WING_GUN) + this->gunCount(HARDPOINT_NOSE_GUN);
    }
    return this->armed_wing_guns + this->armed_nose_guns;
}

std::string PSPlane::weaponText() {
    SCWeaponLoadoutHardPoint *station = this->weaps_load[this->selected_weapon];
    if (!this->isGunSelected()) {
        return station->name;
    }
    HardpointType type = (HardpointType)station->hpts_type;
    int armed = type == HARDPOINT_NOSE_GUN ? this->armed_nose_guns : this->armed_wing_guns;
    return std::to_string(armed) + " of " + std::to_string(this->gunCount(type)) + " " + station->name;
}

void PSPlane::firePacific(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) {
    if (weapon_hard_point_id < 0 || (size_t)weapon_hard_point_id >= this->weaps_load.size()) {
        return;
    }
    SCWeaponLoadoutHardPoint *selected = this->weaps_load[weapon_hard_point_id];
    if (selected == nullptr || selected->objct == nullptr || selected->objct->wdat == nullptr) {
        return;
    }
    RSEntity *launcher = selected->objct;
    if (launcher->wdat->launch_class == 13) {
        this->fireGuns(weapon_hard_point_id, mission);
        return;
    }
    int slot = this->weaponTimerSlot(launcher);
    this->gun_firing = true;
    if (slot < 0 || this->weapon_timers[slot] > 0.0f) {
        return;
    }
    if (launcher->wdat->launch_class == 9) {
        int fullest = -1;
        int count = 0;
        for (int i = 0; i < (int)this->weaps_load.size(); i++) {
            SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
            if (station != nullptr && station->objct == launcher && station->nb_weap > count) {
                fullest = i;
                count = station->nb_weap;
            }
        }
        if (fullest < 0) {
            return;
        }
        this->launchFromHardpoint(fullest, target, mission);
        printf("PSPlane: %s lache %s du point %d, reste %d\n", this->object->member_name.c_str(), selected->name.c_str(), fullest, this->weaps_load[fullest]->nb_weap);
    } else if (launcher->wdat->launch_class == 8) {
        int fullest = -1;
        int count = 0;
        for (int i = 0; i < (int)this->weaps_load.size(); i++) {
            SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
            if (station != nullptr && station->objct == launcher && station->nb_weap > count) {
                fullest = i;
                count = station->nb_weap;
            }
        }
        if (fullest < 0) {
            return;
        }
        this->launchFromHardpoint(fullest, nullptr, mission);
        printf("PSPlane: %s tire %s du point %d, reste %d\n", this->object->member_name.c_str(), selected->name.c_str(), fullest, this->weaps_load[fullest]->nb_weap);
    } else {
        return;
    }
    this->weapon_timers[slot] += (std::max)(launcher->wdat->fire_interval, ORIGINAL_FRAME_SECONDS);
}


int PSPlane::loadOnHardpoint(size_t hardpoint, RSEntity::WEAPS *weapon, int count) {
    if (this->weaps_load[hardpoint] != nullptr) {
        return 0;
    }
    PSWeaponMask mask = weaponMask(weapon->objct);
    int capacity = 0;
    switch (this->object->entity->hpts[hardpoint]->id) {
    case 0:
    case 4:
        if (mask == PS_MASK_GUN) {
            capacity = count;
        }
        break;
    case 1:
        if (mask == PS_MASK_ROCKET) {
            capacity = 1;
        }
        break;
    case 2:
        if (mask == PS_MASK_BOMB_100LB) {
            capacity = 1;
        }
        break;
    case 3:
        if (mask == PS_MASK_BOMB_500LB || mask == PS_MASK_BOMB_1000LB || mask == PS_MASK_TORPEDO || mask == PS_MASK_NAPALM) {
            capacity = 1;
        }
        break;
    default:
        break;
    }
    int loaded = count < capacity ? count : capacity;
    if (loaded <= 0) {
        return 0;
    }
    SCWeaponLoadoutHardPoint *station = new SCWeaponLoadoutHardPoint();
    station->objct = weapon->objct;
    station->nb_weap = loaded;
    station->hpts_type = this->object->entity->hpts[hardpoint]->id;
    station->name = weapon->name;
    station->position = Vector3D(this->object->entity->hpts[hardpoint]->x, this->object->entity->hpts[hardpoint]->y, this->object->entity->hpts[hardpoint]->z);
    station->hud_pos.x = 0;
    station->hud_pos.y = 0;
    this->weaps_load[hardpoint] = station;
    return loaded;
}


void PSPlane::InitLoadout() {
    std::vector<HPTS *> &hardpoints = this->object->entity->hpts;
    this->clearLoadout();
    this->weaps_load.resize(hardpoints.size());
    for (size_t i = 0; i < this->weaps_load.size(); i++) {
        this->weaps_load[i] = nullptr;
    }
    uint8_t gun_hardpoint_type = 0;
    for (auto weapon : this->object->entity->weaps) {
        if (weapon->objct == nullptr) {
            continue;
        }
        if (weaponMask(weapon->objct) == PS_MASK_GUN) {
            for (size_t i = 0; i < hardpoints.size(); i++) {
                if (hardpoints[i]->id == gun_hardpoint_type) {
                    this->loadOnHardpoint(i, weapon, weapon->nb_weap);
                }
            }
            gun_hardpoint_type = 4;
            continue;
        }
        int remaining = weapon->nb_weap;
        int low = 0;
        int high = (int)hardpoints.size() - 1;
        while (remaining > 0 && low <= high) {
            if (low != high && hardpoints[low]->id == hardpoints[high]->id) {
                int half = remaining >> 1;
                remaining -= this->loadOnHardpoint(low, weapon, half);
                low++;
                remaining -= this->loadOnHardpoint(high, weapon, half);
                high--;
            } else {
                remaining -= this->loadOnHardpoint(low, weapon, remaining);
                low++;
            }
        }
        if (remaining > 0) {
            printf("PSPlane: %s, %d %s non charges, aucun point d'emport ne les accepte\n", this->object->member_name.c_str(), remaining, weapon->name.c_str());
        }
    }
    this->station_timers.assign(this->weaps_load.size(), 0.0f);
    this->armed_wing_guns = this->gunCount(HARDPOINT_WING_GUN);
    this->armed_nose_guns = this->gunCount(HARDPOINT_NOSE_GUN);
    this->all_guns = false;
    this->last_gun_station = -1;
    for (size_t i = 0; i < this->weaps_load.size(); i++) {
        if (this->weaps_load[i] != nullptr) {
            printf("PSPlane: %s point %zu (type %d) : %d %s\n", this->object->member_name.c_str(), i, this->weaps_load[i]->hpts_type, this->weaps_load[i]->nb_weap, this->weaps_load[i]->name.c_str());
        }
    }
}


int PSPlane::isOnRunWay() {
    float deck = 0.0f;
    if (static_cast<PSArea *>(this->area)->carrierDeckAt(this->x, this->z, deck)) {
        return 1;
    }
    return SCPlane::isOnRunWay();
}

float PSPlane::pitchCommandDegrees(float q, float bankDeg) {
    if (!this->isPlayerPlane()) {
        return SCJetpPlane::pitchCommandDegrees(q, bankDeg);
    }
    if (q < 1.0f || (this->wing_stall && !this->on_ground)) {
        return 0.0f;
    }
    float stick = -this->elevator;
    if (stick < 0.0f) {
        stick /= 2.0f;
    }
    if (stick != 0.0f) {
        return stick * this->pitch_stick_gain * this->g_elevator;
    }
    return this->alpha_deg;
}

void PSPlane::rotateAttitude(float pitch_rad, float yaw_rad, float roll_rad, float dt) {
    this->ptw.rotateM(pitch_rad, 1, 0, 0);
    this->ptw.rotateM(roll_rad, 0, 0, 1);
    this->ptw.rotateM(yaw_rad, 0, 1, 0);
    this->attitude = this->ptw;
    this->followAttitude(dt);
    this->attitude = this->ptw;
}

float PSPlane::dragAlphaDegrees() {
    if (!this->isPlayerPlane() || this->flight_model == FLIGHT_MODEL_ACE) {
        return this->alpha_total_deg;
    }
    float limit = this->wing_incidence_deg + 1.0f;
    float excess = fabsf(this->alpha_total_deg) - limit;
    if (excess <= 0.0f) {
        return this->alpha_total_deg;
    }
    float factor = 1.0f;
    if (this->flight_model == FLIGHT_MODEL_VETERAN) {
        factor = this->alpha_total_deg > 0.0f ? 0.65625f : 0.796875f;
    } else {
        factor = this->alpha_total_deg > 0.0f ? 0.328125f : 0.5f;
    }
    return copysignf(limit + excess * factor, this->alpha_total_deg);
}

float PSPlane::storesMassKg() {
    if (this->flight_model != FLIGHT_MODEL_ACE) {
        return 0.0f;
    }
    return SCJetpPlane::storesMassKg();
}

float PSPlane::sideForceFactor() {
    return 0.125f;
}

int PSPlane::systemsLeft() {
    return PSDamage::total(this->system_health);
}

void PSPlane::takeZoneDamage(const std::string &hit_zone, int points) {
    PSDamage::apply(this->object->entity, this->system_health, hit_zone, points);
}

// appelée pour chaque avion par les deux moteurs de rendu : la fumée, puis l'objet porté
void PSPlane::RenderSmoke() {
    SCJetpPlane::RenderSmoke();
    if (this->carried_entity == nullptr) {
        return;
    }
    float heading = tenthOfDegreeToRad(this->yaw + 900);
    float pitch_angle = tenthOfDegreeToRad(this->pitch);
    float roll_angle = -tenthOfDegreeToRad(this->roll);
    Matrix placement;
    placement.Identity();
    placement.translateM(this->x, this->y, this->z);
    placement.rotateM(heading, 0, 1, 0);
    placement.rotateM(pitch_angle, 0, 0, 1);
    placement.rotateM(roll_angle, 1, 0, 0);
    placement.translateM(-this->carried_offset.z, this->carried_offset.y, this->carried_offset.x);
    Vector3D position(placement.v[3][0], placement.v[3][1], placement.v[3][2]);
    this->Renderer.drawModel(this->carried_entity, position, Vector3D(heading, pitch_angle, roll_angle));
}

void PSPlane::attachCarried(RSEntity *entity, Vector3D offset) {
    this->carried_entity = entity;
    this->carried_offset = offset;
}

bool PSPlane::detachCarried() {
    bool was_carrying = this->carried_entity != nullptr;
    this->carried_entity = nullptr;
    return was_carrying;
}

void PSPlane::launchTorpedo(int hardpoint, SCMission *mission) {
    SCWeaponLoadoutHardPoint *station = this->weaps_load[hardpoint];
    if (station->nb_weap <= 0) {
        return;
    }
    Vector3D velocity = this->getWeaponIntialVector(1.0f);
    Vector3D offset = this->hardpointOffset(hardpoint);
    PSTorpedo *torpedo = new PSTorpedo();
    torpedo->mission = mission;
    torpedo->shooter = this->pilot;
    torpedo->obj = station->objct;
    torpedo->x = this->x + offset.x;
    torpedo->y = this->y + offset.y;
    torpedo->z = this->z + offset.z;
    torpedo->azimuthf = this->yaw;
    torpedo->elevationf = this->pitch;
    torpedo->vx = velocity.x;
    torpedo->vy = velocity.y;
    torpedo->vz = velocity.z;
    torpedo->weight = station->objct->weight_in_kg;
    if (!this->infinite_ammo) {
        station->nb_weap--;
    }
    mission->playEffect(SoundEffectIds::MK82_DROP, this->position);
    this->weaps_object.push_back(torpedo);
    mission->onWeaponSpawned(torpedo);
    if (this->pilot == mission->player && mission->launched_weapon == nullptr) {
        mission->launched_weapon = torpedo;
    }
}

void PSPlane::computeDrag() {
    SCJetpPlane::computeDrag();
    if (this->wrecked) {
        this->drag_force *= 2.0f;
        this->drag_vector = this->drag_vector * 2.0f;
    }
}

float PSPlane::wreckRollRate(float servoStep) {
    float drift = 2.0f * this->wreck_roll;
    float limit = (drift + 1.0f) * this->max_turn_rate_dps / 2.0f;
    float current = -(float)this->roll_speed;
    float rate = current + drift * servoStep;
    if (limit > current) {
        rate = (std::min)(rate, limit);
    } else {
        rate = (std::max)(rate, limit);
    }
    return -rate;
}

void PSPlane::onPlaneWreck(const PlaneWreckEvent &event) {
    if (event.plane != this) {
        return;
    }
    bool first = !this->wrecked;
    int airbrakes = this->spoilers;
    SCJetpPlane::onPlaneWreck(event);
    this->spoilers = airbrakes;
    if (first) {
        printf("PSPlane: %s tombe de %.0f m a %.0f m/s, moteur coupe, commandes perdues\n", this->object->member_name.c_str(), this->y, this->velocity.Length());
    }
}

Vector3D PSPlane::gunInitialVelocity(int weapon_hard_point_id) {
    auto *info = this->weaps_load[weapon_hard_point_id]->objct->tracer_info;
    if (info == nullptr) {
        return SCPlane::gunInitialVelocity(weapon_hard_point_id);
    }
    Vector3D velocity = this->getWeaponIntialVector(info->muzzle_speed);
    float jitter = info->start_jitter;
    if (jitter > 0.0f) {
        velocity.x += jitter * (2.0f * (float)std::rand() / (float)RAND_MAX - 1.0f);
        velocity.y += jitter * (2.0f * (float)std::rand() / (float)RAND_MAX - 1.0f);
        velocity.z += jitter * (2.0f * (float)std::rand() / (float)RAND_MAX - 1.0f);
    }
    Vector3D right(this->ptw.v[0][0], this->ptw.v[0][1], this->ptw.v[0][2]);
    Vector3D offset = this->hardpointOffset(weapon_hard_point_id);
    float lateral = floorf(offset.DotProduct(&right));
    return velocity - right * lateral;
}

bool PSPlane::stallsApply() {
    return this->isPlayerPlane() && this->flight_model != FLIGHT_MODEL_ROOKIE;
}

float PSPlane::stallSpeed() {
    int speed = (int)static_cast<PSEntity *>(this->object->entity)->stall_speed_ms;
    if (this->flaps > 0) {
        speed -= speed / 8;
    }
    return (float)speed;
}

bool PSPlane::liftStalled(float speed) {
    if (!this->stallsApply()) {
        return false;
    }
    return fabsf(this->alpha_total_deg) > this->stall_alpha_deg || speed < this->stallSpeed();
}

bool PSPlane::sideStalled(float speed) {
    if (fabsf(this->beta_deg) > this->stall_alpha_deg) {
        return true;
    }
    return this->stallsApply() && speed < (float)this->object->entity->jdyn->ai_speed_min;
}

bool PSPlane::attitudeFlowReversed() {
    return SCJetpPlane::attitudeFlowReversed() || (this->wing_stall != 0 && this->stallsApply());
}

void PSPlane::computeLift() {
    bool was_stalled = this->wing_stall != 0;
    SCJetpPlane::computeLift();
    if (this->on_ground) {
        this->wing_stall = 0;
    }
    bool stalled = this->wing_stall != 0;
    if (stalled != was_stalled) {
        float speed = sqrtf(this->vx * this->vx + this->vy * this->vy + this->vz * this->vz);
        printf("PSPlane: %s %s, vitesse %.1f / %.0f m/s, incidence %.1f / %.0f degres, volets %d, force laterale nulle sous %d m/s\n", this->object->member_name.c_str(), stalled ? "decroche" : "retrouve sa portance", speed, this->stallSpeed(), this->alpha_total_deg, this->stall_alpha_deg, this->flaps > 0 ? 1 : 0, (int)this->object->entity->jdyn->ai_speed_min);
    }
}

float PSPlane::groundSteeringSpeed() {
    return 25.0f;
}

void PSPlane::updateVelocity() {
    float max_speed = 2.0f * static_cast<PSEntity *>(this->object->entity)->reference_speed_ms;
    float speed = this->velocity.Length();
    if (speed > max_speed) {
        this->velocity = this->velocity * (max_speed / speed);
    }
    SCJetpPlane::updateVelocity();
}

float PSPlane::groundNoseDownSpeed() {
    return static_cast<PSEntity *>(this->object->entity)->ground_nose_down_speed_ms;
}

void PSPlane::updateGroundPitch(float gain) {
    const float tail_wheel_pitch = 10.0f;
    const float tail_wheel_margin = 0.5f;
    const float tail_wheel_speed = 20.0f;
    const float tail_wheel_rate = 0.5f;
    float speed = this->velocity.Length();
    if (speed >= tail_wheel_speed) {
        return;
    }
    float gap = tail_wheel_pitch - this->nosePitchDegrees();
    if (speed == 0.0f) {
        this->pitch_speed = 0.0f;
        if (fabsf(gap) > tail_wheel_margin) {
            this->pitch = tail_wheel_pitch * 10.0f;
            printf("PSPlane: %s a l'arret, nez a %.0f degres, rabattement du nez sous %.0f m/s\n", this->object->member_name.c_str(), tail_wheel_pitch, this->groundNoseDownSpeed());
        }
        return;
    }
    this->pitch_speed = (std::clamp)(gap * gain, -tail_wheel_rate, tail_wheel_rate);
}

void PSPlane::updateGear(float dt) {
    const float step_seconds = 25.0f / 256.0f;
    if (!this->gear_moving) {
        if ((this->wheels != 0) != this->gear_out) {
            this->gear_moving = true;
            this->gear_timer = 0.0f;
        }
        return;
    }
    if (this->gear_timer < step_seconds) {
        this->gear_timer += dt;
        return;
    }
    this->gear_timer -= step_seconds;
    const int steps = this->object->entity->gearSteps();
    if (!this->gear_out && this->wheel_index < steps) {
        this->wheel_index++;
        return;
    }
    if (this->gear_out && this->wheel_index > 0) {
        this->wheel_index--;
        return;
    }
    this->gear_moving = false;
    this->gear_out = !this->gear_out;
    printf("PSPlane: %s train %s, etape %d / %d\n", this->object->member_name.c_str(), this->gear_out ? "sorti" : "rentre", this->wheel_index, steps);
}

// Sur un pont, l'avion du joueur doit avoir le train sorti, et une inclinaison et un tangage dans les limites de son modèle de
// vol (Landing_CheckTouchdown_B1790) ; Easy Landings les saute.
bool PSPlane::gearContactAllowed() {
    if (this->wrecked) {
        return false;
    }
    float deck = 0.0f;
    SCMissionActors *carrier = static_cast<PSArea *>(this->area)->carrierUnder(this->x, this->z, deck);
    if (carrier == nullptr || (this->pilot != nullptr && carrier->team_id != this->pilot->team_id)) {
        return SCJetpPlane::gearContactAllowed();
    }
    if (!this->isPlayerPlane() || this->easy_landing) {
        return true;
    }
    if (this->wheels == 0) {
        return false;
    }
    if (fabsf(signedDegrees(this->roll)) >= this->ground_max_bank_deg) {
        return false;
    }
    float nose = signedDegrees(this->pitch);
    return nose < this->ground_max_nose_up_deg && nose > -(this->ground_max_nose_down_deg + WIRE_NOSE_DOWN_MARGIN);
}

// TypeCarrier::step (STR4395.CPP) : seul un avion du camp adverse abîme le porte-avions qu'il percute
void PSPlane::strikeCarrier() {
    if (this->pilot == nullptr || this->pilot->mission == nullptr) {
        return;
    }
    float deck = 0.0f;
    SCMissionActors *carrier = static_cast<PSArea *>(this->area)->carrierUnder(this->x, this->z, deck);
    if (carrier == nullptr || carrier->team_id == this->pilot->team_id) {
        return;
    }
    dynamic_cast<PSMission *>(this->pilot->mission)->planeStrikesShip(this->pilot, carrier);
}

void PSPlane::checkStatus() {
    bool was_crashed = this->crached;
    SCJetpPlane::checkStatus();
    if (this->crached && !was_crashed) {
        this->strikeCarrier();
    }
    if (!this->isPlayerPlane()) {
        return;
    }
    if (!this->wire_armed) {
        if (!this->on_ground && this->y > this->groundlevel + WIRE_ARM_HEIGHT) {
            this->wire_armed = true;
            printf("PSPlane: %s, cables d'arret actifs\n", this->object->member_name.c_str());
        }
        return;
    }
    if (this->on_ground && !this->crached) {
        this->catchWire();
    }
}

// L'avion posé près des câbles est ramené à 6 m/s le long de son nez ; les câbles se réarment en vol.
void PSPlane::catchWire() {
    SCMissionActors *carrier = static_cast<PSArea *>(this->area)->carrierWireAt(Vector3D(this->x, this->y, this->z), this->pilot->team_id);
    if (carrier == nullptr) {
        return;
    }
    float speed = this->velocity.Length();
    Vector3D nose(-this->attitude.v[2][0], -this->attitude.v[2][1], -this->attitude.v[2][2]);
    this->velocity = nose * WIRE_SPEED;
    this->vx = 0.0f;
    this->vy = 0.0f;
    this->vz = -WIRE_SPEED;
    this->wire_armed = false;
    printf("PSPlane: %s accroche un cable de %s#%d, vitesse %.1f -> %.1f m/s\n", this->object->member_name.c_str(), carrier->actor_name.c_str(), carrier->actor_id, speed, WIRE_SPEED);
}

bool PSPlane::keepsLiftWhenWrecked() {
    return true;
}

// DamageSys_PercentOfSystem_41595 : 100 * dégâts / points du système
int PSPlane::systemDamagePercent(const std::string &name) {
    for (auto &system : this->object->entity->sysm) {
        auto sub_system = system.second.find(name);
        if (sub_system == system.second.end() || sub_system->second == 0) {
            continue;
        }
        auto health_system = this->system_health.find(system.first);
        if (health_system == this->system_health.end()) {
            return 0;
        }
        auto health = health_system->second.find(name);
        if (health == health_system->second.end()) {
            return 0;
        }
        int damage = (int)sub_system->second - (int)health->second;
        return 100 * damage / (int)sub_system->second;
    }
    return 0;
}

// DamageSys_IsSeriouslyDamaged_41612 : moteur > 30 %, ailerons ou profondeur > 50 %
bool PSPlane::seriouslyDamaged() {
    if (this->systemDamagePercent("ENGINE") > 30) {
        return true;
    }
    if (this->systemDamagePercent("AILERON") > 50) {
        return true;
    }
    return this->systemDamagePercent("ELEVATOR") > 50;
}

// DamageSys_IsCriticallyDamaged_41658 : moteur, ailerons ou profondeur > 90 %
bool PSPlane::criticallyDamaged() {
    if (this->systemDamagePercent("ENGINE") > 90) {
        return true;
    }
    if (this->systemDamagePercent("AILERON") > 90) {
        return true;
    }
    return this->systemDamagePercent("ELEVATOR") > 90;
}

float PSPlane::stickSide(int full) const {
    return this->stick_normalized ? this->stick_norm_x : (float)this->control_stick_x / (float)full;
}

float PSPlane::stickHeight(int full) const {
    return this->stick_normalized ? this->stick_norm_y : (float)this->control_stick_y / (float)full;
}
