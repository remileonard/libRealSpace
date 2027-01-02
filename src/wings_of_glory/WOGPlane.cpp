//
//  WOGPlane.cpp
//  libRealSpace

#include "WOGPlane.h"
#include "WOGState.h"
#include "WOGArea.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGProf.h"
#include "../engine/gametimer.h"
#include "../engine/RSMixer.h"
#include <algorithm>
#include <cmath>

namespace {
const float RAD_TO_DEG = 57.29578f;
const float G_SI = 9.797f;
const float HORSEPOWER_FT_LBF_S = 550.0f;
const float LBF_TO_N = 4.445f;
const float M_TO_FT = 3.277f;
const float THRUST_MIN_SPEED_MS = 20.0f;
const float POWER_BONUS_REFERENCE_HP = 70.0f;
const float POWER_BONUS_REFERENCE = 0.5f;
const float POWER_BONUS_OTHER = 0.125f;
const float LIFT_ALPHA_MARGIN_DEG = 6.0f;
const float STALL_MIN_ALTITUDE_M = 5.0f;
const float DRAG_ALPHA_MARGIN_DEG = 5.0f;
const float GROUND_FRICTION_NOTCH = 5.0f;
const float GROUND_FRICTION_HIGH = 0.5f;
const float GROUND_FRICTION_LOW = 4.0f;
const float NEGATIVE_G_FACTOR = -0.796875f;
// Aero_SumForces_764C0 : son 12 au plus toutes les 3 s (mov dword ptr [0xafff4], 0x300) ; fonction 39BB8h : son 13 rejoué au sol
// toutes les 2,75 s (cmp dword ptr [0xaf68c], 0x2c0) au-dessus de 2 m/s (cmp dword ptr [ebp - 0x28], 0x200)
const float STRUCTURE_SOUND_INTERVAL_S = 3.0f;
const float ROLLING_SOUND_INTERVAL_S = 2.75f;
const float ROLLING_SOUND_MIN_SPEED_MS = 2.0f;
// Music_RequestTune_6769C : morceau 5 (moteur en feu, ailes arrachées, abattu)
const int TUNE_DISASTER = 5;
// clé d'un son tenu de DIGITAL.PAK dans le mixeur, distincte des séquences XMIDI et des clés de SCMission::vocKey
const int DIGITAL_HELD_KEY_BASE = -1000;
// sons tenus du moteur (POSSND.CPP) : vitesses en m/s, distances en mètres, fréquences en Hz
const float DIGITAL_RATE_HZ = 11025.0f;
const float ENGINE_SOUND_SPEED = 44.0f;
const float WINDMILL_SOUND_SPEED = 25.0f;
const float ENGINE_RATE_PER_MS = 40.0f;
const float ENGINE_SLOW_PITCH_FACTOR = 0.125f;
const float ENGINE_RPM_RANGE = 150.0f;
const float ENGINE_RPM_RATE_HZ = 800.0f;
const float ENGINE_MIN_PITCH = 0.1f;
const float ENGINE_MAX_PITCH = 2.0f;
const float ENGINE_NEAR_DISTANCE = 50.0f;
const float ENGINE_FADE_DISTANCE = 750.0f;
const float ENGINE_REACH = 5000.0f;
const float WINDMILL_NEAR_DISTANCE = 10.0f;
const float WINDMILL_FADE_DISTANCE = 250.0f;
const float WINDMILL_REACH = 1000.0f;
const float STRUCTURE_DAMAGE_FRACTION = 0.8984375f;
const float FUEL_LEAK_TANK = 0.03515625f;
const float FUEL_LEAK_LINE = 0.03515625f;
// fuites d'huile en part du réservoir par seconde
const float OIL_LEAK_LINE = 0.00390625f;
const float OIL_LEAK_ENGINE = 0.0390625f;
const float OIL_LEAK_ENGINE_THRESHOLD = 0.25f;
// moteur sans huile (PhysicsTicks_789EC) : degrés gagnés par seconde à pleins gaz, perdus par seconde gaz coupés
const float ENGINE_HEAT_PER_S = 10.0f;
const float ENGINE_COOL_PER_S = 1.0f;
const float ENGINE_OVERHEAT_TEMPERATURE = 75.0f;
const float ENGINE_FIRE_TEMPERATURE = 100.0f;
const float ENGINE_MAX_TEMPERATURE = 150.0f;
// un tirage par seconde : une chance sur 4 de prendre feu, puis part de résistance perdue par l'élément touché
const float FIRE_DRAW_INTERVAL_S = 1.0f;
const int ENGINE_FIRE_ODDS = 4;
const float FIRE_DAMAGE_FRACTION = 0.18f;
const char *const FIRE_COMPONENTS[] = {
    "TWING",
    "MWING",
    "BWING",
    "ELEVATOR"
};
const size_t FIRE_COMPONENT_COUNT = sizeof(FIRE_COMPONENTS) / sizeof(FIRE_COMPONENTS[0]);
// fumée d'un avion touché : modèle 9 à 10 % de dégâts, un modèle de plus tous les 5 %, jusqu'au modèle 16 ; en feu : modèle 5
const int SMOKE_FIRST_PERCENT = 10;
const int SMOKE_PERCENT_STEP = 5;
const int SMOKE_FIRST_MODEL = 9;
const int SMOKE_LAST_MODEL = 16;
const int SMOKE_FIRE_MODEL = 5;
const float DAMAGE_GAIN_SCALE = 0.75f;
const float DAMAGE_GAIN_FLOOR = 0.25f;
const float SERVO_SQRT_GAIN = 2.0f;
const float SERVO_ACCEL_GAIN = 3.0f;
const float NOSE_UP_HOLD_DEG = 2.5f;
const float SPIN_DURATION_S = 1.0f;
const float SPIN_YAW_FACTOR = 16.0f;
const float SPIN_ROLL_FACTOR = 0.25f;
const float SPIN_COUPLING_SCALE = 256.0f;
const float STALL_DIHEDRAL_SCALE = 65536.0f;
const float GYROSCOPIC_FACTOR = 2.0f;
const uint8_t WEAPON_SYNCHRONIZED_GUN = 12;
const uint8_t WEAPON_LEWIS_GUN = 14;
const uint8_t WEAPON_ROCKET = 13;
const uint8_t WEAPON_BOMB = 6;
const uint8_t LAUNCH_ROCKET = 8;
const uint8_t LAUNCH_BOMB = 9;
const uint8_t LAUNCH_GUN = 13;
const int HARDPOINT_GUN = 0;
const int HARDPOINT_BOMB = 2;
const int HARDPOINT_ROCKET = 4;
const int BOMB_CAPACITY = 1;
const int ROCKET_CAPACITY = 6;
const int MAX_PROJECTILES_GUN = 190;
const int MAX_PROJECTILES_ROCKET = 170;
const int AI_GUN_RANDOM_DIVISOR = 500;
const int ROCKET_RANDOM_DIVISOR = 1000;
const int RANDOM_RANGE = 32768;
const float GUN_HEAT_MIN = 1.0f;
const float GUN_HEAT_MAX = 95.0f;
const float GUN_HEAT_PER_SHOT = 0.328125f;
const float GUN_COOL_PER_S = 1.17f;
const int JAM_PERCENT = 100;
const float DEFAULT_BULLET_SPEED = 1000.0f;
const int SHOOTER_ANY = 0;
const int SHOOTER_PLAYER = 1;
const int SHOOTER_OTHERS = 2;
const float AI_STICK_FULL_SCALE = 16.0f;
const float GROUND_YAW_DIVISOR = 4.0f;
const float GROUND_ATTITUDE_RATE_DPS = 25.0f;
const uint8_t LANDABLE_GROUND_1 = 1;
const uint8_t LANDABLE_GROUND_2 = 2;
const uint8_t LANDABLE_RANGE_1_MIN = 174;
const uint8_t LANDABLE_RANGE_1_MAX = 179;
const uint8_t LANDABLE_RANGE_2_MIN = 224;
const uint8_t LANDABLE_RANGE_2_MAX = 241;
const uint8_t LANDABLE_GROUND_3 = 248;

const char *const WING_COMPONENTS[] = {
    "TWING",
    "MWING",
    "BWING"
};
const size_t WING_COMPONENT_COUNT = 3;
const char *const STRUCTURE_COMPONENTS[] = {
    "TWING",
    "MWING",
    "BWING",
    "ELEVATOR",
    "RUDDER",
    "AILERON"
};
const size_t STRUCTURE_COMPONENT_COUNT = 6;
}

WOGPlane::WOGPlane(RSArea *area, MISN_PART *part) : SCJetpPlane(area, part) {
    for (int i = 0; i < GUN_KINDS; i++) {
        this->gun_heat[i] = GUN_HEAT_MIN;
        this->gun_jammed[i] = false;
    }
    this->loadFromWOGEntity();
}

void WOGPlane::loadFromWOGEntity() {
    WOGEntity *entity = dynamic_cast<WOGEntity *>(this->object->entity);
    if (entity == nullptr || entity->wog_jdyn == nullptr) {
        printf("WOGPlane: %s sans JDYN de Wings of Glory\n", this->object->member_name.c_str());
        return;
    }
    this->wog_jdyn = entity->wog_jdyn;
    this->horsepower = entity->horsepower;
    this->power_w = entity->horsepower * HORSEPOWER_FT_LBF_S * LBF_TO_N / M_TO_FT;
    this->fuel_capacity_kg = this->wog_jdyn->fuel_kg;
    this->fuel_kg = this->wog_jdyn->fuel_kg;
    this->fuel = (int)this->fuel_kg;
    this->oil = this->wog_jdyn->oil;
    this->sfc = 0.0f;
    this->max_turn_rate_dps = this->wog_jdyn->max_roll_rate_dps;
    this->stall_alpha_deg = (float)this->wog_jdyn->stall_alpha_deg;
    this->control_speed_ms = this->wog_jdyn->roll_reference_speed_ms;
    this->rate_limit_dps = this->wog_jdyn->roll_accel_dps2;
    this->updateMass();
    this->wog_loaded = true;
    printf("WOGPlane: %s, %.0f kg, %.0f ch, %.1f kg de carburant\n", this->object->member_name.c_str(), this->mass_kg, this->horsepower, this->fuel_kg);
}

// vitesse où la portance à l'incidence de décrochage (champs 8, 17 et 18 de JDYN) égale le poids, à l'altitude de l'avion
float WOGPlane::stallSpeed() {
    if (!this->wog_loaded) {
        return 0.0f;
    }
    this->updateMass();
    float stall = (float)this->wog_jdyn->stall_alpha_deg;
    float coefficient = this->wog_jdyn->lift_slope * stall + this->wog_jdyn->lift_at_zero;
    float speed = sqrtf(2.0f * this->mass_kg * G_SI / (this->airDensity(this->y) * coefficient * this->wog_gain_wing));
    printf("WOGPlane: %s, vitesse de decrochage %.1f m/s (%.0f noeuds) : %.0f kg, coefficient %.2f a %.0f degres, %.0f m\n", this->object->member_name.c_str(), speed, speed * 1.944f, this->mass_kg, coefficient, stall, this->y);
    return speed;
}

bool WOGPlane::isPlayer() {
    return this->pilot != nullptr && this->pilot->actor_name == "PLAYER";
}

// options du panneau du vol (WOGState::flight_options, octets de la structure BCC40h) déjà reliées au modèle de vol :
// BCC60h décrochage réaliste, BCC61h atterrissage facile, BCC66h enrayage, BCC67h puissance augmentée, BCC68h casse de
// structure (analysis/wings/WOG_OPTIONS.md § 3)
void WOGPlane::readFlightOptions() {
    const uint8_t *options = WOGState::getInstance().flight_options;
    this->option_realistic_stall = options[32] != 0;
    this->option_easy_landing = options[33] != 0;
    this->option_gun_jam = options[38] != 0;
    this->option_power_bonus = options[39] != 0;
    this->option_structural_damage = options[40] != 0;
}

float WOGPlane::fuelFraction() {
    if (this->fuel_capacity_kg <= 0.0f) {
        return 0.0f;
    }
    return this->fuel_kg / this->fuel_capacity_kg;
}

float WOGPlane::throttleFraction() {
    return (this->thrust / 10) / 10.0f;
}

float WOGPlane::signedTenths(float tenths) {
    float value = fmodf(tenths, 3600.0f);
    if (value > 1800.0f) {
        value -= 3600.0f;
    }
    if (value < -1800.0f) {
        value += 3600.0f;
    }
    return value / 10.0f;
}

float WOGPlane::componentHealth(const char *const *names, size_t count, bool &found) {
    float current = 0.0f;
    float initial = 0.0f;
    found = false;
    for (auto &system : this->object->entity->sysm) {
        for (auto &sub_system : system.second) {
            bool match = false;
            for (size_t i = 0; i < count; i++) {
                if (sub_system.first == names[i]) {
                    match = true;
                }
            }
            if (!match) {
                continue;
            }
            found = true;
            initial += (float)sub_system.second;
            auto health_system = this->system_health.find(system.first);
            if (health_system == this->system_health.end() || health_system->second.find(sub_system.first) == health_system->second.end()) {
                current += (float)sub_system.second;
            } else {
                current += (float)health_system->second[sub_system.first];
            }
        }
    }
    if (initial <= 0.0f) {
        return 1.0f;
    }
    return current / initial;
}

bool WOGPlane::componentDamaged(const char *name) {
    bool found = false;
    const char *names[] = {
        name
    };
    float health = this->componentHealth(names, 1, found);
    return found && health < 1.0f;
}
bool WOGPlane::componentDestroyed(const char *name) {
    bool found = false;
    const char *names[] = {
        name
    };
    float health = this->componentHealth(names, 1, found);
    return found && health <= 0.0f;
}

void WOGPlane::updateWOGDamageGains() {
    bool found = false;
    this->fuel_leak_kg_s = 0.0f;
    this->oil_leak = 0.0f;
    this->wog_gain_engine = 1.0f;
    this->wog_gain_wing = 1.0f;
    this->wog_gain_elevator = 1.0f;
    this->wog_gain_rudder = 1.0f;
    this->wog_gain_aileron = 1.0f;

    const char *fuel[] = {
        "FUEL"
    };
    float fuelHealth = this->componentHealth(fuel, 1, found);
    if (found && fuelHealth < 1.0f) {
        this->fuel_leak_kg_s = FUEL_LEAK_TANK * (1.0f - fuelHealth);
    }
    if (this->componentDamaged("FUELLINE")) {
        this->fuel_leak_kg_s += FUEL_LEAK_LINE;
    }

    const char *rudder[] = {
        "RUDDER"
    };
    float rudderHealth = this->componentHealth(rudder, 1, found);
    if (found && rudderHealth < 1.0f) {
        this->wog_gain_rudder = rudderHealth;
    }
    const char *elevator[] = {
        "ELEVATOR"
    };
    float elevatorHealth = this->componentHealth(elevator, 1, found);
    if (found && elevatorHealth < 1.0f) {
        this->wog_gain_elevator = elevatorHealth;
    }
    const char *aileron[] = {
        "AILERON"
    };
    float aileronHealth = this->componentHealth(aileron, 1, found);
    if (found && aileronHealth < 1.0f) {
        this->wog_gain_aileron = aileronHealth;
    }
    float wingHealth = this->componentHealth(WING_COMPONENTS, WING_COMPONENT_COUNT, found);
    if (found && wingHealth < 1.0f) {
        this->wog_gain_wing = DAMAGE_GAIN_SCALE * wingHealth + DAMAGE_GAIN_FLOOR;
    }

    if (this->componentDestroyed("OILLINE")) {
        this->oil_leak += OIL_LEAK_LINE;
    }
    const char *engine[] = {
        "ENGINE"
    };
    float engineHealth = this->componentHealth(engine, 1, found);
    if (found && engineHealth < 1.0f) {
        float engineDamage = 1.0f - engineHealth;
        // le code prend FixMul(1, dégâts) : la partie entière des dégâts
        if (engineDamage > OIL_LEAK_ENGINE_THRESHOLD) {
            this->oil_leak += OIL_LEAK_ENGINE * floorf(engineDamage);
        }
        if (engineHealth <= 0.0f) {
            this->wog_gain_engine = 0.0f;
        } else {
            this->wog_gain_engine = DAMAGE_GAIN_SCALE * engineHealth + DAMAGE_GAIN_FLOOR;
        }
    }
}

void WOGPlane::computeThrust() {
    if (!this->wog_loaded) {
        SCJetpPlane::computeThrust();
        return;
    }
    float speed = this->velocity.Length();
    float thrust = 0.0f;
    if (speed > THRUST_MIN_SPEED_MS) {
        thrust = this->power_w / speed;
    } else {
        thrust = this->power_w / THRUST_MIN_SPEED_MS;
    }
    thrust *= this->throttleFraction();
    if (thrust < 0.0f) {
        thrust = 0.0f;
    }
    if (this->option_power_bonus && this->isPlayer()) {
        if (this->horsepower == POWER_BONUS_REFERENCE_HP) {
            thrust += thrust * POWER_BONUS_REFERENCE;
        } else {
            thrust += thrust * POWER_BONUS_OTHER;
        }
    }
    thrust *= this->wog_gain_engine;
    if (this->fuel_kg <= 0.0f || this->oil <= 0.0f) {
        thrust = 0.0f;
    }
    this->thrust_force = thrust;
    this->thrust_vector = Vector3D(0.0f, 0.0f, -thrust);
}

void WOGPlane::computeLift() {
    if (!this->wog_loaded) {
        SCJetpPlane::computeLift();
        return;
    }
    float V = sqrtf(this->vx * this->vx + this->vy * this->vy + this->vz * this->vz);
    if (V < 0.5f) {
        this->alpha_deg = 0.0f;
        this->beta_deg = 0.0f;
        this->alpha_eff_deg = 0.0f;
        this->ae = 0.0f;
        this->dynamic_pressure = 0.0f;
        this->lift_force = 0.0f;
        this->lift_vector = Vector3D(0.0f, 0.0f, 0.0f);
        this->side_vector = Vector3D(0.0f, 0.0f, 0.0f);
        this->wing_stall = 0;
        return;
    }
    this->alpha_deg = -RAD_TO_DEG * (this->vy / V);
    this->beta_deg = -RAD_TO_DEG * (this->vx / V);
    this->dynamic_pressure = 0.5f * this->airDensity(this->y) * V * V;

    float stall = (float)this->wog_jdyn->stall_alpha_deg;
    float limit = stall + LIFT_ALPHA_MARGIN_DEG;
    float alpha = this->alpha_deg + FIXED_INCIDENCE_DEG;
    bool player = this->isPlayer();

    bool hardStall = false;
    if (this->option_realistic_stall && player) {
        if (fabsf(alpha) > limit && this->y > STALL_MIN_ALTITUDE_M) {
            hardStall = true;
            if (!this->stalled && !this->structure_broken) {
                printf("WOGPlane: Stalling\n");
            }
        } else if (this->stalled && !this->structure_broken) {
            printf("WOGPlane: Recovered From Stall\n");
        }
    }
    this->stalled = hardStall;
    this->wing_stall = hardStall ? 1 : 0;

    Vector3D lift(0.0f, 0.0f, 0.0f);
    if (!hardStall) {
        alpha = (std::clamp)(alpha, -limit, limit);
        if (alpha > stall) {
            alpha = stall + (stall - alpha) / 2.0f;
        } else if (alpha < -stall) {
            alpha = -2.0f * stall - alpha;
        }
        float coefficient = this->wog_jdyn->lift_slope * alpha + this->wog_jdyn->lift_at_zero;
        this->lift_force = coefficient * this->dynamic_pressure * this->wog_gain_wing;
        Vector3D direction(0.0f, -this->vz, this->vy);
        direction.Normalize();
        lift = direction * this->lift_force;
    } else {
        this->lift_force = 0.0f;
    }
    this->alpha_eff_deg = alpha;
    this->ae = alpha;
    this->lift_vector = lift;
    Vector3D side(0.0f, 0.0f, 0.0f);
    bool sideStall = this->option_realistic_stall && player && fabsf(this->beta_deg) > limit;
    if (!sideStall) {
        float sideForce = (this->wog_jdyn->lift_at_zero / 8.0f) * this->beta_deg * this->dynamic_pressure;
        Vector3D direction(-this->vz, 0.0f, this->vx);
        direction.Normalize();
        side = direction * sideForce;
    }
    this->side_vector = side;
    this->Lmax = stall;
    this->Lmin = -stall;
}

void WOGPlane::computeDrag() {
    if (!this->wog_loaded) {
        SCJetpPlane::computeDrag();
        return;
    }
    float limit = (float)this->wog_jdyn->stall_alpha_deg + DRAG_ALPHA_MARGIN_DEG;
    float alpha = this->alpha_deg + FIXED_INCIDENCE_DEG;
    if (alpha > 90.0f) {
        alpha -= 180.0f;
    } else if (alpha < -90.0f) {
        alpha += 180.0f;
    }
    alpha = (std::clamp)(alpha, -limit, limit);
    float beta = this->beta_deg;
    if (beta > 90.0f) {
        beta -= 180.0f;
    } else if (beta < -90.0f) {
        beta += 180.0f;
    }
    beta = (std::clamp)(beta, -limit, limit);

    float k = this->wog_jdyn->incidence_drag_k;
    float alphaTerm = k + k * fabsf(alpha) / 2.0f + k * alpha * alpha / 16.0f;
    float betaTerm = k + k * fabsf(beta) / 2.0f + k * beta * beta / 16.0f;
    this->Cd = alphaTerm + betaTerm / 8.0f + this->parasite_drag;
    this->drag_force = this->Cd * this->dynamic_pressure;

    if (this->on_ground) {
        float friction = this->wog_jdyn->ground_friction_n;
        if ((float)(this->thrust / 10) > GROUND_FRICTION_NOTCH) {
            friction *= GROUND_FRICTION_HIGH;
        } else {
            friction *= GROUND_FRICTION_LOW;
        }
        float forwardSpeed = -this->vz;
        if (forwardSpeed >= 0.0f && forwardSpeed < 1.0f) {
            friction *= forwardSpeed;
        }
        this->drag_force += friction;
    }

    float V = sqrtf(this->vx * this->vx + this->vy * this->vy + this->vz * this->vz);
    if (V > 0.01f) {
        Vector3D direction(this->vx / V, this->vy / V, this->vz / V);
        this->drag_vector = direction * (-this->drag_force);
    } else {
        this->drag_vector = Vector3D(0.0f, 0.0f, 0.0f);
    }
}

void WOGPlane::processInput() {
    if (!this->wog_loaded) {
        SCJetpPlane::processInput();
        return;
    }
    float dt = GameTimer::getInstance().getDeltaTime();
    if (dt <= 0.0f) {
        return;
    }
    float refY = 150.0f;
    float refX = 200.0f;
    RSScreen &scr = RSScreen::instance();
    if (scr.height > 2) {
        refY = scr.height / 2.0f;
    }
    if (scr.width > 2) {
        refX = scr.width / 2.0f;
    }
    this->elevator = (std::clamp)(-(this->control_stick_y / refY), -1.0f, 1.0f);
    this->rollers = (std::clamp)(-(this->control_stick_x / refX), -1.0f, 1.0f);
    if (this->stick_normalized) {
        this->elevator = (std::clamp)(-this->stick_norm_y, -1.0f, 1.0f);
        this->rollers = (std::clamp)(-this->stick_norm_x, -1.0f, 1.0f);
    }
    this->limitAIStick();
    float pedal = (std::clamp)(this->rudder / 10.0f, -1.0f, 1.0f);
    float V = sqrtf(this->vx * this->vx + this->vy * this->vy + this->vz * this->vz);
    bool player = this->isPlayer();
    float bankDeg = this->signedTenths(this->roll);
    float pitchDeg = this->signedTenths(this->pitch);
    float alphaCommand = -this->elevator * (float)this->wog_jdyn->max_alpha_command_deg * this->wog_gain_elevator;
    
    if (this->option_gyroscopic && player && !this->on_ground) {
        float cosBank = cosf(bankDeg / RAD_TO_DEG);
        float cosPitch = cosf(pitchDeg / RAD_TO_DEG);
        alphaCommand += GYROSCOPIC_FACTOR * this->wog_jdyn->gyroscopic * cosBank * cosBank * cosPitch;
    }
    this->alpha_command_deg = alphaCommand;

    float betaCommand = pedal * (float)this->wog_jdyn->max_beta_command_deg * this->wog_gain_rudder;
    if (this->option_coupling && player) {
        betaCommand -= this->roll_speed * this->wog_jdyn->roll_yaw_coupling;
    }

    float qServo = this->dynamic_pressure * this->stability_gain / 100.0f;
    if (qServo < 0.0f) {
        qServo = 0.0f;
    }
    float maxAccel = SERVO_ACCEL_GAIN * qServo;

    float errPitch = alphaCommand - this->alpha_deg;
    if (player && errPitch > 0.0f) {
        errPitch = (std::max)(errPitch - NOSE_UP_HOLD_DEG, 0.0f);
    }
    float targetPitchRate = copysignf(SERVO_SQRT_GAIN * sqrtf(qServo * fabsf(errPitch)), errPitch);
    this->pitch_speed += (std::clamp)(targetPitchRate - this->pitch_speed, -maxAccel, maxAccel) * dt;

    float errYaw = betaCommand - this->beta_deg;
    float targetYawRate = copysignf(SERVO_SQRT_GAIN * sqrtf(qServo * fabsf(errYaw)), errYaw);
    
    targetYawRate = -targetYawRate;
    this->yaw_speed += (std::clamp)(targetYawRate - this->yaw_speed, -maxAccel, maxAccel) * dt;

    float rollTarget = this->maxRollRate() * this->rollers * this->wog_gain_aileron;
    float rollLimit = this->wog_jdyn->roll_accel_dps2;
    if (player && !this->on_ground) {
        if (!this->stalled) {
            this->spin_timer = 0.0f;
        } else if (this->spin_timer < SPIN_DURATION_S) {
            this->spin_timer += dt;
            rollTarget = rollTarget - SPIN_YAW_FACTOR * this->yaw_speed + this->roll_speed * SPIN_ROLL_FACTOR;
        }
    } else {
        this->spin_timer = 0.0f;
    }
    if (!this->on_ground && this->option_coupling) {
        float dihedral = this->vx * this->wog_jdyn->dihedral;
        if (this->stalled) {
            dihedral *= STALL_DIHEDRAL_SCALE;
            float spin = this->roll_speed;
            float spinLimit = this->wog_jdyn->max_roll_rate_dps / 4.0f;
            if (spin > spinLimit) {
                spin = spinLimit;
            }
            dihedral += spin * this->wog_jdyn->roll_yaw_coupling * SPIN_COUPLING_SCALE;
        }
        rollTarget -= dihedral;
    }
    if (!this->on_ground && this->option_engine_torque) {
        float throttle = this->throttleFraction();
        float margin = throttle * this->wog_jdyn->torque_roll_margin;
        if (rollTarget < 0.0f) {
            rollLimit -= margin;
        } else {
            rollLimit += margin;
        }
        rollTarget += throttle * this->wog_jdyn->torque_roll;
    }
    if (this->on_ground) {
        float levelRate = this->wog_jdyn->max_roll_rate_dps;
        this->roll_speed = (std::clamp)(-bankDeg / dt, -levelRate, levelRate);
        float steer = pedal;
        if (steer == 0.0f) {
            steer = this->rollers;
        }
        this->yaw_speed = steer * V / GROUND_YAW_DIVISOR;
        if (V < this->wog_jdyn->ground_attitude_speed_ms) {
            float diff = this->wog_jdyn->ground_attitude_deg - pitchDeg;
            this->pitch_speed = (std::clamp)(diff / dt, -GROUND_ATTITUDE_RATE_DPS, GROUND_ATTITUDE_RATE_DPS);
        }
    } else {
        this->roll_speed += (std::clamp)(rollTarget - this->roll_speed, -rollLimit, rollLimit) * dt;
    }

    this->elevation_speedf = this->pitch_speed;
    this->azimuth_speedf = this->yaw_speed;
}

void WOGPlane::limitAIStick() {
    if (this->pilot == nullptr || this->isPlayer()) {
        return;
    }
    WOGIntel *intel = WOGMission::intelOf(this->pilot->mission);
    if (intel == nullptr) {
        return;
    }
    int skill = WOGProf::skillClassOf(this->pilot->profile);
    float pitchLimit = intel->pitch_stick[skill] / AI_STICK_FULL_SCALE;
    float rollLimit = intel->roll_stick[skill] / AI_STICK_FULL_SCALE;
    this->elevator = (std::clamp)(this->elevator, -pitchLimit, pitchLimit);
    this->rollers = (std::clamp)(this->rollers, -rollLimit, rollLimit);
}

void WOGPlane::checkStructure() {
    float speed = this->velocity.Length();
    float maxG = (float)this->wog_jdyn->max_g;
    float load = (this->lift_force * this->inverse_mass) / G_SI;
    if (this->isPlayer()) {
        this->checkStructureSound(load, maxG);
    }
    if (this->option_structural_damage && this->isPlayer() && !this->structure_broken) {
        if (speed > this->wog_jdyn->never_exceed_speed_ms || load > maxG || load < NEGATIVE_G_FACTOR * maxG) {
            this->breakStructure();
        }
        return;
    }
    float limit = this->wog_jdyn->never_exceed_speed_ms;
    if (this->structure_broken) {
        limit *= 2.0f;
    }
    if (speed > limit && speed > 0.0f) {
        this->velocity = this->velocity * (limit / speed);
    }
}

// dégâts d'un élément : part de sa résistance, 1 point au moins
void WOGPlane::damageComponent(const char *name, float fraction) {
    for (auto &system : this->object->entity->sysm) {
        for (auto &sub_system : system.second) {
            if (sub_system.first != name) {
                continue;
            }
            float strength = (float)sub_system.second;
            float damage = floorf(strength * fraction);
            if (damage < 1.0f) {
                damage = 1.0f;
            }
            auto &health = this->system_health[system.first];
            if (health.find(sub_system.first) == health.end()) {
                health[sub_system.first] = sub_system.second;
            }
            float current = (float)health[sub_system.first];
            if (current <= damage) {
                health[sub_system.first] = 0;
            } else {
                health[sub_system.first] = (uint16_t)(current - damage);
            }
        }
    }
}

void WOGPlane::breakStructure() {
    for (size_t i = 0; i < STRUCTURE_COMPONENT_COUNT; i++) {
        this->damageComponent(STRUCTURE_COMPONENTS[i], STRUCTURE_DAMAGE_FRACTION);
    }
    this->structure_broken = true;
    printf("WOGPlane: Your Wings Tear\n");
    this->playDigital(WOGSound::WINGS_TEAR, "ailes arrachees");
    this->requestTune(TUNE_DISASTER, "ailes arrachees");
}

// Fonction 789ECh et Aero_SumForces_764C0 : joue un son de DIGITAL.PAK à la position de l'avion, volume selon la distance à
// la caméra
void WOGPlane::playDigital(WOGSound::DigitalEffect effect, const char *reason) {
    WOGSound *sound = dynamic_cast<WOGSound *>(&RSSound::getInstance());
    if (sound == nullptr) {
        return;
    }
    MemSound *digital = sound->digital(effect);
    if (digital == nullptr) {
        printf("WOGPlane: son %d absent (%s)\n", (int)effect, reason);
        return;
    }
    Vector3D position(this->x, this->y, this->z);
    float distance = (position - SCRenderer::getInstance().getCamera()->getPosition()).Length();
    printf("WOGPlane: %s, son %d (%s), distance %.0f m\n", this->object->member_name.c_str(), (int)effect, reason, distance);
    RSMixer::getInstance().playEffectAt(-1, digital->data, digital->size, position, distance);
}

// son tenu par l'avion (tir de la Lewis) : relancé quand il a fini, sinon position et volume mis à jour
void WOGPlane::playDigitalHeld(WOGSound::DigitalEffect effect) {
    WOGSound *sound = dynamic_cast<WOGSound *>(&RSSound::getInstance());
    if (sound == nullptr) {
        return;
    }
    MemSound *digital = sound->digital(effect);
    if (digital == nullptr) {
        return;
    }
    Vector3D position(this->x, this->y, this->z);
    float distance = (position - SCRenderer::getInstance().getCamera()->getPosition()).Length();
    RSMixer::getInstance().playOrUpdateEffectAt(DIGITAL_HELD_KEY_BASE - (int)effect, digital->data, digital->size, this, position, distance);
}

void WOGPlane::requestTune(int tune, const char *reason) {
    if (!this->isPlayer() || this->pilot == nullptr) {
        return;
    }
    WOGMission *mission = dynamic_cast<WOGMission *>(this->pilot->mission);
    if (mission == nullptr) {
        return;
    }
    mission->requestTune(tune, reason);
}

// Aero_SumForces_764C0 (joueur) : son 12 quand le facteur de charge atteint la moitié du maximum (champ 21 de JDYN) sans
// diminuer, au plus toutes les 3 s
void WOGPlane::checkStructureSound(float load, float maxG) {
    float dt = GameTimer::getInstance().getDeltaTime();
    this->structure_sound_timer -= dt;
    float current = fabsf(load);
    if (current >= this->last_load && current >= maxG / 2.0f && this->structure_sound_timer <= 0.0f) {
        printf("WOGPlane: facteur de charge %.2f (maximum %.0f)\n", load, maxG);
        this->playDigital(WOGSound::STRUCTURE_LOAD, "structure sous charge");
        this->structure_sound_timer = STRUCTURE_SOUND_INTERVAL_S;
    }
    this->last_load = current;
}

// Fonction 39BB8h : au sol, au-dessus de 2 m/s, son 13 toutes les 2,75 s
void WOGPlane::checkRollingSound() {
    float speed = this->velocity.Length();
    if (speed <= ROLLING_SOUND_MIN_SPEED_MS) {
        return;
    }
    if (this->rolling_sound_timer >= ROLLING_SOUND_INTERVAL_S) {
        this->playDigital(WOGSound::TOUCH_DOWN, "roulage");
        this->rolling_sound_timer = 0.0f;
        return;
    }
    this->rolling_sound_timer += GameTimer::getInstance().getDeltaTime();
}

bool WOGPlane::landableGround() {
    WOGArea *wogArea = dynamic_cast<WOGArea *>(this->area);
    if (wogArea == nullptr) {
        return true;
    }
    int column = (int)floorf(this->x / WOGArea::GRID_STEP + WOGArea::GRID_SIDE / 2);
    int row = (int)floorf(this->z / WOGArea::GRID_STEP + WOGArea::GRID_SIDE / 2);
    uint8_t ground = 0;
    uint8_t texture = 0;
    if (!wogArea->gridCell(row, column, ground, texture)) {
        return false;
    }
    uint8_t type = texture;
    if (texture == WOGArea::NO_TEXTURE) {
        type = ground & 0x0F;
    }
    if (type == LANDABLE_GROUND_1 || type == LANDABLE_GROUND_2 || type == LANDABLE_GROUND_3) {
        return true;
    }
    if (type >= LANDABLE_RANGE_1_MIN && type <= LANDABLE_RANGE_1_MAX) {
        return true;
    }
    if (type >= LANDABLE_RANGE_2_MIN && type <= LANDABLE_RANGE_2_MAX) {
        return true;
    }
    return false;
}

bool WOGPlane::groundContactAllowed() {
    float scale = 1.0f;
    if (this->option_easy_landing && this->isPlayer()) {
        scale = 2.0f;
    }
    float sink = -this->velocity.y;
    float horizontal = sqrtf(this->velocity.x * this->velocity.x + this->velocity.z * this->velocity.z);
    float bankDeg = this->signedTenths(this->roll);
    float pitchDeg = this->signedTenths(this->pitch);
    if (sink >= this->wog_jdyn->ground_max_sink_ms * scale) {
        return false;
    }
    if (fabsf(bankDeg) >= this->wog_jdyn->ground_max_bank_deg * scale) {
        return false;
    }
    if (pitchDeg >= this->wog_jdyn->ground_max_nose_up_deg * scale) {
        return false;
    }
    if (pitchDeg <= -(float)this->wog_jdyn->ground_max_nose_down_deg * scale) {
        return false;
    }
    if (horizontal >= this->wog_jdyn->ground_max_speed_ms * scale) {
        return false;
    }
    if (this->structure_broken) {
        return false;
    }
    return this->landableGround();
}

void WOGPlane::checkStatus() {
    if (!this->wog_loaded) {
        SCJetpPlane::checkStatus();
        return;
    }
    this->checkStructure();
    bool was_held = this->held_on_ground;
    this->held_on_ground = false;
    if (this->y > this->groundlevel + 1.0f) {
        if (!this->takeoff) {
            this->takeoff = true;
            this->landed = false;
        }
        this->on_ground = FALSE;
    } else if (this->y <= this->groundlevel + 0.5f) {
        if (this->object->alive == 0) {
            this->status = MEXPLODE;
        }
        if (this->on_ground || this->groundContactAllowed()) {
            if (!this->on_ground) {
                this->playTouchDown();
                this->rolling_sound_timer = 0.0f;
            } else {
                this->checkRollingSound();
            }
            if (fabsf(this->vz) < 5.0f && this->thrust < 20) {
                if (!was_held) {
                    printf("WOGPlane: %s arrete au sol (%.2f m/s, gaz %d)\n", this->object->member_name.c_str(), this->velocity.Length(), this->thrust);
                }
                this->held_on_ground = true;
                this->thrust = 0;
                this->velocity = Vector3D(0.0f, 0.0f, 0.0f);
                this->vx = 0.0f;
                this->vy = 0.0f;
                this->vz = 0.0f;
                if (this->takeoff) {
                    this->landed = true;
                }
            }
        } else {
            this->velocity = Vector3D(0.0f, 0.0f, 0.0f);
            this->vx = 0.0f;
            this->vy = 0.0f;
            this->vz = 0.0f;
            this->makeCrashCrater();
            if (!this->crached) {
                this->playDigital(WOGSound::CRASH, "ecrasement au sol");
            }
            this->crached = true;
            this->object->alive = 0;
        }
        this->on_ground = TRUE;
    }
    if (this->fuel_kg <= 0.0f) {
        this->thrust = 0;
    }
}

void WOGPlane::updateVelocity() {
    float dt = GameTimer::getInstance().getDeltaTime();
    if (dt <= 0.0f) {
        return;
    }
    if (this->on_ground && this->status > MEXPLODE) {
        this->acceleration.x = 0.0f;
        float pitchRad = tenthOfDegreeToRad(this->pitch);
        float cosPitch = cosf(pitchRad);
        if (cosPitch == 0.0f) {
            cosPitch = 0.0001f;
        }
        float floorVy = this->vz * sinf(pitchRad) / cosPitch;
        if (this->vy + this->acceleration.y * dt < floorVy) {
            this->acceleration.y = (floorVy - this->vy) / dt;
        }
    }
    Matrix rot = this->ptw;
    rot.v[3][0] = 0.0f;
    rot.v[3][1] = 0.0f;
    rot.v[3][2] = 0.0f;
    this->velocity += this->acceleration.transformPoint(rot) * dt;
}

void WOGPlane::rotateAttitude(float pitch_rad, float yaw_rad, float roll_rad, float dt) {
    if (pitch_rad != 0.0f) {
        this->ptw.rotateM(pitch_rad, 1, 0, 0);
    }
    if (yaw_rad != 0.0f) {
        this->ptw.rotateM(yaw_rad, 0, 1, 0);
    }
    if (roll_rad != 0.0f) {
        this->ptw.rotateM(roll_rad, 0, 0, 1);
    }
    this->attitude = this->ptw;
}

void WOGPlane::burnFuelAndOil(float dt) {
    if (this->fuel_kg > 0.0f && this->oil > 0.0f) {
        float burn = 0.0f;
        if (!this->option_unlimited_fuel && !WOGState::getInstance().isGauntlet()) {
            burn = this->wog_jdyn->fuel_burn_kg_s * this->throttleFraction();
        }
        this->fuel_kg -= (burn + this->fuel_leak_kg_s) * dt;
        if (this->fuel_kg <= 0.0f) {
            this->fuel_kg = 0.0f;
            if (this->isPlayer()) {
                printf("WOGPlane: Out of Fuel\n");
            }
        }
    }
    if (this->oil > 0.0f && this->oil_leak > 0.0f) {
        this->oil -= this->oil_leak * dt;
        if (this->oil <= 0.0f) {
            this->oil = 0.0f;
            printf("WOGPlane: %s n'a plus d'huile\n", this->object->member_name.c_str());
        }
    }
    this->fuel = (int)this->fuel_kg;
}

bool WOGPlane::outOfOil() {
    return this->wog_loaded && this->oil <= 0.0f;
}

// PhysicsTicks_789EC : sans huile, le moteur chauffe selon les gaz et finit par prendre feu
void WOGPlane::heatEngine(float dt) {
    if (!this->object->alive || this->burning || !this->outOfOil() || this->componentDestroyed("ENGINE")) {
        return;
    }
    float before = this->engine_temperature;
    float change = -ENGINE_COOL_PER_S;
    if (this->thrust > 0) {
        change = ENGINE_HEAT_PER_S * this->throttleFraction();
    }
    this->engine_temperature = (std::clamp)(before + change * dt, 0.0f, ENGINE_MAX_TEMPERATURE);
    if (before <= ENGINE_OVERHEAT_TEMPERATURE && this->engine_temperature > ENGINE_OVERHEAT_TEMPERATURE) {
        printf("WOGPlane: %s, Engine Overheating\n", this->object->member_name.c_str());
    }
    if (this->engine_temperature <= ENGINE_FIRE_TEMPERATURE) {
        this->fire_timer = 0.0f;
        return;
    }
    this->fire_timer += dt;
    if (this->fire_timer < FIRE_DRAW_INTERVAL_S) {
        return;
    }
    this->fire_timer -= FIRE_DRAW_INTERVAL_S;
    if (std::rand() % ENGINE_FIRE_ODDS == 0) {
        this->igniteEngine();
    }
}

void WOGPlane::igniteEngine() {
    this->burning = true;
    this->fire_timer = 0.0f;
    this->damageComponent("ENGINE", 1.0f);
    printf("WOGPlane: %s, Engine On Fire, %.0f degres\n", this->object->member_name.c_str(), this->engine_temperature);
    this->requestTune(TUNE_DISASTER, "moteur en feu");
}

void WOGPlane::burnStructure(float dt) {
    if (!this->burning || !this->object->alive) {
        return;
    }
    this->fire_timer += dt;
    if (this->fire_timer < FIRE_DRAW_INTERVAL_S) {
        return;
    }
    this->fire_timer -= FIRE_DRAW_INTERVAL_S;
    const char *name = FIRE_COMPONENTS[std::rand() % FIRE_COMPONENT_COUNT];
    this->damageComponent(name, FIRE_DAMAGE_FRACTION);
    bool found = false;
    printf("WOGPlane: %s brule, %s a %.0f %%\n", this->object->member_name.c_str(), name, 100.0f * this->componentHealth(&name, 1, found));
}

// dégâts de l'avion en pour cent, un élément détruit compte double
int WOGPlane::smokeDamagePercent() {
    int lost = 0;
    int resistance = 0;
    for (auto &system : this->object->entity->sysm) {
        for (auto &sub_system : system.second) {
            int strength = (int)sub_system.second;
            int left = (int)this->system_health[system.first][sub_system.first];
            int damage = strength - left;
            if (left == 0) {
                damage *= 2;
            }
            lost += damage;
            resistance += strength;
        }
    }
    if (resistance <= 0) {
        return 0;
    }
    return (std::min)(100, lost * 100 / resistance);
}

// la casse des ailes ne change pas la fumée
void WOGPlane::updateDamageSmoke() {
    if (!this->wog_loaded) {
        SCJetpPlane::updateDamageSmoke();
        return;
    }
    if (!this->object->entity->smoke.present) {
        return;
    }
    int model = SMOKE_FIRE_MODEL;
    int percent = 0;
    if (!this->burning) {
        if (this->structure_broken) {
            return;
        }
        percent = this->smokeDamagePercent();
        if (percent < SMOKE_FIRST_PERCENT) {
            return;
        }
        model = (std::min)(SMOKE_LAST_MODEL, SMOKE_FIRST_MODEL + (percent - SMOKE_FIRST_PERCENT) / SMOKE_PERCENT_STEP);
    }
    if (this->smoke_damaged && this->smoke_set->getModel() == model) {
        return;
    }
    this->smoke_damaged = true;
    this->smoke_set->setModel(model);
    printf("[SMOKE] %s : %s, degats %d %%, modele %d\n", this->object->member_name.c_str(), this->burning ? "en feu" : "endommage", percent, model);
}

// sans huile, le moteur se tait mais la manette garde sa position
float WOGPlane::engineRpm() {
    return this->engine_rpm;
}

// cran des gaz, 0 quand le moteur ne tourne plus (ni carburant, ni huile, ou moteur détruit)
int WOGPlane::runningNotch() {
    if (this->wog_loaded && (this->fuel_kg <= 0.0f || this->outOfOil() || this->componentDestroyed("ENGINE"))) {
        return 0;
    }
    return this->GetThrottle() / 10;
}

void WOGPlane::updateEngineRpm(float dt) {
    float target = floorf((float)this->runningNotch() * ENGINE_RPM_PER_NOTCH * this->wog_gain_engine);
    if (target > 0.0f) {
        target += ENGINE_RPM_IDLE;
    }
    float step = ENGINE_RPM_PER_S * dt;
    if (this->engine_rpm < target) {
        this->engine_rpm = (std::min)(target, this->engine_rpm + step);
    } else {
        this->engine_rpm = (std::max)(target, this->engine_rpm - step);
    }
}

// démarrage et arrêt du moteur du joueur
void WOGPlane::updateEngineStartSound() {
    bool running = this->runningNotch() > 0;
    if (running == this->engine_running) {
        return;
    }
    this->engine_running = running;
    if (running) {
        this->playDigital(WOGSound::ENGINE_START, "demarrage du moteur");
    } else {
        this->playDigital(WOGSound::ENGINE_STOP, "arret du moteur");
    }
}

// hauteur du son tenu (POSSND.CPP, updateEngines) : 40 Hz par m/s autour d'une vitesse de référence, 8 fois moins en dessous ;
// 800 Hz sur toute la course du compte-tours du joueur. L'effet Doppler est celui du mixeur.
float WOGPlane::engineSoundPitch(float speed) {
    float reference = ENGINE_SOUND_SPEED;
    if (this->engine_sound == WOGSound::ENGINE_WINDMILL) {
        reference = WINDMILL_SOUND_SPEED;
    }
    float excess = speed - reference;
    if (excess < 0.0f) {
        excess *= ENGINE_SLOW_PITCH_FACTOR;
    } else if (this->engine_sound == WOGSound::ENGINE_WINDMILL) {
        excess = (std::min)(excess, WINDMILL_SOUND_SPEED);
    }
    float rate = DIGITAL_RATE_HZ + excess * ENGINE_RATE_PER_MS;
    if (this->isPlayer() && this->engine_sound == WOGSound::ENGINE_RUNNING) {
        float course = (this->engine_rpm - ENGINE_RPM_IDLE) / ENGINE_RPM_RANGE;
        rate += (course - 0.5f) * ENGINE_RPM_RATE_HZ;
    }
    return (std::clamp)(rate / DIGITAL_RATE_HZ, ENGINE_MIN_PITCH, ENGINE_MAX_PITCH);
}

// volume du son tenu : du quart au plein selon le compte-tours (moteur du joueur) ou la vitesse (moteur arrêté) ; puis la
// distance, plein volume de près, le quart à la distance moyenne, rien à la portée. Un mixeur qui place les sons dans l'espace
// baisse déjà le volume en ligne droite jusqu'à 5 000 m : son effet est retiré du gain.
float WOGPlane::engineSoundGain(float speed, float distance) {
    float gain = 1.0f;
    float fade = ENGINE_FADE_DISTANCE;
    float reach = ENGINE_REACH;
    if (this->engine_sound == WOGSound::ENGINE_WINDMILL) {
        gain = 0.25f + 0.75f * (std::min)(speed / WINDMILL_SOUND_SPEED, 1.0f);
        fade = WINDMILL_FADE_DISTANCE;
        reach = WINDMILL_REACH;
    } else if (this->isPlayer()) {
        gain = 0.25f + 0.75f * (std::clamp)((this->engine_rpm - ENGINE_RPM_IDLE) / ENGINE_RPM_RANGE, 0.0f, 1.0f);
    }
    if (!RSMixer::getInstance().isSpatial()) {
        return gain;
    }
    if (distance >= reach) {
        return 0.0f;
    }
    float near_distance = ENGINE_NEAR_DISTANCE;
    if (this->engine_sound == WOGSound::ENGINE_WINDMILL) {
        near_distance = WINDMILL_NEAR_DISTANCE;
    }
    float attenuation = 1.0f;
    if (distance >= fade) {
        attenuation = 0.25f * (reach - distance) / (reach - fade);
    } else if (distance > near_distance) {
        attenuation = 0.25f + 0.75f * (fade - distance) / (fade - near_distance);
    }
    return gain * (std::min)(attenuation / (1.0f - distance / ENGINE_REACH), 1.0f);
}

bool WOGPlane::isEngineHeard() {
    if (this->pilot == nullptr || this->pilot->mission == nullptr || this->object == nullptr || !this->object->alive) {
        return false;
    }
    SCMission *mission = this->pilot->mission;
    if (!this->pilot->is_active && this->pilot != mission->player) {
        return false;
    }
    return !mission->engine_nearest_only || mission->engine_plane == this;
}

void WOGPlane::stopEngineSound() {
    if (this->engine_sound == -1) {
        return;
    }
    RSMixer::getInstance().stopSoundFx(DIGITAL_HELD_KEY_BASE - this->engine_sound, this);
    WOGSound *sound = dynamic_cast<WOGSound *>(&RSSound::getInstance());
    if (sound != nullptr) {
        MemSound *digital = sound->digitalLoop((size_t)this->engine_sound);
        if (digital != nullptr) {
            RSMixer::getInstance().stopSoundVoc(digital->data, this);
        }
    }
    this->engine_sound = -1;
}

// son tenu du moteur : 9 quand il tourne, 19 pour l'avion du joueur moteur arrêté en vol, rien moteur arrêté au sol
void WOGPlane::updateEngineSound() {
    if (this->isPlayer()) {
        this->updateEngineStartSound();
    }
    int next = -1;
    if (this->isEngineHeard()) {
        if (this->isPlayer() && this->engine_rpm < ENGINE_RPM_IDLE) {
            if (!this->on_ground) {
                next = WOGSound::ENGINE_WINDMILL;
            }
        } else if (WOGState::getInstance().isEngineNoiseOn()) {
            next = WOGSound::ENGINE_RUNNING;
        }
    }
    if (next != this->engine_sound) {
        this->stopEngineSound();
        this->engine_sound = next;
        if (this->isPlayer()) {
            printf("WOGPlane: moteur du joueur, son %d, compte-tours %.0f, au sol %d\n", next, this->engine_rpm, this->on_ground ? 1 : 0);
        }
    }
    if (this->engine_sound == -1) {
        return;
    }
    WOGSound *sound = dynamic_cast<WOGSound *>(&RSSound::getInstance());
    if (sound == nullptr) {
        return;
    }
    MemSound *digital = sound->digitalLoop((size_t)this->engine_sound);
    if (digital == nullptr) {
        return;
    }
    Vector3D position(this->x, this->y, this->z);
    float distance = (position - SCRenderer::getInstance().getCamera()->getPosition()).Length();
    float speed = this->worldVelocity().Length();
    float gain = this->engineSoundGain(speed, distance) * this->pilot->mission->engine_gain;
    int key = DIGITAL_HELD_KEY_BASE - this->engine_sound;
    RSMixer::getInstance().playOrUpdateEffectAt(key, digital->data, digital->size, this, position, distance, true, gain);
    RSMixer::getInstance().setEffectPitch(key, this, this->engineSoundPitch(speed));
}

void WOGPlane::Simulate() {
    if (this->isPlayer()) {
        this->readFlightOptions();
    }
    if (this->wog_loaded) {
        this->updateWOGDamageGains();
    }
    if (this->isPlayer()) {
        this->updateEngineRpm(GameTimer::getInstance().getDeltaTime());
    }
    SCJetpPlane::Simulate();
    // la gravité ajoutée par updateVelocity, après checkStatus, ferait glisser l'avion arrêté (assiette au sol nez levé)
    if (this->held_on_ground) {
        this->velocity = Vector3D(0.0f, 0.0f, 0.0f);
    }
    if (this->wog_loaded) {
        float dt = GameTimer::getInstance().getDeltaTime();
        this->burnFuelAndOil(dt);
        this->heatEngine(dt);
        this->burnStructure(dt);
        this->coolGuns(dt);
    }
}

void WOGPlane::InitLoadout() {
    std::vector<HPTS *> &hardpoints = this->object->entity->hpts;
    std::vector<RSEntity::WEAPS *> &weapons = this->object->entity->weaps;
    this->clearLoadout();
    this->weaps_load.resize(hardpoints.size());
    for (size_t i = 0; i < this->weaps_load.size(); i++) {
        this->weaps_load[i] = nullptr;
    }
    size_t count = (std::min)(weapons.size(), hardpoints.size());
    for (size_t i = 0; i < count; i++) {
        this->loadStation(i, weapons[i]);
    }
    for (size_t i = 0; i < this->weaps_load.size(); i++) {
        if (this->weaps_load[i] != nullptr) {
            printf("WOGPlane: %s point %zu (type %d) : %d %s\n", this->object->member_name.c_str(), i, this->weaps_load[i]->hpts_type, this->weaps_load[i]->nb_weap, this->weaps_load[i]->name.c_str());
        }
    }
}

int WOGPlane::loadStation(size_t hardpoint, RSEntity::WEAPS *weapon) {
    if (weapon == nullptr || weapon->objct == nullptr || weapon->objct->wdat == nullptr || weapon->nb_weap <= 0) {
        return 0;
    }
    uint8_t weaponId = weapon->objct->wdat->weapon_id;
    int type = this->object->entity->hpts[hardpoint]->id;
    int capacity = 0;
    if (type == HARDPOINT_GUN && (weaponId == WEAPON_SYNCHRONIZED_GUN || weaponId == WEAPON_LEWIS_GUN)) {
        capacity = weapon->nb_weap;
    } else if (type == HARDPOINT_BOMB && weaponId == WEAPON_BOMB) {
        capacity = BOMB_CAPACITY;
    } else if (type == HARDPOINT_ROCKET && weaponId == WEAPON_ROCKET) {
        capacity = ROCKET_CAPACITY;
    }
    int loaded = (std::min)(weapon->nb_weap, capacity);
    if (loaded <= 0) {
        return 0;
    }
    SCWeaponLoadoutHardPoint *station = new SCWeaponLoadoutHardPoint();
    station->objct = weapon->objct;
    station->nb_weap = loaded;
    station->hpts_type = type;
    station->name = weapon->name;
    station->position = Vector3D(this->object->entity->hpts[hardpoint]->x, this->object->entity->hpts[hardpoint]->y, this->object->entity->hpts[hardpoint]->z);
    station->hud_pos.x = 0;
    station->hud_pos.y = 0;
    this->weaps_load[hardpoint] = station;
    return loaded;
}

void WOGPlane::Shoot(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) {
    this->fireWOG(weapon_hard_point_id, target, mission);
}

void WOGPlane::ShootDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) {
    this->fireWOG(weapon_hard_point_id, target, mission);
}

int WOGPlane::fullestStation(uint8_t weaponId) {
    int fullest = -1;
    int count = 0;
    for (int i = 0; i < (int)this->weaps_load.size(); i++) {
        SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
        if (station != nullptr && station->objct->wdat->weapon_id == weaponId && station->nb_weap > count) {
            fullest = i;
            count = station->nb_weap;
        }
    }
    return fullest;
}

int WOGPlane::mainRounds() {
    int rounds = 0;
    SCWeaponLoadoutHardPoint *main_station = nullptr;
    for (auto station : this->weaps_load) {
        if (station == nullptr) {
            continue;
        }
        if (main_station == nullptr) {
            main_station = station;
        }
        if (station->objct->wdat->weapon_id == main_station->objct->wdat->weapon_id) {
            rounds += station->nb_weap;
        }
    }
    return rounds;
}

int WOGPlane::countProjectiles(SCMission *mission, int launchClass, int shooterFilter) {
    int count = 0;
    if (mission == nullptr) {
        return 0;
    }
    for (auto actor : mission->actors) {
        if (actor == nullptr || actor->plane == nullptr) {
            continue;
        }
        bool player = actor->actor_name == "PLAYER";
        if (shooterFilter == SHOOTER_PLAYER && !player) {
            continue;
        }
        if (shooterFilter == SHOOTER_OTHERS && player) {
            continue;
        }
        for (auto projectile : actor->plane->weaps_object) {
            if (projectile == nullptr || !projectile->alive) {
                continue;
            }
            if (launchClass >= 0 && (projectile->obj == nullptr || projectile->obj->wdat == nullptr || projectile->obj->wdat->launch_class != launchClass)) {
                continue;
            }
            count++;
        }
    }
    return count;
}

void WOGPlane::fireWOG(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) {
    if (weapon_hard_point_id < 0 || (size_t)weapon_hard_point_id >= this->weaps_load.size()) {
        return;
    }
    SCWeaponLoadoutHardPoint *selected = this->weaps_load[weapon_hard_point_id];
    if (selected == nullptr || selected->objct == nullptr || selected->objct->wdat == nullptr) {
        return;
    }
    RSEntity *launcher = selected->objct;
    uint8_t weaponId = launcher->wdat->weapon_id;
    uint8_t launchClass = launcher->wdat->launch_class;
    int slot = this->weaponTimerSlot(launcher);
    bool player = this->isPlayer();
    if (launchClass == LAUNCH_GUN) {
        int kind = weaponId == WEAPON_LEWIS_GUN ? 1 : 0;
        this->gun_firing = true;
        if (this->gun_jammed[kind]) {
            return;
        }
        this->gun_trigger_held = true;
        if (slot < 0 || this->weapon_timers[slot] > 0.0f) {
            return;
        }
        if (countProjectiles(mission, -1, SHOOTER_ANY) >= MAX_PROJECTILES_GUN) {
            return;
        }
        if (!player && countProjectiles(mission, LAUNCH_GUN, SHOOTER_OTHERS) >= (std::rand() % RANDOM_RANGE) / AI_GUN_RANDOM_DIVISOR) {
            return;
        }
        bool fired = false;
        for (int i = 0; i < (int)this->weaps_load.size(); i++) {
            SCWeaponLoadoutHardPoint *station = this->weaps_load[i];
            if (station == nullptr || station->objct->wdat->weapon_id != weaponId || station->hpts_type != HARDPOINT_GUN || station->nb_weap <= 0) {
                continue;
            }
            this->launchWOG(i, target, mission);
            fired = true;
        }
        if (!fired) {
            return;
        }
        if (player && this->option_gun_jam) {
            this->testGunJam(kind);
        }
    } else if (launchClass == LAUNCH_ROCKET) {
        if (slot < 0 || this->weapon_timers[slot] > 0.0f) {
            return;
        }
        if (countProjectiles(mission, -1, SHOOTER_ANY) >= MAX_PROJECTILES_ROCKET) {
            return;
        }
        int shooters = player ? SHOOTER_PLAYER : SHOOTER_OTHERS;
        if (countProjectiles(mission, LAUNCH_ROCKET, shooters) >= (std::rand() % RANDOM_RANGE) / ROCKET_RANDOM_DIVISOR) {
            return;
        }
        int fullest = this->fullestStation(weaponId);
        if (fullest < 0) {
            return;
        }
        this->launchWOG(fullest, nullptr, mission);
    } else if (launchClass == LAUNCH_BOMB) {
        if (slot < 0 || this->weapon_timers[slot] > 0.0f) {
            return;
        }
        int fullest = this->fullestStation(weaponId);
        if (fullest < 0) {
            return;
        }
        this->launchWOG(fullest, target, mission);
    } else {
        return;
    }
    this->weapon_timers[slot] += (std::max)(launcher->wdat->fire_interval, ORIGINAL_FRAME_SECONDS);
}
float WOGPlane::bulletSpeed(RSEntity *gun) {
    if (gun->tracer_info != nullptr && gun->tracer_info->muzzle_speed > 0.0f) {
        return gun->tracer_info->muzzle_speed;
    }
    return DEFAULT_BULLET_SPEED;
}
void WOGPlane::launchWOG(int hardpoint, SCMissionActors *target, SCMission *mission) {
    SCWeaponLoadoutHardPoint *station = this->weaps_load[hardpoint];
    RSEntity *weaponObject = station->objct;
    SCSimulatedObject *projectile = nullptr;
    Vector3D velocity;
    uint8_t launchClass = weaponObject->wdat->launch_class;
    if (launchClass == LAUNCH_GUN) {
        projectile = new GunSimulatedObject();
        velocity = this->getWeaponIntialVector(bulletSpeed(weaponObject));
        // WeaponSystem_Tick_43058 : son 3 pour la Lewis (masque 8192), 2 pour la mitrailleuse synchronisée
        if (weaponObject->wdat->weapon_id == WEAPON_LEWIS_GUN) {
            this->playDigitalHeld(WOGSound::GUN_LEWIS);
        } else if (mission != nullptr) {
            mission->playOrUpdateEffect(SoundEffectIds::GUN_FIRE, this, this->position);
        }
    } else if (launchClass == LAUNCH_BOMB) {
        projectile = new GunSimulatedObject();
        velocity = this->getWeaponIntialVector(1.0f);
        if (mission != nullptr) {
            mission->playEffect(SoundEffectIds::MK82_DROP, this->position);
        }
    } else {
        projectile = new SCSimulatedObject();
        velocity = this->getWeaponIntialVector(1.0f);
        velocity.Scale(1.0f / (float)this->tps);
        projectile->guidance = false;
        projectile->no_gravity = false;
        if (mission != nullptr) {
            mission->playEffect(SoundEffectIds::POD_SHOOT, this->position);
        }
    }
    projectile->mission = mission;
    projectile->shooter = this->pilot;
    projectile->target = target;
    if (!this->infinite_ammo && !WOGState::getInstance().isGauntlet()) {
        station->nb_weap--;
    }
    projectile->obj = weaponObject;
    Vector3D local(station->position.z, station->position.y, station->position.x);
    Matrix orientation;
    orientation.Identity();
    orientation.rotateM(tenthOfDegreeToRad(this->yaw + 900.0f), 0, 1, 0);
    orientation.rotateM(tenthOfDegreeToRad(this->pitch), 0, 0, 1);
    orientation.rotateM(tenthOfDegreeToRad(-this->roll), 1, 0, 0);
    projectile->x = this->x + local.x * orientation.v[0][0] + local.y * orientation.v[1][0] + local.z * orientation.v[2][0];
    projectile->y = this->y + local.x * orientation.v[0][1] + local.y * orientation.v[1][1] + local.z * orientation.v[2][1];
    projectile->z = this->z + local.x * orientation.v[0][2] + local.y * orientation.v[1][2] + local.z * orientation.v[2][2];
    projectile->azimuthf = this->yaw;
    projectile->elevationf = this->pitch;
    projectile->vx = velocity.x;
    projectile->vy = velocity.y;
    projectile->vz = velocity.z;
    projectile->weight = weaponObject->weight_in_kg;
    this->weaps_object.push_back(projectile);
    if (mission != nullptr) {
        mission->onWeaponSpawned(projectile);
    }
}
void WOGPlane::testGunJam(int kind) {
    if (std::rand() % JAM_PERCENT < (int)this->gun_heat[kind]) {
        this->gun_jammed[kind] = true;
        if (kind == 1) {
            printf("WOGPlane: LEWIS GUN JAMMED\n");
        } else {
            printf("WOGPlane: GUNS JAMMED\n");
        }
    }
    this->gun_heat[kind] += GUN_HEAT_PER_SHOT;
    if (this->gun_heat[kind] > GUN_HEAT_MAX) {
        this->gun_heat[kind] = GUN_HEAT_MAX;
    }
}
void WOGPlane::coolGuns(float dt) {
    if (this->gun_trigger_held) {
        this->gun_trigger_held = false;
        return;
    }
    for (int kind = 0; kind < GUN_KINDS; kind++) {
        this->gun_heat[kind] -= GUN_COOL_PER_S * dt;
        if (this->gun_heat[kind] > GUN_HEAT_MIN) {
            continue;
        }
        this->gun_heat[kind] = GUN_HEAT_MIN;
        if (this->gun_jammed[kind]) {
            this->gun_jammed[kind] = false;
            if (kind == 1) {
                printf("WOGPlane: LEWIS GUN JAM CLEARED\n");
            } else {
                printf("WOGPlane: GUN JAM CLEARED\n");
            }
        }
    }
}
