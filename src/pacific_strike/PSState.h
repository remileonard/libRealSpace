#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "PSLaunchPlan.h"

class PSState {
public:
    static PSState &getInstance() {
        static PSState instance;
        return instance;
    }
    std::unordered_map<uint16_t, int16_t> flags;

    int16_t getFlag(uint16_t number);
    void setFlag(uint16_t number, int16_t value);
    void Reset();

    enum GameFlag : uint16_t {
        VAR_WINGMEN = 60,
        VAR_CAMP_71 = 71,
        VAR_SHIP_KILLED = 84,
        VAR_PILOT_HAS_KILLS = 130,
        VAR_CAMP_150 = 150,
        VAR_PLANE_STOCK = 160,
        VAR_VICTORY_FLAG = 255,
        FLAG_PLAYER_FEW_KILLS = 501,
        FLAG_PLAYER_SOME_KILLS = 502,
        FLAG_PLAYER_MANY_KILLS = 503,
        FLAG_WINGMEN_FEW_KILLS = 504,
        FLAG_WINGMEN_SOME_KILLS = 505,
        FLAG_WINGMEN_MANY_KILLS = 506,
        FLAG_GROUND_KILLED = 508,
        FLAG_PLAYER_KILLED = 600,
        FLAG_PLAYER_RESCUED = 601,
        FLAG_MISSION_COMPLETE = 666,
        FLAG_CARRIER_SUNK = 2172,
        FLAG_PLAYER_WOUNDED = 2174,
        FLAG_CARRIER_MEDAL_GIVEN = 2192,
        FLAG_WOUND_MEDAL_GIVEN = 2194,
        FLAG_SCORE_MEDAL = 2198,
        FLAG_WINGMAN_KILLED = 2199,
        FLAG_NOODLES_HAS_KILLS = 2212,
        FLAG_MISSION_EDITED = 3999,
        FLAG_CAMP_6975 = 6975
    };
    enum ExitCode : uint8_t {
        EXIT_LANDED = 1,
        EXIT_RESCUED = 2,
        EXIT_KILLED = 3,
        EXIT_ABORTED = 5
    };
    enum PilotStatus : int16_t {
        PILOT_AVAILABLE = 0,
        PILOT_AWAY = 1,
        PILOT_KILLED = 2
    };
    enum PilotId {
        PILOT_PLAYER = 0,
        PILOT_BIGGS = 1,
        PILOT_SQUINTS = 2,
        PILOT_PANCAKE = 3,
        PILOT_NOODLES = 4,
        PILOT_REG = 5,
        PILOT_JOCKO = 6,
        PILOT_SLICK = 7,
        PILOT_JESTER = 8
    };
    static const int PILOT_COUNT = 9;
    struct PilotRecord {
        std::string name;
        int air{ 0 };
        int ground{ 0 };
        int ships{ 0 };
    };
    struct FlightKills {
        std::string pilot;
        bool player{ false };
        int air{ 0 };
        int ground{ 0 };
        int ships{ 0 };
    };
    struct FlightReport {
        uint8_t exit_code{ 0 };
        std::string mission_name;
        std::array<int16_t, 8> results{};
        std::vector<FlightKills> kills;
        int score{ 0 };
    };
    std::array<PilotRecord, PILOT_COUNT> pilots;
    int score{ 0 };
    FlightReport report;
    PSLaunchPlan launch_plan;
    int pilotIndex(const std::string &name);
    static uint16_t pilotStatusVariable(int pilot);
    static uint16_t pilotDeathFlag(int pilot);
    void applyReport();

    // bloc des options du vol de PACIFIC.EXE (dword_7CAE4) : un octet par décalage du bloc ; les listes de valeurs y
    // occupent un mot (deux octets, poids faible d'abord). strike_commander_re/analysis/pacific/PACIFIC_OPTIONS.md
    enum FlightOption {
        OPTION_OBJECT_SHADING = 21,
        OPTION_OBJECT_TEXTURES = 22,
        OPTION_OBJECT_DETAIL = 23,
        OPTION_SKY_TEXTURE = 26,
        OPTION_WATER_TEXTURE = 27,
        OPTION_TERRAIN_DISTANCE = 29,
        OPTION_FLIGHT_CONTROL = 31,
        OPTION_PANNING_CONTROL = 33,
        OPTION_FLIGHT_MODEL = 35,
        OPTION_EASY_LANDINGS = 37,
        OPTION_MIDAIR_COLLISIONS = 38,
        OPTION_SHOW_WEAPON = 39,
        OPTION_RUDDER_PEDALS = 40,
        OPTION_UNLIMITED_AMMO = 41,
        OPTION_EASY_GUN_HITS = 42,
        OPTION_UNNAMED_43 = 43,
        OPTION_UNNAMED_44 = 44,
        OPTION_ENEMY_AI = 45,
        OPTION_UNNAMED_47 = 47,
        OPTION_PALETTE_EFFECTS = 48,
        OPTION_UNNAMED_49 = 49,
        OPTION_WEAPON_CAMERA = 50,
        OPTION_VICTIM_CAMERA = 51,
        OPTION_AUTO_CAMERA_SWITCH = 52,
        OPTION_MUSIC = 53,
        OPTION_SOUND_EFFECTS = 54,
        OPTION_SPEECH = 55,
        OPTION_ENGINE_SOUND = 57
    };
    static const int FLIGHT_OPTION_COUNT = 64;
    uint8_t flight_options[FLIGHT_OPTION_COUNT]{};
    // valeurs posées par la fonction pas encore nommée sub_9E638 de PACIFIC.EXE
    void resetFlightOptions();
    void loadFlightOptions();
    void saveFlightOptions();
    int flightOption(int offset, bool word);
    void setFlightOption(int offset, bool word, int value);

private:
    void loadStartingFlags();
    void loadPilots();
    void applyKills();
    void applyScore();
    PSState() {
        this->resetFlightOptions();
        this->loadFlightOptions();
    }
};
