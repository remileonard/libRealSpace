#pragma once
#include "../strike_commander/precomp.h"

class PSMiscParser {
public:
    struct Kills {
        std::string name;
        int air{ 0 };
        int ground{ 0 };
        int ships{ 0 };
    };
    std::vector<Kills> kills;
    void InitFromRam(uint8_t *data, size_t size);

private:
    static const int PILOT_COUNT = 8;
    static const size_t NAME_MAX_LENGTH = 15;
    void parseMISC(uint8_t *data, size_t size);
    void parseMISC_KILL(uint8_t *data, size_t size);
};
