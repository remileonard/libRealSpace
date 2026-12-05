//
//  WOGBrain.h
//  libRealSpace

#pragma once
#include "../strike_commander/SCAIBrain.h"

class WOGIntel;
class WOGBrain : public SCAIBrain {
public:
    WOGBrain(SCMissionActors *owner);

protected:
    WOGIntel *intel();
    int skillClass();
    float floorAltitude() override;
    bool tooLow() override;
};
