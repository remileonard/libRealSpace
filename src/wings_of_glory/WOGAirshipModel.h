//
//  WOGAirshipModel.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGEntity.h"

// Modèle de mouvement simple des objets volants qui ne sont pas des avions : Zeppelin, ballon et épave du Zeppelin (les classes
// dérivées de Dynamics dans le jeu, chunks ZEPD, BLND et DZPD). Distances en mètres, angles en degrés, nez en bas = tangage négatif.
class WOGAirshipModel {
public:
    Vector3D position;
    Vector3D velocity;
    float heading{ 0.0f };
    float pitch{ 0.0f };
    virtual ~WOGAirshipModel() {}
    void start(Vector3D where, float cap, float speed);
    // vers le point demandé ; damage = part des points de vie perdue, de 0 à 1
    virtual void flyTo(Vector3D destination, float damage, float dt) = 0;
    virtual void hold(float damage, float dt) = 0;

protected:
    float groundSpeed();
    void move(float dt);
    static float approach(float value, float wanted, float step);
};

class WOGZeppelinModel : public WOGAirshipModel {
public:
    explicit WOGZeppelinModel(const WOGZEPD &data);
    void flyTo(Vector3D destination, float damage, float dt) override;
    void hold(float damage, float dt) override;

private:
    WOGZEPD data;
    void changeSpeed(float wanted, float dt);
    void turnTowards(Vector3D destination, float dt);
    void settle(float damage, float dt);
};

class WOGBalloonModel : public WOGAirshipModel {
public:
    explicit WOGBalloonModel(const WOGBLND &data);
    void flyTo(Vector3D destination, float damage, float dt) override;
    void hold(float damage, float dt) override;

private:
    WOGBLND data;
};

class WOGWreckModel : public WOGAirshipModel {
public:
    explicit WOGWreckModel(const WOGDZPD &data);
    void flyTo(Vector3D destination, float damage, float dt) override;
    void hold(float damage, float dt) override;
    void fall(float ground, float dt);
    bool isSmoking();
    bool isFinished();
    int smokePuffs();
    // point de fumée tiré au hasard autour de la coque, dans le repère du modèle (nez = x, haut = y, droite = z)
    Vector3D smokePoint();

private:
    WOGDZPD data;
    float stop_pitch{ 0.0f };
    float tilt{ 0.0f };
    float time_left{ 0.0f };
    bool landed{ false };
    bool smoking{ false };
    float restAltitude(float ground);
};
