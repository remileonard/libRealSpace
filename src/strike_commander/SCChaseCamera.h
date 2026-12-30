#pragma once
#include "SCOrbitCamera.h"

//
// Vue CHASE — caméra orbitale à orbite figée (identité) derrière l'avion
// suivi. Cf. SCOrbitCamera pour la formule complète. Une instance par
// RSCameraDef de typeCode RSCAM_CHAS réellement présent dans le monde
// (cf. SCCameraDirector::init()).
//
class SCChaseCamera : public SCOrbitCamera {
public:
    static bool s_debug;;   // true = trace CHASE (activation + par frame) au stdout

    explicit SCChaseCamera(const RSCameraDef *def) : SCOrbitCamera(def) {}

protected:
    const char *debugLabel() const override;
    bool debugEnabled() const override;
};

class SCPursuitCamera : public SCChaseCamera {
public:
    SCPursuitCamera(const RSCameraDef *def, RSArea *area) : SCChaseCamera(def), area(area) {}

    float fov() const override;
    void activate(SCMissionActors *subject, SCMissionActors *target) override;
    void tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) override;
    void changeDistance(float meters) override;

protected:
    Vector3D offsetBehind(float distance) const;

    RSArea *area;
    Vector3D look{0.0f, 0.0f, -1.0f};
};
