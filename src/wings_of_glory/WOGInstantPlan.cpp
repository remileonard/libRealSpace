//
//  WOGInstantPlan.cpp
//  libRealSpace
//

#include "WOGInstantPlan.h"
#include "../strike_commander/precomp.h"
#include <cstdlib>
#include <unordered_map>

static const int FIGHTER_COUNT = 15;
static const int SKILL_COUNT = 3;
static const int RANDOM_ALTITUDE_FEET = 5000;
static const int ENEMY_START_FEET = 2500;
static const int16_t FIGHTER_SPEED = 50;
static const int16_t BOMBER_SPEED = 35;
static const float ENEMY_SPACING = 600.0f;
static const float ZEPPELIN_OFFSET = 2000.0f;
static const uint16_t VARIABLE_MISSION_RUNNING = 300;
static const int16_t ENEMY_AREA = 1;
static const uint8_t PROG_FIGHTER_UPDATE = 1;
static const uint8_t PROG_BOMBER_UPDATE = 2;
static const uint8_t PROG_ENEMY_DESTROYED = 3;
static const uint8_t NO_PROG = 255;
static const uint8_t ENEMY_TEAM = 255;

std::string WOGInstantPlan::aircraftName(WOGInstantAircraft aircraft) {
    static const std::unordered_map<int, std::string> names = {
        {INSTANT_NO_PLANE, "No plane"},
        {INSTANT_PUP, "Sopwith Pup"},
        {INSTANT_CAMEL, "Sopwith Camel"},
        {INSTANT_SE5A, "Se5a"},
        {INSTANT_SPAD_XIII, "SPAD XIII"},
        {INSTANT_ALBATROS_D3, "Albatros D III"},
        {INSTANT_ALBATROS_C3, "Albatros C III"},
        {INSTANT_ALBATROS_D5, "Albatros D V"},
        {INSTANT_FOKKER_D7, "Fokker D VII"},
        {INSTANT_FOKKER_D8, "Fokker D VIII"},
        {INSTANT_FOKKER_DR1, "Fokker Dr. I"},
        {INSTANT_PFALZ_D3, "Pfalz D III"},
        {INSTANT_JUNKERS_D1, "Junkers D I"},
        {INSTANT_BRISTOL_F2B, "Bristol F.2b"},
        {INSTANT_DEHAVILLAND_DH4, "DeHaviland DH 4"},
        {INSTANT_HALBERSTADT, "Halberstadt"},
        {INSTANT_HANDLEY_PAGE, "Handley-Page 0/400"},
        {INSTANT_GOTHA, "Gotha G IV"},
        {INSTANT_STAAKEN, "Staaken R VI"},
        {INSTANT_ZEPPELIN, "Zeppelin L71"},
        {INSTANT_ALLIED_BALLOON, "Allied Balloon"},
        {INSTANT_GERMAN_BALLOON, "German Balloon"}
    };
    return names.at(aircraft);
}

std::string WOGInstantPlan::objectName(WOGInstantAircraft aircraft) {
    static const std::unordered_map<int, std::string> names = {
        {INSTANT_NO_PLANE, ""},
        {INSTANT_PUP, "PUP"},
        {INSTANT_CAMEL, "CAMEL"},
        {INSTANT_SE5A, "SE5A"},
        {INSTANT_SPAD_XIII, "SPADXIII"},
        {INSTANT_ALBATROS_D3, "ALBAD3"},
        {INSTANT_ALBATROS_C3, "ALBAC3"},
        {INSTANT_ALBATROS_D5, "ALBAD5"},
        {INSTANT_FOKKER_D7, "FOKKD7"},
        {INSTANT_FOKKER_D8, "FOKKD8"},
        {INSTANT_FOKKER_DR1, "FOKKDR1"},
        {INSTANT_PFALZ_D3, "PFALZD3"},
        {INSTANT_JUNKERS_D1, "JUNKD1"},
        {INSTANT_BRISTOL_F2B, "BRISF2B"},
        {INSTANT_DEHAVILLAND_DH4, "DEHAVDH4"},
        {INSTANT_HALBERSTADT, "HALBER"},
        {INSTANT_HANDLEY_PAGE, "HP400"},
        {INSTANT_GOTHA, "GOTHA"},
        {INSTANT_STAAKEN, "STAAKEN"},
        {INSTANT_ZEPPELIN, "ZEPPELIN"},
        {INSTANT_ALLIED_BALLOON, "ABALLOON"},
        {INSTANT_GERMAN_BALLOON, "GBALLOON"}
    };
    return names.at(aircraft);
}

std::string WOGInstantPlan::skillName(WOGInstantSkill skill) {
    static const std::unordered_map<int, std::string> names = {
        {INSTANT_SKILL_ROOKIE, "Rookie"},
        {INSTANT_SKILL_VETERAN, "Veteran"},
        {INSTANT_SKILL_ACE, "Ace"}
    };
    return names.at(skill);
}

// Pilotes génériques du jeu ; les bombardiers, le Zeppelin et les ballons ont le profil BOMBER quel que soit le niveau.
std::string WOGInstantPlan::profileName(const WOGInstantEnemy &enemy) {
    static const std::unordered_map<int, std::string> names = {
        {INSTANT_SKILL_ROOKIE, "GEN-R"},
        {INSTANT_SKILL_VETERAN, "GEN-V"},
        {INSTANT_SKILL_ACE, "GEN-A"}
    };
    if (!isFighter(enemy.aircraft)) {
        return "BOMBER";
    }
    return names.at(enemy.skill);
}

bool WOGInstantPlan::isFighter(WOGInstantAircraft aircraft) {
    return aircraft <= FIGHTER_COUNT;
}

bool WOGInstantPlan::hasSkill(WOGInstantAircraft aircraft) {
    return aircraft < INSTANT_ZEPPELIN;
}

std::string WOGInstantPlan::missionFile() const {
    switch (this->mode) {
    case INSTANT_MODE_GROUND_ATTACK:
        return "BOMBRUN.IFF";
    case INSTANT_MODE_GAUNTLET:
        return "GAUNTLET.IFF";
    default:
        return "DOGFIGHT.IFF";
    }
}

WOGInstantEnemy WOGInstantPlan::randomEnemy(int first, int count) {
    WOGInstantEnemy enemy;
    enemy.aircraft = (WOGInstantAircraft)(first + std::rand() % count);
    enemy.skill = (WOGInstantSkill)(std::rand() % SKILL_COUNT);
    return enemy;
}

// Un chasseur, puis un deuxième (50 %), un troisième (35 %) et un quatrième (20 %) ; ces trois-là peuvent tomber sur
// « pas d'avion », comme dans le jeu.
void WOGInstantPlan::drawRandomEnemies() {
    static const std::vector<int> chances = {
        50,
        35,
        20
    };
    this->altitude_feet = RANDOM_ALTITUDE_FEET + std::rand() % RANDOM_ALTITUDE_FEET;
    this->enemies.clear();
    this->enemies.push_back(randomEnemy(INSTANT_PUP, FIGHTER_COUNT));
    int draw = std::rand() % 100;
    for (int chance : chances) {
        if (draw < chance) {
            this->enemies.push_back(randomEnemy(INSTANT_NO_PLANE, FIGHTER_COUNT + 1));
        }
    }
}

std::vector<std::string> WOGInstantPlan::briefing() const {
    std::vector<std::string> lines;
    if (this->mode == INSTANT_MODE_GROUND_ATTACK) {
        lines.push_back("Mission Briefing:  Ground Attack");
        lines.push_back("Search and destroy ground targets at");
        lines.push_back("pilot's discretion.");
        lines.push_back("Your plane - " + aircraftName(this->plane));
        return lines;
    }
    lines.push_back("Mission Briefing:  Enemies Ahead");
    lines.push_back("Your plane - " + aircraftName(this->plane));
    lines.push_back("Enemy planes:");
    for (const WOGInstantEnemy &enemy : this->enemies) {
        std::string line = aircraftName(enemy.aircraft);
        if (hasSkill(enemy.aircraft)) {
            line += " - " + skillName(enemy.skill);
        }
        lines.push_back(line);
    }
    if (this->enemies.empty()) {
        lines.push_back("None");
    }
    return lines;
}

std::string WOGInstantPlan::startText() const {
    if (this->altitude_feet > 0) {
        return "Starting altitude: " + std::to_string(this->altitude_feet) + " feet";
    }
    return "Starting location: Aerodrome";
}

void WOGInstantPlan::placePlayer(RSMission *mission) const {
    MISN_PART *player = mission->mission_data.parts[0];
    player->azymuth = 0;
    if (this->altitude_feet > 0) {
        float altitude = this->altitude_feet / FEET_PER_METER;
        if (this->mode == INSTANT_MODE_GROUND_ATTACK) {
            player->position = Vector3D(32000.0f, altitude, 47000.0f);
        } else {
            player->position = Vector3D(-45000.0f, altitude, 72000.0f);
        }
        player->azymuth = 90;
        player->speed = FIGHTER_SPEED;
    }
    player->relative_position = player->position;
    player->relative_azymuth = player->azymuth;
}

// Programme de départ du joueur (le 6e de DOGFIGHT.IFF), objets, pilotes et scène des ennemis.
void WOGInstantPlan::addEnemies(RSMission *mission) const {
    MISN &data = mission->mission_data;
    float altitude = (this->altitude_feet > 0 ? this->altitude_feet : ENEMY_START_FEET) / FEET_PER_METER;
    Vector3D position(-43800.0f, altitude, 72000.0f);
    MISN_SCEN *scene = new MISN_SCEN();
    scene->is_enabled = 1;
    scene->area_id = ENEMY_AREA;
    for (int i = 0; i < 3; i++) {
        scene->progs_id.push_back(-1);
    }
    scene->arrival_heading = 0;
    for (const WOGInstantEnemy &enemy : this->enemies) {
        if (enemy.aircraft != INSTANT_NO_PLANE) {
            MISN_PART *part = new MISN_PART();
            part->id = (uint8_t)data.casting.size();
            part->member_name = objectName(enemy.aircraft);
            part->area_id = 255;
            part->position = position;
            part->azymuth = 270;
            part->speed = isFighter(enemy.aircraft) ? FIGHTER_SPEED : BOMBER_SPEED;
            part->team = ENEMY_TEAM;
            part->follow_ally = 255;
            part->on_is_activated = NO_PROG;
            part->on_mission_update = isFighter(enemy.aircraft) ? PROG_FIGHTER_UPDATE : PROG_BOMBER_UPDATE;
            part->on_is_destroyed = PROG_ENEMY_DESTROYED;
            part->on_missions_init = NO_PROG;
            if (enemy.aircraft == INSTANT_ZEPPELIN) {
                part->position.x += ZEPPELIN_OFFSET;
                part->azymuth = 0;
                position.z -= ENEMY_SPACING;
            }
            part->relative_position = part->position;
            part->relative_azymuth = part->azymuth;
            part->progs_id.push_back(part->on_is_activated);
            part->progs_id.push_back(part->on_mission_update);
            part->progs_id.push_back(part->on_is_destroyed);
            part->progs_id.push_back(part->on_missions_init);
            CAST *cast = new CAST();
            cast->actor = profileName(enemy);
            cast->profile = nullptr;
            data.casting.push_back(cast);
            scene->cast.push_back((uint16_t)data.parts.size());
            data.parts.push_back(part);
            position.z -= ENEMY_SPACING;
            printf("WOGInstantPlan: ennemi %d %s, pilote %s, position %.0f %.0f %.0f, cap %d\n", part->id, part->member_name.c_str(), cast->actor.c_str(), part->position.x, part->position.y, part->position.z, part->azymuth);
        }
        position.x += ENEMY_SPACING;
    }
    std::vector<PROG> *prog = new std::vector<PROG>();
    prog->push_back({OP_MOVE_VALUE_TO_WORK_REGISTER, 0});
    prog->push_back({OP_MOVE_WORK_REGISTER_TO_FLAG, VARIABLE_MISSION_RUNNING});
    prog->push_back({OP_MOVE_VALUE_TO_WORK_REGISTER, (uint16_t)scene->cast.size()});
    prog->push_back({OP_MOVE_WORK_REGISTER_TO_FLAG, 0});
    data.prog.push_back(prog);
    data.scenes.push_back(scene);
}

void WOGInstantPlan::applyTo(RSMission *mission) const {
    if (this->mode == INSTANT_MODE_GAUNTLET) {
        return;
    }
    this->placePlayer(mission);
    if (this->mode != INSTANT_MODE_GROUND_ATTACK) {
        this->addEnemies(mission);
    }
    const MISN_PART *player = mission->mission_data.parts[0];
    printf("WOGInstantPlan: %s, avion %s, depart %.0f %.0f %.0f, cap %d, %zu emplacements ennemis\n", this->missionFile().c_str(), objectName(this->plane).c_str(), player->position.x, player->position.y, player->position.z, player->azymuth, this->enemies.size());
}
