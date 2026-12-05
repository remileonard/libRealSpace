//
//  WOGPlane.cpp
//  libRealSpace
//
//  Modèle de vol de Wings of Glory, lu dans EGLORY.EXE (strike_commander_re/analysis/wings/IMPL_WOG_PHYSIQUE.md).
//  Repères : ceux de SCJetpPlane. Monde : X/Z horizontal, Y = altitude. Corps : vx = envergure, vy = normale,
//  vz = −nez. Les noms de fonctions entre parenthèses sont ceux proposés pour EGLORY.EXE.
//
#include "WOGPlane.h"
#include "WOGArea.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGProf.h"
#include "../engine/gametimer.h"
#include <algorithm>
#include <cmath>

namespace {
const float RAD_TO_DEG = 57.29578f;
const float G_SI = 9.797f;
// Aero_PropellerThrust_75C2C : FixDiv(FixMul(FixMul(22600h, THRS), 472h), 347h) = ch × 550 × 4,445 / 3,277 (W)
const float HORSEPOWER_FT_LBF_S = 550.0f;
const float LBF_TO_N = 4.445f;
const float M_TO_FT = 3.277f;
// vitesse sous laquelle la puissance n'est plus divisée par la vitesse (cmp [esi+70h], 1400h)
const float THRUST_MIN_SPEED_MS = 20.0f;
// option de puissance augmentée : + 1/2 pour l'avion de 70 ch (cmp [esi+5Ch], 4600h), + 1/8 sinon
const float POWER_BONUS_REFERENCE_HP = 70.0f;
const float POWER_BONUS_REFERENCE = 0.5f;
const float POWER_BONUS_OTHER = 0.125f;
// Aero_ComputeLiftAndSideForce_75E7C : borne de l'incidence = décrochage + 6° (add 600h) ; altitude minimale du
// décrochage réaliste : 5 m (cmp [edi+20h], 500h)
const float LIFT_ALPHA_MARGIN_DEG = 6.0f;
const float STALL_MIN_ALTITUDE_M = 5.0f;
// Aero_ComputeDrag_7621C : borne de l'incidence et du dérapage = décrochage + 5° (add 500h)
const float DRAG_ALPHA_MARGIN_DEG = 5.0f;
// frottement au sol : cran de manette au-dessus duquel il est divisé par 2 (cmp byte ptr [esi+68h], 5), sinon × 4
const float GROUND_FRICTION_NOTCH = 5.0f;
const float GROUND_FRICTION_HIGH = 0.5f;
const float GROUND_FRICTION_LOW = 4.0f;
// PhysicsTicks_789EC : casse de structure sous −0,8 × facteur de charge maximal (FFFFFF34h)
const float NEGATIVE_G_FACTOR = -204.0f / 256.0f;
// dégâts de la casse sur chaque composant : 230/256 de sa résistance, au moins 1 (mov [ebp-78h], 0E6h)
const float STRUCTURE_DAMAGE_FRACTION = 230.0f / 256.0f;
// JDYN_UpdateDamageGains_7714C : fuite de carburant = 9 × dégâts du réservoir, + 9 si la conduite est touchée
// (/256 kg/s) ; gains des ailes et du moteur = 0,75 × état + 0,25 (lea ecx,[ecx+ecx*2] / sar 2 / add 40h)
const float FUEL_LEAK_TANK = 9.0f / 256.0f;
const float FUEL_LEAK_LINE = 9.0f / 256.0f;
const float OIL_LEAK_LINE = 1.0f / 65536.0f;
const float OIL_LEAK_ENGINE = 10.0f / 65536.0f;
const float OIL_LEAK_ENGINE_THRESHOLD = 0.25f;
const float DAMAGE_GAIN_SCALE = 0.75f;
const float DAMAGE_GAIN_FLOOR = 0.25f;
// Aero_AttitudeServo_75A38 : vitesse visée = ±2·√(q'·écart), accélération bornée à ±3·q'
const float SERVO_SQRT_GAIN = 2.0f;
const float SERVO_ACCEL_GAIN = 3.0f;
// fréquence du tic d'origine prise par SCJetpPlane pour le servo (dword_70454 de STRIKE.EXE) ; la fréquence du tic
// de GLORY.EXE n'est pas lue
const float ORIGINAL_FPS = 25.0f;
// Aero_RollCommand_76898 : vrille au décrochage pendant 1 s au plus (cmp [BEE9Ch], 100h) ; lacet × 16 (shl 4),
// roulis / 4 (sar 2) ; terme de vrille borné au quart du roulis maximal, puis × 256 (shl 8) ; dièdre × 65536
// au décrochage (shl 10h)
const float SPIN_DURATION_S = 1.0f;
const float SPIN_YAW_FACTOR = 16.0f;
const float SPIN_ROLL_FACTOR = 0.25f;
const float SPIN_COUPLING_SCALE = 256.0f;
const float STALL_DIHEDRAL_SCALE = 65536.0f;
// Aero_PitchCommand_7672C : effet gyroscopique = 2 × champ 24 × cos²(inclinaison) × cos(assiette) (lea [ecx+eax*2])
const float GYROSCOPIC_FACTOR = 2.0f;
// armes de Wings of Glory : numéro d'arme du chunk WDAT (masque du code = 1 << (numéro − 1))
const uint8_t WEAPON_SYNCHRONIZED_GUN = 12;
const uint8_t WEAPON_LEWIS_GUN = 14;
const uint8_t WEAPON_ROCKET = 13;
const uint8_t WEAPON_BOMB = 6;
// classe de lancement du chunk WDAT ([arme+74h] dans WeaponSystem_LaunchFromStation_429C0)
const uint8_t LAUNCH_ROCKET = 8;
const uint8_t LAUNCH_BOMB = 9;
const uint8_t LAUNCH_GUN = 13;
// type du point d'emport (octet 1 de HPTS) et capacité (fonction 41B2C : mov esi, 6 / mov esi, 1)
const int HARDPOINT_GUN = 0;
const int HARDPOINT_BOMB = 2;
const int HARDPOINT_ROCKET = 4;
const int BOMB_CAPACITY = 1;
const int ROCKET_CAPACITY = 6;
// plafonds de projectiles en vol (cmp [BCDF0h], 0BEh / 0AAh) et tirages (rand ÷ 500, rand ÷ 1000)
const int MAX_PROJECTILES_GUN = 190;
const int MAX_PROJECTILES_ROCKET = 170;
const int AI_GUN_RANDOM_DIVISOR = 500;
const int ROCKET_RANDOM_DIVISOR = 1000;
const int RANDOM_RANGE = 32768;
// enrayage (WeaponSystem_Tick_43058, constructeur 41C58) : chaleur de 1 à 95, + 84/256 par coup, − 12/256 par tic
// sans tir ; enrayage si un nombre au hasard de 0 à 99 est inférieur à la chaleur
const float GUN_HEAT_MIN = 1.0f;
const float GUN_HEAT_MAX = 95.0f;
const float GUN_HEAT_PER_SHOT = 84.0f / 256.0f;
const float GUN_COOL_PER_TICK = 12.0f / 256.0f;
const int JAM_PERCENT = 100;
// vitesse de la balle sans TRCR (valeur de SCPlane::launchDirect pour le canon de Strike Commander)
const float DEFAULT_BULLET_SPEED = 1000.0f;
// filtre de countProjectiles
const int SHOOTER_ANY = 0;
const int SHOOTER_PLAYER = 1;
const int SHOOTER_OTHERS = 2;
// pleine butée des manches de l'IA ([commandes+3Ch], [commandes+40h])
const float AI_STICK_FULL_SCALE = 16.0f;
// PhysicsTicks_789EC, au sol : lacet = palonnier × vitesse / 4 (sar 2) ; assiette ramenée vers le champ 27 d'au plus
// 1° par tic (100h)
const float GROUND_YAW_DIVISOR = 4.0f;
const float GROUND_ATTITUDE_STEP_DEG = 1.0f;
// Aero_GroundContactTest_76CE4 : types de sol où l'avion peut se poser (texture de la case, ou sa classe)
const uint8_t LANDABLE_GROUND_1 = 1;
const uint8_t LANDABLE_GROUND_2 = 2;
const uint8_t LANDABLE_RANGE_1_MIN = 174;
const uint8_t LANDABLE_RANGE_1_MAX = 179;
const uint8_t LANDABLE_RANGE_2_MIN = 224;
const uint8_t LANDABLE_RANGE_2_MAX = 241;
const uint8_t LANDABLE_GROUND_3 = 248;
// composants des gains de dégâts (noms du chunk SYSM)
const char *const WING_COMPONENTS[] = {
    "TWING",
    "MWING",
    "BWING"
};
const size_t WING_COMPONENT_COUNT = 3;
// composants abîmés par la casse de structure (table de sauts de PhysicsTicks_789EC, 6 entrées)
const char *const STRUCTURE_COMPONENTS[] = {
    "TWING",
    "MWING",
    "BWING",
    "ELEVATOR",
    "RUDDER",
    "AILERON"
};
const size_t STRUCTURE_COMPONENT_COUNT = 6;
} // namespace

WOGPlane::WOGPlane(float LmaxDEF, float LminDEF, float Fmax, float Smax, float ELEVF_CSTE, float ROLLFF_CSTE, float s, float W, float fuel_weight, float Mthrust, float b, float ie_pi_AR, int MIN_LIFT_SPEED, RSArea *area, float x, float y, float z)
    : SCJetpPlane(LmaxDEF, LminDEF, Fmax, Smax, ELEVF_CSTE, ROLLFF_CSTE, s, W, fuel_weight, Mthrust, b, ie_pi_AR, MIN_LIFT_SPEED, area, x, y, z) {
    for (int i = 0; i < GUN_KINDS; i++) {
        this->gun_heat[i] = GUN_HEAT_MIN;
        this->gun_jammed[i] = false;
    }
}

// Valeurs de DYNM, ATMO, STBL (lues par RSEntity) et de JDYN, THRS (lues par WOGEntity).
void WOGPlane::loadFromWOGEntity() {
    if (this->wog_loaded) {
        return;
    }
    if (this->object == nullptr || this->object->entity == nullptr) {
        return;
    }
    // masse à vide, STBL, ATMO, AIRDENS.TBL ; les champs de la structure JDYN de Strike remplie par WOGEntity
    this->loadFromEntity();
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
    // la consommation de Strike (SCJetpPlane::Simulate) est remplacée par burnFuelAndOil
    this->sfc = 0.0f;
    // Aero_MaxRollRate_79B1C est celui de SCJetpPlane::maxRollRate : champs 7, 8 et 15
    this->max_turn_rate_dps = this->wog_jdyn->max_roll_rate_dps;
    this->stall_alpha_deg = (float)this->wog_jdyn->stall_alpha_deg;
    this->control_speed_ms = this->wog_jdyn->roll_reference_speed_ms;
    this->rate_limit_dps = this->wog_jdyn->roll_rate_step_dps;
    this->updateMass();
    this->wog_loaded = true;
    printf("WOGPlane: %s, %.0f kg, %.0f ch, %.1f kg de carburant\n", this->object->member_name.c_str(), this->mass_kg, this->horsepower, this->fuel_kg);
}

bool WOGPlane::isPlayer() {
    return this->pilot != nullptr && this->pilot->actor_name == "PLAYER";
}

// cran de manette / 10 ([avion+64h] = cran × 256 / 10)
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

// part de résistance restante d'un ou plusieurs composants (somme des valeurs courantes / somme des valeurs du
// fichier), comme les sommes de dégâts des fonctions 3DB6C et 3DB10 d'EGLORY.EXE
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

// fonction 3DA60 : un composant du nom a reçu des dégâts
bool WOGPlane::componentDamaged(const char *name) {
    bool found = false;
    const char *names[] = {
        name
    };
    float health = this->componentHealth(names, 1, found);
    return found && health < 1.0f;
}

// fonction 3DAB8 : les composants du nom sont détruits. Écart : la fonction répond vrai quand aucun composant ne
// porte ce nom ; ici il en faut au moins un.
bool WOGPlane::componentDestroyed(const char *name) {
    bool found = false;
    const char *names[] = {
        name
    };
    float health = this->componentHealth(names, 1, found);
    return found && health <= 0.0f;
}

// JDYN_UpdateDamageGains_7714C : gains 1 et fuites nulles pour un avion intact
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

// Aero_PropellerThrust_75C2C : poussée = puissance / max(vitesse, 20 m/s) × manette × gain moteur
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
    // PhysicsTicks_789EC : moteur arrêté sans carburant ou sans huile
    if (this->fuel_kg <= 0.0f || this->oil <= 0.0f) {
        thrust = 0.0f;
    }
    this->thrust_force = thrust;
    this->thrust_vector = Vector3D(0.0f, 0.0f, -thrust);
}

// Aero_ComputeLiftAndSideForce_75E7C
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
    // Aero_DynamicPressure_75930 : ½ v² × densité de AIRDENS.TBL à l'altitude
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
        // au-delà du décrochage la portance retombe ; côté négatif le code n'a pas la division par 2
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

    // force latérale : (champ 17 / 8) × β × q ; nulle au-delà de la borne si l'option est active (joueur)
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

// Aero_ComputeDrag_7621C : D = q × [ k(1 + |α|/2 + α²/16) + k(1 + |β|/2 + β²/16)/8 + ATMO ], plus le frottement au sol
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

// Aero_PitchCommand_7672C, Aero_YawCommand_76B40, Aero_AttitudeServo_75A38, Aero_RollCommand_76898, et le bloc
// « au sol » de PhysicsTicks_789EC. Manche et palonnier normalisés à ±1 comme dans SCJetpPlane::processInput.
void WOGPlane::processInput() {
    if (!this->wog_loaded) {
        SCJetpPlane::processInput();
        return;
    }
    float dt = GameTimer::getInstance().getDeltaTime();
    if (dt <= 0.0f) {
        dt = 1.0f / ORIGINAL_FPS;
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

    // consigne d'incidence : manche × champ 19 × gain de la gouverne de profondeur
    float alphaCommand = -this->elevator * (float)this->wog_jdyn->max_alpha_command_deg * this->wog_gain_elevator;
    // effet gyroscopique, en vol, avion du joueur
    if (this->option_gyroscopic && player && !this->on_ground) {
        float cosBank = cosf(bankDeg / RAD_TO_DEG);
        float cosPitch = cosf(pitchDeg / RAD_TO_DEG);
        alphaCommand += GYROSCOPIC_FACTOR * this->wog_jdyn->gyroscopic * cosBank * cosBank * cosPitch;
    }
    this->alpha_command_deg = alphaCommand;

    // consigne de dérapage : palonnier × champ 20 × gain de la dérive ; lacet induit par le roulis (joueur)
    float betaCommand = pedal * (float)this->wog_jdyn->max_beta_command_deg * this->wog_gain_rudder;
    if (this->option_coupling && player) {
        betaCommand -= this->roll_speed * this->wog_jdyn->roll_yaw_coupling;
    }

    // servo d'attitude, celui de STRIKE.EXE : q' = q × STBL / 100
    float qServo = this->dynamic_pressure * this->stability_gain / 100.0f;
    if (qServo < 0.0f) {
        qServo = 0.0f;
    }
    float servoStep = (std::min)(ORIGINAL_FPS * dt, 1.0f);
    float maxAccel = SERVO_ACCEL_GAIN * qServo * dt;

    float errPitch = alphaCommand - this->alpha_deg;
    float targetPitchRate = copysignf(SERVO_SQRT_GAIN * sqrtf(qServo * fabsf(errPitch)), errPitch);
    this->pitch_speed += (std::clamp)((targetPitchRate - this->pitch_speed) * servoStep, -maxAccel, maxAccel);

    float errYaw = betaCommand - this->beta_deg;
    float targetYawRate = copysignf(SERVO_SQRT_GAIN * sqrtf(qServo * fabsf(errYaw)), errYaw);
    // même chiralité que SCJetpPlane::processInput (Z-up du jeu → Y-up)
    targetYawRate = -targetYawRate;
    this->yaw_speed += (std::clamp)((targetYawRate - this->yaw_speed) * servoStep, -maxAccel, maxAccel);

    // roulis
    float rollTarget = 0.0f;
    if (this->on_ground) {
        // au sol : l'inclinaison est ramenée à 0 ; le facteur AEAE4h d'EGLORY.EXE n'est pas lu, pris ici à 1 / dt
        rollTarget = -bankDeg / dt;
    } else {
        rollTarget = this->maxRollRate() * this->rollers * this->wog_gain_aileron;
    }
    float rollLimit = this->wog_jdyn->roll_rate_step_dps;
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
        // dièdre : vitesse latérale (corps) × champ 26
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
    // le champ 6 borne l'écart de vitesse de roulis à chaque tic du jeu ; ramené ici à dt avec la fréquence du tic
    // de SCJetpPlane
    float rollStep = (std::clamp)(rollTarget - this->roll_speed, -rollLimit * dt * ORIGINAL_FPS, rollLimit * dt * ORIGINAL_FPS);
    this->roll_speed += rollStep;

    // au sol : lacet au palonnier (ou au manche) × vitesse / 4 ; assiette ramenée vers le champ 27 sous le champ 28
    if (this->on_ground) {
        float steer = pedal;
        if (steer == 0.0f) {
            steer = this->rollers;
        }
        this->yaw_speed = steer * V / GROUND_YAW_DIVISOR;
        if (V < this->wog_jdyn->ground_attitude_speed_ms) {
            float diff = this->wog_jdyn->ground_attitude_deg - pitchDeg;
            diff = (std::clamp)(diff, -GROUND_ATTITUDE_STEP_DEG, GROUND_ATTITUDE_STEP_DEG);
            this->pitch_speed = diff * ORIGINAL_FPS;
        }
    }

    this->elevation_speedf = this->pitch_speed;
    this->azimuth_speedf = this->yaw_speed;
}

// commandes de l'IA (7DA54, 7DB44 d'EGLORY.EXE) : manche en profondeur et manche latéral bornés au débattement de la
// classe d'habileté du pilote (INTEL.IFF, octets 34 à 39, sur 16)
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

// PhysicsTicks_789EC : casse au-delà de la vitesse à ne pas dépasser ou du facteur de charge (joueur, option) ; sinon
// vitesse bornée au champ 30 (au double après la casse)
void WOGPlane::checkStructure() {
    float speed = this->velocity.Length();
    float maxG = (float)this->wog_jdyn->max_g;
    float load = (this->lift_force * this->inverse_mass) / G_SI;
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

void WOGPlane::breakStructure() {
    for (size_t i = 0; i < STRUCTURE_COMPONENT_COUNT; i++) {
        for (auto &system : this->object->entity->sysm) {
            for (auto &sub_system : system.second) {
                if (sub_system.first != STRUCTURE_COMPONENTS[i]) {
                    continue;
                }
                float strength = (float)sub_system.second;
                float damage = floorf(strength * STRUCTURE_DAMAGE_FRACTION);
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
    this->structure_broken = true;
    printf("WOGPlane: Your Wings Tear\n");
}

// Aero_GroundContactTest_76CE4 : type du sol sous l'avion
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

// Aero_GroundContactTest_76CE4 : vitesses et attitude ; limites doublées avec l'atterrissage facile (joueur)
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

// SCJetpPlane::checkStatus, avec le contact de Wings of Glory à la place de la piste
void WOGPlane::checkStatus() {
    if (!this->wog_loaded) {
        SCJetpPlane::checkStatus();
        return;
    }
    this->checkStructure();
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
            }
            if (fabsf(this->vz) < 5.0f && this->thrust < 20) {
                this->thrust = 0;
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
            this->crached = true;
            this->object->alive = 0;
        }
        this->on_ground = TRUE;
    }
    if (this->fuel_kg <= 0.0f || this->oil <= 0.0f) {
        this->thrust = 0;
    }
}

// PhysicsTicks_789EC : carburant = champ 2 × manette + fuite ; huile = fuite seule
void WOGPlane::burnFuelAndOil(float dt) {
    if (this->fuel_kg > 0.0f && this->oil > 0.0f) {
        float burn = 0.0f;
        if (!this->option_unlimited_fuel) {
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
        if (this->oil < 0.0f) {
            this->oil = 0.0f;
        }
    }
    this->fuel = (int)this->fuel_kg;
}

void WOGPlane::Simulate() {
    this->loadFromWOGEntity();
    if (this->wog_loaded) {
        this->updateWOGDamageGains();
    }
    SCJetpPlane::Simulate();
    if (this->wog_loaded) {
        float dt = GameTimer::getInstance().getDeltaTime();
        if (dt <= 0.0f) {
            dt = 1.0f / ORIGINAL_FPS;
        }
        this->burnFuelAndOil(dt);
        this->coolGuns(dt);
    }
}

// Chargement : l'entrée i de la liste (WPNS, WPNG ou WPNB, choisie par WOGMission) va sur le point d'emport i
// (fonction 42314 : un poste par point d'emport, dans l'ordre).
void WOGPlane::InitLoadout() {
    std::vector<HPTS *> &hardpoints = this->object->entity->hpts;
    std::vector<RSEntity::WEAPS *> &weapons = this->object->entity->weaps;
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

// fonction 41B2C : capacité selon le type du point d'emport ; une arme que le point n'accepte pas n'est pas chargée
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
    station->position = Vector3D((float)this->object->entity->hpts[hardpoint]->x, (float)this->object->entity->hpts[hardpoint]->y, (float)this->object->entity->hpts[hardpoint]->z);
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

// poste le plus chargé portant cette arme ; −1 sinon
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

// projectiles en vol dans la mission (classe de lancement, −1 : toutes), tirés par le joueur, par les autres, ou tous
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

// WeaponSystem_LaunchFromStation_429C0 : mitrailleuses (classe 13), fusées (8), bombes (9 : branche 4145C)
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
        // détente tenue sur une mitrailleuse enrayée : elle refroidit (WeaponSystem_Tick_43058)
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
        // IA : balles en vol des autres avions < nombre au hasard ÷ 500 (le joueur passe toujours)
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
        // fusées en vol du même camp (joueur : AEB00h, autres : AEAFCh) < nombre au hasard ÷ 1000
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

// Un projectile depuis le point d'emport : position du point tournée par l'orientation de l'avion (comme
// PSPlane::launchFromHardpoint) ; balle : vitesse de l'avion + nez × vitesse initiale du TRCR ; bombe et fusée : comme
// la MK-82 et le panier LAU-3 de SCPlane::launchDirect.
void WOGPlane::launchWOG(int hardpoint, SCMissionActors *target, SCMission *mission) {
    SCWeaponLoadoutHardPoint *station = this->weaps_load[hardpoint];
    RSEntity *weaponObject = station->objct;
    SCSimulatedObject *projectile = nullptr;
    Vector3D velocity;
    uint8_t launchClass = weaponObject->wdat->launch_class;
    if (launchClass == LAUNCH_GUN) {
        projectile = new GunSimulatedObject();
        float speed = DEFAULT_BULLET_SPEED;
        if (weaponObject->tracer_info != nullptr && weaponObject->tracer_info->muzzle_speed > 0.0f) {
            speed = weaponObject->tracer_info->muzzle_speed;
        }
        velocity = this->getWeaponIntialVector(speed);
        if (mission != nullptr) {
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
        float ticks = this->tps > 0 ? (float)this->tps : ORIGINAL_FPS;
        velocity.Scale(1.0f / ticks);
        projectile->guidance = false;
        projectile->no_gravity = false;
        if (mission != nullptr) {
            mission->playEffect(SoundEffectIds::POD_SHOOT, this->position);
        }
    }
    projectile->mission = mission;
    projectile->shooter = this->pilot;
    projectile->target = target;
    if (!this->infinite_ammo) {
        station->nb_weap--;
    }
    projectile->obj = weaponObject;
    Vector3D local(station->position.z / 256.0f, station->position.y / 256.0f, station->position.x / 256.0f);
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

// WeaponSystem_Tick_43058 : tirage, puis chaleur + 84/256 (au plus 95)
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

// sans détente : les deux chaleurs baissent de 12/256 par tic du jeu (ramené à dt à 25 tics par seconde, la fréquence
// de SCJetpPlane) ; revenue à 1, la mitrailleuse se débloque
void WOGPlane::coolGuns(float dt) {
    if (this->gun_trigger_held) {
        this->gun_trigger_held = false;
        return;
    }
    for (int kind = 0; kind < GUN_KINDS; kind++) {
        this->gun_heat[kind] -= GUN_COOL_PER_TICK * dt * ORIGINAL_FPS;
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
