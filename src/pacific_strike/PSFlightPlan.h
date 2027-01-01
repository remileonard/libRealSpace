#pragma once
//
//  PSFlightPlan.h
//  libRealSpace
//
//  Plan de vol d'une mission de Pacific Strike (MEDIT_SCREEN, Gameflow_MeditScreen_E3D9D) : trois patrouilles, leur
//  avion, leur mission et leurs pilotes ; au départ, le plan accepté remplace la dotation du fichier de mission.
//

#include <array>
#include <cstdint>
#include <string>
#include <vector>

class PSMissionParser;
class PSStringParser;
class ByteWriter;
class ByteStream;

enum PSMissionType {
    MISSION_ESCORT = 0,
    MISSION_LIGHT_GROUND = 1,
    MISSION_HEAVY_GROUND = 2,
    MISSION_SHIP_ATTACK = 3,
    MISSION_ROCKET_ESCORT = 4,
    MISSION_ROCKET_LIGHT_GROUND = 5,
    MISSION_ROCKET_HEAVY_GROUND = 6,
    MISSION_ROCKET_SHIP_ATTACK = 7
};

class PSFlightPlan {
public:
    static constexpr int FLIGHT_COUNT = 3;
    static constexpr int PLANES_PER_FLIGHT = 4;
    static constexpr int PLANES_IN_PLAN = 6;
    static constexpr int AIRCRAFT_COUNT = 10;
    static constexpr int MISSION_TYPE_COUNT = 8;
    static constexpr int PILOT_CHOICE_COUNT = 10;
    static constexpr int NO_AIRCRAFT = -1;
    static constexpr int PILOT_PLAYER = 0;
    static constexpr int PILOT_UNASSIGNED = 1;
    static constexpr int FIRST_NAMED_PILOT = 2;

    struct Flight {
        int aircraft{ 0 };
        int planes{ 0 };
        int mission_type{ MISSION_ESCORT };
        std::array<int, PLANES_PER_FLIGHT + 1> pilots{};
        std::array<bool, PLANES_PER_FLIGHT + 1> locked{};
    };
    std::array<Flight, FLIGHT_COUNT> flights;
    int current{ 0 };
    bool has_leader{ false };
    int leader_flight{ 0 };

    PSFlightPlan(const PSStringParser &strings);
    virtual ~PSFlightPlan() = default;
    void setup(PSMissionParser *mission);
    void open();
    void takePlanes();

    void nextFlight();
    void previousFlight();
    virtual void nextAircraft();
    virtual void previousAircraft();
    virtual void addPlane();
    virtual void removePlane();
    virtual void nextPilot(int slot);
    virtual void previousPilot(int slot);
    void nextMission();
    void previousMission();
    virtual void clear();
    void restore(const PSFlightPlan &source);

    const Flight &currentFlight() const;
    std::string aircraftName() const;
    std::string missionName() const;
    std::string pilotName(int slot) const;
    virtual int planesInReserve() const;
    int planesAllocated() const;

    void setMissionFlags() const;
    void applyTo(PSMissionParser *mission, const std::string &leader_plane) const;
    void trace(const char *title) const;
    void write(ByteWriter &writer) const;
    void read(ByteStream &stream);

protected:
    static constexpr size_t TEXT_LENGTH = 20;
    static constexpr size_t MISSION_TEXT_LENGTH = 9;
    std::vector<std::string> aircraft_names;
    std::vector<std::string> mission_names;
    std::vector<std::string> pilot_names;
    std::vector<std::string> plane_files;
    std::vector<std::string> load_files;
    std::array<bool, AIRCRAFT_COUNT> usable_aircraft{};
    std::array<bool, MISSION_TYPE_COUNT> usable_missions{};
    std::array<bool, PILOT_CHOICE_COUNT> free_pilots{};

    virtual void reset();
    void refreshPilots();
    void refreshAircraft();
    virtual void refreshMissions(int aircraft);
    virtual void refreshLocks();
    void togglePilot(int pilot);
    int freePilotCount() const;
    int findPilot(const std::string &name) const;
    int chooseMission(int kind, int aircraft);
    bool aircraftUsable(int aircraft) const;
    virtual void stepFlight(int step);
    void returnPlanes();
    std::vector<int> launchOrder() const;
    virtual std::string loadFile(const Flight &flight) const;
    static uint16_t reserveVariable(int aircraft);
    static int wingmanKind(int mission_type);
};
