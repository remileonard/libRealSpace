#pragma once
#include "SCOrbitCamera.h"

class SCVictimCamera : public SCOrbitCamera {
public:
    SCVictimCamera(const RSCameraDef *def, RSArea *area) : SCOrbitCamera(def), area(area) {}

    float fov() const override;
    void activate(SCMissionActors *subject, SCMissionActors *target) override;
    void tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) override;
    bool isFinished() const override;
    virtual void start(SCMissionActors *victim, SCMissionActors *player, Vector3D direction);

protected:
    const char *debugLabel() const override;
    bool debugEnabled() const override;

protected:
    enum VictimParam {
        PARAM_DURATION = 0,
        PARAM_OFFSET_RIGHT = 1,
        PARAM_OFFSET_FORWARD = 2,
        PARAM_OFFSET_UP = 3
    };
    void followPlane(float frames);
    void approachWreck(float dt);

    RSArea *area;
    SCMissionActors *player{nullptr};
    Vector3D anchor{0.0f, 0.0f, 0.0f};
    Vector3D look{0.0f, 0.0f, -1.0f};
    float max_distance{0.0f};
    float closing_speed{0.0f};
    float time_left{0.0f};
};
