//
//  WOGEntity.cpp
//  libRealSpace
//
//  Lecture des chunks JDYN et THRS de Wings of Glory (strike_commander_re/analysis/wings/IMPL_WOG_PHYSIQUE.md).
//
#include "WOGEntity.h"

namespace {
// valeurs par défaut des champs IA de Strike Commander (PlayerComponent_ResetVisualStateDefaults_A5620) : les champs
// de l'IA de GLORY.EXE ne sont pas lus, SCAIBrain les prend dans la structure JDYN de Strike Commander
const int16_t STRIKE_AI_SPEED_MAX = 500;
const int16_t STRIKE_AI_SPEED_MIN = 100;
const int16_t STRIKE_AI_SPEED_CRUISE = 231;
const float STRIKE_AI_ENGAGE_RANGE = 11005.0f;
const uint8_t STRIKE_AI_UNKNOWN_8A = 3;
const uint8_t STRIKE_AI_DECISION_WEIGHT = 2;
// TYPE de la mission (octet AEBA0h d'EGLORY.EXE, chunk TYPE lu par le chargeur de mission)
const uint8_t LOADOUT_GROUND = 1;
const uint8_t LOADOUT_BALLOON = 2;
// champ 16 : FixMul(valeur, 280h) à la lecture
const float INCIDENCE_DRAG_SCALE = 2.5f;
} // namespace

WOGEntity::~WOGEntity() {
    delete this->wog_jdyn;
}

// THRS de 4 octets : puissance en chevaux (24.8). Aero_PropellerThrust_75C2C en fait des watts.
void WOGEntity::parseREAL_OBJT_JETP_DYNM_THRS(uint8_t *data, size_t size) {
    if (size != 4) {
        RSEntity::parseREAL_OBJT_JETP_DYNM_THRS(data, size);
        return;
    }
    ByteStream bs(data, size);
    this->horsepower = bs.ReadFixedFloatLE();
}

// JDYN_ReadChunkFields_7A24C : 31 champs, little-endian. Les champs 1 à 4 sont des entiers décalés de 8 bits
// (shl 8) à la lecture : la valeur réelle est le mot ÷ 256. Les autres i32 sont du 24.8 (÷ 256).
void WOGEntity::parseREAL_OBJT_JETP_DYNM_JDYN(uint8_t *data, size_t size) {
    if (size != JDYN_SIZE) {
        RSEntity::parseREAL_OBJT_JETP_DYNM_JDYN(data, size);
        return;
    }
    ByteStream bs(data, size);
    WOGJDYN *dyn = new WOGJDYN();
    dyn->fuel_kg = bs.ReadInt32LE() / 256.0f;
    dyn->fuel_burn_kg_s = bs.ReadInt32LE() / 256.0f;
    dyn->oil = bs.ReadInt32LE() / 256.0f;
    dyn->field4 = bs.ReadInt32LE();
    // le code fait (valeur 24.8) shl 8 : le mot du fichier est la force en newtons
    dyn->ground_friction_n = (float)bs.ReadInt32LE();
    dyn->roll_rate_step_dps = bs.ReadFixedFloatLE();
    dyn->max_roll_rate_dps = bs.ReadFixedFloatLE();
    dyn->stall_alpha_deg = bs.ReadByte();
    dyn->wing_incidence_deg = bs.ReadByte();
    dyn->ground_max_sink_ms = bs.ReadFixedFloatLE();
    dyn->ground_max_speed_ms = bs.ReadFixedFloatLE();
    dyn->ground_max_bank_deg = bs.ReadByte();
    dyn->ground_max_nose_up_deg = bs.ReadByte();
    dyn->ground_max_nose_down_deg = bs.ReadByte();
    dyn->roll_reference_speed_ms = bs.ReadFixedFloatLE();
    dyn->incidence_drag_k = bs.ReadFixedFloatLE() * INCIDENCE_DRAG_SCALE;
    dyn->lift_at_zero = bs.ReadFixedFloatLE();
    dyn->lift_slope = bs.ReadFixedFloatLE();
    dyn->max_alpha_command_deg = bs.ReadByte();
    dyn->max_beta_command_deg = bs.ReadByte();
    dyn->max_g = bs.ReadByte();
    dyn->torque_roll_margin = bs.ReadFixedFloatLE();
    dyn->torque_roll = bs.ReadFixedFloatLE();
    dyn->gyroscopic = bs.ReadFixedFloatLE();
    dyn->roll_yaw_coupling = bs.ReadFixedFloatLE();
    dyn->dihedral = bs.ReadFixedFloatLE();
    dyn->ground_attitude_deg = bs.ReadFixedFloatLE();
    dyn->ground_attitude_speed_ms = bs.ReadFixedFloatLE();
    dyn->field29 = bs.ReadFixedFloatLE();
    dyn->never_exceed_speed_ms = bs.ReadFixedFloatLE();
    dyn->ai_speed_ms = bs.ReadUShort();
    delete this->wog_jdyn;
    this->wog_jdyn = dyn;

    // structure JDYN de Strike Commander, lue par SCCockpit (facteur de charge, carburant) et SCAIBrain : les
    // champs qui ont le même rôle dans les deux jeux, et les valeurs par défaut de Strike pour l'IA
    JDYN *strike = new JDYN();
    strike->fuel_capacity = (uint32_t)dyn->fuel_kg;
    strike->rate_limit_dps = dyn->roll_rate_step_dps;
    strike->max_turn_rate_dps = dyn->max_roll_rate_dps;
    strike->stall_alpha_deg = dyn->stall_alpha_deg;
    strike->wing_incidence_deg = dyn->wing_incidence_deg;
    strike->control_speed_ms = dyn->roll_reference_speed_ms;
    strike->induced_drag_k = dyn->incidence_drag_k;
    strike->lift_gain = dyn->lift_slope;
    strike->pitch_stick_gain = dyn->max_alpha_command_deg;
    strike->yaw_authority = dyn->max_beta_command_deg;
    strike->max_g = dyn->max_g;
    strike->ai_speed_max = STRIKE_AI_SPEED_MAX;
    strike->ai_speed_min = STRIKE_AI_SPEED_MIN;
    strike->ai_speed_cruise = STRIKE_AI_SPEED_CRUISE;
    strike->ai_engage_range = STRIKE_AI_ENGAGE_RANGE;
    strike->ai_unknown_8a = STRIKE_AI_UNKNOWN_8A;
    strike->ai_decision_weight = STRIKE_AI_DECISION_WEIGHT;
    this->jdyn = strike;
}

// copie de RSEntity::parseREAL_OBJT_JETP_WEAP, avec WPNG et WPNB
void WOGEntity::parseREAL_OBJT_JETP_WEAP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_WEAP_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DCOY"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_WEAP_DCOY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WPNS"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_WEAP_WPNS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WPNG"] = std::bind(&WOGEntity::parseWPNG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WPNB"] = std::bind(&WOGEntity::parseWPNB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HPTS"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_WEAP_HPTS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_WEAP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->weaps_standard = this->weaps;
}

// WPNG (bombes) : même lecture que WPNS (RSEntity::parseREAL_OBJT_JETP_WEAP_WPNS), rangée à part
void WOGEntity::parseWPNG(uint8_t *data, size_t size) {
    std::vector<WEAPS *> saved = this->weaps;
    this->weaps.clear();
    this->parseREAL_OBJT_JETP_WEAP_WPNS(data, size);
    this->weaps_ground = this->weaps;
    this->weaps = saved;
}

// WPNB (fusées) : même lecture que WPNS, rangée à part
void WOGEntity::parseWPNB(uint8_t *data, size_t size) {
    std::vector<WEAPS *> saved = this->weaps;
    this->weaps.clear();
    this->parseREAL_OBJT_JETP_WEAP_WPNS(data, size);
    this->weaps_balloon = this->weaps;
    this->weaps = saved;
}

void WOGEntity::selectLoadout(uint8_t missionType) {
    if (missionType == LOADOUT_GROUND && !this->weaps_ground.empty()) {
        this->weaps = this->weaps_ground;
        return;
    }
    if (missionType == LOADOUT_BALLOON && !this->weaps_balloon.empty()) {
        this->weaps = this->weaps_balloon;
        return;
    }
    if (!this->weaps_standard.empty()) {
        this->weaps = this->weaps_standard;
    }
}
