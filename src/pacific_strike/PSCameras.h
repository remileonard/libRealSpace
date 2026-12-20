#pragma once
#include "../strike_commander/precomp.h"
#include "../strike_commander/SCChaseCamera.h"
#include "../strike_commander/SCRotaCamera.h"
#include "../strike_commander/SCVictimCamera.h"
#include "../strike_commander/SCWeaponCamera.h"

class PSPursuitCamera : public SCPursuitCamera {
public:
    PSPursuitCamera(const RSCameraDef *def, RSArea *area) : SCPursuitCamera(def, area) {}
    void tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) override;
};

class PSExternalCamera : public SCExternalCamera {
public:
    PSExternalCamera(const RSCameraDef *def, RSArea *area) : SCExternalCamera(def, area) {}
    void follow(SCMissionActors *actor) override;
    void changeDistance(float meters) override;

protected:
    void stayAboveGround() override;
};

class PSVictimCamera : public SCVictimCamera {
public:
    static const size_t PARAM_TOTAL = 4;
    PSVictimCamera(const RSCameraDef *def, RSArea *area) : SCVictimCamera(def, area) {}
    void start(SCMissionActors *victim, SCMissionActors *player, Vector3D direction) override;
};

class PSWeaponCamera : public SCWeaponCamera {
public:
    PSWeaponCamera(const RSCameraDef *def, RSArea *area) : SCWeaponCamera(def, area) {}
    void tick(float dt, Vector3D &out_pos, Vector3D &out_aim, Vector3D &out_up) override;

protected:
    void prepare(SCSimulatedObject *weapon, SCMissionActors *player) override;
    void trackBomb(float frames) override;

private:
    bool is_torpedo{ false };
};
