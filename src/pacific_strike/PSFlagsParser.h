#pragma once
#include "../strike_commander/precomp.h"

class PSFlagsParser {
public:
    std::vector<uint8_t> values;
    void InitFromRam(uint8_t *data, size_t size);

private:
    void parseFLAG(uint8_t *data, size_t size);
    void parseFLAG_FLAG(uint8_t *data, size_t size);
};
