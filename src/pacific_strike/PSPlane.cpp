#include "PSPlane.h"
#include "PSArea.h"

PSPlane::PSPlane(float LmaxDEF, float LminDEF, float Fmax, float Smax, float ELEVF_CSTE, float ROLLFF_CSTE, float s, float W, float fuel_weight, float Mthrust, float b, float ie_pi_AR, int MIN_LIFT_SPEED, RSArea *area, float x, float y, float z) : SCJetpPlane(LmaxDEF, LminDEF, Fmax, Smax, ELEVF_CSTE, ROLLFF_CSTE, s, W, fuel_weight, Mthrust, b, ie_pi_AR, MIN_LIFT_SPEED, area, x, y, z) {
    this->gun_firing = true;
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
    if (this->fuel_kg <= 0.0f) {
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
    // SCPlane::launchDirect place deja le projectile au point d'emport (SCPlane::hardpointOffset)
    this->launchDirect(hardpoint, target, mission);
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
    int slot = this->weaponTimerSlot(launcher);
    this->gun_firing = true;
    if (slot < 0 || this->weapon_timers[slot] > 0.0f) {
        return;
    }
    if (launcher->wdat->launch_class == 13) {
        for (int i = 0; i < (int)this->weaps_load.size(); i++) {
            SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
            if (station == nullptr || station->objct != launcher || station->hpts_type != selected->hpts_type || station->nb_weap <= 0) {
                continue;
            }
            this->launchFromHardpoint(i, target, mission);
        }
    } else if (launcher->wdat->launch_class == 9) {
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
    station->position = Vector3D((float)this->object->entity->hpts[hardpoint]->x, (float)this->object->entity->hpts[hardpoint]->y, (float)this->object->entity->hpts[hardpoint]->z);
    station->hud_pos.x = 0;
    station->hud_pos.y = 0;
    this->weaps_load[hardpoint] = station;
    return loaded;
}


void PSPlane::InitLoadout() {
    std::vector<HPTS *> &hardpoints = this->object->entity->hpts;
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
    float trim = this->wing_incidence_deg;
    if (this->flaps > 0) {
        trim += this->flap_lift_increment_deg;
    }
    return (std::max)(this->alpha_deg, -trim);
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

bool PSPlane::gearContactAllowed() {
    float deck = 0.0f;
    if (static_cast<PSArea *>(this->area)->carrierDeckAt(this->x, this->z, deck)) {
        return true;
    }
    return SCJetpPlane::gearContactAllowed();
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
