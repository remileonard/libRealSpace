//
//  WOGEntity.cpp
//  libRealSpace

#include "WOGEntity.h"

namespace {
const int16_t STRIKE_AI_SPEED_MAX = 500;
const int16_t STRIKE_AI_SPEED_MIN = 100;
const int16_t STRIKE_AI_SPEED_CRUISE = 231;
const float STRIKE_AI_ENGAGE_RANGE = 11005.0f;
const uint8_t STRIKE_AI_UNKNOWN_8A = 3;
const uint8_t STRIKE_AI_DECISION_WEIGHT = 2;
const uint8_t LOADOUT_GROUND = 1;
const uint8_t LOADOUT_BALLOON = 2;
const float INCIDENCE_DRAG_SCALE = 2.5f;
}

WOGEntity::~WOGEntity() {
    delete this->wog_jdyn;
}

bool WOGEntity::flies() {
    return this->airship == AIRSHIP_ZEPPELIN || this->airship == AIRSHIP_BALLOON;
}

bool WOGEntity::isAircraft() {
    return RSEntity::isAircraft() || this->flies();
}

// Zeppelin, ballon et épave du Zeppelin, en plus des classes d'objets de Strike Commander
void WOGEntity::parseREAL_OBJT(uint8_t *data, size_t size) {
    RSEntity::parseREAL_OBJT(data, size);
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["ZEPP"] = std::bind(&WOGEntity::parseREAL_OBJT_ZEPP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["BLLN"] = std::bind(&WOGEntity::parseREAL_OBJT_BLLN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DZEP"] = std::bind(&WOGEntity::parseREAL_OBJT_DZEP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGEntity::parseREAL_OBJT_ZEPP(uint8_t *data, size_t size) {
    this->airship = AIRSHIP_ZEPPELIN;
    this->parseAirship(data, size);
}

void WOGEntity::parseREAL_OBJT_BLLN(uint8_t *data, size_t size) {
    this->airship = AIRSHIP_BALLOON;
    this->parseAirship(data, size);
}

void WOGEntity::parseREAL_OBJT_DZEP(uint8_t *data, size_t size) {
    this->airship = AIRSHIP_WRECK;
    this->parseAirship(data, size);
}

void WOGEntity::parseAirship(uint8_t *data, size_t size) {
    this->entity_type = EntityType::object_mobile;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&WOGEntity::parseREAL_OBJT_JETP_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&WOGEntity::parseAirship_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&WOGEntity::parseAirship_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    printf("WOGEntity: %s, dirigeable %d, %d points de vie, epave %s %s\n", this->name.c_str(), (int)this->airship, this->health, this->destroyed_object_name.c_str(), this->destroyed_object != nullptr ? "lue" : "absente");
}

void WOGEntity::parseAirship_DEST(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    std::string wreck_name = bs.ReadString(8);
    std::transform(wreck_name.begin(), wreck_name.end(), wreck_name.begin(), ::toupper);
    this->destroyed_object_name = assetsManager.object_root_path + wreck_name + ".IFF";
    TreEntry *entry = assetsManager.GetEntryByName(this->destroyed_object_name);
    if (entry == nullptr) {
        return;
    }
    WOGEntity *wreck = new WOGEntity();
    this->children.push_back(wreck);
    wreck->InitFromRAM(entry->data, entry->size, this->destroyed_object_name);
    this->destroyed_object = wreck;
}

void WOGEntity::parseAirship_DYNM(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["ZEPD"] = std::bind(&WOGEntity::parseAirship_DYNM_ZEPD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["BLND"] = std::bind(&WOGEntity::parseAirship_DYNM_BLND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DZPD"] = std::bind(&WOGEntity::parseAirship_DYNM_DZPD, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGEntity::parseAirship_DYNM_ZEPD(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    this->zepd.acceleration = bs.ReadFixedFloatLE();
    this->zepd.max_speed = bs.ReadFixedFloatLE();
    this->zepd.turn_rate = bs.ReadFixedFloatLE();
    this->zepd.lift = bs.ReadFixedFloatLE();
    this->zepd.damping = bs.ReadFixedFloatLE();
    this->zepd.lift_loss = bs.ReadFixedFloatLE();
    this->zepd.sink_rate = bs.ReadFixedFloatLE();
}

void WOGEntity::parseAirship_DYNM_BLND(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    this->blnd.speed = bs.ReadFixedFloatLE();
    this->blnd.lift = bs.ReadFixedFloatLE();
    this->blnd.sink = bs.ReadFixedFloatLE();
}

void WOGEntity::parseAirship_DYNM_DZPD(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    this->dzpd.acceleration = bs.ReadFixedFloatLE();
    this->dzpd.max_speed = bs.ReadFixedFloatLE();
    this->dzpd.pitch_rate = bs.ReadFixedFloatLE();
}

void WOGEntity::parseREAL_OBJT_JETP_DYNM_THRS(uint8_t *data, size_t size) {
    if (size != 4) {
        RSEntity::parseREAL_OBJT_JETP_DYNM_THRS(data, size);
        return;
    }
    ByteStream bs(data, size);
    this->horsepower = bs.ReadFixedFloatLE();
}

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
    delete this->jdyn;
    this->jdyn = strike;
}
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
void WOGEntity::parseWPNG(uint8_t *data, size_t size) {
    std::vector<WEAPS *> saved = this->weaps;
    this->weaps.clear();
    this->parseREAL_OBJT_JETP_WEAP_WPNS(data, size);
    this->weaps_ground = this->weaps;
    this->weaps = saved;
}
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
