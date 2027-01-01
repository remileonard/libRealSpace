#include "PSFlightPlan.h"
#include "PSLaunchPlan.h"
#include "PSMissionParser.h"
#include "../commons/ByteStream.h"
#include "../commons/ByteWriter.h"
#include "PSState.h"
#include "PSStringParser.h"

template <size_t N> static int nextChoice(const std::array<bool, N> &choices, int current) {
    for (int i = current + 1; i < (int)N; i++) {
        if (choices[i]) {
            return i;
        }
    }
    return current;
}

template <size_t N> static int previousChoice(const std::array<bool, N> &choices, int current) {
    for (int i = (std::max)(current - 1, 0); i >= 0; i--) {
        if (choices[i]) {
            return i;
        }
    }
    return current;
}

PSFlightPlan::PSFlightPlan(const PSStringParser &strings) {
    this->aircraft_names = strings.aircraft_names;
    this->mission_names = strings.mission_types;
    this->pilot_names = strings.pilot_names;
    this->pilot_names.insert(this->pilot_names.begin(), SCState::getInstance().player_callsign);
    this->plane_files = strings.planes;
    this->load_files = strings.load_names;
    this->usable_missions.fill(true);
    this->refreshAircraft();
    this->reset();
}

void PSFlightPlan::reset() {
    for (Flight &flight : this->flights) {
        flight = Flight();
        flight.pilots.fill(PILOT_UNASSIGNED);
    }
    this->current = 0;
    this->has_leader = false;
    this->refreshPilots();
}

void PSFlightPlan::refreshPilots() {
    PSState &state = PSState::getInstance();
    this->free_pilots[PILOT_PLAYER] = true;
    this->free_pilots[PILOT_UNASSIGNED] = true;
    for (int i = FIRST_NAMED_PILOT; i < PILOT_CHOICE_COUNT; i++) {
        this->free_pilots[i] = state.getFlag(PSState::pilotStatusVariable(i - 1)) == PSState::PILOT_AVAILABLE;
    }
}

uint16_t PSFlightPlan::reserveVariable(int aircraft) {
    return (uint16_t)(PSState::VAR_PLANE_STOCK + aircraft);
}

void PSFlightPlan::refreshAircraft() {
    PSState &state = PSState::getInstance();
    bool f4f4 = state.getFlag(PSLaunchPlan::FLAG_USE_F4F4) != 0;
    bool hellcat2 = state.getFlag(PSLaunchPlan::FLAG_USE_HELLCAT2) != 0;
    bool f4f = state.getFlag(PSState::FLAG_F4F_AVAILABLE) != 0;
    bool hellcat = state.getFlag(PSState::FLAG_HELLCAT_AVAILABLE) != 0;
    std::map<PSAircraft, bool> available = {
        {PSAircraft::F4F3, f4f && !f4f4},
        {PSAircraft::F4F4, f4f && f4f4},
        {PSAircraft::HELLCAT, hellcat && !hellcat2},
        {PSAircraft::HELLCAT2, hellcat && hellcat2},
        {PSAircraft::CORSAIR, state.getFlag(PSState::FLAG_CORSAIR_AVAILABLE) != 0},
        {PSAircraft::TBD, state.getFlag(PSState::FLAG_TBD_AVAILABLE) != 0},
        {PSAircraft::SBD, state.getFlag(PSState::FLAG_SBD_AVAILABLE) != 0},
        {PSAircraft::TBF, state.getFlag(PSState::FLAG_TBF_AVAILABLE) != 0},
        {PSAircraft::HELLDIVER, state.getFlag(PSState::FLAG_HELLDIVER_AVAILABLE) != 0}
    };
    for (auto &aircraft : available) {
        int rank = (int)aircraft.first;
        this->usable_aircraft[rank] = aircraft.second && state.getFlag(PSFlightPlan::reserveVariable(rank)) != 0;
    }
    this->usable_aircraft[(int)PSAircraft::BEARCAT] = state.getFlag(PSState::FLAG_BEARCAT_AVAILABLE) != 0;
}

bool PSFlightPlan::aircraftUsable(int aircraft) const {
    return aircraft != NO_AIRCRAFT && this->usable_aircraft[aircraft];
}

void PSFlightPlan::refreshMissions(int aircraft) {
    bool rockets = PSState::getInstance().getFlag(PSState::FLAG_ROCKETS_AVAILABLE) != 0;
    if (aircraft == NO_AIRCRAFT) {
        this->usable_missions.fill(true);
        return;
    }
    this->usable_missions.fill(false);
    this->usable_missions[MISSION_ESCORT] = true;
    switch ((PSAircraft)aircraft) {
    case PSAircraft::F4F3:
        this->usable_missions[MISSION_LIGHT_GROUND] = true;
        break;
    case PSAircraft::HELLCAT:
    case PSAircraft::HELLCAT2:
    case PSAircraft::TBF:
        this->usable_missions[MISSION_LIGHT_GROUND] = true;
        this->usable_missions[MISSION_HEAVY_GROUND] = true;
        this->usable_missions[MISSION_SHIP_ATTACK] = true;
        this->usable_missions[MISSION_ROCKET_ESCORT] = rockets;
        this->usable_missions[MISSION_ROCKET_LIGHT_GROUND] = rockets;
        this->usable_missions[MISSION_ROCKET_HEAVY_GROUND] = rockets;
        this->usable_missions[MISSION_ROCKET_SHIP_ATTACK] = rockets;
        break;
    case PSAircraft::CORSAIR:
        this->usable_missions[MISSION_ROCKET_ESCORT] = rockets;
        break;
    case PSAircraft::TBD:
    case PSAircraft::SBD:
    case PSAircraft::HELLDIVER:
        this->usable_missions[MISSION_LIGHT_GROUND] = true;
        this->usable_missions[MISSION_HEAVY_GROUND] = true;
        this->usable_missions[MISSION_SHIP_ATTACK] = true;
        break;
    default:
        break;
    }
}

void PSFlightPlan::togglePilot(int pilot) {
    if (pilot != PILOT_UNASSIGNED) {
        this->free_pilots[pilot] = !this->free_pilots[pilot];
    }
}

int PSFlightPlan::freePilotCount() const {
    return (int)std::count(this->free_pilots.begin() + FIRST_NAMED_PILOT, this->free_pilots.end(), true);
}

int PSFlightPlan::findPilot(const std::string &name) const {
    std::string wanted = name;
    std::transform(wanted.begin(), wanted.end(), wanted.begin(), ::toupper);
    for (int i = FIRST_NAMED_PILOT; i < PILOT_CHOICE_COUNT; i++) {
        std::string known = this->pilot_names[i];
        std::transform(known.begin(), known.end(), known.begin(), ::toupper);
        if (known == wanted) {
            return i;
        }
    }
    return PILOT_UNASSIGNED;
}

int PSFlightPlan::chooseMission(int kind, int aircraft) {
    PSState &state = PSState::getInstance();
    bool rockets = state.getFlag(PSState::FLAG_ROCKETS_AVAILABLE) != 0;
    this->refreshMissions(aircraft);
    std::vector<int> choices;
    if (kind == 1) {
        if (rockets) {
            choices.push_back(MISSION_ROCKET_ESCORT);
        }
    } else if (kind == 2 && state.getFlag(PSState::FLAG_CAMP_6975) != 0 && this->usable_missions[MISSION_SHIP_ATTACK]) {
        if (rockets) {
            choices.push_back(MISSION_ROCKET_SHIP_ATTACK);
        }
        choices.push_back(MISSION_SHIP_ATTACK);
    } else if (kind == 2 || kind == 3) {
        if (rockets) {
            choices.push_back(MISSION_ROCKET_HEAVY_GROUND);
            choices.push_back(MISSION_ROCKET_LIGHT_GROUND);
        }
        choices.push_back(MISSION_HEAVY_GROUND);
        choices.push_back(MISSION_LIGHT_GROUND);
    }
    for (int choice : choices) {
        if (this->usable_missions[choice]) {
            return choice;
        }
    }
    return MISSION_ESCORT;
}

void PSFlightPlan::setup(PSMissionParser *mission) {
    PSState &state = PSState::getInstance();
    for (int i = 0; i < (int)PSMissionParser::PLANE_TYPE_COUNT; i++) {
        if (state.getFlag(PSFlightPlan::reserveVariable(i)) < 0) {
            state.setFlag(PSFlightPlan::reserveVariable(i), 0);
        }
    }
    for (int i = 0; i < FLIGHT_COUNT; i++) {
        this->flights[i].aircraft = state.getFlag((uint16_t)(PSState::VAR_CAMP_150 + i)) - 1;
    }
    this->flights[0].planes = 1;
    this->flights[0].pilots[1] = PILOT_PLAYER;
    this->togglePilot(PILOT_PLAYER);
    this->has_leader = true;
    this->leader_flight = 0;
    this->flights[0].mission_type = this->chooseMission(state.getFlag(PSState::VAR_WINGMEN), this->flights[0].aircraft);
    std::vector<CAST *> &casting = mission->mission_data.casting;
    size_t first = casting.size() - PSMissionParser::WINGMAN_COUNT;
    int flight = 0;
    int slot = 2;
    for (size_t i = 0; i < PSMissionParser::WINGMAN_COUNT; i++) {
        uint16_t variable = (uint16_t)(PSState::VAR_WINGMEN + i);
        if (state.getFlag(variable) != 0) {
            this->flights[flight].planes++;
            int pilot = this->findPilot(casting[first + i]->actor);
            this->flights[flight].pilots[slot] = pilot;
            this->togglePilot(pilot);
        }
        slot++;
        if (slot > PLANES_PER_FLIGHT) {
            slot = 1;
            flight++;
            if (flight < FLIGHT_COUNT) {
                this->flights[flight].mission_type = this->chooseMission(state.getFlag((uint16_t)(variable + 1)), this->flights[flight].aircraft);
            }
        }
    }
}

void PSFlightPlan::refreshLocks() {
    Flight &flight = this->flights[this->current];
    int missing = PLANES_PER_FLIGHT - this->freePilotCount();
    flight.locked.fill(false);
    if (this->has_leader && this->leader_flight == this->current) {
        flight.locked[1] = true;
    }
    for (int slot = 1; slot <= flight.planes; slot++) {
        if (flight.pilots[slot] != PILOT_UNASSIGNED) {
            missing--;
        }
    }
    for (int slot = PLANES_PER_FLIGHT; slot > PLANES_PER_FLIGHT - missing; slot--) {
        if (flight.pilots[slot] == PILOT_UNASSIGNED) {
            flight.locked[slot] = true;
        }
    }
}

void PSFlightPlan::open() {
    this->current = 0;
    this->refreshLocks();
    this->refreshAircraft();
    this->refreshMissions(this->flights[0].aircraft);
}

void PSFlightPlan::takePlanes() {
    PSState &state = PSState::getInstance();
    for (Flight &flight : this->flights) {
        uint16_t reserve = PSFlightPlan::reserveVariable(flight.aircraft);
        int stock = (std::max)((int)state.getFlag(reserve), flight.planes);
        state.setFlag(reserve, (int16_t)(stock - flight.planes));
    }
}

void PSFlightPlan::returnPlanes() {
    PSState &state = PSState::getInstance();
    for (Flight &flight : this->flights) {
        if (flight.planes == 0) {
            continue;
        }
        uint16_t reserve = PSFlightPlan::reserveVariable(flight.aircraft);
        int stock = (std::max)((int)state.getFlag(reserve), 0);
        state.setFlag(reserve, (int16_t)(stock + flight.planes));
    }
}

void PSFlightPlan::stepFlight(int step) {
    int last = step > 0 ? FLIGHT_COUNT - 1 : 0;
    while (this->current != last) {
        this->current += step;
        Flight &flight = this->flights[this->current];
        if (!this->aircraftUsable(flight.aircraft) && flight.planes == 0) {
            flight.aircraft = nextChoice(this->usable_aircraft, NO_AIRCRAFT);
            flight.mission_type = MISSION_ESCORT;
        }
        if (flight.aircraft != NO_AIRCRAFT) {
            this->refreshLocks();
            this->refreshMissions(flight.aircraft);
            return;
        }
    }
}

void PSFlightPlan::nextFlight() {
    this->stepFlight(1);
}

void PSFlightPlan::previousFlight() {
    this->stepFlight(-1);
}

void PSFlightPlan::nextAircraft() {
    Flight &flight = this->flights[this->current];
    flight.aircraft = nextChoice(this->usable_aircraft, flight.aircraft);
    this->refreshMissions(flight.aircraft);
    flight.mission_type = nextChoice(this->usable_missions, -1);
}

void PSFlightPlan::previousAircraft() {
    Flight &flight = this->flights[this->current];
    flight.aircraft = previousChoice(this->usable_aircraft, flight.aircraft);
    this->refreshMissions(flight.aircraft);
    flight.mission_type = nextChoice(this->usable_missions, -1);
}

void PSFlightPlan::addPlane() {
    PSState &state = PSState::getInstance();
    Flight &flight = this->flights[this->current];
    uint16_t reserve = PSFlightPlan::reserveVariable(flight.aircraft);
    if (this->planesAllocated() >= PLANES_IN_PLAN || state.getFlag(reserve) == 0) {
        return;
    }
    if (flight.planes < PLANES_PER_FLIGHT) {
        flight.planes++;
        state.setFlag(reserve, (int16_t)(state.getFlag(reserve) - 1));
        this->refreshAircraft();
    }
    if (flight.planes == 1 && !this->has_leader) {
        this->has_leader = true;
        this->leader_flight = this->current;
        flight.pilots[1] = PILOT_PLAYER;
    }
    this->refreshLocks();
}

void PSFlightPlan::removePlane() {
    PSState &state = PSState::getInstance();
    Flight &flight = this->flights[this->current];
    if (flight.planes == 0) {
        return;
    }
    uint16_t reserve = PSFlightPlan::reserveVariable(flight.aircraft);
    this->togglePilot(flight.pilots[flight.planes]);
    flight.pilots[flight.planes] = PILOT_UNASSIGNED;
    flight.planes--;
    state.setFlag(reserve, (int16_t)(state.getFlag(reserve) + 1));
    this->refreshAircraft();
    if (flight.planes == 0 && this->has_leader && this->leader_flight == this->current) {
        this->has_leader = false;
        this->togglePilot(PILOT_PLAYER);
    }
    this->refreshLocks();
}

void PSFlightPlan::nextPilot(int slot) {
    int &pilot = this->flights[this->current].pilots[slot];
    this->togglePilot(pilot);
    pilot = nextChoice(this->free_pilots, pilot);
    this->togglePilot(pilot);
    this->refreshLocks();
}

void PSFlightPlan::previousPilot(int slot) {
    int &pilot = this->flights[this->current].pilots[slot];
    this->togglePilot(pilot);
    pilot = (std::max)(previousChoice(this->free_pilots, pilot), (int)PILOT_UNASSIGNED);
    this->togglePilot(pilot);
    this->refreshLocks();
}

void PSFlightPlan::nextMission() {
    Flight &flight = this->flights[this->current];
    flight.mission_type = nextChoice(this->usable_missions, flight.mission_type);
}

void PSFlightPlan::previousMission() {
    Flight &flight = this->flights[this->current];
    flight.mission_type = previousChoice(this->usable_missions, flight.mission_type);
}

void PSFlightPlan::clear() {
    this->returnPlanes();
    this->reset();
    this->open();
    this->flights[0].aircraft = nextChoice(this->usable_aircraft, 0);
}

void PSFlightPlan::restore(const PSFlightPlan &source) {
    this->returnPlanes();
    *this = source;
    this->takePlanes();
    this->open();
}

const PSFlightPlan::Flight &PSFlightPlan::currentFlight() const {
    return this->flights[this->current];
}

std::string PSFlightPlan::aircraftName() const {
    int aircraft = this->currentFlight().aircraft;
    return aircraft == NO_AIRCRAFT ? "" : this->aircraft_names[aircraft];
}

std::string PSFlightPlan::missionName() const {
    return this->mission_names[this->currentFlight().mission_type];
}

std::string PSFlightPlan::pilotName(int slot) const {
    return this->pilot_names[this->currentFlight().pilots[slot]];
}

int PSFlightPlan::planesInReserve() const {
    return PSState::getInstance().getFlag(PSFlightPlan::reserveVariable(this->currentFlight().aircraft));
}

int PSFlightPlan::planesAllocated() const {
    int total = 0;
    for (const Flight &flight : this->flights) {
        total += flight.planes;
    }
    return total;
}

void PSFlightPlan::setMissionFlags() const {
    PSState &state = PSState::getInstance();
    const Flight &flight = this->flights[this->leader_flight];
    int mission = flight.mission_type;
    bool rockets = mission >= MISSION_ROCKET_ESCORT;
    int target = mission % MISSION_ROCKET_ESCORT;
    std::vector<uint16_t> flags;
    switch ((PSAircraft)flight.aircraft) {
    case PSAircraft::F4F3:
    case PSAircraft::F4F4:
        flags.push_back(PSLaunchPlan::FLAG_PLANE_F4F);
        if (target == MISSION_LIGHT_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_100LB);
        }
        break;
    case PSAircraft::HELLCAT:
    case PSAircraft::HELLCAT2:
        flags.push_back(PSLaunchPlan::FLAG_PLANE_HELLCAT);
        if (target == MISSION_LIGHT_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_NAPALM);
        } else if (target != MISSION_ESCORT) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_500LB);
        }
        break;
    case PSAircraft::CORSAIR:
        flags.push_back(PSLaunchPlan::FLAG_PLANE_CORSAIR);
        break;
    case PSAircraft::TBD:
        flags.push_back(PSLaunchPlan::FLAG_PLANE_TBD);
        if (target == MISSION_LIGHT_GROUND || target == MISSION_HEAVY_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_100LB);
        }
        if (target == MISSION_HEAVY_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_500LB);
        } else if (target == MISSION_SHIP_ATTACK) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_TORPEDO);
        }
        break;
    case PSAircraft::SBD:
        flags.push_back(PSLaunchPlan::FLAG_PLANE_SBD);
        if (target == MISSION_LIGHT_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_100LB);
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_500LB);
        } else if (target != MISSION_ESCORT) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_1000LB);
        }
        break;
    case PSAircraft::TBF:
        flags.push_back(PSLaunchPlan::FLAG_PLANE_TBF);
        if (target == MISSION_LIGHT_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_500LB);
        } else if (target == MISSION_HEAVY_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_1000LB);
        } else if (target == MISSION_SHIP_ATTACK) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_TORPEDO);
        }
        break;
    case PSAircraft::HELLDIVER:
        flags.push_back(PSLaunchPlan::FLAG_PLANE_HELLDIVER);
        if (target == MISSION_LIGHT_GROUND || target == MISSION_HEAVY_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_100LB);
        }
        if (target == MISSION_HEAVY_GROUND) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_500LB);
        } else if (target == MISSION_SHIP_ATTACK) {
            flags.push_back(PSLaunchPlan::FLAG_LOAD_BOMB_1000LB);
        }
        break;
    default:
        break;
    }
    if (rockets) {
        flags.push_back(PSLaunchPlan::FLAG_LOAD_ROCKETS);
    }
    state.setFlag(PSState::FLAG_MISSION_PLANNED, 1);
    for (uint16_t flag = PSLaunchPlan::FLAG_PLANE_F4F; flag <= PSLaunchPlan::FLAG_PLANE_TBD; flag++) {
        state.setFlag(flag, 0);
    }
    for (uint16_t flag = PSLaunchPlan::FLAG_LOAD_TORPEDO; flag <= PSLaunchPlan::FLAG_LOAD_NAPALM; flag++) {
        state.setFlag(flag, 0);
    }
    for (uint16_t flag : flags) {
        state.setFlag(flag, 1);
        printf("PSFlightPlan: drapeau %d pose\n", flag);
    }
}

std::vector<int> PSFlightPlan::launchOrder() const {
    std::vector<int> order;
    order.push_back(this->leader_flight);
    for (int i = 0; i < FLIGHT_COUNT; i++) {
        if (i != this->leader_flight) {
            order.push_back(i);
        }
    }
    return order;
}

int PSFlightPlan::wingmanKind(int mission_type) {
    switch (mission_type) {
    case MISSION_ESCORT:
    case MISSION_ROCKET_ESCORT:
        return 1;
    case MISSION_SHIP_ATTACK:
    case MISSION_ROCKET_SHIP_ATTACK:
        return 2;
    default:
        return 3;
    }
}

std::string PSFlightPlan::loadFile(const Flight &flight) const {
    std::map<int, std::string> suffixes = {
        {MISSION_ESCORT, "E"},
        {MISSION_LIGHT_GROUND, "G"},
        {MISSION_HEAVY_GROUND, "D"},
        {MISSION_SHIP_ATTACK, "T"},
        {MISSION_ROCKET_ESCORT, "ER"},
        {MISSION_ROCKET_LIGHT_GROUND, "GR"},
        {MISSION_ROCKET_HEAVY_GROUND, "DR"},
        {MISSION_ROCKET_SHIP_ATTACK, "TR"}
    };
    return this->load_files[flight.aircraft] + suffixes[flight.mission_type];
}

void PSFlightPlan::applyTo(PSMissionParser *mission, const std::string &leader_plane) const {
    PSState &state = PSState::getInstance();
    std::vector<CAST *> &casting = mission->mission_data.casting;
    std::vector<MISN_PART *> &parts = mission->mission_data.parts;
    size_t first_cast = casting.size() - PSLaunchPlan::FLIGHT_SIZE;
    size_t first_part = parts.size() - PSLaunchPlan::FLIGHT_SIZE;
    for (uint16_t variable = PSState::VAR_WINGMEN; variable <= PSState::VAR_CAMP_71; variable++) {
        state.setFlag(variable, 0);
    }
    std::vector<bool> used_blues(PSLaunchPlan::BLUE_COUNT, false);
    used_blues[PSLaunchPlan::BLUE_3] = true;
    int rank = 0;
    for (int index : this->launchOrder()) {
        const Flight &flight = this->flights[index];
        for (int slot = 1; slot <= flight.planes; slot++) {
            int position = rank * PLANES_PER_FLIGHT + slot - 1;
            CAST *cast = casting[first_cast + position];
            MISN_PART *part = parts[first_part + position];
            if (position == 0) {
                part->member_name = leader_plane;
            } else {
                part->member_name = this->plane_files[flight.aircraft];
                int pilot = flight.pilots[slot];
                if (pilot == PILOT_UNASSIGNED) {
                    cast->actor = "BLUE" + std::to_string(PSLaunchPlan::pickBlue(used_blues));
                } else {
                    cast->actor = this->pilot_names[pilot].substr(0, 8);
                    std::transform(cast->actor.begin(), cast->actor.end(), cast->actor.begin(), ::toupper);
                }
                state.setFlag((uint16_t)(PSState::VAR_WINGMEN + position - 1), (int16_t)PSFlightPlan::wingmanKind(flight.mission_type));
            }
            part->weapon_load = this->loadFile(flight);
            state.setFlag(PSState::VAR_CAMP_71, (int16_t)(state.getFlag(PSState::VAR_CAMP_71) + 1));
            printf("PSFlightPlan: objet %d, %s, avion %s, emport %s\n", part->id, cast->actor.c_str(), part->member_name.c_str(), part->weapon_load.c_str());
        }
        rank++;
    }
    for (int i = 0; i < FLIGHT_COUNT; i++) {
        state.setFlag((uint16_t)(PSState::VAR_CAMP_150 + i), (int16_t)(this->flights[i].aircraft + 1));
    }
}

void PSFlightPlan::trace(const char *title) const {
    printf("PSFlightPlan: %s\n", title);
    for (int i = 0; i < FLIGHT_COUNT; i++) {
        const Flight &flight = this->flights[i];
        if (flight.planes == 0) {
            continue;
        }
        printf("PSFlightPlan: patrouille %d, %d %s, mission %s%s\n", i + 1, flight.planes, this->aircraft_names[flight.aircraft].c_str(), this->mission_names[flight.mission_type].c_str(), this->has_leader && this->leader_flight == i ? ", joueur en tete" : "");
        for (int slot = 1; slot <= flight.planes; slot++) {
            printf("PSFlightPlan:   poste %d, %s\n", slot, this->pilot_names[flight.pilots[slot]].c_str());
        }
    }
}

void PSFlightPlan::write(ByteWriter &writer) const {
    for (const std::string &name : this->pilot_names) {
        writer.WriteFixedString(name, TEXT_LENGTH);
    }
    for (bool available : this->free_pilots) {
        writer.WriteByte(available ? 1 : 0);
    }
    for (const std::string &name : this->aircraft_names) {
        writer.WriteFixedString(name, TEXT_LENGTH);
    }
    for (bool available : this->usable_aircraft) {
        writer.WriteByte(available ? 1 : 0);
    }
    for (const std::string &name : this->mission_names) {
        writer.WriteFixedString(name, TEXT_LENGTH);
    }
    for (bool available : this->usable_missions) {
        writer.WriteByte(available ? 1 : 0);
    }
    for (const Flight &flight : this->flights) {
        writer.WriteShort((int16_t)flight.aircraft);
    }
    for (const Flight &flight : this->flights) {
        for (int pilot : flight.pilots) {
            writer.WriteShort((int16_t)pilot);
        }
    }
    for (const Flight &flight : this->flights) {
        for (bool locked : flight.locked) {
            writer.WriteByte(locked ? 1 : 0);
        }
    }
    for (const Flight &flight : this->flights) {
        writer.WriteShort((int16_t)flight.planes);
    }
    for (const Flight &flight : this->flights) {
        writer.WriteShort((int16_t)flight.mission_type);
    }
    writer.WriteShort((int16_t)this->current);
    writer.WriteByte(this->has_leader ? 1 : 0);
    writer.WriteShort((int16_t)this->leader_flight);
    writer.WriteZeros(MISSION_TEXT_LENGTH);
}

void PSFlightPlan::read(ByteStream &stream) {
    stream.MoveForward(PILOT_CHOICE_COUNT * TEXT_LENGTH);
    for (bool &available : this->free_pilots) {
        available = stream.ReadByte() != 0;
    }
    stream.MoveForward(AIRCRAFT_COUNT * TEXT_LENGTH);
    for (bool &available : this->usable_aircraft) {
        available = stream.ReadByte() != 0;
    }
    stream.MoveForward(MISSION_TYPE_COUNT * TEXT_LENGTH);
    for (bool &available : this->usable_missions) {
        available = stream.ReadByte() != 0;
    }
    for (Flight &flight : this->flights) {
        flight.aircraft = stream.ReadShort();
    }
    for (Flight &flight : this->flights) {
        for (int &pilot : flight.pilots) {
            pilot = stream.ReadShort();
        }
    }
    for (Flight &flight : this->flights) {
        for (bool &locked : flight.locked) {
            locked = stream.ReadByte() != 0;
        }
    }
    for (Flight &flight : this->flights) {
        flight.planes = stream.ReadShort();
    }
    for (Flight &flight : this->flights) {
        flight.mission_type = stream.ReadShort();
    }
    this->current = stream.ReadShort();
    this->has_leader = stream.ReadByte() != 0;
    this->leader_flight = stream.ReadShort();
}
