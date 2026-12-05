//
//  WOGStrike.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGMission.h"

class WOGStrike : public virtual SCStrike {
public:
    WOGStrike();
    ~WOGStrike();

protected:
    SCMission *createMission(char const *missionName) override;
};
