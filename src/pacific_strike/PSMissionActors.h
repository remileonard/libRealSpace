#pragma once
#include "../strike_commander/precomp.h"
#include "PSDamage.h"
#include "PSEntity.h"
#include "PSLandingOfficer.h"

class PSMissionActors : public SCMissionActors {
public:
    bool respondToRadioMessage(int message_id, SCMission *mission, SCMissionActors *sender = nullptr) override;
    bool setObjective(prog_op command, uint8_t arg) override;

protected:
    void forcedMessage(uint8_t message);
    bool last_in_progress{ false };
};

class PSMissionActorsShip : public PSMissionActors {
public:
    ~PSMissionActorsShip() override;
    bool takeZoneDamage(SCSimulatedObject *weapon, int points);
    bool respondToRadioMessage(int message_id, SCMission *mission, SCMissionActors *sender = nullptr) override;
    PSLandingOfficer *officer{ nullptr };

protected:
    void onMissionUpdate(const MissionUpdateEvent &event) override;

private:
    enum ShipState {
        SHIP_AFLOAT,
        SHIP_CAPSIZING,
        SHIP_SINKING,
        SHIP_GONE
    };
    PSDamage::Systems systems;
    std::vector<std::string> lost_systems;
    bool systems_ready{ false };
    ShipState state{ SHIP_AFLOAT };
    float depth{ 0.0f };
    float list{ 0.0f };
    float nose_up{ 0.0f };
    float surface{ 0.0f };
    PSEntity::ShipData ship;
    void initSystems();
    void callOfficer(SCMissionActors *pilot);
    bool systemLost(const std::string &zone, const std::string &name);
    void checkSystems();
    void burnAt(const std::string &zone);
    void placeHull();
};

// Tourelle portée par un avion ou un navire (enfant SWPN du chunk CHLD) : un SWPN qui suit son porteur. Elle n'est pas dans la liste
// des acteurs de la mission : ni visée, ni touchée, ni comptée par les scripts.
class PSMissionActorsTurret : public SCMissionActorsSwpn {
public:
    SCMissionActors *parent{ nullptr };
    // Enregistrement CHLD du porteur : décalage (nez = z, haut = y, droite = x) ; lacet positif vers la droite, tangage
    // positif vers le haut.
    RSEntity::CHLD *mount{ nullptr };
    float azimuth{ 0.0f };
    float elevation{ 0.0f };
    bool manned{ false };
    Vector3D gunPosition();
    Vector3D barrelToWorld(Vector3D local);
    Vector3D parentToWorld(Vector3D model);
    void steer(float new_azimuth, float new_elevation);
    void manualFire(bool unlimited);
    void onMissionUpdate(const MissionUpdateEvent &event) override;

protected:
    void updateFire() override;

private:
    float fire_wait{ 0.0f };
    bool gun_sounding{ false };
    bool parentActive();
    Vector3D parentPosition();
    Vector3D parentVelocity();
    Vector3D mountToWorld(Vector3D local);
    bool targetLost();
    Vector3D aimPoint(float lead);
    bool turnTowards(Vector3D to_target, float dt);
    void fireBarrel(Vector3D barrel, float lead);
    void fire(float lead, SoundEffectIds sound);
    void giveShotsToParent();
};
