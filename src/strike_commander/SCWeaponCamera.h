#pragma once
#include "SCOrbitCamera.h"

class SCSimulatedObject;

class SCWeaponCamera : public SCOrbitCamera {
public:
    SCWeaponCamera(const RSCameraDef *def, RSArea *area) : SCOrbitCamera(def), area(area) {}

    float fov() const override;
    void activate(SCMissionActors *subject, SCMissionActors *target) override;
    void tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) override;
    bool isFinished() const override;
    bool isSlowMotion() const override;
    void start(SCSimulatedObject *weapon, SCMissionActors *player);
    void startFrom(SCSimulatedObject *weapon, SCMissionActors *player, Vector3D position, Vector3D look);

    enum WeaponParam {
        PARAM_MISSILE_START = 0,
        PARAM_BOMB_START = 3,
        PARAM_WATCH_TIME = 6,
        PARAM_MISSILE_OFFSET = 7,
        PARAM_BOMB_OFFSET = 10,
        PARAM_POSITION_LAG = 13,
        PARAM_BOMB_LAG = 14,
        PARAM_LOOK_LAG = 15,
        PARAM_CONE = 16,
        PARAM_NEAR_RATE = 17,
        PARAM_FAR_RATE = 18,
        PARAM_IMPACT_TIME = 19,
        PARAM_TARGET_OFFSET = 20,
        PARAM_AFTER_TIME = 23,
        PARAM_TOTAL = 24
    };

protected:
    const char *debugLabel() const override;
    bool debugEnabled() const override;

protected:
    enum State {
        STATE_WATCH,
        STATE_TRACK,
        STATE_BOMB,
        STATE_IMPACT,
        STATE_BOMB_IMPACT,
        STATE_FOLLOW_TARGET,
        STATE_RISE
    };
    virtual void prepare(SCSimulatedObject *weapon, SCMissionActors *player);
    void setState(State state);
    Vector3D param(WeaponParam first) const;
    Vector3D playerToWorld(const Vector3D &local) const;
    void turnTowards(const Vector3D &point, float lag, float frames);
    void watchLaunch(float dt);
    void trackMissile(float frames);
    void checkImpact();
    void waitForImpact(float frames);
    virtual void trackBomb(float frames);
    void watchBombImpact(float dt);
    void followTarget(float dt, float frames);
    void rise(float dt);

    RSArea *area;
    SCSimulatedObject *weapon{nullptr};
    SCMissionActors *player{nullptr};
    SCMissionActors *weapon_target{nullptr};
    State state{STATE_WATCH};
    bool is_bomb{false};
    bool slow_motion{false};
    bool rising{false};
    Vector3D player_offset{0.0f, 0.0f, 0.0f};
    Vector3D look{0.0f, 0.0f, -1.0f};
    Vector3D weapon_position{0.0f, 0.0f, 0.0f};
    Vector3D weapon_velocity{0.0f, 0.0f, 0.0f};
    Vector3D relative{0.0f, 0.0f, 0.0f};
    Vector3D rise_position{0.0f, 0.0f, 0.0f};
    Vector3D rise_side{0.0f, 0.0f, 0.0f};
    float near_distance{0.0f};
    float far_distance{0.0f};
    float watch_time{0.0f};
    float after_time{0.0f};
};
