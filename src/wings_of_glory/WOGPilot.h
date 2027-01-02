//
//  WOGPilot.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGPilot : public SCPilot {
public:
    bool CmdRollTo(float bank_deg, float deadzone_deg) override;
    float rollStickFromError(float error, float dt) override;

private:
    static constexpr float ROLL_RESPONSE_PER_S = 1.5f;
};
