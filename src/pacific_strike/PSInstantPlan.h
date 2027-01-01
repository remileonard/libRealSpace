#pragma once
//
//  PSInstantPlan.h
//  libRealSpace
//
//  Plans d'Instant Action de Pacific Strike (éditeur de mission, sub_DB462) : les patrouilles du joueur, les patrouilles
//  ennemies, et leur application à la mission INST-M1, INST-M1J, INST-M2, INST-M2J, INST-MG ou INST-MGJ.
//

#include "PSFlightPlan.h"
#include "PSLaunchPlan.h"
#include <map>

enum PSJapaneseAircraft {
    JAPAN_BAKA = 10,
    JAPAN_BETTY = 11,
    JAPAN_CLAUDE = 12,
    JAPAN_EMILY = 13,
    JAPAN_FRANK = 14,
    JAPAN_GEORGE = 15,
    JAPAN_JILL = 16,
    JAPAN_JUDY = 17,
    JAPAN_KATE = 18,
    JAPAN_KATE_TORPEDO = 19,
    JAPAN_VAL = 20,
    JAPAN_ZERO = 21,
    JAPAN_ZERO_FLOAT = 22,
    JAPAN_ZERO5 = 23
};

enum PSJapaneseLoad {
    LOAD_GUNS_7MM = 0,
    LOAD_GUNS_20MM = 1,
    LOAD_GUNS_20MM_HEAVY = 3,
    LOAD_BETTY_GROUND = 5,
    LOAD_BETTY_TORPEDO = 6,
    LOAD_FRANK_BOMBS = 8,
    LOAD_JILL_BOMBS = 9,
    LOAD_JILL_TORPEDO = 10,
    LOAD_KATE1_GROUND = 11,
    LOAD_KATE1_HEAVY_GROUND = 12,
    LOAD_KATE2_GROUND = 13,
    LOAD_KATE2_TORPEDO = 14,
    LOAD_VAL_BOMBS = 18,
    LOAD_CLAUDE_GROUND = 20,
    LOAD_EMILY_BOMBS = 21,
    LOAD_EMILY_ESCORT = 22,
    LOAD_EMILY_TORPEDO = 23,
    LOAD_FRANK_GROUND = 24,
    LOAD_GEORGE_ESCORT = 25,
    LOAD_ZERO_GROUND = 26,
    LOAD_ZERO5_GROUND = 27
};

enum PSInstantTarget {
    INSTANT_GAUNTLET = 0,
    INSTANT_LAND_ATTACK = 1,
    INSTANT_SHIP_ATTACK = 2
};

// Patrouilles du joueur : avions des deux camps, sans réserve.
class PSEditorPlan : public PSFlightPlan {
public:
    static constexpr int FIRST_JAPANESE = JAPAN_BAKA;
    static constexpr int ALL_AIRCRAFT_COUNT = 24;

    PSEditorPlan(const PSStringParser &strings);
    void nextAircraft() override;
    void previousAircraft() override;
    void addPlane() override;
    void removePlane() override;
    void clear() override;
    int planesInReserve() const override;
    void refreshChoices();
    void setSinglePlane(int aircraft);
    std::string leaderPlane() const;

protected:
    std::vector<std::string> japanese_loads;

    void refreshMissions(int aircraft) override;
    void stepFlight(int step) override;
    std::string loadFile(const Flight &flight) const override;
    virtual void stepAircraft(int step);
    void chooseFirstMission();
    void allow(int mission_type);
    void allowRockets(PSAircraft aircraft);

private:
    static PSJapaneseLoad japaneseLoad(int aircraft, int mission_type);
};

// Patrouilles ennemies : l'objectif tient la place de la mission, le niveau de chaque pilote celle de son nom.
class PSEnemyPlan : public PSEditorPlan {
public:
    enum Job {
        JOB_DEFEND = 0,
        JOB_ATTACK_CARRIER = 1,
        JOB_INTERCEPT = 2
    };
    enum Rank {
        RANK_ROOKIE = 0,
        RANK_VETERAN = 1,
        RANK_ACE = 2
    };
    static constexpr int JOB_COUNT = 3;
    static constexpr int RANK_COUNT = 3;

    PSEnemyPlan(const PSStringParser &strings);
    void addPlane() override;
    void removePlane() override;
    void nextPilot(int slot) override;
    void previousPilot(int slot) override;
    void applyEnemies(PSMissionParser *mission, PSInstantTarget target) const;

protected:
    void reset() override;
    void refreshMissions(int aircraft) override;
    void refreshLocks() override;
    void stepAircraft(int step) override;

private:
    static const std::map<int, int> JOB_FLIGHTS;
    static const std::map<int, std::string> RANK_PROFILES;
    std::string enemyLoad(int aircraft, int job, int rank, PSInstantTarget target) const;
    static int enemyMission(int aircraft, int job, int rank);
    static PSJapaneseLoad japaneseEnemyLoad(int aircraft, int job, PSInstantTarget target);
};

class PSInstantPlan {
public:
    std::string mission_name;
    PSInstantTarget target{ INSTANT_GAUNTLET };
    PSEditorPlan friends;
    PSEnemyPlan enemies;

    PSInstantPlan(const PSStringParser &strings, const std::string &mission_file, PSInstantTarget mission_target);
    void applyTo(PSMissionParser *mission) const;
};
