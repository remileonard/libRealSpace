//
//  WOGProf.h
//  libRealSpace
#pragma once
#include "../strike_commander/precomp.h"

class WOGProf : public RSProf {
public:
    uint8_t atrb_extra{ 0 };

    int skillClass();
    static int skillClassOf(RSProf *profile);

protected:
    void parsePROF__AI_ATRB(uint8_t *data, size_t size) override;
};
