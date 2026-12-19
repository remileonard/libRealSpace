//
//  WOGStrike.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGMission.h"
#include "WOGCockpit.h"

class WOGStrike : public virtual SCStrike {
public:
    WOGStrike();
    ~WOGStrike();

    SCCockpit *createCockpit() override;
    SCVirtualCockpit *createVirtualCockpit(SCCockpit *cockpit) override;
    SCFlightOptions *createFlightOptions() override;
    bool hasTargetLock() override { return false; }

protected:
    SCMission *createMission(char const *missionName) override;
};
