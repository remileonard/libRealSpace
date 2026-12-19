#pragma once
#include "../strike_commander/precomp.h"
#include "../strike_commander/SCJetpPlane.h"
#include "PSEntity.h"


class PSPlane : public SCJetpPlane {
protected:

    enum PSWeaponMask : uint8_t {
        PS_MASK_NONE = 0,
        PS_MASK_BOMB_100LB = 1,
        PS_MASK_BOMB_500LB = 2,
        PS_MASK_BOMB_1000LB = 4,
        PS_MASK_TORPEDO = 8,
        PS_MASK_ROCKET = 16,
        PS_MASK_NAPALM = 32,
        PS_MASK_GUN = 64
    };
    enum FlightModel {
        FLIGHT_MODEL_ACE = 0,
        FLIGHT_MODEL_VETERAN = 1,
        FLIGHT_MODEL_ROOKIE = 2
    };
    int flight_model{ FLIGHT_MODEL_VETERAN };
    int enemy_ai{ 0 };
    int thrust_notch_computed{ -1 };
    int thrust_frame{ 0 };

    static PSWeaponMask weaponMask(RSEntity *weapon);
    int loadOnHardpoint(size_t hardpoint, RSEntity::WEAPS *weapon, int count);
    float lowSpeedPowerFactor();
    bool gearContactAllowed() override;
    float groundNoseDownSpeed() override;
    float pitchCommandDegrees(float q, float bankDeg) override;
    float dragAlphaDegrees() override;
    void updateGroundPitch(float gain) override;

public:
    PSPlane(float LmaxDEF, float LminDEF, float Fmax, float Smax, float ELEVF_CSTE, float ROLLFF_CSTE, float s, float W, float fuel_weight, float Mthrust, float b, float ie_pi_AR, int MIN_LIFT_SPEED, RSArea *area, float x, float y, float z);
    void computeThrust() override;
    void InitLoadout() override;
    int isOnRunWay() override;
    int systemDamagePercent(const std::string &name);
    bool seriouslyDamaged();
    bool criticallyDamaged();
    int gunHardpoint();
    int hardpointForMask(uint8_t mask);
    uint8_t hardpointMask(int hardpoint);
    void Shoot(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;
    void ShootDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;
    void firePacific(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission);
    void launchFromHardpoint(int hardpoint, SCMissionActors *target, SCMission *mission);
};
