//
//  WOGBrain.h
//  libRealSpace

#pragma once
#include "../strike_commander/SCAIBrain.h"

class WOGIntel;
class WOGBrain : public SCAIBrain {
public:
    WOGBrain(SCMissionActors *owner);
    bool say(uint8_t message, bool urgent) override;
    void noteHit(SCSimulatedObject *weapon, SCMissionActors *shooter) override;
    void planeDestroyed() override {}
    void abandonPlane(float damage) override;
    void radioEvents() override;

protected:
    WOGIntel *intel();
    int skillClass();
    float floorAltitude() override;
    bool tooLow() override;
};
