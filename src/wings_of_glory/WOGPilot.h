//
//  WOGPilot.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGPilot : public SCPilot {
public:
    static constexpr int GUN_WEAPON_ID = 12;
    static constexpr uint16_t GUN_MASK = 1 << (GUN_WEAPON_ID - 1);
    bool CmdRollTo(float bank_deg, float deadzone_deg) override;
    float rollStickFromError(float error, float dt) override;
    void FlyTo() override;
    void aimGun(SCMissionActors *target, float turn_rate_dps, bool trigger);
    void releaseGun();
    Vector3D gunLead(SCMissionActors *target);

private:
    static constexpr float ROLL_RESPONSE_PER_S = 1.5f;
    SCMissionActors *gun_target{nullptr};
    float gun_turn_rate_dps{0.0f};
    bool gun_trigger{false};
    void turnNoseTo(Vector3D direction, float max_angle_deg);
};
