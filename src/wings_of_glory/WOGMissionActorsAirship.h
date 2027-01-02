//
//  WOGMissionActorsAirship.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGAirshipModel.h"

// Zeppelin ou ballon d'une mission : ordres, points de vie et épave. Le mouvement est celui de son modèle (WOGAirshipModel).
class WOGMissionActorsAirship : public SCMissionActors {
public:
    ~WOGMissionActorsAirship() override;
    // après le chargement de l'objet de mission
    void setUp();
    // objet neuf, à sa place de départ
    void restore();
    // points retirés par un impact : parfois la totalité
    int impactPoints(int points);
    bool restsOnGround() override;
    bool setObjective(prog_op command, uint8_t arg) override;
    int getDistanceToSpot(uint8_t arg) override;

protected:
    void onMissionUpdate(const MissionUpdateEvent &event) override;

private:
    static constexpr float ARRIVAL_DISTANCE = 1000.0f;
    static constexpr float ARRIVAL_HEIGHT = 150.0f;
    static constexpr int WRECK_SMOKE = 8;
    WOGEntity *intact{ nullptr };
    Vector3D start_position;
    uint16_t start_azymuth{ 0 };
    WOGAirshipModel *model{ nullptr };
    WOGWreckModel *wreck{ nullptr };
    bool flying{ false };
    bool has_destination{ false };
    bool wreck_done{ false };
    Vector3D destination;
    float smoke_wait{ 0.0f };
    float damageFraction();
    void runUpdateScript();
    void fly(float dt);
    void nextWreck();
    void updateWreck(float dt);
    void emitSmoke(float dt);
    void place(WOGAirshipModel *source);
};
