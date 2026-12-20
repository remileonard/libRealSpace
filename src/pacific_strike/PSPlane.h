#pragma once
#include "../strike_commander/precomp.h"
#include "../strike_commander/SCJetpPlane.h"
#include "PSEntity.h"


class PSPlane : public SCJetpPlane {
public:
    enum FlightModel {
        FLIGHT_MODEL_ACE = 0,
        FLIGHT_MODEL_VETERAN = 1,
        FLIGHT_MODEL_ROOKIE = 2
    };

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
    enum HardpointType {
        HARDPOINT_WING_GUN = 0,
        HARDPOINT_NOSE_GUN = 4
    };
    int flight_model{ FLIGHT_MODEL_VETERAN };
    int armed_wing_guns{ 0 };
    int armed_nose_guns{ 0 };
    bool all_guns{ false };
    int last_gun_station{ -1 };
    float gun_frame_timer{ 0.0f };
    std::vector<float> station_timers;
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
    float storesMassKg() override;
    float sideForceFactor() override;
    bool stallsApply();
    float stallSpeed();
    bool liftStalled(float speed) override;
    bool sideStalled(float speed) override;
    bool attitudeFlowReversed() override;
    void computeLift() override;
    void updateWeaponTimers(float dt) override;
    bool isGunStation(int hardpoint);
    int gunCount(HardpointType type);
    int firstGun(HardpointType type);
    int nextGunStation(HardpointType type);
    bool fireGunStation(int hardpoint, SCMission *mission);
    void fireGuns(int hardpoint, SCMission *mission);
    void computeDrag() override;
    bool keepsLiftWhenWrecked() override;
    float wreckRollRate(float servoStep) override;
    void onPlaneWreck(const PlaneWreckEvent &event) override;
    Vector3D gunInitialVelocity(int weapon_hard_point_id) override;
    int systemLeft(const std::string &name);
    int absorb(const std::string &zone, const std::string &name, int points);
    static const char *zoneArmor(const std::string &zone);
    static std::string randomZone();
    float groundSteeringSpeed() override;
    void updateVelocity() override;
    void rotateAttitude(float pitch_rad, float yaw_rad, float roll_rad, float dt) override;
    void updateGroundPitch(float gain) override;

public:
    void setDifficulty(int player_flight_model, int enemy_intelligence);
    PSPlane(float LmaxDEF, float LminDEF, float Fmax, float Smax, float ELEVF_CSTE, float ROLLFF_CSTE, float s, float W, float fuel_weight, float Mthrust, float b, float ie_pi_AR, int MIN_LIFT_SPEED, RSArea *area, float x, float y, float z);
    void computeThrust() override;
    void InitLoadout() override;
    int isOnRunWay() override;
    int systemDamagePercent(const std::string &name);
    void takeZoneDamage(const std::string &hit_zone, int points);
    int systemsLeft();
    bool seriouslyDamaged();
    bool criticallyDamaged();
    int gunHardpoint();
    bool isGunSelected();
    bool nextGuns();
    bool selectAllGuns();
    bool nextOrdnance();
    int armedGuns();
    std::string weaponText();
    int hardpointForMask(uint8_t mask);
    uint8_t hardpointMask(int hardpoint);
    void Shoot(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;
    void ShootDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;
    void firePacific(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission);
    void launchFromHardpoint(int hardpoint, SCMissionActors *target, SCMission *mission);
};
