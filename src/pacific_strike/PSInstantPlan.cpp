#include "PSInstantPlan.h"
#include "PSMissionParser.h"
#include "PSState.h"
#include "PSStringParser.h"

const std::map<int, int> PSEnemyPlan::JOB_FLIGHTS = {
    {JOB_DEFEND, 1},
    {JOB_ATTACK_CARRIER, 2},
    {JOB_INTERCEPT, 3}
};

const std::map<int, std::string> PSEnemyPlan::RANK_PROFILES = {
    {RANK_ROOKIE, "JAP-R"},
    {RANK_VETERAN, "JAP-V"},
    {RANK_ACE, "JAP-A"}
};

PSEditorPlan::PSEditorPlan(const PSStringParser &strings) : PSFlightPlan(strings) {
    this->pilot_names[PILOT_PLAYER] = "HERO";
    this->aircraft_names.insert(this->aircraft_names.end(), strings.japanese_names.begin(), strings.japanese_names.end());
    this->plane_files.insert(this->plane_files.end(), strings.japanese_planes.begin(), strings.japanese_planes.end());
    this->japanese_loads = strings.japanese_loads;
    this->free_pilots.fill(true);
    this->refreshChoices();
}

void PSEditorPlan::refreshChoices() {
    this->refreshLocks();
    this->refreshMissions(this->currentFlight().aircraft);
}

void PSEditorPlan::allow(int mission_type) {
    this->usable_missions[mission_type] = true;
}

void PSEditorPlan::allowRockets(PSAircraft aircraft) {
    switch (aircraft) {
    case PSAircraft::HELLCAT:
    case PSAircraft::HELLCAT2:
    case PSAircraft::TBF:
        this->allow(MISSION_ROCKET_ESCORT);
        this->allow(MISSION_ROCKET_LIGHT_GROUND);
        this->allow(MISSION_ROCKET_HEAVY_GROUND);
        this->allow(MISSION_ROCKET_SHIP_ATTACK);
        break;
    case PSAircraft::CORSAIR:
        this->allow(MISSION_ROCKET_ESCORT);
        break;
    default:
        break;
    }
}

void PSEditorPlan::refreshMissions(int aircraft) {
    if (aircraft < FIRST_JAPANESE) {
        PSFlightPlan::refreshMissions(aircraft);
        this->allowRockets((PSAircraft)aircraft);
        return;
    }
    this->usable_missions.fill(false);
    switch (aircraft) {
    case JAPAN_BAKA:
        this->allow(MISSION_SHIP_ATTACK);
        break;
    case JAPAN_BETTY:
        this->allow(MISSION_ESCORT);
        this->allow(MISSION_LIGHT_GROUND);
        this->allow(MISSION_SHIP_ATTACK);
        break;
    case JAPAN_EMILY:
        this->allow(MISSION_ESCORT);
        this->allow(MISSION_HEAVY_GROUND);
        this->allow(MISSION_SHIP_ATTACK);
        break;
    case JAPAN_FRANK:
        this->allow(MISSION_ESCORT);
        this->allow(MISSION_LIGHT_GROUND);
        this->allow(MISSION_HEAVY_GROUND);
        break;
    case JAPAN_JILL:
    case JAPAN_KATE_TORPEDO:
        this->allow(MISSION_LIGHT_GROUND);
        this->allow(MISSION_SHIP_ATTACK);
        break;
    case JAPAN_KATE:
        this->allow(MISSION_LIGHT_GROUND);
        this->allow(MISSION_HEAVY_GROUND);
        break;
    case JAPAN_GEORGE:
    case JAPAN_ZERO_FLOAT:
        this->allow(MISSION_ESCORT);
        break;
    default:
        this->allow(MISSION_ESCORT);
        this->allow(MISSION_LIGHT_GROUND);
        break;
    }
}

void PSEditorPlan::chooseFirstMission() {
    this->flights[this->current].mission_type = -1;
    this->nextMission();
}

void PSEditorPlan::stepFlight(int step) {
    this->current = std::clamp(this->current + step, 0, FLIGHT_COUNT - 1);
    this->refreshChoices();
}

void PSEditorPlan::stepAircraft(int step) {
    Flight &flight = this->flights[this->current];
    flight.aircraft = (flight.aircraft + step + ALL_AIRCRAFT_COUNT) % ALL_AIRCRAFT_COUNT;
    this->refreshMissions(flight.aircraft);
    this->chooseFirstMission();
}

void PSEditorPlan::nextAircraft() {
    this->stepAircraft(1);
}

void PSEditorPlan::previousAircraft() {
    this->stepAircraft(-1);
}

int PSEditorPlan::planesInReserve() const {
    return PLANES_IN_PLAN - this->planesAllocated();
}

void PSEditorPlan::addPlane() {
    Flight &flight = this->flights[this->current];
    if (this->planesInReserve() == 0 || flight.planes == PLANES_PER_FLIGHT) {
        return;
    }
    flight.planes++;
    if (flight.planes == 1 && !this->has_leader) {
        this->has_leader = true;
        this->leader_flight = this->current;
        flight.pilots[1] = PILOT_PLAYER;
    }
    this->refreshLocks();
}

void PSEditorPlan::removePlane() {
    Flight &flight = this->flights[this->current];
    if (flight.planes == 0) {
        return;
    }
    this->togglePilot(flight.pilots[flight.planes]);
    flight.pilots[flight.planes] = PILOT_UNASSIGNED;
    flight.planes--;
    if (flight.planes == 0 && this->has_leader && this->leader_flight == this->current) {
        this->has_leader = false;
        this->togglePilot(PILOT_PLAYER);
    }
    this->refreshLocks();
}

void PSEditorPlan::clear() {
    this->reset();
    this->free_pilots.fill(true);
    this->refreshChoices();
}

void PSEditorPlan::setSinglePlane(int aircraft) {
    this->clear();
    this->flights[0].aircraft = aircraft;
    this->addPlane();
}

std::string PSEditorPlan::leaderPlane() const {
    return this->plane_files[this->flights[this->leader_flight].aircraft];
}

std::string PSEditorPlan::loadFile(const Flight &flight) const {
    if (flight.aircraft < FIRST_JAPANESE) {
        return PSFlightPlan::loadFile(flight);
    }
    return this->japanese_loads[PSEditorPlan::japaneseLoad(flight.aircraft, flight.mission_type)];
}

PSJapaneseLoad PSEditorPlan::japaneseLoad(int aircraft, int mission_type) {
    bool escort = mission_type == MISSION_ESCORT;
    bool heavy = mission_type == MISSION_HEAVY_GROUND;
    bool ship = mission_type == MISSION_SHIP_ATTACK;
    switch (aircraft) {
    case JAPAN_BETTY:
        if (escort) {
            return LOAD_GUNS_7MM;
        }
        return ship ? LOAD_BETTY_TORPEDO : LOAD_BETTY_GROUND;
    case JAPAN_CLAUDE:
        return escort ? LOAD_GUNS_7MM : LOAD_CLAUDE_GROUND;
    case JAPAN_EMILY:
        if (escort) {
            return LOAD_EMILY_ESCORT;
        }
        return ship ? LOAD_EMILY_TORPEDO : LOAD_EMILY_BOMBS;
    case JAPAN_FRANK:
        if (escort) {
            return LOAD_GUNS_20MM_HEAVY;
        }
        return heavy ? LOAD_FRANK_BOMBS : LOAD_FRANK_GROUND;
    case JAPAN_GEORGE:
        return LOAD_GEORGE_ESCORT;
    case JAPAN_JILL:
        return ship ? LOAD_JILL_TORPEDO : LOAD_JILL_BOMBS;
    case JAPAN_KATE:
        return heavy ? LOAD_KATE1_HEAVY_GROUND : LOAD_KATE1_GROUND;
    case JAPAN_KATE_TORPEDO:
        return ship ? LOAD_KATE2_TORPEDO : LOAD_KATE2_GROUND;
    case JAPAN_JUDY:
    case JAPAN_VAL:
        return escort ? LOAD_GUNS_7MM : LOAD_VAL_BOMBS;
    case JAPAN_ZERO:
        return escort ? LOAD_GUNS_20MM : LOAD_ZERO_GROUND;
    case JAPAN_ZERO_FLOAT:
        return LOAD_GUNS_20MM;
    case JAPAN_ZERO5:
        return escort ? LOAD_GUNS_20MM : LOAD_ZERO5_GROUND;
    default:
        return LOAD_GUNS_7MM;
    }
}

PSEnemyPlan::PSEnemyPlan(const PSStringParser &strings) : PSEditorPlan(strings) {
    this->mission_names = strings.enemy_jobs;
    this->pilot_names = strings.enemy_ranks;
    this->clear();
}

void PSEnemyPlan::reset() {
    for (Flight &flight : this->flights) {
        flight = Flight();
        flight.aircraft = FIRST_JAPANESE;
    }
    this->current = 0;
}

void PSEnemyPlan::refreshLocks() {
}

void PSEnemyPlan::refreshMissions(int aircraft) {
    this->usable_missions.fill(false);
    switch (aircraft) {
    case (int)PSAircraft::F4F3:
    case (int)PSAircraft::F4F4:
    case (int)PSAircraft::CORSAIR:
    case (int)PSAircraft::BEARCAT:
    case JAPAN_GEORGE:
        this->allow(JOB_DEFEND);
        this->allow(JOB_INTERCEPT);
        break;
    case JAPAN_BAKA:
    case JAPAN_JILL:
    case JAPAN_JUDY:
        this->allow(JOB_ATTACK_CARRIER);
        break;
    default:
        this->allow(JOB_DEFEND);
        this->allow(JOB_ATTACK_CARRIER);
        this->allow(JOB_INTERCEPT);
        break;
    }
    std::map<int, int> taken;
    for (int i = 0; i < FLIGHT_COUNT; i++) {
        if (i != this->current && this->flights[i].planes > 0) {
            taken[this->flights[i].mission_type]++;
        }
    }
    for (auto &job : JOB_FLIGHTS) {
        if (taken[job.first] >= job.second) {
            this->usable_missions[job.first] = false;
        }
    }
    int job = this->currentFlight().mission_type;
    if (!this->usable_missions[job]) {
        this->chooseFirstMission();
        if (this->currentFlight().mission_type < 0) {
            this->flights[this->current].mission_type = job;
        }
    }
}

void PSEnemyPlan::stepAircraft(int step) {
    Flight &flight = this->flights[this->current];
    flight.aircraft = (flight.aircraft + step + ALL_AIRCRAFT_COUNT) % ALL_AIRCRAFT_COUNT;
    this->refreshMissions(flight.aircraft);
}

void PSEnemyPlan::addPlane() {
    Flight &flight = this->flights[this->current];
    if (!this->usable_missions[flight.mission_type]) {
        printf("PSEnemyPlan: aucun objectif libre pour %s\n", this->aircraftName().c_str());
        return;
    }
    if (this->planesInReserve() > 0 && flight.planes < PLANES_PER_FLIGHT) {
        flight.planes++;
    }
}

void PSEnemyPlan::removePlane() {
    Flight &flight = this->flights[this->current];
    if (flight.planes > 0) {
        flight.planes--;
    }
}

void PSEnemyPlan::nextPilot(int slot) {
    int &rank = this->flights[this->current].pilots[slot];
    rank = (std::min)(rank + 1, RANK_COUNT - 1);
}

void PSEnemyPlan::previousPilot(int slot) {
    int &rank = this->flights[this->current].pilots[slot];
    rank = (std::max)(rank - 1, 0);
}

// Mission dont l'emport est pris pour un avion américain ennemi (sub_DC811) ; entre deux emports, tirage au sort.
int PSEnemyPlan::enemyMission(int aircraft, int job, int rank) {
    bool rockets = rank == RANK_ACE || (rank == RANK_VETERAN && std::rand() % 100 <= 50);
    if (job == JOB_ATTACK_CARRIER) {
        if (aircraft == (int)PSAircraft::SBD) {
            return MISSION_HEAVY_GROUND;
        }
        if (aircraft == (int)PSAircraft::TBD || aircraft == (int)PSAircraft::HELLDIVER) {
            return MISSION_SHIP_ATTACK;
        }
        return rockets ? MISSION_ROCKET_SHIP_ATTACK : MISSION_SHIP_ATTACK;
    }
    switch ((PSAircraft)aircraft) {
    case PSAircraft::HELLCAT:
    case PSAircraft::HELLCAT2:
    case PSAircraft::CORSAIR:
    case PSAircraft::TBF:
        return rockets ? MISSION_ROCKET_ESCORT : MISSION_ESCORT;
    default:
        return MISSION_ESCORT;
    }
}

PSJapaneseLoad PSEnemyPlan::japaneseEnemyLoad(int aircraft, int job, PSInstantTarget target) {
    bool attack = job == JOB_ATTACK_CARRIER;
    bool land = target == INSTANT_LAND_ATTACK;
    switch (aircraft) {
    case JAPAN_BETTY:
        if (!attack) {
            return LOAD_GUNS_7MM;
        }
        return land ? LOAD_BETTY_GROUND : LOAD_BETTY_TORPEDO;
    case JAPAN_CLAUDE:
        return attack ? LOAD_CLAUDE_GROUND : LOAD_GUNS_7MM;
    case JAPAN_EMILY:
        if (!attack) {
            return LOAD_EMILY_ESCORT;
        }
        return land ? LOAD_EMILY_BOMBS : LOAD_EMILY_TORPEDO;
    case JAPAN_FRANK:
        return attack ? LOAD_FRANK_BOMBS : LOAD_GUNS_20MM_HEAVY;
    case JAPAN_GEORGE:
        return LOAD_GEORGE_ESCORT;
    case JAPAN_JILL:
        return land ? LOAD_JILL_BOMBS : LOAD_JILL_TORPEDO;
    case JAPAN_JUDY:
        return LOAD_VAL_BOMBS;
    case JAPAN_KATE:
        return attack ? LOAD_KATE1_GROUND : LOAD_GUNS_20MM;
    case JAPAN_KATE_TORPEDO:
        return land ? LOAD_KATE2_GROUND : LOAD_KATE2_TORPEDO;
    case JAPAN_VAL:
        return attack ? LOAD_VAL_BOMBS : LOAD_GUNS_7MM;
    case JAPAN_ZERO:
        return attack ? LOAD_ZERO_GROUND : LOAD_GUNS_20MM;
    case JAPAN_ZERO_FLOAT:
        return LOAD_GUNS_20MM;
    case JAPAN_ZERO5:
        return attack ? LOAD_ZERO5_GROUND : LOAD_GUNS_20MM;
    default:
        return LOAD_GUNS_7MM;
    }
}

std::string PSEnemyPlan::enemyLoad(int aircraft, int job, int rank, PSInstantTarget target) const {
    if (aircraft >= FIRST_JAPANESE) {
        return this->japanese_loads[PSEnemyPlan::japaneseEnemyLoad(aircraft, job, target)];
    }
    Flight armed;
    armed.aircraft = aircraft;
    armed.mission_type = PSEnemyPlan::enemyMission(aircraft, job, rank);
    return PSFlightPlan::loadFile(armed);
}

// Les 24 objets qui précèdent les 12 avions du joueur : un groupe de 4 pour la défense, deux pour l'attaque du
// porte-avions, trois pour l'interception. Un groupe sans patrouille garde les avions du fichier, sa variable vaut 0.
void PSEnemyPlan::applyEnemies(PSMissionParser *mission, PSInstantTarget target) const {
    static const std::map<int, uint16_t> JOB_VARIABLES = {
        {JOB_DEFEND, PSState::VAR_ENEMY_DEFEND},
        {JOB_ATTACK_CARRIER, PSState::VAR_ENEMY_ATTACK},
        {JOB_INTERCEPT, PSState::VAR_ENEMY_INTERCEPT}
    };
    PSState &state = PSState::getInstance();
    std::vector<CAST *> &casting = mission->mission_data.casting;
    std::vector<MISN_PART *> &parts = mission->mission_data.parts;
    size_t position = parts.size() - PSLaunchPlan::FLIGHT_SIZE - FLIGHT_COUNT * (size_t)PLANES_PER_FLIGHT * 2;
    for (uint16_t variable = PSState::VAR_ENEMY_ATTACK; variable <= PSState::VAR_ENEMY_DEFEND; variable++) {
        state.setFlag(variable, 0);
    }
    for (auto &job : JOB_FLIGHTS) {
        size_t group = position;
        uint16_t variable = JOB_VARIABLES.at(job.first);
        for (const Flight &flight : this->flights) {
            if (flight.planes == 0 || flight.mission_type != job.first) {
                continue;
            }
            for (int slot = 1; slot <= flight.planes; slot++) {
                CAST *cast = casting[group + slot - 1];
                MISN_PART *part = parts[group + slot - 1];
                cast->actor = RANK_PROFILES.at(flight.pilots[slot]);
                part->member_name = this->plane_files[flight.aircraft];
                part->weapon_load = this->enemyLoad(flight.aircraft, job.first, flight.pilots[slot], target);
                printf("PSEnemyPlan: objet %d, %s, avion %s, emport %s\n", part->id, cast->actor.c_str(), part->member_name.c_str(), part->weapon_load.c_str());
            }
            state.setFlag(variable, (int16_t)flight.planes);
            printf("PSEnemyPlan: %s, variable %d = %d\n", this->mission_names[job.first].c_str(), variable, flight.planes);
            group += PLANES_PER_FLIGHT;
            variable++;
        }
        position += (size_t)job.second * PLANES_PER_FLIGHT;
    }
}

PSInstantPlan::PSInstantPlan(const PSStringParser &strings, const std::string &mission_file, PSInstantTarget mission_target) : mission_name(mission_file), target(mission_target), friends(strings), enemies(strings) {
}

void PSInstantPlan::applyTo(PSMissionParser *mission) const {
    printf("PSInstantPlan: mission %s\n", this->mission_name.c_str());
    this->enemies.applyEnemies(mission, this->target);
    this->friends.applyTo(mission, this->friends.leaderPlane());
}
