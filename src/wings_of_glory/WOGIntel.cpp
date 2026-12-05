//
//  WOGIntel.cpp
//  libRealSpace
//
//  INTEL\INTEL.IFF de Wings of Glory (strike_commander_re/analysis/wings/WOG_IA.md § 3, IMPL_WOG_IA.md).
//
#include "WOGIntel.h"

namespace {
// valeurs par défaut d'EGLORY.EXE sans fichier (AI_LoadIntelTables_7CC68), une ligne par classe d'habileté
const uint16_t DEFAULT_FLOOR_ALTITUDE[WOGIntel::SKILL_CLASSES] = {
    300,
    200,
    100
};
const uint8_t DEFAULT_PITCH_STICK[WOGIntel::SKILL_CLASSES] = {
    8,
    12,
    16
};
const uint8_t DEFAULT_ROLL_STICK[WOGIntel::SKILL_CLASSES] = {
    8,
    10,
    16
};
const uint8_t DEFAULT_BANK_DEG[WOGIntel::SKILL_CLASSES] = {
    30,
    60,
    80
};
const uint16_t DEFAULT_PURSUIT_SPEED[WOGIntel::SKILL_CLASSES] = {
    45,
    50,
    55
};
// en-tête du NUMS de Strike Commander (INTEL.IFF de Strike), absent de celui de Wings of Glory : repris tel quel
// pour la formation, en attendant la lecture du code de formation d'EGLORY.EXE
const float STRIKE_UNKNOWN_OFFSET = -40.0f;
const int16_t STRIKE_UNKNOWN_A = 15;
const int16_t STRIKE_UNKNOWN_B = 25;
const float STRIKE_FORMATION_X = 300.0f;
const float STRIKE_FORMATION_Y = 0.0f;
const float STRIKE_FORMATION_Z = 0.0f;
const float STRIKE_UNKNOWN_VECTOR_X = 0.0f;
const float STRIKE_UNKNOWN_VECTOR_Y = 0.0f;
const float STRIKE_UNKNOWN_VECTOR_Z = -800.0f;
const float STRIKE_UNKNOWN_VALUE = 2000.0f;
} // namespace

WOGIntel::WOGIntel() {
    for (int i = 0; i < SKILL_CLASSES; i++) {
        this->floor_altitude[i] = DEFAULT_FLOOR_ALTITUDE[i];
        this->pitch_stick[i] = DEFAULT_PITCH_STICK[i];
        this->roll_stick[i] = DEFAULT_ROLL_STICK[i];
        this->bank_deg[i] = DEFAULT_BANK_DEG[i];
        this->pursuit_speed[i] = DEFAULT_PURSUIT_SPEED[i];
    }
}

void WOGIntel::InitFromRAM(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INTL"] = std::bind(&WOGIntel::parseINTL, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGIntel::parseINTL(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["VERS"] = std::bind(&WOGIntel::parseINTL_VERS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["NUMS"] = std::bind(&WOGIntel::parseINTL_NUMS, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// VERS : un octet (Resource_ReadByte_8EF60) comparé à 6
void WOGIntel::parseINTL_VERS(uint8_t *data, size_t size) {
    if (data == nullptr || size < 1) {
        return;
    }
    this->version = data[0];
}

// NUMS : 7 × i32, 3 × u16, 3 × 3 × u8, 3 × u16, u8 (little-endian)
void WOGIntel::parseINTL_NUMS(uint8_t *data, size_t size) {
    if (data == nullptr || size < NUMS_SIZE || this->version != VERSION) {
        printf("WOGIntel: NUMS ignoré (version %d, %d octets), valeurs par défaut\n", this->version, (int)size);
        return;
    }
    ByteStream bs(data, size);
    this->range_gun = bs.ReadInt32LE();
    this->range_medium = bs.ReadInt32LE();
    this->range_far = bs.ReadInt32LE();
    this->range_close = bs.ReadInt32LE();
    this->range_long = bs.ReadInt32LE();
    this->range_ground = bs.ReadInt32LE();
    this->unknown_range = bs.ReadInt32LE();
    for (int i = 0; i < SKILL_CLASSES; i++) {
        this->floor_altitude[i] = bs.ReadUShort();
    }
    for (int i = 0; i < SKILL_CLASSES; i++) {
        this->pitch_stick[i] = bs.ReadByte();
    }
    for (int i = 0; i < SKILL_CLASSES; i++) {
        this->roll_stick[i] = bs.ReadByte();
    }
    for (int i = 0; i < SKILL_CLASSES; i++) {
        this->bank_deg[i] = bs.ReadByte();
    }
    for (int i = 0; i < SKILL_CLASSES; i++) {
        this->pursuit_speed[i] = bs.ReadUShort();
    }
    this->last_byte = bs.ReadByte();
    this->loaded = true;
}

void WOGIntel::fillStrikeIntel(RSIntel &intel) {
    intel.version = this->version;
    intel.unknown_offset = STRIKE_UNKNOWN_OFFSET;
    intel.unknown_a = STRIKE_UNKNOWN_A;
    intel.unknown_b = STRIKE_UNKNOWN_B;
    intel.formation_offset.x = STRIKE_FORMATION_X;
    intel.formation_offset.y = STRIKE_FORMATION_Y;
    intel.formation_offset.z = STRIKE_FORMATION_Z;
    intel.unknown_vector.x = STRIKE_UNKNOWN_VECTOR_X;
    intel.unknown_vector.y = STRIKE_UNKNOWN_VECTOR_Y;
    intel.unknown_vector.z = STRIKE_UNKNOWN_VECTOR_Z;
    // EGLORY.EXE lit la distance de tir comme un entier en mètres (Strike Commander : 24.8)
    intel.range_gun = (float)this->range_gun;
    intel.range_medium = this->range_medium;
    intel.range_far = this->range_far;
    intel.range_close = this->range_close;
    intel.range_long = this->range_long;
    intel.range_ground = this->range_ground;
    intel.unknown_range = this->unknown_range;
    intel.unknown_value = STRIKE_UNKNOWN_VALUE;
    intel.status_flag = (this->last_byte & 1) != 0;
}
