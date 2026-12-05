//
//  WOGIntel.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGIntel {
public:
    static const int SKILL_CLASSES = 3;
    static const uint8_t VERSION = 6;
    static const size_t NUMS_SIZE = 50;

    int32_t range_gun{ 150 };
    int32_t range_medium{ 50 };
    int32_t range_far{ 100 };
    int32_t range_close{ 10 };
    int32_t range_long{ 20 };
    int32_t range_ground{ 1500 };
    int32_t unknown_range{ 3100 };
    uint16_t floor_altitude[SKILL_CLASSES];
    uint8_t pitch_stick[SKILL_CLASSES];
    uint8_t roll_stick[SKILL_CLASSES];
    uint8_t bank_deg[SKILL_CLASSES];
    uint16_t pursuit_speed[SKILL_CLASSES];
    uint8_t last_byte{ 1 };
    bool loaded{ false };

    WOGIntel();
    void InitFromRAM(uint8_t *data, size_t size);
    void fillStrikeIntel(RSIntel &intel);

private:
    uint8_t version{ 0 };
    void parseINTL(uint8_t *data, size_t size);
    void parseINTL_VERS(uint8_t *data, size_t size);
    void parseINTL_NUMS(uint8_t *data, size_t size);
};
