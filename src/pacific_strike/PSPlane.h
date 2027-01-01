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
    float gear_timer{ 0.0f };
    bool gear_moving{ false };
    bool gear_out{ false };
    bool wire_armed{ false };
    // objet porté sous l'avion, hors des armes tirables ; place : x = droite, y = haut, z = arrière
    RSEntity *carried_entity{ nullptr };
    Vector3D carried_offset;
    std::vector<float> station_timers;
    int enemy_ai{ 0 };
    int thrust_notch_computed{ -1 };
    int thrust_frame{ 0 };

    static PSWeaponMask weaponMask(RSEntity *weapon);
    int loadOnHardpoint(size_t hardpoint, RSEntity::WEAPS *weapon, int count);
    float lowSpeedPowerFactor();
    bool gearContactAllowed() override;
    void checkStatus() override;
    void catchWire();
    static constexpr float WIRE_ARM_HEIGHT = 10.0f;
    static constexpr float WIRE_SPEED = 6.0f;
    static constexpr float WIRE_NOSE_DOWN_MARGIN = 10.0f;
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
    void launchTorpedo(int hardpoint, SCMission *mission);
    float groundSteeringSpeed() override;
    void updateVelocity() override;
    void rotateAttitude(float pitch_rad, float yaw_rad, float roll_rad, float dt) override;
    void updateGroundPitch(float gain) override;
    void updateGear(float dt) override;

public:
    void updateEngineSound() override;
    void setDifficulty(int player_flight_model, int enemy_intelligence);
    PSPlane(RSArea *area, MISN_PART *part);
    void RenderSmoke() override;
    void attachCarried(RSEntity *entity, Vector3D offset);
    bool detachCarried();
    void strikeCarrier();
    void computeThrust() override;
    void InitLoadout() override;
    int isOnRunWay() override;
    int systemDamagePercent(const std::string &name);
    float stickSide(int full) const;
    float stickHeight(int full) const;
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
