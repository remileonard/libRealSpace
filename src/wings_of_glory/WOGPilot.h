//
//  WOGPilot.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGPilot : public SCPilot {
public:
    bool CmdRollTo(float bank_deg, float deadzone_deg) override;
};
