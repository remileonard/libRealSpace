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
