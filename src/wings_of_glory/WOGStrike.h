//
//  WOGStrike.h
//  libRealSpace
//
//  Le vol de Wings of Glory (strike_commander_re/analysis/wings/IMPL_WOG_VOL.md).
//
#pragma once
#include "../strike_commander/precomp.h"
#include "WOGMission.h"

// SCStrike avec la mission de Wings of Glory (WOGMission). SCStrike est une base virtuelle, comme pour PSStrike :
// R4WOGStrike la partage avec R4Strike.
class WOGStrike : public virtual SCStrike {
public:
    WOGStrike();
    ~WOGStrike();

protected:
    SCMission *createMission(char const *missionName) override;
};
