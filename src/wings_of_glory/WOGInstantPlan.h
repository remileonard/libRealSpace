//
//  WOGInstantPlan.h
//  libRealSpace
//
//  Mission choisie dans Create Mission (InstantAction du jeu) : avion, ennemis et altitude, appliqués au fichier de mission
//  au chargement.
//

#pragma once
#include <string>
#include <vector>

class RSMission;

enum WOGInstantMode {
    INSTANT_MODE_DOGFIGHT = 1,
    INSTANT_MODE_GROUND_ATTACK = 2,
    INSTANT_MODE_RANDOM = 3,
    INSTANT_MODE_GAUNTLET = 4
};

enum WOGInstantSkill {
    INSTANT_SKILL_ROOKIE = 0,
    INSTANT_SKILL_VETERAN = 1,
    INSTANT_SKILL_ACE = 2
};

// Rangs de la table des avions du jeu.
enum WOGInstantAircraft {
    INSTANT_NO_PLANE = 0,
    INSTANT_PUP = 1,
    INSTANT_CAMEL = 2,
    INSTANT_SE5A = 3,
    INSTANT_SPAD_XIII = 4,
    INSTANT_ALBATROS_D3 = 5,
    INSTANT_ALBATROS_C3 = 6,
    INSTANT_ALBATROS_D5 = 7,
    INSTANT_FOKKER_D7 = 8,
    INSTANT_FOKKER_D8 = 9,
    INSTANT_FOKKER_DR1 = 10,
    INSTANT_PFALZ_D3 = 11,
    INSTANT_JUNKERS_D1 = 12,
    INSTANT_BRISTOL_F2B = 13,
    INSTANT_DEHAVILLAND_DH4 = 14,
    INSTANT_HALBERSTADT = 15,
    INSTANT_HANDLEY_PAGE = 16,
    INSTANT_GOTHA = 17,
    INSTANT_STAAKEN = 18,
    INSTANT_ZEPPELIN = 19,
    INSTANT_ALLIED_BALLOON = 20,
    INSTANT_GERMAN_BALLOON = 21
};

struct WOGInstantEnemy {
    WOGInstantAircraft aircraft{ INSTANT_NO_PLANE };
    WOGInstantSkill skill{ INSTANT_SKILL_ROOKIE };
};

class WOGInstantPlan {
public:
    static constexpr size_t MAX_ENEMIES = 4;

    WOGInstantMode mode{ INSTANT_MODE_DOGFIGHT };
    WOGInstantAircraft plane{ INSTANT_PUP };
    int altitude_feet{ 0 };
    std::vector<WOGInstantEnemy> enemies;

    std::string missionFile() const;
    void drawRandomEnemies();
    std::vector<std::string> briefing() const;
    std::string startText() const;
    void applyTo(RSMission *mission) const;
    // Le Zeppelin et les ballons n'ont pas de niveau de pilote.
    static bool hasSkill(WOGInstantAircraft aircraft);

private:
    static constexpr float FEET_PER_METER = 3.2808f;

    static std::string aircraftName(WOGInstantAircraft aircraft);
    static std::string objectName(WOGInstantAircraft aircraft);
    static std::string skillName(WOGInstantSkill skill);
    static std::string profileName(const WOGInstantEnemy &enemy);
    static bool isFighter(WOGInstantAircraft aircraft);
    static WOGInstantEnemy randomEnemy(int first, int count);
    void placePlayer(RSMission *mission) const;
    void addEnemies(RSMission *mission) const;
};
