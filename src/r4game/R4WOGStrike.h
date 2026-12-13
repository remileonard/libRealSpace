//
//  R4WOGStrike.h
//  libRealSpace
//
//  Wings of Glory on R4nkine, like R4PSStrike for Pacific Strike. SCStrike and SCMission are virtual bases: R4WOGStrike
//  is WOGStrike (the game) and R4Strike (the view), R4WOGMission is WOGMission (it loads and runs the mission) and
//  R4Mission (the graph). strike_commander_re/analysis/wings/IMPL_WOG_DEROULEMENT.md.
//
#pragma once

#include "R4Mission.h"
#include "R4Strike.h"
#include "R4WOGDecor.h"

#include "wings_of_glory/WOGStrike.h"

class R4WOGMission : public WOGMission, public R4Mission {
public:
    R4WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache);
};

class R4WOGStrike : public WOGStrike, public R4Strike {
public:
    ~R4WOGStrike() override;
    void runFrame() override;

protected:
    // les arbres, les maisons et les tranchées des cartes de Wings of Glory, installés sur le renderer
    R4WOGDecor decor;
    SCMission *createMission(char const *missionName) override;
};
