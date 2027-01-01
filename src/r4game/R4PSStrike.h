//
//  R4PSStrike.h
//  libRealSpace
//
//  Pacific Strike on R4nkine. SCStrike and SCMission are virtual bases: R4PSStrike is PSStrike (the game) and R4Strike (the
//  view), R4PSMission is PSMission (it loads and runs the mission) and R4Mission (the graph).
//
#pragma once

#include "R4Mission.h"
#include "R4Strike.h"

#include "pacific_strike/PSMissionActors.h"
#include "pacific_strike/PSStrike.h"

#include <memory>
#include <vector>

class R4PSMission : public PSMission, public R4Mission {
public:
    R4PSMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache);

protected:
    void placeOnGround(MISN_PART *part) override;

private:
    struct TurretPlace {
        SCMissionActors *carrier{ nullptr };
        RSEntity *entity{ nullptr };
        PSMissionActorsTurret *turret{ nullptr };
        std::shared_ptr<r4::scene::Group> node;
        r4::Mat4 rest{ 1.0f };
    };
    std::vector<std::unique_ptr<TurretPlace>> turret_places_;
    std::shared_ptr<r4::scene::Group> turret_layer_;
    void placeTurrets();
    void updateTurret(TurretPlace *place, r4::scene::Node &node);
    static r4::Mat4 carrierMatrix(const SCMissionActors *carrier);
};

class R4PSStrike : public PSStrike, public R4Strike {
public:
    void runFrame() override;

protected:
    SCMission *createMission(char const *missionName) override;
    void afterCameraPlaced() override;
    void renderWorld() override;
};
