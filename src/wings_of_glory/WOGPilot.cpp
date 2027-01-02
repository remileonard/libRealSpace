//
//  WOGPilot.cpp
//  libRealSpace

#include "WOGPilot.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGProf.h"
#include <algorithm>

bool WOGPilot::CmdRollTo(float bank_deg, float deadzone_deg) {
    if (this->actor != nullptr) {
        WOGIntel *intel = WOGMission::intelOf(this->actor->mission);
        if (intel != nullptr) {
            float limit = (float)intel->bank_deg[WOGProf::skillClassOf(this->actor->profile)];
            bank_deg = (std::clamp)(bank_deg, -limit, limit);
        }
    }
    return SCPilot::CmdRollTo(bank_deg, deadzone_deg);
}

float WOGPilot::rollStickFromError(float error, float dt) {
    float max_rate = this->plane->maxRollRate();
    if (max_rate == 0.0f) {
        return 0.0f;
    }
    float rate = -(float)this->plane->roll_speed;
    float target = rate + ROLL_RESPONSE_PER_S * ROLL_RESPONSE_PER_S * error - 2.0f * ROLL_RESPONSE_PER_S * rate;
    target = (std::clamp)(target, -max_rate, max_rate);
    return 16.0f * target / max_rate;
}
