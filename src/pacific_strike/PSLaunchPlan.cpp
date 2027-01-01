#include "PSLaunchPlan.h"
#include "PSMissionParser.h"
#include "PSState.h"
#include "PSStringParser.h"

void PSLaunchPlan::prepare(const std::string &mission, const PSStringParser &strings) {
    this->mission_name = mission;
    this->chooseAircraft();
    this->plane_name = strings.planes[(size_t)this->aircraft];
    this->chooseLoads(strings);
    this->active = true;
    printf("PSLaunchPlan: mission %s, avion %s\n", this->mission_name.c_str(), this->plane_name.c_str());
    for (const Load &load : this->loads) {
        printf("PSLaunchPlan: emport %d %s\n", load.count, load.name.c_str());
    }
}

void PSLaunchPlan::setAircraft(PSAircraft choice, WeaponRank gun_type, int rounds) {
    this->aircraft = choice;
    this->gun = gun_type;
    this->gun_rounds = rounds;
}

void PSLaunchPlan::chooseAircraft() {
    PSState &state = PSState::getInstance();
    this->setAircraft(PSAircraft::F4F3, GUN_50CAL, 450);
    if (state.getFlag(FLAG_PLANE_F4F) != 0) {
        if (state.getFlag(FLAG_USE_F4F4) != 0) {
            this->setAircraft(PSAircraft::F4F4, GUN_50CAL, 240);
        }
    }
    if (state.getFlag(FLAG_PLANE_SBD) != 0) {
        this->setAircraft(PSAircraft::SBD, GUN_50CAL, 210);
    }
    if (state.getFlag(FLAG_PLANE_TBD) != 0) {
        this->setAircraft(PSAircraft::TBD, GUN_30CAL, 300);
    }
    if (state.getFlag(FLAG_PLANE_HELLCAT) != 0) {
        if (state.getFlag(FLAG_USE_HELLCAT2) != 0) {
            this->setAircraft(PSAircraft::HELLCAT2, GUN_50CAL, 400);
        } else {
            this->setAircraft(PSAircraft::HELLCAT, GUN_50CAL, 400);
        }
    }
    if (state.getFlag(FLAG_PLANE_CORSAIR) != 0) {
        this->setAircraft(PSAircraft::CORSAIR, GUN_50CAL, 388);
    }
    if (state.getFlag(FLAG_PLANE_TBF) != 0) {
        this->setAircraft(PSAircraft::TBF, GUN_50CAL, 410);
    }
    if (state.getFlag(FLAG_PLANE_HELLDIVER) != 0) {
        this->setAircraft(PSAircraft::HELLDIVER, GUN_20MM, 600);
    }
}

void PSLaunchPlan::addLoad(const PSStringParser &strings, WeaponRank weapon, int count) {
    Load load;
    load.name = strings.weapons[weapon];
    load.count = count;
    this->loads.push_back(load);
}

void PSLaunchPlan::chooseLoads(const PSStringParser &strings) {
    PSState &state = PSState::getInstance();
    this->loads.clear();
    if (state.getFlag(FLAG_LOAD_BOMB_100LB) != 0) {
        this->addLoad(strings, BOMB_100LB, state.getFlag(FLAG_PLANE_TBD) != 0 ? 3 : 2);
    }
    if (state.getFlag(FLAG_LOAD_BOMB_500LB) != 0) {
        this->addLoad(strings, BOMB_500LB, state.getFlag(FLAG_PLANE_TBF) != 0 ? 1 : 2);
    }
    if (state.getFlag(FLAG_LOAD_ROCKETS) != 0) {
        bool eight_rockets = state.getFlag(FLAG_PLANE_CORSAIR) != 0 || state.getFlag(FLAG_PLANE_TBF) != 0;
        this->addLoad(strings, ROCKET_HVAR, eight_rockets ? 8 : 6);
    }
    if (state.getFlag(FLAG_LOAD_BOMB_1000LB) != 0) {
        this->addLoad(strings, BOMB_1000LB, 2);
    }
    if (state.getFlag(FLAG_LOAD_TORPEDO) != 0) {
        this->addLoad(strings, TORPEDO_MK13, 2);
    }
    if (state.getFlag(FLAG_LOAD_NAPALM) != 0) {
        this->addLoad(strings, NAPALM, 1);
    }
    this->addLoad(strings, this->gun, this->gun_rounds);
}

void PSLaunchPlan::applyTo(PSMissionParser *mission) const {
    const std::optional<PSFlightPlan> &flight_plan = PSState::getInstance().flight_plan;
    if (flight_plan.has_value()) {
        flight_plan->applyTo(mission, this->plane_name);
        return;
    }
    PSLaunchPlan::castPilots(mission);
    std::vector<MISN_PART *> &parts = mission->mission_data.parts;
    MISN_PART *leader = parts[parts.size() - FLIGHT_SIZE];
    printf("PSLaunchPlan: objet %d, avion %s remplace par %s\n", leader->id, leader->member_name.c_str(), this->plane_name.c_str());
    leader->member_name = this->plane_name;
}

int PSLaunchPlan::pickPilot(std::vector<int> &available) {
    size_t rank = (size_t)std::rand() % available.size();
    int pilot = available[rank];
    available.erase(available.begin() + rank);
    return pilot;
}

size_t PSLaunchPlan::pickBlue(std::vector<bool> &used) {
    size_t rank = (size_t)std::rand() % BLUE_COUNT;
    if (used[rank]) {
        for (size_t i = 0; i < BLUE_COUNT; i++) {
            if (!used[i]) {
                rank = i;
                break;
            }
        }
    }
    used[rank] = true;
    return rank + 1;
}

void PSLaunchPlan::castPilots(PSMissionParser *mission) {
    PSState &state = PSState::getInstance();
    std::vector<CAST *> &casting = mission->mission_data.casting;
    size_t first = casting.size() - FLIGHT_SIZE;
    std::vector<int> available;
    for (int pilot = PSState::PILOT_BIGGS; pilot < PSState::PILOT_COUNT; pilot++) {
        bool already_cast = false;
        for (size_t i = first; i < casting.size(); i++) {
            if (pilot != PSState::PILOT_JESTER && state.pilotIndex(casting[i]->actor) == pilot) {
                already_cast = true;
            }
        }
        if (!already_cast && state.getFlag(PSState::pilotStatusVariable(pilot)) == PSState::PILOT_AVAILABLE) {
            available.push_back(pilot);
        }
    }
    std::vector<bool> used_blues(BLUE_COUNT, false);
    used_blues[BLUE_3] = true;
    for (size_t k = 1; k < FLIGHT_SIZE; k++) {
        if (mission->campaign.wingmen[k - 1] == 0) {
            continue;
        }
        CAST *cast = casting[first + k];
        std::string before = cast->actor;
        bool is_blue = before.compare(0, 4, "BLUE") == 0;
        bool is_jester = before.compare(0, 6, "JESTER") == 0;
        if ((is_blue || is_jester) && !available.empty()) {
            cast->actor = state.pilots[PSLaunchPlan::pickPilot(available)].name;
            std::transform(cast->actor.begin(), cast->actor.end(), cast->actor.begin(), ::toupper);
        } else if (is_blue) {
            cast->actor = "BLUE" + std::to_string(PSLaunchPlan::pickBlue(used_blues));
        }
        printf("PSLaunchPlan: ailier %zu, %s devient %s\n", k, before.c_str(), cast->actor.c_str());
    }
}
