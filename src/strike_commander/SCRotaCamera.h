#pragma once
#include "SCOrbitCamera.h"

//
// Vue ROTA — même formule que CHASE/TARGET (cf. SCOrbitCamera). Une
// instance par RSCameraDef de typeCode RSCAM_ROTA réellement présent dans
// le monde (cf. SCCameraDirector::init()). La matrice d'orbite `orbit` est
// tournée par les entrées joueur (souris/joystick) et la distance `dist`
// est zoomable, au lieu de rester figée à l'identité. ASM
// (CAMERA_SYSTEM.md §4bis) :
//   Matrix_BuildAxisZ_572BC(orbit, dx<<8) ; Matrix_BuildAxisX_56EC3(orbit, dy<<8)
//   zoom : dist += / -= dword_70448, borné [taille*1, taille*4]
// PAS ENCORE CÂBLÉ : la lecture des entrées joueur (dx/dy, zoom in/out)
// n'est pas branchée ici — tick() ne fait pour l'instant que déléguer à
// SCOrbitCamera::tick() avec `orbit` restée à l'identité, donc ROTA se
// comporte comme CHASE tant que ce n'est pas fait. Voir tick() ci-dessous
// pour le point d'insertion exact.
//
class SCRotaCamera : public SCOrbitCamera {
public:
    static bool s_debug;;   // true = trace ROTA (activation + par frame) au stdout

    explicit SCRotaCamera(const RSCameraDef *def) : SCOrbitCamera(def) {}

    void tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) override;

protected:
    const char *debugLabel() const override;
    bool debugEnabled() const override;
};

class SCExternalCamera : public SCRotaCamera {
public:
    SCExternalCamera(const RSCameraDef *def, RSArea *area) : SCRotaCamera(def), area(area) {}

    float fov() const override;
    void activate(SCMissionActors *subject, SCMissionActors *target) override;
    void tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) override;
    void changeDistance(float meters) override;
    void turn(float heading, float pitch) override;
    void follow(SCMissionActors *actor) override;

protected:
    Vector3D lookDirection() const;
    virtual void stayAboveGround();

    RSArea *area;
    float heading{0.0f};
    float pitch{0.0f};
    float min_distance{0.0f};
    float max_distance{0.0f};
};
