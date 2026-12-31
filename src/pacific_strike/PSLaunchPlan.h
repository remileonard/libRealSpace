#pragma once
#include <cstdint>
#include <string>
#include <vector>

class PSMissionParser;
class PSStringParser;

enum class PSAircraft : uint8_t {
    F4F3 = 0,
    F4F4 = 1,
    HELLCAT = 2,
    HELLCAT2 = 3,
    CORSAIR = 4,
    TBD = 5,
    SBD = 6,
    TBF = 7,
    HELLDIVER = 8,
    BEARCAT = 9
};

class PSLaunchPlan {
public:
    enum WeaponRank : uint8_t {
        BOMB_100LB = 0,
        BOMB_500LB = 1,
        BOMB_1000LB = 2,
        NAPALM = 3,
        TORPEDO_MK13 = 4,
        ROCKET_HVAR = 5,
        GUN_20MM = 6,
        GUN_30CAL = 7,
        GUN_50CAL = 8
    };
    enum LaunchFlag : uint16_t {
        FLAG_PLANE_F4F = 2100,
        FLAG_PLANE_SBD = 2101,
        FLAG_PLANE_TBF = 2102,
        FLAG_PLANE_HELLCAT = 2103,
        FLAG_PLANE_CORSAIR = 2104,
        FLAG_PLANE_HELLDIVER = 2105,
        FLAG_PLANE_TBD = 2106,
        FLAG_LOAD_TORPEDO = 2110,
        FLAG_LOAD_BOMB_100LB = 2111,
        FLAG_LOAD_ROCKETS = 2112,
        FLAG_LOAD_BOMB_1000LB = 2113,
        FLAG_LOAD_BOMB_500LB = 2114,
        FLAG_LOAD_NAPALM = 2115,
        FLAG_USE_F4F4 = 2200,
        FLAG_USE_HELLCAT2 = 2201
    };
    struct Load {
        std::string name;
        int count{ 0 };
    };
    static const size_t FLIGHT_SIZE = 12;
    static const size_t BLUE_COUNT = 10;
    static const size_t BLUE_3 = 2;
    bool active{ false };
    std::string mission_name;
    PSAircraft aircraft{ PSAircraft::F4F3 };
    std::string plane_name;
    std::vector<Load> loads;

    void prepare(const std::string &mission, const PSStringParser &strings);
    void applyTo(PSMissionParser *mission) const;

    static size_t pickBlue(std::vector<bool> &used);

private:
    WeaponRank gun{ GUN_50CAL };
    int gun_rounds{ 0 };

    void chooseAircraft();
    void setAircraft(PSAircraft choice, WeaponRank gun_type, int rounds);
    void chooseLoads(const PSStringParser &strings);
    void addLoad(const PSStringParser &strings, WeaponRank weapon, int count);
    static void castPilots(PSMissionParser *mission);
    static int pickPilot(std::vector<int> &available);
};
