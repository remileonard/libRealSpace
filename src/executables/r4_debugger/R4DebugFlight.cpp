//
//  R4DebugFlight.cpp
//  libRealSpace
//
//  The windows of DebugStrike (executables/debugger/DebugStrike.cpp), with the same content and the same actions.
//
#include "R4DebugFlight.h"
#include "R4DebugGame.h"
#include "../../strike_commander/SCAIBrain.h"
#include "../../engine/gametimer.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4Mission.h"
#include "../../pacific_strike/PSGameFlowParser.h"
#include "../../wings_of_glory/WOGGameFlowParser.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <set>
#include <tuple>
#include <unordered_map>
#include "../../strike_commander/SCManeuvers.h"

// la manœuvre en cours de l'IA : phase, bits (poursuite, 7), minuteur
static int maneuverPhase(SCManeuver *running) {
    if (running == nullptr) {
        return 0;
    }
    return running->phase;
}

static int maneuverBits(SCManeuver *running) {
    SCManeuverPursuit *pursuit = dynamic_cast<SCManeuverPursuit *>(running);
    if (pursuit == nullptr) {
        return 0;
    }
    return pursuit->bits;
}

static float maneuverTimer(SCManeuver *running) {
    if (running == nullptr) {
        return 0.0f;
    }
    return running->timer;
}

// banc sans note : les manœuvres 5 et 6 partent de la phase 3, comme leur note par défaut
static void benchDefaultHint(SCManeuver *bench_maneuver) {
    SCManeuverVerticalReversal *reversal = dynamic_cast<SCManeuverVerticalReversal *>(bench_maneuver);
    if (reversal != nullptr) {
        reversal->phase_hint = 3;
    }
    SCManeuverSplitS *split = dynamic_cast<SCManeuverSplitS *>(bench_maneuver);
    if (split != nullptr) {
        split->phase_hint = 3;
    }
}

namespace {

constexpr float kWindowGap = 4;

// the maneuvers of tickManeuver (DebugStrike.cpp, test_maneuver_ids)
const int kTestManeuverIds[] = {
    1,
    2,
    3,
    4,
    5,
    6,
    7,
    13,
    14,
    15,
    16,
    19,
};
const int kTestManeuverCount = 12;

// the planes of the model "sgi sim" (DebugStrike.cpp, imperial_planes)
struct ImperialPlane {
    float LmaxDef;
    float LminDef;
    float Fmax;
    float Fmin;
    float ELEVF_CSTE;
    float ROLLF_CSTE;
    float s;
    float W;
    float fuel_weight;
    float Mthrust;
    float b;
    float ie_pi_AR;
    float MIN_LIFT_SPEED;
};

ImperialPlane imperialPlane(float lmax, float lmin, float fmax, float fmin, float elev, float roll, float s, float w, float fuel, float thrust, float b, float ie, float lift) {
    ImperialPlane p;
    p.LmaxDef = lmax;
    p.LminDef = lmin;
    p.Fmax = fmax;
    p.Fmin = fmin;
    p.ELEVF_CSTE = elev;
    p.ROLLF_CSTE = roll;
    p.s = s;
    p.W = w;
    p.fuel_weight = fuel;
    p.Mthrust = thrust;
    p.b = b;
    p.ie_pi_AR = ie;
    p.MIN_LIFT_SPEED = lift;
    return p;
}

const std::unordered_map<std::string, ImperialPlane> &imperialPlanes() {
    static std::unordered_map<std::string, ImperialPlane> planes;
    if (planes.empty()) {
        planes["747"] = imperialPlane(4.0f, -2.0f, 50.0f, 80.0f, 25.0f, 50.0f, 5500.0f, 500000.0f, 100000.0f, 200000.0f, 220.0f, .83f, 200.0f);
        planes["F-18"] = imperialPlane(9.0f, -6.0f, 50.0f, 60.0f, 30.0f, 100.0f, 510.0f, 24000.0f, 12000.0f, 32000.0f, 38.0f, .90f, 200.0f);
        planes["F-16DES"] = imperialPlane(10.0f, -7.0f, 40.0f, 40.0f, 30.0f, 100.0f, 390.0f, 18000.0f, 8000.0f, 23000.0f, 32.0f, .93f, 120.0f);
        planes["F-16GRAY"] = imperialPlane(10.0f, -7.0f, 40.0f, 40.0f, 30.0f, 100.0f, 390.0f, 18000.0f, 8000.0f, 23000.0f, 32.0f, .93f, 120.0f);
        planes["F-15"] = imperialPlane(8.0f, -5.0f, 30.0f, 60.0f, 32.0f, 140.0f, 608.0f, 28000.0f, 14000.0f, 46000.0f, 43.0f, .87f, 100.0f);
    }
    return planes;
}

// the missions of Tactical Operations of the window Mission
const char *const kToMissions[] = {
    "MISN-a1.IFF",
    "MISN-a2.IFF",
    "MISN-b1.IFF",
    "MISN-bw.IFF",
    "MISN-b2.IFF",
    "MISN-b3.IFF",
    "MISN-b4.IFF",
    "MISN-c1.IFF",
    "MISN-cw.IFF",
    "MISN-c2.IFF",
    "MISN-c3.IFF",
    "MISN-cy.IFF",
    "MISN-c4.IFF",
    "MISN-cz.IFF",
    "MISN-d1.IFF",
    "MISN-dw.IFF",
    "MISN-d2.IFF",
    "MISN-e1.IFF",
    "MISN-e2.IFF",
    "MISN-e3.IFF",
    "MISN-e4.IFF",
    "MISN-f1.IFF",
    "MISN-f2.IFF",
    "MISN-fx.IFF",
    "MISN-f3.IFF",
    "MISN-f4.IFF",
    "MISN-g1.IFF",
    "MISN-g2.IFF",
    "MISN-g3.IFF",
    "MISN-h1.IFF",
};
const int kToMissionCount = 30;

std::string fmt(const char *f, ...) {
    char buf[1024];
    va_list args;
    va_start(args, f);
    std::vsnprintf(buf, sizeof buf, f, args);
    va_end(args);
    return buf;
}

r4::ui::Color rgba(int r, int g, int b, int a) {
    r4::ui::Color c;
    c.r = (uint8_t)r;
    c.g = (uint8_t)g;
    c.b = (uint8_t)b;
    c.a = (uint8_t)a;
    return c;
}

r4::ui::Rect rect(float x, float y, float w, float h) {
    r4::ui::Rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

// a rectangle from two corners
r4::ui::Rect corners(float x0, float y0, float x1, float y1) {
    return rect(std::min(x0, x1), std::min(y0, y1), std::fabs(x1 - x0), std::fabs(y1 - y0));
}

std::string actorLabel(SCMissionActors *actor) {
    if (actor == nullptr) {
        return "aucun";
    }
    return actor->actor_name + " [" + std::to_string(actor->actor_id) + "]";
}

std::string orderName(prog_op command) {
    auto order = prog_op_names.find(command);
    return order != prog_op_names.end() ? order->second : "?";
}

void text(r4::ui::Context &gui, const std::string &line) {
    gui.label(line.c_str());
}

void vectorText(r4::ui::Context &gui, const char *label, Vector3D v) {
    text(gui, fmt("%s (%.0f, %.0f, %.0f)", label, v.x, v.y, v.z));
}

const r4::ui::Color kOk = r4::ui::Color::rgb(0.3f, 0.8f, 0.3f);
const r4::ui::Color kKo = r4::ui::Color::rgb(0.9f, 0.4f, 0.3f);
const r4::ui::Color kAlarm = r4::ui::Color::rgb(1.0f, 0.3f, 0.3f);
const r4::ui::Color kDisabled = r4::ui::Color::rgb(0.45f, 0.45f, 0.45f);

} // namespace

R4DebugFlight::R4DebugFlight(SCStrike *strike, bool countermeasures) : strike_(strike), countermeasures_(countermeasures) {
}

R4DebugFlight::~R4DebugFlight() {
}

void R4DebugFlight::ensureCountermeasures(SCPlane *plane) {
    if (!this->countermeasures_) {
        return;
    }
    if (plane->chaffs == 0) {
        plane->chaffs = DEBUG_COUNTERMEASURES;
        printf("R4DEBUG: aucune paillette dans l'emport, %d ajoutees\n", plane->chaffs);
    }
    if (plane->flares == 0) {
        plane->flares = DEBUG_COUNTERMEASURES;
        printf("R4DEBUG: aucune fusee dans l'emport, %d ajoutees\n", plane->flares);
    }
}

// DebugStrike::setMission, et la carte du renderer remise à zéro : la nouvelle carte (RSArea) peut prendre l'adresse de
// l'ancienne, que R4Renderer::useArea prendrait pour la carte déjà construite
bool R4DebugFlight::prepareMission(const char *missionName) {
    std::string mission_name = missionName;
    bool reload = this->strike_->current_mission != nullptr;
    if (reload) {
        printf("DEBUG: nettoyage de la mission %s avant %s\n", this->strike_->miss_file_name.c_str(), mission_name.c_str());
        this->disablePlayerAI();
        this->strike_->target = nullptr;
        this->debug_entity_mode = DebugEntityMode::Actor;
        this->debug_scene = nullptr;
        this->debug_area = nullptr;
        this->debug_spot = nullptr;
        this->debug_order_command = prog_op::OP_NOOP;
        this->debug_order_arg = 0;
        this->debug_order_arg2 = 0xFF;
        this->debug_order_executed = false;
        this->debug_order_target = nullptr;
        this->saved_target = nullptr;
        this->player_ai_accumulator = 0.0f;
        this->maneuver_test = false;
        this->bench_active = false;
        this->bench_trace.clear();
        this->decision_trace_active = false;
        this->decision_actor_id = -1;
        this->decision_last.clear();
        this->decision_lines.clear();
        for (auto object : this->strike_->simulated_objects) {
            delete object;
        }
        this->strike_->simulated_objects.clear();
        this->strike_->ejected_object = nullptr;
        R4Renderer *renderer = R4Renderer::current();
        if (renderer != nullptr && renderer->active()) {
            renderer->useArea(nullptr);
            printf("R4DEBUG: carte du renderer remise a zero avant %s\n", mission_name.c_str());
        }
    }
    return reload;
}

void R4DebugFlight::missionStarted(bool reload) {
    if (reload) {
        printf("DEBUG: musique arretee (%u), musique de la nouvelle mission\n", this->strike_->Mixer.getMusicID());
        this->strike_->Mixer.stopMusic();
        this->strike_->current_mission->startMusic();
    }
}

void R4DebugFlight::decisionSelect(int actor_id) {
    if (actor_id == this->decision_actor_id) {
        return;
    }
    this->decision_actor_id = actor_id;
    this->decision_lines.clear();
    this->decision_last.clear();
    this->decision_time = 0.0f;
}
// acteur suivi par la trace, choisi dans la liste des acteurs de la mission qui ont un cerveau
SCMissionActors *R4DebugFlight::decisionActor() {
    for (auto actor : this->strike_->current_mission->actors) {
        if (actor->actor_id == this->decision_actor_id && actor->brain != nullptr) {
            return actor;
        }
    }
    return nullptr;
}
// le chemin sans les valeurs entre parentheses (distances, caps), qui changent a chaque tick
std::string R4DebugFlight::decisionKey(const std::string &path) {
    std::string key;
    int depth = 0;
    for (char c : path) {
        if (c == '(') {
            depth++;
        } else if (c == ')') {
            depth--;
        } else if (depth == 0) {
            key += c;
        }
    }
    return key;
}
// une ligne a chaque changement du chemin de decision (le cerveau le reecrit a chaque tick d'IA)
void R4DebugFlight::decisionTracePoll() {
    if (!this->decision_trace_active || this->strike_->pause_simu) {
        return;
    }
    this->decision_time += GameTimer::getInstance().getDeltaTime();
    SCMissionActors *actor = this->decisionActor();
    if (actor == nullptr || actor->plane == nullptr) {
        return;
    }
    std::string path = actor->brain->decision;
    std::string key = R4DebugFlight::decisionKey(path);
    if (path.empty() || key == this->decision_last) {
        return;
    }
    this->decision_last = key;
    SCAIBrain *brain = actor->brain;
    float reference_distance = -1.0f;
    if (brain->nav.reference != nullptr) {
        Vector3D reference = brain->nav.reference->plane != nullptr ? brain->nav.reference->plane->position : brain->nav.reference->object->position;
        reference_distance = (reference - actor->plane->position).Length();
    }
    float target_distance = -1.0f;
    if (brain->air_target != nullptr && brain->air_target->plane != nullptr) {
        target_distance = (brain->air_target->plane->position - actor->plane->position).Length();
    }
    char line[512];
    snprintf(line, sizeof(line), "t=%7.2f s  %s : %s  | d reference %.0f  d cible air %.0f  alt %.0f", this->decision_time, actor->actor_name.c_str(), path.c_str(),
             reference_distance, target_distance, actor->plane->y);
    this->decision_lines.push_back(line);
    if (this->decision_lines.size() > 2000) {
        this->decision_lines.erase(this->decision_lines.begin());
    }
    printf("DECISION %s\n", line);
}

void R4DebugFlight::enablePlayerAI(RSProf *profile) {
    SCMissionActors *player = this->strike_->current_mission->player;
    this->player_profile_saved = player->profile;
    player->profile = profile;
    player->pilot = new SCPilot();
    player->pilot->actor = player;
    player->pilot->plane = this->strike_->player_plane;
    player->pilot->throttle = (float)this->strike_->player_plane->GetThrottle();
    player->brain = new SCAIBrain(player);
    this->player_ai_accumulator = 0.0f;
    this->saved_command = player->current_command;
    this->saved_command_arg = player->current_command_arg;
    this->saved_command_arg2 = player->current_command_arg2;
    this->saved_command_executed = player->current_command_executed;
    this->saved_target = player->target;
    this->debug_order_command = player->current_command;
    this->debug_order_arg = player->current_command_arg;
    this->debug_order_arg2 = player->current_command_arg2;
    this->debug_order_executed = player->current_command_executed;
    this->debug_order_target = player->target;
    // les PROG de mission sont ignores : le cerveau demarre en errance (0xBE) et ne suit que les ordres de test
    this->giveDebugOrder(OP_PACIFY_TARGET, 0, 0xFF);
    this->maneuver_test = false;
    this->bench_active = false;
    this->strike_->autopilot = true;
}
void R4DebugFlight::disablePlayerAI() {
    SCMissionActors *player = this->strike_->current_mission->player;
    if (player->brain == nullptr) {
        return;
    }
    player->pilot->disengageAutopilot();
    player->pilot->CmdKinematic(false, this->strike_->player_plane->worldVelocity(), this->strike_->player_plane->forward, player->pilot->NosePitch());
    PlaneControlEvent release;
    release.plane = this->strike_->player_plane;
    release.normalized_stick = false;
    release.control_stick_x = 0;
    release.control_stick_y = 0;
    release.throttle = (float)this->strike_->player_plane->GetThrottle();
    release.flaps = this->strike_->player_plane->GetFlaps();
    release.spoilers = this->strike_->player_plane->GetSpoilers();
    release.wheel = this->strike_->player_plane->GetWheel();
    MessageBus::getInstance().publish(std::make_unique<PlaneControlEvent>(release));
    MessageBus::getInstance().processEvents();
    delete player->brain;
    player->brain = nullptr;
    delete player->pilot;
    player->pilot = nullptr;
    player->profile = this->player_profile_saved;
    this->player_profile_saved = nullptr;
    this->bench_active = false;
    player->current_command = this->saved_command;
    player->current_command_arg = this->saved_command_arg;
    player->current_command_arg2 = this->saved_command_arg2;
    player->current_command_executed = this->saved_command_executed;
    player->target = this->saved_target;
    this->strike_->player_plane->alignVelocityToNose();
    this->strike_->autopilot = false;
}
// le script du joueur repasse par setObjective a chaque frame : l'ordre de test est repose avant chaque tick du cerveau
void R4DebugFlight::restoreDebugOrder() {
    SCMissionActors *player = this->strike_->current_mission->player;
    player->current_command = this->debug_order_command;
    player->current_command_arg = this->debug_order_arg;
    player->current_command_arg2 = this->debug_order_arg2;
    player->current_command_executed = this->debug_order_executed;
    if (this->debug_order_command == OP_SET_OBJ_DESTROY_TARGET || this->debug_order_command == OP_SET_OBJ_DEFEND_TARGET) {
        player->target = this->debug_order_target;
    }
}
void R4DebugFlight::giveDebugOrder(prog_op command, uint8_t arg, uint8_t arg2) {
    SCMissionActors *player = this->strike_->current_mission->player;
    this->restoreDebugOrder();
    player->SCMissionActors::setObjective(command, arg);
    player->current_command_arg2 = arg2;
    this->debug_order_command = player->current_command;
    this->debug_order_arg = player->current_command_arg;
    this->debug_order_arg2 = player->current_command_arg2;
    this->debug_order_executed = player->current_command_executed;
    this->debug_order_target = player->target;
}

// AI_ManeuverTournament : scores de chaque candidat, etat de manoeuvre et contexte de combat preserves
void R4DebugFlight::evaluateTournament() {
    SCAIBrain *brain = this->strike_->current_mission->player->brain;
    static const int fixed_ids[8] = {
        20,
        14,
        15,
        16,
        21,
        7,
        19,
        4,
    };
    std::vector<int> ids;
    std::vector<int> weights;
    for (int i = 0; i < 8; i++) {
        ids.push_back(fixed_ids[i]);
        weights.push_back(0);
    }
    for (auto &entry : this->strike_->current_mission->player->profile->ai.mvrs) {
        bool fixed = false;
        for (int i = 0; i < 8; i++) {
            if (ids[i] == entry.node_id) {
                weights[i] = entry.value;
                fixed = true;
            }
        }
        if (!fixed && ids.size() < 25) {
            ids.push_back(entry.node_id);
            weights.push_back(entry.value);
        }
    }
    CombatContext saved_ctx = brain->ctx;
    this->tournament_scores.clear();
    for (size_t i = 0; i < ids.size(); i++) {
        int score = brain->checkManeuver(ids[i], brain->air_target);
        this->tournament_scores.push_back(std::make_tuple(ids[i], score, weights[i]));
    }
    brain->ctx = saved_ctx;
}

SCMissionActors *R4DebugFlight::testManeuverTarget() {
    for (auto actor : this->strike_->current_mission->actors) {
        if (actor->actor_id == this->test_maneuver_target && !actor->is_destroyed) {
            return actor;
        }
    }
    return nullptr;
}
// tick du mode test : minuterie et reflexes comme AI_TopLevelThink, puis uniquement la manoeuvre testee (ni GOAL ni ordre)
void R4DebugFlight::maneuverTestTick() {
    SCMissionActors *player = this->strike_->current_mission->player;
    SCAIBrain *brain = player->brain;
    SCMissionActors *test_target = this->testManeuverTarget();
    player->pilot->ClearGuidance();
    brain->selector_ran = false;
    brain->updateTimers();
    brain->air_target = test_target;
    bool reacted = false;
    if (this->maneuver_test_reflexes && !this->strike_->player_plane->on_ground) {
        reacted = !brain->behaviorRunning() && brain->runReflexes();
        if (!reacted && brain->reaction_level <= REACT_COLLISION) {
            reacted = brain->scanCollisionThreats();
        }
    }
    if (!reacted) {
        if (brain->behaviorRunning()) {
            brain->tickBehavior();
        } else if (this->maneuver_test_policy == 0) {
            int id = kTestManeuverIds[this->test_maneuver_index];
            if (test_target != nullptr) {
                brain->checkManeuver(id, test_target);
            }
            brain->applyManeuver(id, test_target, REACT_NONE);
            this->maneuver_test_runs++;
            brain->tickManeuver();
        } else if (this->maneuver_test_policy == 1 && test_target != nullptr) {
            if (brain->runTournament()) {
                this->maneuver_test_runs++;
            }
        } else {
            brain->wander();
        }
    }
    brain->just_hit = false;
    brain->escort_leader_free = false;
}
// banc de manoeuvre : le tick de la manoeuvre seul, sans score, tournoi, reflexes ni GOAL
void R4DebugFlight::benchStart() {
    this->maneuver_test = false;
    this->strike_->current_mission->player->pilot->throttle = (float)this->strike_->player_plane->GetThrottle();
    this->strike_->current_mission->player->brain->abandonBehavior();
    this->benchSituation();
    this->benchApply();
    SCAIBrain *brain = this->strike_->current_mission->player->brain;
    this->bench_active = true;
    this->bench_runs = 1;
    this->bench_time = 0.0f;
    this->bench_run_start = 0.0f;
    this->bench_last_phase = maneuverPhase(brain->current);
    this->bench_last_bits = maneuverBits(brain->current);
    this->bench_next_sample = 0.5f;
    this->bench_trace.clear();
    std::string start_label = "depart, situation " + std::to_string(this->bench_situation) + ", ordre " + prog_op_names[this->debug_order_command] + " " +
                              std::to_string(this->debug_order_arg);
    this->benchRecord(start_label.c_str());
}
void R4DebugFlight::benchSituation() {
    SCMissionActors *player = this->strike_->current_mission->player;
    printf("BANC situation %d : player_plane %p, acteur %p, pilote %p\n", this->bench_situation, (void *)this->strike_->player_plane, (void *)player->plane,
           (void *)player->pilot->plane);
    if (this->bench_situation == 0) {
        return;
    }
    SCPlane *plane = this->strike_->player_plane;
    player->pilot->disengageAutopilot();
    plane->kinematic_mode = false;
    JDYN *jdyn = plane->object->entity->jdyn;
    float pitch = 0.0f;
    float speed = (float)jdyn->ai_speed_min;
    if (this->bench_situation == 1) {
        pitch = -10.0f;
        speed = (float)jdyn->ai_speed_cruise;
        plane->y = plane->groundlevel + 150.0f;
    } else if (this->bench_situation == 2) {
        pitch = 45.0f;
    }
    Vector3D level(plane->forward.x, 0.0f, plane->forward.z);
    level.Normalize();
    float cos_pitch = cosf(degreeToRad(pitch));
    Vector3D nose(level.x * cos_pitch, sinf(degreeToRad(pitch)), level.z * cos_pitch);
    plane->pitch = pitch * 10.0f;
    plane->roll = 0.0f;
    plane->forward = nose;
    plane->velocity = nose * speed;
    plane->pitch_speed = 0.0f;
    plane->yaw_speed = 0.0f;
    plane->roll_speed = 0.0f;
}
void R4DebugFlight::benchApply() {
    SCAIBrain *brain = this->strike_->current_mission->player->brain;
    int id = kTestManeuverIds[this->test_maneuver_index];
    SCMissionActors *bench_target = this->testManeuverTarget();
    if (this->bench_use_score && bench_target != nullptr) {
        // effets du score seulement (bits, point memorise, phase de depart), resultat ignore
        brain->checkManeuver(id, bench_target);
    } else {
        benchDefaultHint(brain->maneuverFor(id));
    }
    brain->applyManeuver(id, bench_target, REACT_NONE);
    if (this->bench_start_phase > 0 && brain->current != nullptr) {
        brain->current->phase = this->bench_start_phase;
    }
}
void R4DebugFlight::benchTick() {
    SCMissionActors *player = this->strike_->current_mission->player;
    SCAIBrain *brain = player->brain;
    this->bench_time += SCAIBrain::TICK_DURATION;
    player->pilot->ClearGuidance();
    brain->selector_ran = false;
    SCManeuver *running = brain->current;
    int last_phase = maneuverPhase(running);
    brain->tickManeuver();
    if (brain->maneuverId() == 0) {
        std::string reason = "fin : ";
        if (running != nullptr && running->end_reason[0] != '\0') {
            reason += running->end_reason;
        } else {
            reason += maneuverTimer(running) <= 0.0f ? "minuteur" : "phase " + std::to_string(last_phase);
        }
        reason += ", ordre " + prog_op_names[player->current_command];
        this->benchRecord(reason.c_str());
        if (!this->bench_repeat) {
            this->bench_active = false;
            return;
        }
        if (this->bench_time - this->bench_run_start < 1.5f * SCAIBrain::TICK_DURATION) {
            this->benchRecord("relance arretee : fin immediate");
            this->bench_active = false;
            return;
        }
        // comme le tournoi qui reprend le meme gagnant : nouvelle application, sans les autres candidats
        this->benchApply();
        this->bench_runs++;
        this->bench_run_start = this->bench_time;
        this->bench_last_phase = maneuverPhase(brain->current);
        this->bench_last_bits = maneuverBits(brain->current);
        std::string relaunch = "relance " + std::to_string(this->bench_runs);
        this->benchRecord(relaunch.c_str());
        return;
    }
    if (maneuverPhase(brain->current) != this->bench_last_phase) {
        this->bench_last_phase = maneuverPhase(brain->current);
        this->bench_last_bits = maneuverBits(brain->current);
        this->benchRecord("phase");
    } else if (maneuverBits(brain->current) != this->bench_last_bits) {
        this->bench_last_bits = maneuverBits(brain->current);
        this->benchRecord("bits");
    } else if (this->bench_time >= this->bench_next_sample) {
        this->benchRecord("");
    } else {
        return;
    }
    while (this->bench_next_sample <= this->bench_time) {
        this->bench_next_sample += 0.5f;
    }
}
void R4DebugFlight::benchRecord(const char *label) {
    SCMissionActors *player = this->strike_->current_mission->player;
    SCAIBrain *brain = player->brain;
    char line[320];
    snprintf(line, sizeof(line),
             "t=%6.2f s  %-60s ID %d phase %d bits %02X  assiette %5.0f  incl %5.0f  vit %5.0f  gaz %3d  minuteur %5.1f  alt %6.0f  d %6.0f  nez %4.0f",
             this->bench_time, label, kTestManeuverIds[this->test_maneuver_index], maneuverPhase(brain->current), maneuverBits(brain->current),
             player->pilot->NosePitch(), player->pilot->BankAngle(), this->strike_->player_plane->indicatedAirspeed(), this->strike_->player_plane->GetThrottle(),
             maneuverTimer(brain->current), this->strike_->player_plane->y, brain->ctx.dist, brain->ctx.nose_angle);
    std::string full = line;
    SCPilot *pilot = player->pilot;
    char guidance[160];
    snprintf(guidance, sizeof(guidance), "  | h %6.2f v %6.2f r %7.1f t %6.2f s %5.2f  manche roulis %6.2f tangage %6.2f", pilot->guidance_log_h,
             pilot->guidance_log_v, pilot->guidance_log_r, pilot->guidance_log_t, pilot->guidance_log_s, pilot->roll_stick, pilot->pitch_stick);
    full += guidance;
    SCJetpPlane *jetp = dynamic_cast<SCJetpPlane *>(this->strike_->player_plane);
    if (jetp != nullptr) {
        Vector3D velocity = jetp->worldVelocity();
        char flight[160];
        snprintf(flight, sizeof(flight), "  | pente %6.2f alpha %6.2f consigne %6.2f vtang %7.2f", velocity.Elevation(), jetp->alpha_deg, jetp->alpha_command_deg,
                 jetp->pitch_speed);
        full += flight;
    }
    this->bench_trace.push_back(full);
    printf("BANC %s\n", full.c_str());
}

// DebugStrike::runFrame, around the flight of R4Strike
void R4DebugFlight::beforeFrame() {
    SCMissionActors *player = this->strike_->current_mission->player;
    if (player->brain != nullptr && !this->strike_->pause_simu && this->strike_->camera_mode != View::AUTO_PILOT) {
        player->pilot->plane = this->strike_->player_plane;
        this->player_ai_accumulator += GameTimer::getInstance().getDeltaTime();
        if (this->player_ai_accumulator > 1.0f) {
            this->player_ai_accumulator = 1.0f;
        }
        while (this->player_ai_accumulator >= SCAIBrain::TICK_DURATION) {
            this->player_ai_accumulator -= SCAIBrain::TICK_DURATION;
            if (this->bench_active) {
                this->benchTick();
            } else if (this->maneuver_test) {
                this->maneuverTestTick();
            } else {
                this->restoreDebugOrder();
                player->brain->tick();
                this->debug_order_executed = player->current_command_executed;
            }
        }
        player->pilot->FlyTo();
    }
}

void R4DebugFlight::afterFrame() {
    this->decisionTracePoll();
}

void R4DebugFlight::copyLines(const std::vector<std::string> &lines) {
    std::string all;
    for (auto &line : lines) {
        all += line + "\n";
    }
    SDL_SetClipboardText(all.c_str());
    printf("R4DEBUG: %zu lignes copiees\n", lines.size());
}

void R4DebugFlight::debugMenus(r4::ui::Context &gui) {
    if (gui.beginMenu("SCStrike")) {
        gui.menuCheck("Mission", this->show_mission_);
        gui.menuCheck("Mission part and Area", this->show_mission_parts_and_areas_);
        gui.menuCheck("Music", this->show_music_player_);
        gui.endMenu();
    }
    if (gui.beginMenu("Debug")) {
        gui.menuCheck("Simulation", this->show_simulation_);
        gui.menuCheck("Simulation config", this->show_simulation_config_);
        gui.menuCheck("Camera", this->show_camera_);
        gui.menuCheck("GunSight HUD angular offset", this->show_gunsight_hud_offset_);
        gui.menuCheck("Cockpit", this->show_cockpit_);
        gui.menuCheck("Show BBox", this->strike_->show_bbox);
        gui.menuCheck("Ai pilot", this->show_ai_);
        gui.menuCheck("IA sur l'avion du joueur", this->show_player_ai_);
        gui.menuCheck("Trace de decision IA", this->show_decision_trace_);
        gui.menuCheck("Load plane", this->show_load_plane_);
        gui.menuCheck("Radar", this->show_radar_);
        gui.menuCheck("Show Textures", this->show_textures_);
        gui.menuCheck("Visual config", this->show_visual_config_);
        gui.endMenu();
    }
}

std::string R4DebugFlight::debugStatus() {
    Vector3D plane_player_pos = {
        this->strike_->player_plane->x,
        this->strike_->player_plane->y,
        this->strike_->player_plane->z
    };
    uint8_t area_id = this->strike_->current_mission->getAreaID(plane_player_pos);
    return fmt("Speed %d   Altitude %.0f   Heading %.0f   TPS: %03d   Area %s   filename: %s   Area ID: %d", this->strike_->player_plane->airspeed, this->strike_->new_position.y, 360 - (this->strike_->player_plane->azimuthf / 10.0f), this->strike_->player_plane->tps, this->strike_->current_mission->mission->mission_data.name.c_str(), this->strike_->miss_file_name.c_str(), area_id);
}

bool R4DebugFlight::beginWindow(r4::ui::Context &gui, const char *id, const char *title, bool &open, float width, float height) {
    if (!open) {
        return false;
    }
    const float w = std::min(width, this->window_area_.w);
    const float h = std::min(height, this->window_area_.h);
    if (this->window_y_ + h > this->window_area_.y + this->window_area_.h && this->window_y_ > this->window_area_.y) {
        this->window_x_ += this->window_column_ + kWindowGap;
        this->window_y_ = this->window_area_.y;
        this->window_column_ = 0.0f;
    }
    gui.beginPanel(id, rect(this->window_x_, this->window_y_, w, h), title, &open);
    this->window_y_ += h + kWindowGap;
    this->window_column_ = std::max(this->window_column_, w);
    return true;
}

void R4DebugFlight::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->window_area_ = windows;
    this->window_x_ = windows.x;
    this->window_y_ = windows.y;
    this->window_column_ = 0.0f;
    this->sidePanel(gui, side);
    if (beginWindow(gui, "visual", "Visual Config", this->show_visual_config_, 360, 230)) {
        this->uiVisualConfig(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "textures", "Textures", this->show_textures_, 360, 400)) {
        this->uiTextures(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "player_ai", "IA sur l'avion du joueur", this->show_player_ai_, 560, 700)) {
        this->uiPlayerAI(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "decision", "Trace de decision IA", this->show_decision_trace_, 700, 400)) {
        this->uiDecisionTrace(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "load_plane", "Load plane", this->show_load_plane_, 420, 380)) {
        this->uiLoadPlane(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "radar_window", "Actors Position", this->show_radar_, 520, 540)) {
        this->uiRadar(gui, std::max(100.0f, gui.remainingHeight()));
        gui.endPanel();
    }
    if (beginWindow(gui, "ai", "AI", this->show_ai_, this->window_area_.w, 640)) {
        this->uiAIOverview(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "music", "Music Player", this->show_music_player_, 360, 110)) {
        this->uiMusic(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "sim_config", "Simulation Config", this->show_simulation_config_, 420, 330)) {
        this->uiSimConfig(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "simulation", "Simulation", this->show_simulation_, 560, 520)) {
        this->uiSimInfo(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "camera", "Camera", this->show_camera_, 420, 330)) {
        this->uiCamera(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "gunsight", "GunSight HUD angular offset", this->show_gunsight_hud_offset_, 420, 130)) {
        this->uiGunsight(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "cockpit", "Cockpit", this->show_cockpit_, 560, 330)) {
        this->uiCockpit(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "mission", "Mission", this->show_mission_, 420, 130)) {
        this->uiMissionLoading(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "parts", "Mission Parts and Areas", this->show_mission_parts_and_areas_, 520, 640)) {
        this->uiMissionPartsAndAreas(gui);
        gui.endPanel();
    }
}

// DebugStrike::renderUI: the tabs Mission Info, Simulation and Missions Scripts
void R4DebugFlight::sidePanel(r4::ui::Context &gui, r4::ui::Rect side) {
    gui.beginPanel("debug_side", side, "SCStrike");
    std::vector<std::string> tabs;
    tabs.push_back("Mission Info");
    tabs.push_back("Simulation");
    tabs.push_back("Missions Scripts");
    gui.tabs("debug_tabs", this->side_tab_, tabs);
    gui.beginBox("debug_tab");
    if (this->side_tab_ == 0) {
        gui.beginBox("radar_box", 400);
        this->uiRadar(gui, 390);
        gui.endBox();
        gui.beginBox("target_box", 200);
        this->uiTargetSummary(gui);
        gui.endBox();
        this->uiEntityDetails(gui);
    } else if (this->side_tab_ == 1) {
        gui.beginBox("sim_info_box", 370);
        this->uiSimInfo(gui);
        gui.endBox();
        gui.beginBox("sim_config_box", 250);
        this->uiSimConfig(gui);
        gui.endBox();
        this->uiLoadPlane(gui);
    } else {
        gui.beginBox("registers_box", 400);
        this->uiWorkingRegisters(gui);
        gui.endBox();
        this->uiMissionScripts(gui);
    }
    gui.endBox();
    gui.endPanel();
}

void R4DebugFlight::uiTargetSummary(r4::ui::Context &gui) {
    if (this->strike_->target == nullptr || this->strike_->target->object == nullptr) {
        gui.label("No target", kDisabled);
        return;
    }
    text(gui, fmt("Target: %s", this->strike_->target->object->member_name.c_str()));
    if (this->strike_->target->plane) {
        text(gui, fmt("Air Speed: %d", this->strike_->target->plane->airspeed));
        text(gui, fmt("Altitude: %.0f", this->strike_->target->plane->y));
        text(gui, fmt("Heading: %.0f", 360 - (this->strike_->target->plane->azimuthf / 10.0f)));
        text(gui, fmt("Position: (%.2f, %.2f, %.2f)", this->strike_->target->plane->x, this->strike_->target->plane->y, this->strike_->target->plane->z));
    } else {
        text(gui, fmt("Position: (%.2f, %.2f, %.2f)", this->strike_->target->object->position.x, this->strike_->target->object->position.y, this->strike_->target->object->position.z));
    }
    if (this->strike_->target->pilot != nullptr) {
        text(gui, fmt("{TH %.0f TA %d}", this->strike_->target->pilot->target_azimut, this->strike_->target->pilot->target_climb));
        text(gui, fmt("Turning %d, L/R/N %d, TRoll %.3f", this->strike_->target->pilot->turning, this->strike_->target->pilot->turnState, this->strike_->target->pilot->targetRoll));
        text(gui, fmt("AI OBJ %d", this->strike_->target->current_objective));
        text(gui, fmt("AI Target %d", this->strike_->target->current_target));
    }
    if (gui.button("Destroy")) {
        this->strike_->target->object->alive = false;
        printf("R4DEBUG: cible %s detruite\n", this->strike_->target->actor_name.c_str());
    }
}

void R4DebugFlight::uiEntityDetails(r4::ui::Context &gui) {
    switch (this->debug_entity_mode) {
    case DebugEntityMode::None:
        text(gui, "No entity selected");
        break;
    case DebugEntityMode::Actor:
        if (this->strike_->target != nullptr) {
            this->uiActorDetails(gui, this->strike_->target);
        } else {
            text(gui, "No target selected");
        }
        break;
    case DebugEntityMode::Spot:
        if (this->debug_spot != nullptr) {
            text(gui, fmt("Spot ID: %d", this->debug_spot->id));
            text(gui, fmt("Position: (%.0f, %.0f, %.0f)", this->debug_spot->position.x, this->debug_spot->position.y, this->debug_spot->position.z));
            text(gui, fmt("Origin: (%.0f, %.0f, %.0f)", this->debug_spot->origin.x, this->debug_spot->origin.y, this->debug_spot->origin.z));
            text(gui, fmt("Area ID: %d", this->debug_spot->area_id));
        } else {
            text(gui, "No spot selected");
        }
        break;
    case DebugEntityMode::Area:
        if (this->debug_area != nullptr) {
            text(gui, fmt("Area ID: %d", this->debug_area->id));
            text(gui, fmt("Area Name: %s", this->debug_area->AreaName));
            this->uiAreaShape(gui, this->debug_area);
        } else {
            text(gui, "No area selected");
        }
        break;
    case DebugEntityMode::Scene:
        if (this->debug_scene != nullptr) {
            MISN_SCEN *scene = this->debug_scene;
            text(gui, fmt("Scene ID: %d", scene->area_id));
            text(gui, fmt("Is Enabled: %d", scene->is_enabled));
            text(gui, fmt("Autopilot arrival point: %d", scene->has_arrival_point));
            if (scene->cast.size() > 0) {
                if (gui.treeNode("Cast Actors")) {
                    for (auto cast_actor : scene->cast) {
                        std::string node = fmt("Cast Actor [SCENE ID:%d]##cast%d", cast_actor, cast_actor);
                        if (gui.treeNode(node.c_str())) {
                            int i = 0;
                            for (auto part : this->strike_->current_mission->mission->mission_data.parts) {
                                if (i == cast_actor) {
                                    for (auto actor : this->strike_->current_mission->actors) {
                                        if (actor->actor_id == part->id) {
                                            this->uiActorDetails(gui, actor);
                                            break;
                                        }
                                    }
                                    break;
                                }
                                i++;
                            }
                            gui.treePop();
                        }
                    }
                    gui.treePop();
                }
            }
            bool has_progs = false;
            for (auto prog : scene->progs_id) {
                if (prog != -1) {
                    has_progs = true;
                    break;
                }
            }
            if (has_progs) {
                auto &progs = this->strike_->current_mission->mission->mission_data.prog;
                if (scene->on_is_activated > 0) {
                    if (gui.treeNode("On is activated Prog")) {
                        text(gui, fmt("On is activated: %d", scene->on_is_activated));
                        this->uiProgTable(gui, "scene_activated", *(progs[scene->on_is_activated]), this->strike_->current_mission->player, scene->on_is_activated);
                        gui.treePop();
                    }
                }
                if (scene->on_mission_update > 0) {
                    if (gui.treeNode("On updated Prog")) {
                        text(gui, fmt("On updated: %d", scene->on_mission_update));
                        this->uiProgTable(gui, "scene_updated", *(progs[scene->on_mission_update]), this->strike_->current_mission->player, scene->on_mission_update);
                        gui.treePop();
                    }
                }
                if (scene->on_leaving > 0) {
                    if (gui.treeNode("On leaving Prog")) {
                        text(gui, fmt("On leaving: %d", scene->on_leaving));
                        this->uiProgTable(gui, "scene_leaving", *(progs[scene->on_leaving]), this->strike_->current_mission->player, scene->on_leaving);
                        gui.treePop();
                    }
                }
            }
            if (scene->has_arrival_point) {
                text(gui, fmt("Arrival heading: %d", scene->arrival_heading));
                text(gui, fmt("Arrival position: %.0f %.0f %.0f", scene->arrival_position.x, scene->arrival_position.y, scene->arrival_position.z));
            }
        } else {
            text(gui, "No scene selected");
        }
        break;
    default:
        text(gui, "No entity selected");
        break;
    }
}

// DebugStrike::radar: the map of the mission seen from above, moved by the mouse and zoomed by the wheel
void R4DebugFlight::uiRadar(r4::ui::Context &gui, float height) {
    r4::ui::Rect area = gui.next(height);
    gui.beginCanvas("radar", area);
    const float notches = gui.wheel(area);
    if (notches != 0.0f) {
        const float prev_zoom = this->radar_zoom_;
        this->radar_zoom_ += notches * this->radar_zoom_ * 0.1f;
        if (this->radar_zoom_ < 0.1f) {
            this->radar_zoom_ = 0.1f;
        }
        const float k = this->radar_zoom_ / prev_zoom;
        this->radar_pan_x_ = this->radar_pan_x_ * k + (gui.mouseX() - area.x) * (1 - k);
        this->radar_pan_y_ = this->radar_pan_y_ * k + (gui.mouseY() - area.y) * (1 - k);
    }
    const float canvas_x = area.x + this->radar_pan_x_;
    const float canvas_y = area.y + this->radar_pan_y_;
    const float canvas_w = area.w * this->radar_zoom_;
    const float canvas_h = area.h * this->radar_zoom_;
    const float scale_x = canvas_w / (BLOCK_WIDTH * 18.0f);
    const float scale_z = canvas_h / (BLOCK_WIDTH * 18.0f);
    const r4::ui::Color white = rgba(255, 255, 255, 255);
    gui.fill(rect(canvas_x, canvas_y, canvas_w, canvas_h), rgba(6, 57, 112, 255));
    const float center_x = canvas_x + canvas_w * 0.5f;
    const float center_y = canvas_y + canvas_h * 0.5f;
    for (int i = -9; i <= 9; ++i) {
        const float x = center_x + i * BLOCK_WIDTH * scale_x;
        gui.line(x, canvas_y, x, canvas_y + canvas_h, rgba(200, 200, 200, 255));
        const float y = center_y + i * BLOCK_WIDTH * scale_z;
        gui.line(canvas_x, y, canvas_x + canvas_w, y, rgba(200, 200, 200, 255));
    }
    for (auto runway : this->strike_->current_mission->area->objectOverlay) {
        if (runway.vertices && runway.nbTriangles > 0) {
            float label_x = 0.0f;
            float label_y = 0.0f;
            for (int i = 0; i < runway.nbTriangles; i++) {
                AreaOverlayTriangles triangle = runway.trianles[i];
                std::vector<Vector3D> vertices;
                for (auto vid : triangle.verticesIdx) {
                    Vector3D v = {
                        (float)runway.vertices[vid].x,
                        (float)runway.vertices[vid].y,
                        (float)runway.vertices[vid].z
                    };
                    vertices.push_back(v);
                }
                const float x1 = center_x + vertices[0].x * scale_x;
                const float y1 = center_y + vertices[0].z * scale_z;
                const float x2 = center_x + vertices[1].x * scale_x;
                const float y2 = center_y + vertices[1].z * scale_z;
                const float x3 = center_x + vertices[2].x * scale_x;
                const float y3 = center_y + vertices[2].z * scale_z;
                label_x = x3;
                label_y = y3;
                gui.triangle(x1, y1, x2, y2, x3, y3, rgba(0, 255, 0, 100));
            }
            gui.text(label_x, label_y, "RUNWAY", white);
        }
    }
    MISN_SCEN *current_scene = nullptr;
    if (this->strike_->current_mission->current_scene != nullptr) {
        current_scene = this->strike_->current_mission->current_scene->scene;
    }
    int area_index = 0;
    for (auto mission_area : this->strike_->current_mission->mission->mission_data.areas) {
        if (!mission_area) {
            continue;
        }
        // vue de dessus : x vers la droite, z vers le bas (le nord, -Z, est en haut)
        const float ax = center_x + mission_area->position.x * scale_x;
        const float ay = center_y + mission_area->position.z * scale_z;
        r4::ui::Color area_color = rgba(0, 255, 0, 255);
        if (current_scene != nullptr && current_scene->area_id == area_index) {
            area_color = rgba(255, 255, 0, 255);
        }
        r4::ui::Rect box;
        if (mission_area->AreaType == 'B') {
            box = corners(center_x + (mission_area->position.x - mission_area->west) * scale_x, center_y + (mission_area->position.z - mission_area->north) * scale_z, center_x + (mission_area->position.x + mission_area->east) * scale_x, center_y + (mission_area->position.z + mission_area->south) * scale_z);
            gui.rect(box, area_color);
        } else {
            box = corners(ax - mission_area->radius * scale_x, ay - mission_area->radius * scale_z, ax + mission_area->radius * scale_x, ay + mission_area->radius * scale_z);
            gui.circle(ax, ay, mission_area->radius * scale_x, area_color);
        }
        gui.fillCircle(ax, ay, 2.0f, area_color);
        area_index++;
        gui.text(box.x + box.w + 2, box.y, mission_area->AreaName, white);
        if (gui.clickable(mission_area, box)) {
            this->debug_area = mission_area;
            this->debug_entity_mode = DebugEntityMode::Area;
            printf("R4DEBUG: zone %s choisie sur la carte\n", mission_area->AreaName);
        }
    }
    for (auto spot : this->strike_->current_mission->mission->mission_data.spots) {
        if (!spot) {
            continue;
        }
        const float sx = center_x + spot->position.x * scale_x;
        const float sy = center_y + spot->position.z * scale_z;
        r4::ui::Rect box = rect(sx - 2.5f, sy - 2.5f, 5.0f, 5.0f);
        gui.rect(box, rgba(0, 255, 255, 255));
        gui.text(box.x + box.w + 2, box.y, fmt("SPOT: %d", spot->id).c_str(), white);
        if (gui.clickable(spot, box)) {
            this->debug_spot = spot;
            this->debug_entity_mode = DebugEntityMode::Spot;
            printf("R4DEBUG: point %d choisi sur la carte\n", spot->id);
        }
    }
    SCMissionActors *hovered = nullptr;
    for (auto actor : this->strike_->current_mission->actors) {
        if (actor && actor->plane) {
            const float px = center_x + actor->plane->x * scale_x;
            const float py = center_y + actor->plane->z * scale_z;
            const float square_size = 10.0f;
            r4::ui::Rect box = rect(px - square_size * 0.5f, py - square_size * 0.5f, square_size, square_size);
            r4::ui::Color actor_color = rgba(128, 128, 128, 255);
            if (actor->is_active) {
                actor_color = rgba(0, 255, 0, 255);
            } else if (actor->is_destroyed) {
                actor_color = rgba(128, 0, 128, 255);
            } else if (actor->plane == this->strike_->player_plane) {
                actor_color = rgba(255, 0, 0, 255);
            }
            gui.rect(box, actor_color);
            for (auto wp : actor->plane->weaps_object) {
                if (wp) {
                    gui.rect(rect(center_x + wp->x * scale_x - 2.5f, center_y + wp->z * scale_z - 2.5f, 5.0f, 5.0f), rgba(255, 255, 0, 255));
                }
            }
            if (actor->pilot != nullptr) {
                const float wx = center_x + actor->pilot->target_waypoint.x * scale_x;
                const float wy = center_y + actor->pilot->target_waypoint.z * scale_z;
                gui.rect(rect(wx - 2.5f, wy - 2.5f, 5.0f, 5.0f), rgba(255, 0, 255, 255));
                gui.line(px, py, wx, wy, rgba(255, 0, 255, 255));
                if (actor->target != nullptr) {
                    const float tx = center_x + actor->target->object->position.x * scale_x;
                    const float ty = center_y + actor->target->object->position.z * scale_z;
                    gui.line(px, py, tx, ty, rgba(255, 0, 0, 255));
                }
            }
            if (actor->is_active || actor->plane == this->strike_->player_plane) {
                const float dx = actor->plane->x - actor->plane->last_px;
                const float dz = actor->plane->z - actor->plane->last_pz;
                gui.line(px, py, px + dx * 5.0f, py + dz * 5.0f, actor_color);
            }
            gui.text(box.x + box.w + 2, box.y, actor->actor_name.c_str(), white);
            if (gui.hovered(box)) {
                hovered = actor;
            }
            if (gui.clickable(actor, box)) {
                this->strike_->target = actor;
                this->strike_->current_mission->player->target = actor;
                this->debug_entity_mode = DebugEntityMode::Actor;
                printf("R4DEBUG: acteur %s choisi sur la carte\n", actor->actor_name.c_str());
            }
        } else if (actor) {
            if (actor->object == nullptr || actor->object->entity == nullptr) {
                continue;
            }
            const float ox = center_x + actor->object->position.x * scale_x;
            const float oy = center_y + actor->object->position.z * scale_z;
            const float square_size = 10.0f;
            r4::ui::Rect box = rect(ox - square_size * 0.5f, oy - square_size * 0.5f, square_size, square_size);
            r4::ui::Color color = rgba(255, 255, 0, 255);
            switch (actor->object->entity->entity_type) {
            case EntityType::swpn:
                color = actor->is_active ? rgba(0, 255, 0, 255) : rgba(0, 128, 0, 255);
                break;
            case EntityType::ornt:
            case EntityType::lson:
                color = rgba(255, 255, 0, 255);
                break;
            case EntityType::ground:
            case EntityType::ship:
            case EntityType::carr:
                color = actor->is_active ? rgba(240, 255, 255, 255) : rgba(120, 128, 128, 255);
                break;
            case EntityType::destroyed_object:
                color = rgba(128, 0, 128, 255);
                break;
            default:
                color = rgba(255, 255, 0, 255);
                break;
            }
            if (actor->is_destroyed) {
                color = rgba(128, 128, 128, 255);
            }
            gui.circle(ox, oy, square_size, color);
            gui.rect(box, color);
            if (gui.hovered(box)) {
                hovered = actor;
            }
            if (gui.clickable(actor, box)) {
                this->strike_->target = actor;
                this->debug_entity_mode = DebugEntityMode::Actor;
                printf("R4DEBUG: objet %s choisi sur la carte\n", actor->object->member_name.c_str());
            }
            gui.text(box.x + box.w + 2, box.y, actor->object->member_name.c_str(), white);
            for (auto wp : actor->weapons_shooted) {
                if (wp) {
                    gui.rect(rect(center_x + wp->x * scale_x - 2.5f, center_y + wp->z * scale_z - 2.5f, 5.0f, 5.0f), rgba(255, 255, 0, 255));
                }
            }
        }
    }
    int cpt_scenes = 0;
    auto &areas = this->strike_->current_mission->mission->mission_data.areas;
    for (auto scene : this->strike_->current_mission->mission->mission_data.scenes) {
        if (!scene) {
            continue;
        }
        float world_x = 0.0f;
        float world_z = 0.0f;
        if (scene->area_id >= 0 && scene->area_id < (int)areas.size()) {
            world_x = areas[scene->area_id]->position.x;
            world_z = areas[scene->area_id]->position.z;
        }
        const float sx = center_x + world_x * scale_x;
        const float sy = center_y + world_z * scale_z;
        const float square_size = 30.0f;
        r4::ui::Rect box = rect(sx - square_size * 0.5f, sy - square_size * 0.5f, square_size, square_size);
        gui.rect(box, rgba(0, 255, 255, 255));
        gui.text(box.x + box.w + 2, box.y, fmt("Scene: %d%s", cpt_scenes, scene->is_enabled ? " ENABLED " : " DISABLED").c_str(), white);
        if (gui.clickable(scene, box)) {
            this->debug_scene = scene;
            this->debug_entity_mode = DebugEntityMode::Scene;
            printf("R4DEBUG: scene %d choisie sur la carte\n", cpt_scenes);
        }
        cpt_scenes++;
    }
    float dx = 0.0f;
    float dy = 0.0f;
    if (gui.drag(this, area, dx, dy)) {
        this->radar_pan_x_ += dx;
        this->radar_pan_y_ += dy;
    }
    // la bulle de l'acteur sous la souris (popup « Actor Details » de DebugStrike)
    if (hovered != nullptr) {
        std::vector<std::string> lines;
        if (hovered->plane) {
            lines.push_back(fmt("Actor: %s   ID: %d", hovered->actor_name.c_str(), hovered->actor_id));
            lines.push_back(fmt("Air Speed: %d", hovered->plane->airspeed));
            lines.push_back(fmt("Altitude: %.0f", hovered->plane->y));
            lines.push_back(fmt("Heading: %.0f", 360 - (hovered->plane->azimuthf / 10.0f)));
            lines.push_back(fmt("Position: (%.2f, %.2f, %.2f)", hovered->plane->x, hovered->plane->y, hovered->plane->z));
            lines.push_back(fmt("Current Target: %d", hovered->current_target));
        } else {
            lines.push_back(fmt("Actor: %s", hovered->object->member_name.c_str()));
            lines.push_back(fmt("Position: (%.2f, %.2f, %.2f)", hovered->object->position.x, hovered->object->position.y, hovered->object->position.z));
        }
        float width = 0.0f;
        for (auto &line : lines) {
            width = std::max(width, gui.textWidth(line.c_str()));
        }
        const float line_h = 15.0f;
        r4::ui::Rect bubble = rect(gui.mouseX() + 12, gui.mouseY() + 12, width + 10, lines.size() * line_h + 6);
        gui.fill(bubble, rgba(30, 30, 40, 230));
        gui.rect(bubble, rgba(200, 200, 200, 255));
        for (size_t i = 0; i < lines.size(); i++) {
            gui.text(bubble.x + 5, bubble.y + 3 + i * line_h, lines[i].c_str(), white);
        }
    }
    gui.endCanvas();
}

void R4DebugFlight::uiProgTable(r4::ui::Context &gui, const char *id, std::vector<PROG> &prog, SCMissionActors *actor, int prog_id) {
    std::vector<std::string> headers;
    headers.push_back("Opcode");
    headers.push_back("Valeur");
    std::vector<float> weights;
    weights.push_back(0.8f);
    weights.push_back(0.2f);
    gui.beginTable(id, headers, weights);
    int cpt = 0;
    for (auto op : prog) {
        bool executed = false;
        if (prog_id >= 0 && actor != nullptr) {
            for (auto opt_traced : actor->mission->progs_traces[prog_id]) {
                if (opt_traced == cpt) {
                    executed = true;
                    break;
                }
            }
        } else if (actor != nullptr) {
            for (auto opt_traced : actor->executed_opcodes) {
                if (opt_traced == cpt) {
                    executed = true;
                    break;
                }
            }
        }
        std::vector<std::string> cells;
        cells.push_back(fmt("[%03d] %s", op.opcode, prog_op_names[prog_op(op.opcode)].c_str()));
        cells.push_back(fmt("[%d]", op.arg));
        gui.tableRow(cells, false, executed ? r4::ui::Color::rgb(0.3f, 0.7f, 0.3f, 0.35f) : r4::ui::Color::rgb(0.7f, 0.3f, 0.3f, 0.35f));
        cpt++;
    }
    gui.endTable();
}

// RSMission::parseMISN_AREA (formes) et AREA::contains (le joueur)
void R4DebugFlight::uiAreaShape(r4::ui::Context &gui, AREA *mission_area) {
    text(gui, fmt("Position: (%.0f, %.0f, %.0f)", mission_area->position.x, mission_area->position.y, mission_area->position.z));
    if (mission_area->AreaType == 'S') {
        text(gui, fmt("Sphere, radius %.0f", mission_area->radius));
    } else if (mission_area->AreaType == 'C') {
        text(gui, fmt("Cylinder, radius %.0f, height %.0f", mission_area->radius, mission_area->height));
    } else if (mission_area->AreaType == 'B') {
        text(gui, fmt("Box, east %.0f, west %.0f, north %.0f, south %.0f, height %.0f", mission_area->east, mission_area->west, mission_area->north, mission_area->south, mission_area->height));
        text(gui, fmt("x %.0f .. %.0f, z %.0f .. %.0f", mission_area->position.x - mission_area->west, mission_area->position.x + mission_area->east, mission_area->position.z - mission_area->north, mission_area->position.z + mission_area->south));
    }
    if (mission_area->AreaType == 'S') {
        text(gui, fmt("Altitude %.0f .. %.0f", mission_area->position.y - mission_area->radius, mission_area->position.y + mission_area->radius));
    } else {
        text(gui, fmt("Altitude %.0f .. %.0f", mission_area->position.y, mission_area->position.y + mission_area->height));
    }
    if (this->strike_->player_plane != nullptr) {
        Vector3D player_position = {
            this->strike_->player_plane->x,
            this->strike_->player_plane->y,
            this->strike_->player_plane->z
        };
        text(gui, fmt("Player inside: %s (player altitude %.0f)", mission_area->contains(player_position) ? "yes" : "no", player_position.y));
    }
}

void R4DebugFlight::uiProfile(r4::ui::Context &gui, RSProf *profile, bool with_score, SCMissionActors *actor) {
    text(gui, fmt("Name %s", profile->radi.info.name.c_str()));
    text(gui, fmt("CallSign %s", profile->radi.info.callsign.c_str()));
    text(gui, fmt("Is AI %d", profile->ai.isAI));
    if (gui.treeNode("MSGS")) {
        for (auto msg : profile->radi.msgs) {
            text(gui, fmt("- [%d]: %s", msg.first, msg.second.c_str()));
        }
        gui.treePop();
    }
    if (gui.treeNode("ASKS")) {
        for (auto msg : profile->radi.asks) {
            text(gui, fmt("- [%s]: %s", msg.first.c_str(), msg.second.c_str()));
        }
        gui.treePop();
    }
    if (!with_score) {
        if (gui.treeNode("ASKS_VECTOR")) {
            for (auto msg : profile->radi.asks_vector) {
                text(gui, fmt("- %s", msg.c_str()));
            }
            gui.treePop();
        }
        return;
    }
    if (gui.treeNode("OPS")) {
        for (auto msg : profile->radi.opts) {
            text(gui, fmt("- %c", msg));
        }
        gui.treePop();
    }
    if (gui.treeNode("AI MVRS")) {
        for (auto ai : profile->ai.mvrs) {
            text(gui, fmt("NODE [%d] - [%d]", ai.node_id, ai.value));
        }
        gui.treePop();
    }
    if (actor != nullptr && actor->brain != nullptr && gui.treeNode("Places du tirage")) {
        SCAIBrain *brain = actor->brain;
        if (!brain->maneuvers_loaded) {
            text(gui, "pas encore construites (premier tirage)");
        }
        for (size_t i = 0; i < brain->slots.size(); i++) {
            SCManeuver *slot_maneuver = brain->slots[i].maneuver;
            const char *kind = typeid(*slot_maneuver) == typeid(SCManeuver) ? "sans effet" : "classe";
            text(gui, fmt("%2zu : manoeuvre %d, poids %d, %s%s", i, slot_maneuver->id, brain->slots[i].weight, kind, slot_maneuver == brain->current ? "  <- en cours" : ""));
        }
        for (SCManeuver *extra : brain->extra_maneuvers) {
            text(gui, fmt("hors tirage : manoeuvre %d%s", extra->id, extra == brain->current ? "  <- en cours" : ""));
        }
        gui.treePop();
    }
    if (gui.treeNode("AI GOAL")) {
        for (auto goal : profile->ai.goal) {
            text(gui, fmt("[%d]", goal));
        }
        gui.treePop();
    }
    if (gui.treeNode("AI ATRB")) {
        text(gui, fmt("TH %d", profile->ai.atrb.TH));
        text(gui, fmt("CN %d", profile->ai.atrb.CN));
        text(gui, fmt("VB %d", profile->ai.atrb.VB));
        text(gui, fmt("LY %d", profile->ai.atrb.LY));
        text(gui, fmt("FL %d", profile->ai.atrb.FL));
        text(gui, fmt("AG %d", profile->ai.atrb.AG));
        text(gui, fmt("AA %d", profile->ai.atrb.AA));
        text(gui, fmt("SM %d", profile->ai.atrb.SM));
        text(gui, fmt("AR %d", profile->ai.atrb.AR));
        gui.treePop();
    }
    if (gui.treeNode("Score")) {
        text(gui, fmt("Score %d", actor->score));
        text(gui, fmt("Plane %d", actor->plane_down));
        text(gui, fmt("Ground %d", actor->ground_down));
        gui.treePop();
    }
}

void R4DebugFlight::uiActorDetails(r4::ui::Context &gui, SCMissionActors *actor) {
    if (actor->object != nullptr) {
        text(gui, fmt("Actor ID: %d", actor->actor_id));
        text(gui, fmt("Actor Team Id: %d", actor->team_id));
        text(gui, fmt("Active: %d", actor->is_active));
        text(gui, fmt("Destroyed: %d", actor->is_destroyed));
        if (gui.treeNode("Object")) {
            RSEntity *entity = actor->object->entity;
            text(gui, fmt("Name: %s", actor->object->member_name.c_str()));
            if (entity->explos != nullptr) {
                if (gui.treeNode("Explosion")) {
                    text(gui, fmt("Explosion: %s", entity->explos->name.c_str()));
                    text(gui, fmt("X %d, Y%d", entity->explos->x, entity->explos->y));
                    gui.treePop();
                }
            }
            if (entity->jdyn != nullptr) {
                if (gui.treeNode("JDYN")) {
                    text(gui, fmt("WEIGHT: %d", entity->weight_in_kg));
                    text(gui, fmt("THRUST: %d", entity->thrust_in_newton));
                    text(gui, fmt("MAX G-LOAD: %d", entity->jdyn->max_g));
                    text(gui, fmt("WING AREA: %.3f", entity->wing_area));
                    gui.treePop();
                }
            }
            if (entity->sysm.size() > 0) {
                if (gui.treeNode("SYSM")) {
                    for (auto &sys_pair : entity->sysm) {
                        if (gui.treeNode(sys_pair.first.c_str())) {
                            for (auto &sys : sys_pair.second) {
                                text(gui, fmt("Name: %s, pv %d", sys.first.c_str(), sys.second));
                            }
                            gui.treePop();
                        }
                    }
                    gui.treePop();
                }
            }
            gui.treePop();
        }
    } else {
        text(gui, "No object");
    }
    if (actor->profile != nullptr) {
        if (gui.treeNode("Profile")) {
            this->uiProfile(gui, actor->profile, true, actor);
            gui.treePop();
        }
    } else {
        text(gui, fmt("Name %s", actor->actor_name.c_str()));
        text(gui, "No profile");
    }
    if (gui.treeNode("Progs")) {
        if (actor->on_is_activated.size() > 0 && gui.treeNode("On is activated")) {
            this->uiProgTable(gui, "actor_activated", actor->on_is_activated, actor, actor->object->on_is_activated);
            gui.treePop();
        }
        if (actor->on_update.size() > 0 && gui.treeNode("On update")) {
            this->uiProgTable(gui, "actor_update", actor->on_update, actor, actor->object->on_mission_update);
            gui.treePop();
        }
        if (actor->on_is_destroyed.size() > 0 && gui.treeNode("On is destroyed")) {
            this->uiProgTable(gui, "actor_destroyed", actor->on_is_destroyed, actor, actor->object->on_is_destroyed);
            gui.treePop();
        }
        if (actor->on_mission_start.size() > 0 && gui.treeNode("On mission start")) {
            this->uiProgTable(gui, "actor_start", actor->on_mission_start, actor, actor->object->on_missions_init);
            gui.treePop();
        }
        gui.treePop();
    }
    if (actor->plane != nullptr) {
        if (gui.treeNode("Plane")) {
            text(gui, fmt("Position: (%.2f, %.2f, %.2f)", actor->plane->x, actor->plane->y, actor->plane->z));
            text(gui, fmt("Yaw: %.2f", actor->plane->yaw));
            text(gui, fmt("Pitch: %.2f", actor->plane->pitch));
            text(gui, fmt("Roll: %.2f", actor->plane->roll));
            text(gui, fmt("Airspeed: %d", actor->plane->airspeed));
            text(gui, fmt("Altitude: %.0f", actor->plane->y));
            if (actor->plane->weaps_load.size() > 0 && gui.treeNode("Weapons")) {
                for (auto weap : actor->plane->weaps_load) {
                    if (weap) {
                        text(gui, fmt("Weapon: %s", weap->name.c_str()));
                        text(gui, fmt("Ammo: %d", weap->nb_weap));
                    }
                }
                gui.treePop();
            }
            gui.treePop();
        }
    } else {
        text(gui, "No plane");
    }
}

void R4DebugFlight::uiSimInfo(r4::ui::Context &gui) {
    SCPlane *plane = this->strike_->player_plane;
    text(gui, fmt("Speed %d, Mach %.3f, Altitude %.0f, Heading %.0f", plane->airspeed, plane->mach, this->strike_->new_position.y, plane->azimuthf));
    text(gui, fmt("Throttle %d", plane->GetThrottle()));
    text(gui, fmt("Control Stick %d %d", plane->control_stick_x, plane->control_stick_y));
    text(gui, fmt("Pitch %.3f, Yaw %.3f, roll %.3f", plane->elevationf, plane->azimuthf, plane->twist));
    text(gui, fmt("Pich speed %.3f, Roll speed %.3f, Yaw speed %.3f", plane->elevation_speedf, plane->roll_speed, plane->azimuth_speedf));
    text(gui, fmt("CCIRP pitch[%.3f] yaw[%.3f]", plane->m_pitch_var, plane->m_yaw_var));
    text(gui, fmt("Y %.3f, On ground %d", plane->y, plane->on_ground));
    text(gui, fmt("flight [roller:%4f, elevator:%4f, rudder:%4f]", plane->rollers, plane->elevator, plane->rudder));
    text(gui, fmt("Acceleration (vx,vy,vz) [%.3f ,%.3f ,%.3f ]", plane->vx, plane->vy, plane->vz));
    text(gui, fmt("Acceleration (ax,ay,az) [%.3f ,%.3f ,%.3f ]", plane->ax, plane->ay, plane->az));
    text(gui, fmt("Forces : drag %.3f, thrust %.3f, lift %.3f, weight %.3f", plane->drag_force, plane->thrust_force, plane->lift_force, plane->gravity_force));
    text(gui, fmt("ae %.3f, stall %d", plane->ae, plane->wing_stall));
    OldPlane *old_model = dynamic_cast<OldPlane *>(plane);
    if (old_model != nullptr) {
        text(gui, fmt("Gravity drag %.3f, lift drag %.3f, drag %.3f", old_model->gravity_drag_force, old_model->lift_drag_force, old_model->drag));
        text(gui, fmt("Lift %.3f, cl %.3f, cdp %.3f, titl %.3f", old_model->lift, old_model->Cl, old_model->Cdp, old_model->tilt_factor));
    }
    text(gui, fmt("Gravity %.3f", plane->gravity));
    text(gui, fmt("Inv mass %.8f", plane->inverse_mass));
    text(gui, fmt("Thrust %.3f", plane->thrust_force));
    text(gui, fmt("G-Load %.3f", plane->g_load));
    text(gui, "ptw");
    for (int o = 0; o < 4; o++) {
        text(gui, fmt("PTW[%d]=[%f,%f,%f,%f]", o, plane->ptw.v[o][0], plane->ptw.v[o][1], plane->ptw.v[o][2], plane->ptw.v[o][3]));
    }
    text(gui, "incremental");
    for (int o = 0; o < 4; o++) {
        text(gui, fmt("INC[%d]=[%f,%f,%f,%f]", o, plane->incremental.v[o][0], plane->incremental.v[o][1], plane->incremental.v[o][2], plane->incremental.v[o][3]));
    }
}

// la partie de DebugStrike::simConfig qui pilote à chaque image tant que son bouton est enfoncé
void R4DebugFlight::simConfigTick() {
    if (this->strike_->current_mission->player->brain != nullptr) {
        this->config_go_autopilot_ = false;
        this->config_go_to_nav_ = false;
    }
    if (this->config_go_autopilot_) {
        this->strike_->pilot.target_speed = -this->config_speed_;
        this->strike_->pilot.target_climb = this->config_altitude_;
        this->strike_->pilot.target_azimut = (float)this->config_azimuth_ * 10.0f;
        this->strike_->autopilot = true;
        this->strike_->pilot.FlyTo();
    }
    if (this->config_go_to_nav_) {
        this->strike_->pilot.plane = this->strike_->player_plane;
        this->strike_->pilot.target_speed = -this->config_speed_;
        this->strike_->autopilot = true;
        this->strike_->pilot.SetTargetWaypoint(this->strike_->current_mission->waypoints[this->strike_->nav_point_id]->spot->position);
        this->strike_->pilot.FlyTo();
    }
}

void R4DebugFlight::uiSimConfig(r4::ui::Context &gui) {
    this->simConfigTick();
    gui.inputInt("set altitude", this->config_altitude_, 100);
    gui.inputInt("set throttle", this->config_throttle_, 10);
    gui.inputInt("set azimuth", this->config_azimuth_, 1);
    gui.inputInt("set speed", this->config_speed_, 2);
    this->config_altitude_ = std::max(0, std::min(30000, this->config_altitude_));
    this->config_throttle_ = std::max(0, std::min(100, this->config_throttle_));
    this->config_azimuth_ = std::max(0, std::min(360, this->config_azimuth_));
    this->config_speed_ = std::max(0, std::min(30, this->config_speed_));
    gui.columns(3);
    if (gui.button("set")) {
        SCPlane *plane = this->strike_->player_plane;
        plane->vz = (float)-this->config_speed_;
        plane->y = (float)this->config_altitude_;
        plane->last_py = plane->y;
        plane->rollers = 0;
        plane->roll_speed = 0;
        plane->elevation_speedf = 0;
        plane->elevator = 0;
        plane->SetThrottle(this->config_throttle_);
        plane->ptw.Identity();
        plane->ptw.translateM(plane->x, plane->y, plane->z);
        plane->ptw.rotateM(tenthOfDegreeToRad(this->config_azimuth_ * 10.0f), 0, 1, 0);
        plane->ptw.rotateM(tenthOfDegreeToRad(plane->elevationf), 1, 0, 0);
        plane->ptw.rotateM(tenthOfDegreeToRad(plane->twist), 0, 0, 1);
        plane->Simulate();
        this->strike_->pause_simu = true;
        printf("R4DEBUG: avion place a %d m, gaz %d, cap %d, vitesse %d, simulation en pause\n", this->config_altitude_, this->config_throttle_, this->config_azimuth_, this->config_speed_);
    }
    bool autopilot_on = this->config_go_autopilot_;
    if (gui.toggle("Autopilot", autopilot_on)) {
        this->strike_->pilot.plane = this->strike_->player_plane;
        this->config_go_autopilot_ = !this->config_go_autopilot_;
        this->strike_->autopilot = this->config_go_autopilot_;
        this->config_go_to_nav_ = false;
        printf("R4DEBUG: autopilote %s\n", this->config_go_autopilot_ ? "oui" : "non");
    }
    bool nav_on = this->config_go_to_nav_;
    if (gui.toggle("Go To Waypoint", nav_on)) {
        this->strike_->pilot.plane = this->strike_->player_plane;
        this->strike_->pilot.SetTargetWaypoint(this->strike_->current_mission->waypoints[this->strike_->nav_point_id]->spot->position);
        this->config_go_to_nav_ = !this->config_go_to_nav_;
        this->strike_->autopilot = this->config_go_to_nav_;
        this->config_go_autopilot_ = false;
        printf("R4DEBUG: vers le point de navigation %s\n", this->config_go_to_nav_ ? "oui" : "non");
    }
    gui.columns(1);
    text(gui, fmt("turnstate %d", this->strike_->pilot.turnState));
    text(gui, fmt("target speed %d", this->strike_->pilot.target_speed));
    text(gui, fmt("target azimuth %.2f", this->strike_->pilot.target_azimut));
    text(gui, fmt("target climb %d", this->strike_->pilot.target_climb));
    text(gui, fmt("target roll %.2f", this->strike_->pilot.targetRoll));
}

void R4DebugFlight::onPlaneJetp(uint8_t *data, size_t size) {
    this->plane_has_jetp_ = true;
}

void R4DebugFlight::onPlaneObjt(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["JETP"] = std::bind(&R4DebugFlight::onPlaneJetp, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void R4DebugFlight::onPlaneReal(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["OBJT"] = std::bind(&R4DebugFlight::onPlaneObjt, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void R4DebugFlight::listGamePlanes() {
    this->game_planes_.clear();
    std::set<std::string> seen;
    size_t objects = 0;
    for (TreArchive *tre : this->strike_->Assets.tres) {
        for (TreEntry *entry : tre->entries) {
            std::string name = entry->name;
            std::transform(name.begin(), name.end(), name.begin(), ::toupper);
            size_t folder = name.find("\\OBJECTS\\");
            if (folder == std::string::npos || name.size() < 4 || name.compare(name.size() - 4, 4, ".IFF") != 0) {
                continue;
            }
            std::string label = name.substr(folder + 9, name.size() - folder - 13);
            if (seen.count(label) > 0) {
                continue;
            }
            seen.insert(label);
            objects++;
            this->plane_has_jetp_ = false;
            IFFSaxLexer lexer;
            std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
            handlers["REAL"] = std::bind(&R4DebugFlight::onPlaneReal, this, std::placeholders::_1, std::placeholders::_2);
            lexer.InitFromRAM(entry->data, entry->size, handlers);
            if (this->plane_has_jetp_) {
                this->game_planes_.push_back(label);
            }
        }
    }
    std::sort(this->game_planes_.begin(), this->game_planes_.end());
    this->game_planes_listed_ = true;
    printf("R4DEBUG: %zu avions (FORM JETP) parmi %zu objets du jeu\n", this->game_planes_.size(), objects);
}

// DebugStrike::loadPlane : remplace l'avion du joueur par un autre objet, avec l'un des quatre modèles de vol
void R4DebugFlight::uiLoadPlane(r4::ui::Context &gui) {
    if (!this->game_planes_listed_) {
        this->listGamePlanes();
    }
    std::vector<std::string> planes = this->game_planes_;
    int plane_index = -1;
    for (size_t i = 0; i < planes.size(); i++) {
        if (this->plane_name_ == planes[i]) {
            plane_index = (int)i;
        }
    }
    if (gui.select("Plane", plane_index, planes)) {
        this->plane_name_ = planes[plane_index];
    }
    std::vector<std::string> sim_types;
    sim_types.push_back("simple sim");
    sim_types.push_back("jdyn sim");
    sim_types.push_back("sgi sim");
    R4DebugGame *engine = R4DebugGame::current();
    const R4DebugGame::Game game = engine != nullptr ? engine->game() : R4DebugGame::Game::STRIKE_COMMANDER;
    if (game == R4DebugGame::Game::PACIFIC_STRIKE) {
        sim_types.push_back("Pacific Strike sim");
    } else if (game == R4DebugGame::Game::WINGS_OF_GLORY) {
        sim_types.push_back("Wings of Glory sim");
    } else {
        sim_types.push_back("Strike Commander sim");
    }
    gui.radio("##sim_type", this->sim_type_, sim_types);
    if (gui.button("Load") && this->plane_name_ != "") {
        RSEntity *plane_to_load = this->strike_->current_mission->ownEntity(this->strike_->current_mission->createEntity());
        TreEntry *entry = this->strike_->Assets.GetEntryByName(this->strike_->Assets.object_root_path + this->plane_name_ + ".IFF");
        if (entry == nullptr) {
            printf("Unable to load plane %s\n", this->plane_name_.c_str());
            return;
        }
        plane_to_load->InitFromRAM(entry->data, entry->size, this->strike_->Assets.object_root_path + this->plane_name_ + ".IFF");
        BoudingBox *bb = plane_to_load->GetBoudingBpx();
        float envergure = (bb->max.z - bb->min.z) / 2.0f;
        float surface = plane_to_load->wing_area;
        float thrust = plane_to_load->thrust_in_newton / 4.448f;
        float weight = plane_to_load->weight_in_kg * 2.208588957f;
        float fuel = plane_to_load->jdyn->fuel_capacity * 2.208588957f;
        this->plane_roll_rate_max_ = plane_to_load->jdyn->rate_limit_dps;
        this->plane_pitch_rate_max_ = plane_to_load->jdyn->max_turn_rate_dps;
        SCPlane *new_plane = nullptr;
        MISN_PART *part = this->strike_->player_plane->object;
        part->entity = plane_to_load;
        surface = surface * 10.7639f;
        envergure = envergure * 3.28084f;
        this->plane_wing_aspect_ratio_ = (envergure * envergure) / surface;
        float twist_rate = plane_to_load->jdyn->max_turn_rate_dps;
        float roll_rate = plane_to_load->jdyn->rate_limit_dps;
        switch (this->sim_type_) {
        case 0:
            thrust = (float)plane_to_load->thrust_in_newton;
            envergure = (bb->max.z - bb->min.z) / 2.0f;
            surface = plane_to_load->wing_area;
            weight = (float)plane_to_load->weight_in_kg;
            fuel = (float)plane_to_load->jdyn->fuel_capacity;
            new_plane = new SCSimplePlane(10.0f, -7.0f, 40.0f, 40.0f, twist_rate, roll_rate, surface, weight, fuel, thrust, envergure, 0.83f, 120, this->strike_->current_mission->area, part);
            new_plane->yaw = this->strike_->player_plane->azimuthf;
            break;
        case 1:
            thrust = (float)plane_to_load->thrust_in_newton;
            surface = plane_to_load->wing_area;
            envergure = sqrtf(surface / ((float)M_PI * 0.83f * plane_to_load->jdyn->induced_drag_k));
            weight = (float)plane_to_load->weight_in_kg;
            fuel = (float)plane_to_load->jdyn->fuel_capacity;
            twist_rate = (float)plane_to_load->jdyn->pitch_rate_limit_dps / 3.0f;
            roll_rate = (float)plane_to_load->jdyn->rate_limit_dps / 3.0f;
            new_plane = new SCJdynPlane(plane_to_load->jdyn->max_g, -(float)plane_to_load->jdyn->max_g / 2.0f, 40.0f, 60.0f, twist_rate, roll_rate, surface, weight, fuel, thrust, envergure, plane_to_load->jdyn->induced_drag_k, (int)plane_to_load->jdyn->stall_speed_ms, this->strike_->current_mission->area, part);
            new_plane->yaw = this->strike_->player_plane->azimuthf;
            break;
        case 2:
            if (!imperialPlanes().count(this->plane_name_)) {
                twist_rate = 30.0f;
                roll_rate = 100.0f;
                fuel = 0;
                new_plane = new OldPlane(10.0f, -7.0f, 40.0f, 40.0f, twist_rate, roll_rate, surface, weight, fuel, thrust, envergure, 0.83f, 120, this->strike_->current_mission->area, part);
            } else {
                const ImperialPlane &plane_data = imperialPlanes().at(this->plane_name_);
                new_plane = new OldPlane(plane_data.LmaxDef, plane_data.LminDef, plane_data.Fmax, plane_data.Fmin, plane_data.ELEVF_CSTE, plane_data.ROLLF_CSTE, plane_data.s, plane_data.W, plane_data.fuel_weight, plane_data.Mthrust, plane_data.b, plane_data.ie_pi_AR, (int)plane_data.MIN_LIFT_SPEED, this->strike_->current_mission->area, part);
                envergure = plane_data.b;
                weight = plane_data.W;
                fuel = plane_data.fuel_weight;
                thrust = plane_data.Mthrust;
            }
            break;
        case 3: {
            thrust = (float)plane_to_load->thrust_in_newton;
            surface = plane_to_load->wing_area;
            weight = (float)plane_to_load->weight_in_kg;
            fuel = (float)plane_to_load->jdyn->fuel_capacity;
            envergure = sqrtf(surface / ((float)M_PI * 0.83f * plane_to_load->jdyn->induced_drag_k));
            new_plane = this->strike_->current_mission->createPlane(part);
            printf("R4DEBUG: modele de vol du jeu (createPlane de la mission)\n");
            break;
        }
        }
        this->plane_envergure_ = envergure;
        this->plane_thrust_ = thrust;
        this->plane_weight_ = weight;
        this->plane_fuel_ = fuel;
        new_plane->simple_simulation = false;
        new_plane->x = this->strike_->player_plane->x;
        new_plane->y = this->strike_->player_plane->y;
        new_plane->z = this->strike_->player_plane->z;
        new_plane->position = Vector3D(new_plane->x, new_plane->y, new_plane->z);
        new_plane->yaw = this->strike_->player_plane->yaw;
        new_plane->pilot = this->strike_->player_plane->pilot;
        SCPlane *previous = this->strike_->player_plane;
        new_plane->on_ground = previous->on_ground;
        new_plane->velocity = previous->velocity;
        new_plane->vx = previous->vx;
        new_plane->vy = previous->vy;
        new_plane->vz = previous->vz;
        new_plane->pitch = previous->pitch;
        new_plane->roll = previous->roll;
        new_plane->azimuthf = previous->azimuthf;
        new_plane->elevationf = previous->elevationf;
        new_plane->twist = previous->twist;
        new_plane->wheels = previous->wheels;
        new_plane->flaps = previous->flaps;
        new_plane->spoilers = previous->spoilers;
        new_plane->SetThrottle(previous->GetThrottle());
        new_plane->ground_clearance = clearanceOf(plane_to_load);
        if (previous->on_ground) {
            float rest = this->strike_->current_mission->area->getY(new_plane->x, new_plane->z) + new_plane->ground_clearance;
            new_plane->y = rest;
            new_plane->object->position.y = rest;
        }
        printf("R4DEBUG: hauteur des roues %.2f m (avion precedent %.2f m), altitude %.2f\n", new_plane->ground_clearance, previous->ground_clearance, new_plane->y);
        printf("R4DEBUG: etat repris de l'avion precedent : %s, vitesse %.1f (%.1f %.1f %.1f), gaz %d, train %d, volets %d, aerofreins %d, cap %.1f, tangage %.1f, roulis %.1f\n", previous->on_ground ? "au sol" : "en vol", previous->velocity.Length(), previous->vx, previous->vy, previous->vz, previous->GetThrottle(), previous->wheels, previous->flaps, previous->spoilers, previous->yaw, previous->pitch, previous->roll);
        new_plane->InitLoadout();
        this->ensureCountermeasures(new_plane);
        for (auto &sys : plane_to_load->sysm) {
            for (auto &subsys : sys.second) {
                new_plane->system_health[sys.first][subsys.first] = subsys.second;
            }
        }
        SCPlane *old_plane = this->strike_->player_plane;
        for (auto weapon : old_plane->weaps_object) {
            this->strike_->current_mission->keepRemovedWeapon(weapon);
        }
        printf("R4DEBUG: ancien avion retire (%zu armes en vol retirees de la mission)\n", old_plane->weaps_object.size());
        this->strike_->player_plane = new_plane;
        this->strike_->current_mission->player->plane = this->strike_->player_plane;
        this->strike_->current_mission->player->health = plane_to_load->health;
        old_plane->weaps_object.clear();
        delete old_plane;
        plane_to_load->cockpit_name = this->strike_->current_mission->cockpitFor(plane_to_load, this->plane_name_);
        this->strike_->initCockpit();
        printf("R4DEBUG: cockpit reconstruit, %zu systemes, vie %d\n", plane_to_load->sysm.size(), (int)this->strike_->current_mission->player->health);
        printf("R4DEBUG: avion %s charge (modele de vol %s)\n", this->plane_name_.c_str(), sim_types[this->sim_type_].c_str());
        printf("R4DEBUG: %s, masse %.1f, carburant %.1f, poussee %.1f, surface %.2f, envergure %.2f, position %.1f %.1f %.1f, cap %.1f, vitesse %.2f, cockpit %s\n", this->plane_name_.c_str(), weight, fuel, thrust, surface, envergure, new_plane->x, new_plane->y, new_plane->z, new_plane->yaw, new_plane->vz, this->strike_->cockpit->cockpit != nullptr ? "oui" : "non");
    }
    text(gui, fmt("Plane name: %s", this->plane_name_.c_str()));
    text(gui, fmt("Envergure: %.2f", this->plane_envergure_));
    text(gui, fmt("Thrust: %.2f", this->plane_thrust_));
    text(gui, fmt("Weight: %.2f", this->plane_weight_));
    text(gui, fmt("Fuel: %.2f", this->plane_fuel_));
    OldPlane *old_model = dynamic_cast<OldPlane *>(this->strike_->player_plane);
    text(gui, fmt("Surface: %.2f", old_model != nullptr ? old_model->s : this->strike_->player_plane->object->entity->wing_area));
    text(gui, fmt("Wing aspect ratio: %.2f", this->plane_wing_aspect_ratio_));
    if (old_model != nullptr) {
        text(gui, fmt("Induced efficiency: %.2f", old_model->ie_pi_AR));
    }
    text(gui, fmt("Roll rate max: %.2f", this->plane_roll_rate_max_));
    text(gui, fmt("Pitch rate max: %.2f", this->plane_pitch_rate_max_));
    text(gui, fmt("G-Load: Max %.2f, Min %.2f", this->strike_->player_plane->Lmax, this->strike_->player_plane->Lmin));
}

void R4DebugFlight::uiWorkingRegisters(r4::ui::Context &gui) {
    std::vector<std::string> headers;
    headers.push_back("Flag Index");
    headers.push_back("Value");
    gui.beginTable("mission_flags", headers);
    int cpt_flags = 0;
    for (auto flag : this->strike_->current_mission->mission->mission_data.flags) {
        if (flag != 0) {
            std::vector<std::string> cells;
            cells.push_back(std::to_string(cpt_flags));
            cells.push_back(std::to_string(flag));
            gui.tableRow(cells, false, r4::ui::Color::rgb(1.0f, 1.0f, 0.0f, 0.5f));
        }
        cpt_flags++;
    }
    gui.endTable();
    std::vector<std::string> gameflow_headers;
    gameflow_headers.push_back("GameFlow Register");
    gameflow_headers.push_back("Value");
    gui.beginTable("gameflow_registers", gameflow_headers);
    for (auto flag : this->strike_->current_mission->gameflow_registers) {
        std::vector<std::string> cells;
        cells.push_back(std::to_string(flag.first));
        cells.push_back(std::to_string(flag.second));
        gui.tableRow(cells, false, flag.second != 0 ? r4::ui::Color::rgb(1.0f, 1.0f, 0.0f, 0.5f) : rgba(0, 0, 0, 0));
    }
    gui.endTable();
}

void R4DebugFlight::uiMissionScripts(r4::ui::Context &gui) {
    gui.label("Mission Programs", r4::ui::Font::BOLD);
    gui.separator();
    auto &progs = this->strike_->current_mission->mission->mission_data.prog;
    std::vector<std::string> labels;
    for (size_t i = 0; i < progs.size(); i++) {
        labels.push_back("Program #" + std::to_string(i));
    }
    if (this->selected_prog_index_ >= (int)progs.size()) {
        this->selected_prog_index_ = (int)progs.size() - 1;
    }
    if (labels.empty()) {
        text(gui, "No programs");
        return;
    }
    gui.select("Select Program", this->selected_prog_index_, labels);
    if (this->selected_prog_index_ < 0) {
        return;
    }
    gui.separator();
    text(gui, fmt("Program #%d Operations", this->selected_prog_index_));
    if (progs[this->selected_prog_index_] == nullptr) {
        gui.label("Program is nullptr", kAlarm);
        return;
    }
    if (gui.button("Run Program")) {
        SCProg *program = this->strike_->current_mission->createProg(this->strike_->current_mission->player, *progs[this->selected_prog_index_], this->selected_prog_index_);
        program->execute();
        delete program;
        printf("R4DEBUG: programme %d execute\n", this->selected_prog_index_);
    }
    this->uiProgTable(gui, "selected_prog", *progs[this->selected_prog_index_], this->strike_->current_mission->player, this->selected_prog_index_);
}

void R4DebugFlight::uiVisualConfig(r4::ui::Context &gui) {
    SCRenderer &renderer = SCRenderer::getInstance();
    float distance = (float)renderer.max_view_distance;
    if (gui.slider("Max view distance", distance, 1000, 300000, "%.0f")) {
        renderer.max_view_distance = (int)distance;
        renderer.resetCameraPerspective();
    }
    float world_lod = (float)this->strike_->world_lod;
    if (gui.slider("World LOD", world_lod, 0, 2, "%.0f")) {
        this->strike_->world_lod = (int)std::lround(world_lod);
    }
    float object_lod = (float)renderer.lodLevel;
    if (gui.slider("Object LOD", object_lod, 0, 2, "%.0f")) {
        renderer.lodLevel = (int)std::lround(object_lod);
    }
    gui.columns(3);
    gui.toggle("Textures", renderer.show_textured);
    gui.toggle("Show Fog", renderer.show_fog);
    gui.toggle("Show Clouds", renderer.show_clouds);
    gui.columns(1);
}

// les images des textures ne sont pas affichées : elles sont dans les textures de R4Renderer, privées
void R4DebugFlight::uiTextures(r4::ui::Context &gui) {
    std::vector<Texture *> textures;
    for (const auto part : this->strike_->current_mission->mission->mission_data.parts) {
        if (part->entity != nullptr) {
            for (const auto &texture : part->entity->images) {
                textures.push_back(texture->GetTexture());
            }
        }
    }
    text(gui, fmt("Textures loaded: %zu", textures.size()));
    std::vector<std::string> headers;
    headers.push_back("Texture Name");
    headers.push_back("Size");
    gui.beginTable("textures_table", headers);
    for (const auto &texture : textures) {
        std::vector<std::string> cells;
        cells.push_back(texture->name);
        cells.push_back(fmt("%zu x %zu", texture->width, texture->height));
        gui.tableRow(cells);
    }
    gui.endTable();
}

bool R4DebugFlight::uiSpotCombo(r4::ui::Context &gui, const char *label, uint8_t &spot, bool allow_none) {
    std::vector<SPOT *> &spots = this->strike_->current_mission->mission->mission_data.spots;
    std::vector<std::string> items;
    std::vector<int> values;
    int selected = -1;
    if (allow_none) {
        items.push_back("aucun");
        values.push_back(0xFF);
        if (spot >= spots.size()) {
            selected = 0;
        }
    }
    for (size_t i = 0; i < spots.size(); i++) {
        items.push_back("Spot " + std::to_string(spots[i]->id) + " (" + std::to_string((int)spots[i]->position.x) + ", " + std::to_string((int)spots[i]->position.y) + ", " + std::to_string((int)spots[i]->position.z) + ")");
        values.push_back((int)i);
        if (spot == i) {
            selected = (int)items.size() - 1;
        }
    }
    if (gui.select(label, selected, items) && selected >= 0) {
        spot = (uint8_t)values[selected];
        return true;
    }
    return false;
}

bool R4DebugFlight::uiActorCombo(r4::ui::Context &gui, const char *label, uint8_t &actor_id) {
    std::vector<std::string> items;
    std::vector<int> values;
    int selected = -1;
    for (auto actor : this->strike_->current_mission->actors) {
        if (actor == this->strike_->current_mission->player || actor->is_destroyed || actor->object == nullptr) {
            continue;
        }
        items.push_back(actorLabel(actor));
        values.push_back(actor->actor_id);
        if (actor->actor_id == actor_id) {
            selected = (int)items.size() - 1;
        }
    }
    if (gui.select(label, selected, items) && selected >= 0) {
        actor_id = (uint8_t)values[selected];
        return true;
    }
    return false;
}

void R4DebugFlight::uiPlayerAI(r4::ui::Context &gui) {
    SCMissionActors *player = this->strike_->current_mission->player;
    if (player->brain != nullptr) {
        gui.columns(2);
        text(gui, fmt("Profil %s", player->profile->radi.info.callsign.c_str()));
        if (gui.button("Desactiver l'IA")) {
            this->disablePlayerAI();
            printf("R4DEBUG: IA du joueur desactivee\n");
            gui.columns(1);
            return;
        }
        gui.columns(1);
        this->uiPlayerAIOrders(gui);
        this->uiPlayerAIControls(gui);
        this->uiBrainState(gui, player);
        return;
    }
    std::vector<SCMissionActors *> candidates;
    std::vector<std::string> names;
    int selected = -1;
    for (auto actor : this->strike_->current_mission->actors) {
        if (actor == player || actor->profile == nullptr || !actor->profile->ai.isAI || actor->profile->ai.goal.empty()) {
            continue;
        }
        candidates.push_back(actor);
        names.push_back(actor->actor_name);
        if (actor->profile == this->selected_profile_) {
            selected = (int)names.size() - 1;
        }
    }
    if (selected < 0) {
        this->selected_profile_ = nullptr;
    }
    if (gui.select("Profil IA", selected, names) && selected >= 0) {
        this->selected_profile_ = candidates[selected]->profile;
    }
    if (gui.button("Activer l'IA") && this->selected_profile_ != nullptr) {
        this->enablePlayerAI(this->selected_profile_);
        printf("R4DEBUG: IA du joueur activee\n");
    }
}

void R4DebugFlight::uiPlayerAIOrders(r4::ui::Context &gui) {
    static const prog_op orders[] = {
        OP_SET_OBJ_TAKE_OFF,
        OP_SET_OBJ_LAND,
        OP_SET_OBJ_FLY_TO_WP,
        OP_SET_OBJ_DESTROY_TARGET,
        OP_SET_OBJ_DEFEND_TARGET,
        OP_SET_OBJ_DEFEND_AREA,
        OP_SET_OBJ_FOLLOW_ALLY,
        OP_PACIFY_TARGET,
    };
    std::vector<std::string> order_names;
    order_names.push_back("Decoller");
    order_names.push_back("Atterrir");
    order_names.push_back("Aller au waypoint");
    order_names.push_back("Detruire la cible");
    order_names.push_back("Defendre la cible");
    order_names.push_back("Defendre la zone");
    order_names.push_back("Suivre un allie");
    order_names.push_back("Errance (0xBE)");
    SCMissionActors *player = this->strike_->current_mission->player;
    gui.select("Ordre", this->order_index_, order_names);
    prog_op command = orders[this->order_index_];
    uint8_t arg = 0;
    uint8_t arg2 = 0xFF;
    switch (command) {
    case OP_SET_OBJ_LAND:
        this->uiSpotCombo(gui, "Spot d'approche", this->order_spot_a_, false);
        this->uiSpotCombo(gui, "Spot de toucher", this->order_spot_b_, true);
        arg = this->order_spot_a_;
        arg2 = this->order_spot_b_;
        break;
    case OP_SET_OBJ_FLY_TO_WP:
        this->uiSpotCombo(gui, "Point", this->order_spot_a_, false);
        this->uiSpotCombo(gui, "Vitesse", this->order_spot_b_, true);
        arg = this->order_spot_a_;
        arg2 = this->order_spot_b_;
        break;
    case OP_SET_OBJ_DEFEND_AREA:
        this->uiSpotCombo(gui, "Centre", this->order_spot_a_, false);
        arg = this->order_spot_a_;
        break;
    case OP_SET_OBJ_DESTROY_TARGET:
    case OP_SET_OBJ_DEFEND_TARGET:
    case OP_SET_OBJ_FOLLOW_ALLY:
        this->uiActorCombo(gui, "Acteur", this->order_actor_);
        if (gui.button("Cible radar") && this->strike_->target != nullptr) {
            this->order_actor_ = (uint8_t)this->strike_->target->actor_id;
        }
        arg = this->order_actor_;
        break;
    default:
        break;
    }
    if (gui.button("Donner l'ordre")) {
        this->giveDebugOrder(command, arg, arg2);
        printf("R4DEBUG: ordre %s arg %d arg2 %d donne au joueur\n", orderName(command).c_str(), arg, arg2);
    }
    text(gui, fmt("Ordre : %s arg %d arg2 %d, termine %d, verrouille %d", orderName(this->debug_order_command).c_str(), this->debug_order_arg, this->debug_order_arg2, this->debug_order_executed, player->brain->objective_locked));
}

void R4DebugFlight::uiTargetGeometry(r4::ui::Context &gui) {
    SCMissionActors *test_target = this->testManeuverTarget();
    if (test_target == nullptr) {
        gui.label("Pas de cible de manoeuvre", kDisabled);
        return;
    }
    Vector3D target_position = test_target->plane != nullptr ? test_target->plane->position : test_target->object->position;
    Vector3D delta = target_position - this->strike_->player_plane->position;
    float distance = delta.Length();
    float horizontal = sqrtf(delta.x * delta.x + delta.z * delta.z);
    float nose = this->strike_->player_plane->forward.AngleBetween(delta);
    float heading = signed180(this->strike_->player_plane->forward.Azimuth() - delta.Azimuth());
    text(gui, fmt("Distance %.0f m (horizontale %.0f m)", distance, horizontal));
    gui.label(distance >= 17700.0f ? "[> 17 700 : ID 13 possible]" : "[< 17 700 : ID 13 s'arrete]", distance >= 17700.0f ? kOk : kKo);
    gui.label(distance < 1800.0f ? "[< 1800 : recalage de visee]" : "[> 1800]", distance < 1800.0f ? kOk : kKo);
    text(gui, fmt("Angle nez %.1f deg, ecart de cap %.1f deg, elevation %.1f deg, altitude relative %.0f m", nose, heading, delta.Elevation(), delta.y));
    if (test_target->plane != nullptr) {
        JDYN *jdyn = this->strike_->player_plane->object->entity->jdyn;
        text(gui, fmt("Vitesse cible %.0f, ma vitesse indiquee %.0f (croisiere %d, mini %d)", test_target->plane->worldVelocity().Length(), this->strike_->player_plane->indicatedAirspeed(), jdyn->ai_speed_cruise, jdyn->ai_speed_min));
    }
}

void R4DebugFlight::uiBenchConfig(r4::ui::Context &gui) {
    SCAIBrain *brain = this->strike_->current_mission->player->brain;
    if (!gui.treeNode("Banc de manoeuvre", true)) {
        return;
    }
    gui.message("Execute seulement le tick de la manoeuvre choisie ci-dessus :\nni score, ni tournoi, ni reflexes, ni GOAL. Cible facultative.");
    std::vector<std::string> phases;
    phases.push_back("auto (application)");
    for (int i = 1; i <= 8; i++) {
        phases.push_back(std::to_string(i));
    }
    gui.select("Phase de depart", this->bench_start_phase, phases);
    std::vector<std::string> situations;
    situations.push_back("actuelle");
    situations.push_back("pres du sol (ID 14)");
    situations.push_back("nez haut (ID 15)");
    situations.push_back("lent, a plat (ID 16)");
    gui.radio("Situation", this->bench_situation, situations);
    gui.columns(2);
    gui.toggle("Preparer avec le score", this->bench_use_score);
    gui.toggle("Relancer a la fin", this->bench_repeat);
    gui.columns(1);
    if (!this->bench_active) {
        if (gui.button("Executer")) {
            this->benchStart();
        }
    } else {
        if (gui.button("Arreter")) {
            if (brain->current != nullptr) {
                brain->current->end_reason = "arret manuel";
            }
            brain->endManeuver(false);
            this->benchRecord("arret manuel");
            this->bench_active = false;
        }
        text(gui, fmt("en cours : ID %d, phase %d, minuteur %.1f, t = %.1f s", brain->maneuverId(), maneuverPhase(brain->current), maneuverTimer(brain->current), this->bench_time));
    }
    if (!this->bench_trace.empty()) {
        if (gui.button("Copier la trace")) {
            this->copyLines(this->bench_trace);
        }
        gui.beginBox("bench_trace", 160);
        for (auto &line : this->bench_trace) {
            gui.label(line.c_str(), r4::ui::Font::SMALL);
        }
        gui.endBox();
    }
    gui.treePop();
}

void R4DebugFlight::uiManeuverTestConfig(r4::ui::Context &gui) {
    SCAIBrain *brain = this->strike_->current_mission->player->brain;
    if (!gui.treeNode("Mode test MVRS", true)) {
        return;
    }
    gui.columns(2);
    if (gui.toggle("Mode test actif", this->maneuver_test)) {
        this->bench_active = false;
        brain->abandonBehavior();
        this->maneuver_test_runs = 0;
        if (!this->maneuver_test) {
            brain->air_target = nullptr;
        }
        printf("R4DEBUG: mode test MVRS %s\n", this->maneuver_test ? "actif" : "arrete");
    }
    gui.toggle("Reflexes (decrochage, sol, collision)", this->maneuver_test_reflexes);
    gui.columns(1);
    std::vector<std::string> policies;
    policies.push_back("Repeter la manoeuvre");
    policies.push_back("Tournoi MVRS");
    policies.push_back("Une fois puis errance");
    gui.radio("##policy", this->maneuver_test_policy, policies);
    if (this->maneuver_test_policy == 2) {
        if (gui.button("Lancer") && this->maneuver_test) {
            int id = kTestManeuverIds[this->test_maneuver_index];
            SCMissionActors *test_target = this->testManeuverTarget();
            brain->abandonBehavior();
            if (test_target != nullptr) {
                brain->checkManeuver(id, test_target);
            }
            brain->applyManeuver(id, test_target, REACT_NONE);
            this->maneuver_test_runs++;
        }
    }
    text(gui, fmt("Executions %d, manoeuvre en cours ID %d, derniere terminee %d", this->maneuver_test_runs, brain->maneuverId(), brain->last_finished_behavior));
    if (this->maneuver_test_policy == 1 && this->testManeuverTarget() == nullptr) {
        gui.label("Le tournoi demande une cible", kAlarm);
    }
    gui.treePop();
}

void R4DebugFlight::uiPlayerAIControls(r4::ui::Context &gui) {
    SCAIBrain *brain = this->strike_->current_mission->player->brain;
    std::vector<std::string> maneuvers;
    for (int i = 0; i < kTestManeuverCount; i++) {
        maneuvers.push_back("ID " + std::to_string(kTestManeuverIds[i]));
    }
    gui.select("Manoeuvre", this->test_maneuver_index, maneuvers);
    this->uiActorCombo(gui, "Cible de manoeuvre", this->test_maneuver_target);
    gui.columns(2);
    if (gui.button("Cible radar##manoeuvre") && this->strike_->target != nullptr) {
        this->test_maneuver_target = (uint8_t)this->strike_->target->actor_id;
    }
    if (gui.button("Sans cible")) {
        this->test_maneuver_target = 0xFF;
    }
    gui.columns(1);
    this->uiTargetGeometry(gui);
    this->uiBenchConfig(gui);
    this->uiManeuverTestConfig(gui);
    if (!gui.treeNode("Forcage")) {
        return;
    }
    SCMissionActors *chosen = this->testManeuverTarget();
    if (chosen == nullptr) {
        chosen = brain->air_target;
    }
    text(gui, fmt("Cible utilisee : %s", actorLabel(chosen).c_str()));
    gui.columns(3);
    if (gui.button("Forcer la manoeuvre") && chosen != nullptr) {
        // comme AI_ManeuverTournament : le score prepare phase_hint, bits et point, puis la manoeuvre est appliquee
        brain->abandonBehavior();
        brain->checkManeuver(kTestManeuverIds[this->test_maneuver_index], chosen);
        brain->applyManeuver(kTestManeuverIds[this->test_maneuver_index], chosen, REACT_NONE);
        printf("R4DEBUG: manoeuvre ID %d forcee sur %s\n", kTestManeuverIds[this->test_maneuver_index], actorLabel(chosen).c_str());
    }
    if (gui.button("Finir la manoeuvre")) {
        brain->endManeuver(false);
    }
    if (gui.button("Abandonner le comportement")) {
        brain->abandonBehavior();
    }
    if (gui.button("Prendre comme cible air") && chosen != nullptr) {
        brain->air_target = chosen;
    }
    if (gui.button("Effacer la cible air")) {
        brain->air_target = nullptr;
    }
    if (gui.button("Deverrouiller l'ordre")) {
        brain->objective_locked = false;
    }
    gui.columns(1);
    if (gui.button("Evaluer le tournoi (cible air)") && brain->air_target != nullptr) {
        this->evaluateTournament();
    }
    if (!this->tournament_scores.empty()) {
        std::vector<std::string> headers;
        headers.push_back("ID");
        headers.push_back("Score");
        headers.push_back("Poids MVRS");
        headers.push_back("Total (+/-1 aleatoire)");
        gui.beginTable("tournament", headers);
        for (auto &entry : this->tournament_scores) {
            int id = std::get<0>(entry);
            int score = std::get<1>(entry);
            int weight = std::get<2>(entry);
            std::vector<std::string> cells;
            cells.push_back(std::to_string(id));
            cells.push_back(std::to_string(score));
            cells.push_back(std::to_string(weight));
            cells.push_back(score == 0 ? std::string("exclu") : std::to_string(score + weight));
            gui.tableRow(cells);
        }
        gui.endTable();
    }
    gui.treePop();
}

void R4DebugFlight::uiBrainState(r4::ui::Context &gui, SCMissionActors *actor) {
    static const char *reaction_names[] = {
        "aucune",
        "engage",
        "missile",
        "collision",
        "evitement sol",
        "sortie de decrochage",
    };
    static const char *behavior_names[] = {
        "manoeuvre",
        "navigation",
        "attaque sol",
        "decollage",
        "atterrissage",
    };
    static const char *ground_op_names[] = {
        "aucune",
        "decollage",
        "atterrissage",
    };
    SCAIBrain *brain = actor->brain;
    SCPilot *pilot = actor->pilot;
    if (gui.treeNode("Ordre et decision", true)) {
        text(gui, fmt("Ordre %s, arg %d, arg2 %d, termine %d, verrouille %d", orderName(actor->current_command).c_str(), actor->current_command_arg, actor->current_command_arg2, actor->current_command_executed, brain->objective_locked));
        text(gui, fmt("Cible de mission %s, objet de navigation %s", actorLabel(actor->target).c_str(), actorLabel(brain->nav.reference).c_str()));
        text(gui, fmt("Decision du dernier tick : %s", brain->decision));
        gui.treePop();
    }
    if (gui.treeNode("Etat du cerveau", true)) {
        text(gui, fmt("Reaction %s (%d), moral %d, qualite de tir %d", brain->reaction_level < 6 ? reaction_names[brain->reaction_level] : "?", brain->reaction_level, brain->morale, brain->fire_solution_quality));
        text(gui, fmt("Cible air %s", actorLabel(brain->air_target).c_str()));
        text(gui, fmt("Cible sol %s", actorLabel(brain->ground_target).c_str()));
        text(gui, fmt("Cible de mission %s, engagee %s, annoncee %s", actorLabel(actor->target).c_str(), actorLabel(brain->engage_target).c_str(), actorLabel(brain->announced_target).c_str()));
        text(gui, fmt("Missile menacant %p, alerte %d", (void *)brain->missile_threat, brain->threat_alerted));
        text(gui, fmt("Touche %d par %s", brain->just_hit, actorLabel(brain->last_attacker).c_str()));
        text(gui, fmt("Masque d'armes 0x%04X, attaque sol %d", brain->weapon_mask, brain->ground_attack_active));
        text(gui, fmt("Ordre verrouille %d, selecteur passe %d, leader libre %d", brain->objective_locked, brain->selector_ran, brain->escort_leader_free));
        text(gui, fmt("Candidats air %d, sol %d, missiles %d", brain->last_air_candidates, brain->last_ground_candidates, brain->last_missile_candidates));
        text(gui, fmt("Ciblage : horloge %.2f, masque %d, fenetre lente %d, rapide %d", brain->retarget.clock, brain->retarget.mask, brain->retarget.slow_fired, brain->retarget.fast_fired));
        gui.treePop();
    }
    if (gui.treeNode("Comportements")) {
        std::string stack;
        for (auto kind : brain->behaviors) {
            stack += std::string(kind < 5 ? behavior_names[kind] : "?") + " > ";
        }
        text(gui, fmt("Pile : %s", stack.empty() ? "vide" : stack.c_str()));
        text(gui, fmt("Dernier comportement termine : %d", brain->last_finished_behavior));
        gui.treePop();
    }
    if (gui.treeNode("Manoeuvre")) {
        SCManeuver *running = brain->current;
        if (running != nullptr) {
            text(gui, fmt("ID %d, cible %s, niveau %d", running->id, actorLabel(running->target).c_str(), running->level));
            text(gui, fmt("Minuterie %.2f, phase %d", running->timer, running->phase));
            text(gui, running->describe().c_str());
        } else {
            text(gui, "Aucune manoeuvre en cours");
        }
        std::string uses;
        for (auto &slot : brain->slots) {
            if (slot.maneuver->uses > 0) {
                uses += "ID" + std::to_string(slot.maneuver->id) + "x" + std::to_string(slot.maneuver->uses) + " ";
            }
        }
        text(gui, fmt("Utilisations : %s", uses.c_str()));
        gui.treePop();
    }
    if (gui.treeNode("Contexte de combat")) {
        CombatContext &ctx = brain->ctx;
        text(gui, fmt("Cible %s, avion %d", actorLabel(ctx.target).c_str(), ctx.aircraft));
        text(gui, fmt("Vitesse %.0f, croisiere %.0f, mini %.0f, IAS %.0f", ctx.my_speed, ctx.cruise, ctx.min_speed, ctx.ias));
        vectorText(gui, "D", ctx.D);
        vectorText(gui, "Position relative future", ctx.future_rel);
        text(gui, fmt("Distance %.0f, angle nez %.1f, angle futur %.1f, angle vitesse cible %.1f", ctx.dist, ctx.nose_angle, ctx.future_angle, ctx.target_vel_angle));
        text(gui, fmt("Aspect %.1f, vitesse cible %.0f, cote %.1f, derriere %d, face a face %d", ctx.aspect, ctx.target_speed, ctx.side, ctx.behind, ctx.head_on));
        gui.treePop();
    }
    if (gui.treeNode("Tir")) {
        text(gui, fmt("Rafale restante %d, derniere arme %d, dernier tir a %.2f s", brain->burst_remaining, brain->last_fired_weapon, brain->last_fire_time));
        text(gui, fmt("Objet suivi par le point d'emport %s", actorLabel(brain->station_tracked).c_str()));
        text(gui, fmt("Missile signale %p", (void *)brain->complained_missile));
        gui.treePop();
    }
    if (gui.treeNode("Navigation")) {
        text(gui, fmt("Reference %s", actorLabel(brain->nav.reference).c_str()));
        vectorText(gui, "Centre", brain->nav.center);
        text(gui, fmt("Rayon %.0f, altitude %.0f, vitesse %.0f", brain->nav.radius, brain->nav.altitude, brain->nav.speed));
        vectorText(gui, "Point", brain->nav.point);
        vectorText(gui, "Vitesse voulue", brain->nav.velocity);
        text(gui, fmt("Minuterie %.2f, atteint %d", brain->nav.timer, brain->nav.reached));
        gui.treePop();
    }
    if (gui.treeNode("Attaque sol")) {
        text(gui, fmt("Cible %s, phase %d, arme %s", actorLabel(brain->ground.target).c_str(), brain->ground.phase, brain->ground.weapon != nullptr ? brain->ground.weapon->name.c_str() : "aucune"));
        text(gui, fmt("Largue %p, attente %d, temps phase 3 %.2f", (void *)brain->ground.released, brain->ground.release_wait, brain->ground.phase3_time));
        vectorText(gui, "Point d'autopilote", brain->ground.autopilot_target);
        gui.treePop();
    }
    if (gui.treeNode("Decollage / atterrissage")) {
        GroundOpsState &ops = brain->ground_ops;
        text(gui, fmt("Operation %s, phase %d, temps %.2f, manche %.1f", ops.kind < 3 ? ground_op_names[ops.kind] : "?", ops.phase, ops.time, ops.stick));
        vectorText(gui, "Axe", ops.axis);
        vectorText(gui, "Origine", ops.origin);
        vectorText(gui, "Point de toucher", ops.landing_target);
        vectorText(gui, "Cap pendant la descente", ops.approach_heading);
        text(gui, fmt("Vitesse finale %.0f, vitesse %.0f, assiette %.1f, compteur %d, palier %d, termine %d", ops.landing_speed, ops.approach_speed, ops.landing_pitch, ops.landing_counter, ops.landing_leveled, ops.landing_done));
        gui.treePop();
    }
    if (gui.treeNode("Formation")) {
        text(gui, fmt("Leader %s (arg %d), etat %d, active %d, historique %d, index %d, horloge %.2f", actorLabel(brain->formation.leader).c_str(), brain->formation.leader_arg, brain->formation.leader_state, brain->formation.active, brain->formation.history_ready, brain->formation.index, brain->formation.clock));
        vectorText(gui, "Poste", actor->follow_slot);
        gui.treePop();
    }
    if (gui.treeNode("Moral")) {
        text(gui, fmt("Discipline %d (minuterie %.2f), minuterie %.2f, mutinerie %d, fuite %d", brain->mood.disciplined, brain->mood.discipline_timer, brain->mood.timer, brain->mood.mutiny, brain->mood.fleeing));
        vectorText(gui, "Destination", brain->mood.destination);
        vectorText(gui, "Base", brain->mood.home);
        text(gui, fmt("Ennemis vivants %d, pertes %d, ennemis actifs %d", brain->mood.enemies_alive, brain->mood.own_losses, brain->mood.enemies_active));
        gui.treePop();
    }
    if (gui.treeNode("Pilote")) {
        text(gui, fmt("Autopilote %d, atteint %d, operations au sol %d", pilot->autopilotActive(), pilot->autopilotReached(), pilot->GroundOpsActive()));
        text(gui, fmt("Inclinaison %.1f, assiette %.1f, manche roulis %.1f", pilot->BankAngle(), pilot->NosePitch(), pilot->RollStickValue()));
        text(gui, fmt("Mode attitude %d : erreur cap %.1f, tangage %.1f, zone morte %.1f", pilot->attitude_mode, pilot->attitude_heading_error, pilot->attitude_pitch_error, pilot->attitude_deadband));
        text(gui, fmt("Manche %d %d, gaz %d, cinematique %d", actor->plane->control_stick_x, actor->plane->control_stick_y, actor->plane->GetThrottle(), actor->plane->kinematicMode()));
        gui.treePop();
    }
}

// vue d'ensemble des cerveaux IA : une ligne par acteur, détail du cerveau de la ligne choisie
void R4DebugFlight::uiAIOverview(r4::ui::Context &gui) {
    static const char *reaction_names[] = {
        "-",
        "engage",
        "missile",
        "collision",
        "sol",
        "decrochage",
    };
    gui.toggle("Acteurs actifs seulement", this->overview_active_only_);
    std::vector<std::string> headers;
    headers.push_back("Acteur");
    headers.push_back("Camp");
    headers.push_back("Ordre");
    headers.push_back("Reaction");
    headers.push_back("Comportement");
    headers.push_back("Cible air");
    headers.push_back("Vitesse / alt");
    headers.push_back("Gaz");
    headers.push_back("Decision");
    std::vector<float> weights;
    weights.push_back(1.6f);
    weights.push_back(0.5f);
    weights.push_back(1.6f);
    weights.push_back(0.9f);
    weights.push_back(1.4f);
    weights.push_back(1.4f);
    weights.push_back(1.0f);
    weights.push_back(0.5f);
    weights.push_back(3.0f);
    gui.beginBox("ai_table", 260);
    gui.beginTable("brains", headers, weights);
    for (auto actor : this->strike_->current_mission->actors) {
        if (actor->brain == nullptr || actor->plane == nullptr || actor->pilot == nullptr) {
            continue;
        }
        if (this->overview_active_only_ && !actor->is_active && actor != this->strike_->current_mission->player) {
            continue;
        }
        SCAIBrain *brain = actor->brain;
        std::string order_name = orderName(actor->current_command);
        if (order_name.rfind("OP_SET_OBJ_", 0) == 0) {
            order_name = order_name.substr(11);
        }
        std::vector<std::string> cells;
        cells.push_back(actorLabel(actor) + (actor->is_destroyed ? " (detruit)" : ""));
        cells.push_back(std::to_string(actor->team_id));
        cells.push_back(fmt("%s %d%s%s", order_name.c_str(), actor->current_command_arg, actor->current_command_executed ? " fini" : "", brain->objective_locked ? " verrou" : ""));
        cells.push_back(brain->reaction_level < 6 ? reaction_names[brain->reaction_level] : "?");
        if (brain->maneuverId() != 0) {
            cells.push_back(fmt("%s ph %d", brain->behaviorLabel().c_str(), maneuverPhase(brain->current)));
        } else {
            cells.push_back(brain->behaviorLabel());
        }
        if (brain->air_target != nullptr && brain->air_target->plane != nullptr) {
            float distance = (brain->air_target->plane->position - actor->plane->position).Length();
            cells.push_back(fmt("%s %.0f m", brain->air_target->actor_name.c_str(), distance));
        } else {
            cells.push_back("-");
        }
        cells.push_back(fmt("%.0f / %.0f", actor->plane->indicatedAirspeed(), actor->plane->y));
        cells.push_back(std::to_string(actor->plane->GetThrottle()));
        cells.push_back(brain->decision);
        if (gui.tableRow(cells, this->overview_selected_id_ == actor->actor_id)) {
            this->overview_selected_id_ = actor->actor_id;
        }
    }
    gui.endTable();
    gui.endBox();
    SCMissionActors *selected = nullptr;
    for (auto actor : this->strike_->current_mission->actors) {
        if (actor->actor_id == this->overview_selected_id_ && actor->brain != nullptr && actor->plane != nullptr && actor->pilot != nullptr) {
            selected = actor;
        }
    }
    if (selected == nullptr) {
        gui.label("Cliquer une ligne pour afficher le detail de son cerveau", kDisabled);
        return;
    }
    gui.separator();
    gui.columns(2);
    text(gui, fmt("Detail : %s", actorLabel(selected).c_str()));
    if (gui.button("Suivre dans la trace de decision")) {
        this->decisionSelect(selected->actor_id);
    }
    gui.columns(1);
    gui.beginBox("brain_detail");
    this->uiBrainState(gui, selected);
    gui.endBox();
}

void R4DebugFlight::uiDecisionTrace(r4::ui::Context &gui) {
    std::vector<std::string> names;
    std::vector<int> ids;
    int selected = -1;
    for (auto candidate : this->strike_->current_mission->actors) {
        if (candidate->brain == nullptr) {
            continue;
        }
        names.push_back(actorLabel(candidate) + (candidate->is_active ? "" : " (inactif)") + (candidate->is_destroyed ? " (detruit)" : ""));
        ids.push_back(candidate->actor_id);
        if (candidate->actor_id == this->decision_actor_id) {
            selected = (int)names.size() - 1;
        }
    }
    if (gui.select("Acteur suivi", selected, names) && selected >= 0) {
        this->decisionSelect(ids[selected]);
    }
    SCMissionActors *actor = this->decisionActor();
    gui.columns(3);
    gui.toggle("Enregistrer", this->decision_trace_active);
    if (gui.button("Effacer")) {
        this->decision_lines.clear();
        this->decision_last.clear();
        this->decision_time = 0.0f;
    }
    if (gui.button("Copier")) {
        this->copyLines(this->decision_lines);
    }
    gui.columns(1);
    if (actor != nullptr) {
        text(gui, fmt("Dernier tick : %s", actor->brain->decision));
    }
    gui.beginBox("decision_lines");
    for (auto &line : this->decision_lines) {
        gui.label(line.c_str(), r4::ui::Font::SMALL);
    }
    gui.endBox();
}

void R4DebugFlight::uiMusic(r4::ui::Context &gui) {
    int count = (int)this->strike_->Mixer.music->musics[2].size();
    std::vector<std::string> musics;
    for (int i = 0; i < count; i++) {
        musics.push_back(std::to_string(i));
    }
    gui.select("Music list", this->music_id_, musics);
    gui.columns(4);
    if (gui.button("Play")) {
        this->strike_->Mixer.playMusic(this->music_id_);
    }
    if (gui.button("Stop")) {
        this->strike_->Mixer.stopMusic();
    }
    if (gui.button("Next")) {
        this->music_id_++;
        if (this->music_id_ >= count) {
            this->music_id_ = 0;
        }
        this->strike_->Mixer.playMusic(this->music_id_);
    }
    if (gui.button("Prev")) {
        this->music_id_--;
        if (this->music_id_ < 0) {
            this->music_id_ = count - 1;
        }
        this->strike_->Mixer.playMusic(this->music_id_);
    }
    gui.columns(1);
}

void R4DebugFlight::uiCamera(r4::ui::Context &gui) {
    text(gui, fmt("Tps %d", this->strike_->player_plane->tps));
    text(gui, fmt("Camera mode %d", this->strike_->camera_mode));
    text(gui, fmt("Position [%.3f,%.3f,%.3f]", this->strike_->camera_pos.x, this->strike_->camera_pos.y, this->strike_->camera_pos.z));
    text(gui, fmt("Pilot lookat [%d,%d]", this->strike_->pilote_lookat.x, this->strike_->pilote_lookat.y));
    gui.slider("Camera pos x", this->strike_->camera_pos.x, -150.0f, 150.0f);
    gui.slider("Camera pos y", this->strike_->camera_pos.y, -150.0f, 150.0f);
    gui.slider("Camera pos z", this->strike_->camera_pos.z, -150.0f, 150.0f);
    text(gui, fmt("Light position [%.3f,%.3f,%.3f]", this->strike_->light.x, this->strike_->light.y, this->strike_->light.z));
    text(gui, fmt("Renderer Light [%.3f,%.3f,%.3f]", this->strike_->Renderer.light.x, this->strike_->Renderer.light.y, this->strike_->Renderer.light.z));
    gui.slider("Light x", this->strike_->light.x, -150.0f, 150.0f);
    gui.slider("Light y", this->strike_->light.y, -150.0f, 150.0f);
    gui.slider("Light z", this->strike_->light.z, -150.0f, 150.0f);
}

void R4DebugFlight::uiGunsight(r4::ui::Context &gui) {
    text(gui, fmt("Current offset: [%.2f, %.2f]", this->strike_->gunsight_hud_offset.x, this->strike_->gunsight_hud_offset.y));
    gui.slider("Offset X", this->strike_->gunsight_hud_offset.x, -1.0f, 1.0f);
    gui.slider("Offset Y", this->strike_->gunsight_hud_offset.y, -1.0f, 1.0f);
}

void R4DebugFlight::uiCockpit(r4::ui::Context &gui) {
    gui.columns(4);
    text(gui, fmt("Throttle %d", this->strike_->player_plane->GetThrottle()));
    bool gears = this->strike_->player_plane->GetWheel() != 0;
    if (gui.toggle("Gears", gears)) {
        this->strike_->player_plane->SetWheel();
    }
    bool flaps = this->strike_->player_plane->GetFlaps() != 0;
    if (gui.toggle("Flaps", flaps)) {
        this->strike_->player_plane->SetFlaps();
    }
    bool brakes = this->strike_->player_plane->GetSpoilers() != 0;
    if (gui.toggle("Breaks", brakes)) {
        this->strike_->player_plane->SetSpoilers();
    }
    gui.columns(1);
    if (this->strike_->mouse_control) {
        text(gui, "Mouse control enabled");
    }
    text(gui, fmt("Target %s", this->strike_->current_mission->actors[this->strike_->current_target]->actor_name.c_str()));
    if (this->strike_->target == nullptr || this->strike_->target->object == nullptr) {
        return;
    }
    Vector3D targetPos = {
        this->strike_->target->object->position.x,
        this->strike_->target->object->position.y,
        this->strike_->target->object->position.z
    };
    Vector3D playerPos = {
        this->strike_->new_position.x,
        this->strike_->new_position.y,
        this->strike_->new_position.z
    };
    Camera totarget;
    totarget.SetPosition(&playerPos);
    totarget.lookAt(&targetPos);
    float raw = 0.0f;
    float yawn = 0.0f;
    float pitch = 0.0f;
    totarget.getOrientation().GetAngles(pitch, yawn, raw);
    text(gui, fmt("Target position [%.3f,%.3f,%.3f]", targetPos.x, targetPos.y, targetPos.z));
    text(gui, fmt("Player position [%.3f,%.3f,%.3f]", playerPos.x, playerPos.y, playerPos.z));
    text(gui, fmt("Azimuth to target %.3f", (360 - (this->strike_->player_plane->azimuthf / 10.0f)) - (atan2(targetPos.z - playerPos.z, targetPos.x - playerPos.x) * (180.0 / M_PI) + 90.0f)));
    text(gui, fmt("Q angles [%.3f,%.3f,%.3f] rel %.3f", pitch * 180.0 / M_PI, yawn * 180.0 / M_PI, 180.0f - (raw * 180.0 / M_PI), (180.0f - (raw * 180.0 / M_PI)) - (360 - (this->strike_->player_plane->azimuthf / 10.0f))));
    if (gui.treeNode("missiles")) {
        for (auto missils : this->strike_->player_plane->weaps_object) {
            text(gui, fmt("VX:%.3f  VY:%.3f  VZ:%.3f  elevation:%.3f  azimut:%.3f  speed%.3f", missils->vx, missils->vy, missils->vz, missils->elevationf, missils->azimuthf, Vector3D(missils->vx, missils->vy, missils->vz).Length()));
            text(gui, fmt("X:%.3f  Y:%.3f  Z:%.3f", missils->x + 180000.0f, missils->y, missils->z + 180000.0f));
            if (missils->target != nullptr) {
                text(gui, fmt("Target X:%.0f  Y:%.0f  Z:%.0f", missils->target->object->position.x, missils->target->object->position.y, missils->target->object->position.z));
            }
        }
        gui.treePop();
    }
}

// the missions of the game loaded: the lists of Strike Commander and Tactical Operations, the MLST of GAMEFLOW.IFF for Pacific
// Strike and Wings of Glory
void R4DebugFlight::uiMissionLoading(r4::ui::Context &gui) {
    R4DebugGame *engine = R4DebugGame::current();
    const R4DebugGame::Game game = engine != nullptr ? engine->game() : R4DebugGame::Game::STRIKE_COMMANDER;
    gui.columns(2);
    if (game == R4DebugGame::Game::STRIKE_COMMANDER) {
        std::vector<std::string> sc_missions;
        for (int n = 0; n < SCSTRIKE_MAX_MISSIONS; n++) {
            sc_missions.push_back(mission_list[n]);
        }
        gui.select("Strike Commander", this->sc_mission_index_, sc_missions);
        if (gui.button("Load SC Mission")) {
            this->strike_->Assets.navmap_filename = "..\\..\\DATA\\COCKPITS\\NAVMAP.IFF";
            this->strike_->Assets.navmap_add_filename = "";
            printf("R4DEBUG: chargement de la mission %s\n", mission_list[this->sc_mission_index_]);
            this->strike_->setMission((char *)mission_list[this->sc_mission_index_]);
        }
    } else if (game == R4DebugGame::Game::TACTICAL_OPERATIONS) {
        std::vector<std::string> to_missions;
        for (int n = 0; n < kToMissionCount; n++) {
            to_missions.push_back(kToMissions[n]);
        }
        gui.select("Tactical Operation", this->to_mission_index_, to_missions);
        if (gui.button("Load TO Mission")) {
            this->strike_->Assets.navmap_filename = "..\\..\\DATA\\COCKPITS\\NAVMAP2.IFF";
            this->strike_->Assets.navmap_add_filename = "";
            printf("R4DEBUG: chargement de la mission %s\n", kToMissions[this->to_mission_index_]);
            this->strike_->setMission((char *)kToMissions[this->to_mission_index_]);
        }
    } else {
        this->readGameMissions();
        gui.select(R4DebugGame::gameName(game), this->game_mission_index_, this->game_missions_);
        if (gui.button("Load Mission") && this->game_mission_index_ >= 0 && this->game_mission_index_ < (int)this->game_missions_.size()) {
            const std::string mission = this->game_missions_[this->game_mission_index_] + ".IFF";
            printf("R4DEBUG: chargement de la mission %s\n", mission.c_str());
            this->strike_->setMission(mission.c_str());
        }
    }
    gui.columns(1);
}

// the missions of Pacific Strike or Wings of Glory: the list MLST of GAMEFLOW.IFF, read by the parser of the game, without the
// names given twice and the missions that are not in the archives
void R4DebugFlight::readGameMissions() {
    if (this->game_missions_read_) {
        return;
    }
    this->game_missions_read_ = true;
    R4DebugGame *engine = R4DebugGame::current();
    if (engine == nullptr) {
        return;
    }
    AssetManager &assets = AssetManager::getInstance();
    TreEntry *entry = assets.GetEntryByName(assets.gameflow_filename);
    if (entry == nullptr) {
        printf("R4DEBUG: pas de deroulement %s, pas de liste de missions\n", assets.gameflow_filename.c_str());
        return;
    }
    PSGameFlowParser ps_gameflow;
    WOGGameFlowParser wog_gameflow;
    RSGameFlow *gameflow = nullptr;
    if (engine->game() == R4DebugGame::Game::PACIFIC_STRIKE) {
        gameflow = &ps_gameflow;
    } else if (engine->game() == R4DebugGame::Game::WINGS_OF_GLORY) {
        gameflow = &wog_gameflow;
    } else {
        return;
    }
    gameflow->InitFromRam(entry->data, entry->size);
    if (gameflow->game.mlst == nullptr) {
        printf("R4DEBUG: pas de MLST dans %s\n", assets.gameflow_filename.c_str());
        return;
    }
    std::map<std::string, bool> seen;
    for (std::string *name : gameflow->game.mlst->data) {
        if (name == nullptr || name->empty()) {
            continue;
        }
        std::string upper_name = *name;
        for (char &c : upper_name) {
            c = (char)toupper((unsigned char)c);
        }
        if (seen[upper_name]) {
            continue;
        }
        seen[upper_name] = true;
        const std::string file = assets.mission_root_path + upper_name + ".IFF";
        if (assets.GetEntryByName(file) == nullptr) {
            printf("R4DEBUG: mission %s du MLST absente des archives\n", file.c_str());
            continue;
        }
        this->game_missions_.push_back(upper_name);
    }
    printf("R4DEBUG: %zu missions dans le MLST de %s\n", this->game_missions_.size(), assets.gameflow_filename.c_str());
}

void R4DebugFlight::uiMissionPartsAndAreas(r4::ui::Context &gui) {
    RSMission *mission = this->strike_->current_mission->mission;
    text(gui, fmt("Mission %s", mission->mission_data.name.c_str()));
    text(gui, fmt("Area %s", mission->mission_data.world_filename.c_str()));
    text(gui, fmt("Player Coord %.0f %.0f %.0f", mission->getPlayerCoord()->position.x, mission->getPlayerCoord()->position.y, mission->getPlayerCoord()->position.z));
    text(gui, fmt("Messages %zu", mission->mission_data.messages.size()));
    if (gui.treeNode("Messages")) {
        for (auto msg : mission->mission_data.messages) {
            text(gui, fmt("- %s", msg->c_str()));
        }
        gui.treePop();
    }
    if (gui.treeNode("Areas")) {
        for (auto mission_area : mission->mission_data.areas) {
            std::string node = fmt("Area id %d##area%d", mission_area->id, mission_area->id);
            if (gui.treeNode(node.c_str())) {
                text(gui, fmt("Area name %s", mission_area->AreaName));
                text(gui, fmt("Area Type %c", mission_area->AreaType));
                this->uiAreaShape(gui, mission_area);
                gui.treePop();
            }
        }
        gui.treePop();
    }
    if (gui.treeNode("Area Objects")) {
        for (size_t g = 0; g < this->strike_->area->objects.size(); g++) {
            auto obj = &this->strike_->area->objects.at(g);
            std::string node = fmt("Object id %zu##object%zu", g, g);
            if (gui.treeNode(node.c_str())) {
                text(gui, fmt("Object name %s", obj->name));
                text(gui, fmt("Object x %.3f y %.3f z %.3f", obj->position.x, obj->position.y, obj->position.z));
                for (auto unknown_byte : obj->unknowns) {
                    text(gui, fmt("ub %d", unknown_byte));
                }
                gui.treePop();
            }
        }
        gui.treePop();
    }
    if (gui.treeNode("Area overlay")) {
        for (auto overlay : this->strike_->current_mission->area->objectOverlay) {
            text(gui, fmt("Overlay nbtrianbles %d", overlay.nbTriangles));
            text(gui, fmt("Overlay nbvertices %zu", overlay.verticesVec.size()));
            for (auto vertex : overlay.verticesVec) {
                text(gui, fmt("Overlay vertex x %d y %d z %d", vertex.x, vertex.y, vertex.z));
            }
            for (size_t i = 0; i < overlay.verticesVec.size(); i++) {
                text(gui, fmt("Overlay vertices [%zu] (%d, %d, %d)", i, overlay.vertices[i].x, overlay.vertices[i].y, overlay.vertices[i].z));
            }
            for (int i = 0; i < overlay.nbTriangles; i++) {
                text(gui, fmt("Overlay triangle [%d] vertices:%d, %d, %d", i, overlay.trianles[i].verticesIdx[0], overlay.trianles[i].verticesIdx[1], overlay.trianles[i].verticesIdx[2]));
            }
        }
        gui.treePop();
    }
    if (gui.treeNode("SPOT")) {
        for (auto spot : mission->mission_data.spots) {
            std::string node = fmt("Spot %d##spot%p", spot->id, (void *)spot);
            if (gui.treeNode(node.c_str())) {
                text(gui, fmt("Spot area_id %d", spot->area_id));
                text(gui, fmt("Spot x %.0f y %.0f z %.0f", spot->position.x, spot->position.y, spot->position.z));
                text(gui, fmt("Spot from file x %.0f y %.0f z %.0f", spot->origin.x, spot->origin.y, spot->origin.z));
                gui.treePop();
            }
        }
        gui.treePop();
    }
    if (gui.treeNode("PROG")) {
        int id = 1;
        for (auto prog : mission->mission_data.prog) {
            std::string node = fmt("Prog %d##prog%d", id, id);
            if (gui.treeNode(node.c_str())) {
                std::vector<std::string> headers;
                headers.push_back("opcode");
                headers.push_back("arg");
                gui.beginTable(node.c_str(), headers);
                for (auto op : *prog) {
                    std::vector<std::string> cells;
                    cells.push_back(fmt("opcode:[%03d] %s", op.opcode, prog_op_names[prog_op(op.opcode)].c_str()));
                    cells.push_back(fmt("arg:[%d]", op.arg));
                    gui.tableRow(cells);
                }
                gui.endTable();
                gui.treePop();
            }
            id++;
        }
        gui.treePop();
    }
    if (gui.treeNode("Flags")) {
        int cpt_flags = 0;
        bool only_set = mission->mission_data.flags.size() > 256;
        for (auto flag : mission->mission_data.flags) {
            if (!only_set || flag != 0) {
                text(gui, fmt("Flag %d : %d", cpt_flags, flag));
            }
            cpt_flags++;
        }
        gui.treePop();
    }
    if (gui.treeNode("Scenes")) {
        int cpt_scenes = 0;
        for (auto scene : mission->mission_data.scenes) {
            std::string node = fmt("Scene %d##scene%d", cpt_scenes, cpt_scenes);
            if (gui.treeNode(node.c_str())) {
                if (scene->area_id >= 0) {
                    text(gui, fmt("Scene area_id %s", mission->mission_data.areas[scene->area_id]->AreaName));
                } else {
                    text(gui, fmt("Scene area_id %d", scene->area_id));
                }
                text(gui, fmt("IS ENABLED %d", scene->is_enabled));
                text(gui, fmt("Arrival point %d, heading %d, position %.0f %.0f %.0f", scene->has_arrival_point, scene->arrival_heading, scene->arrival_position.x, scene->arrival_position.y, scene->arrival_position.z));
                for (auto cast : scene->cast) {
                    text(gui, fmt("Cast %d", cast));
                }
                for (auto prog : scene->progs_id) {
                    text(gui, fmt("Prog %d", prog));
                }
                gui.treePop();
            }
            cpt_scenes++;
        }
        gui.treePop();
    }
    text(gui, fmt("Mission Parts %zu", mission->mission_data.parts.size()));
    if (gui.treeNode("Parts")) {
        for (auto part : mission->mission_data.parts) {
            std::string node = fmt("Parts id %d, area id %d##part%d", part->id, part->area_id, part->id);
            if (gui.treeNode(node.c_str())) {
                text(gui, fmt("placement %d", part->placement));
                text(gui, fmt("x %.0f y %.0f z %.0f", part->position.x, part->position.y, part->position.z));
                text(gui, fmt("azymuth %d", part->azymuth));
                text(gui, fmt("Name %s", part->member_name.c_str()));
                text(gui, fmt("Destroyed %s", part->member_name_destroyed.c_str()));
                text(gui, fmt("speed %d", part->speed));
                text(gui, fmt("team %d", part->team));
                text(gui, fmt("follow ally %d", part->follow_ally));
                text(gui, fmt("formation %d %d %d", part->formation_side, part->formation_ahead, part->formation_up));
                text(gui, fmt("Weapon load %s", part->weapon_load.c_str()));
                if (gui.treeNode("RS ENTITY")) {
                    text(gui, fmt("weight %d", part->entity->weight_in_kg));
                    text(gui, fmt("Thrust %d", part->entity->thrust_in_newton));
                    if (gui.treeNode("childs")) {
                        for (auto child : part->entity->chld) {
                            text(gui, fmt("%s - %.3f %.3f %.3f", child->name.c_str(), child->x, child->y, child->z));
                        }
                        gui.treePop();
                    }
                    if (gui.treeNode("weapons")) {
                        for (auto weapon : part->entity->weaps) {
                            text(gui, fmt("%s - %d", weapon->name.c_str(), weapon->nb_weap));
                            if (weapon->objct != nullptr) {
                                std::string weapon_node = "weapon data##" + weapon->name;
                                if (gui.treeNode(weapon_node.c_str())) {
                                    if (weapon->objct->wdat != nullptr) {
                                        text(gui, fmt("Weapon DATA %d, %d, %d, %d, %d", weapon->objct->wdat->damage, weapon->objct->wdat->effective_range, weapon->objct->wdat->target_range, weapon->objct->wdat->tracking_cone, weapon->objct->wdat->radius));
                                    }
                                    if (weapon->objct->dynn_miss != nullptr) {
                                        text(gui, fmt("Dynamics: %.2f, %.2f, %d, %d", weapon->objct->dynn_miss->velovity_m_per_sec, weapon->objct->dynn_miss->turn_degre_per_sec, weapon->objct->dynn_miss->proximity_cm, weapon->objct->weight_in_kg));
                                    }
                                    gui.treePop();
                                }
                            }
                        }
                        gui.treePop();
                    }
                    if (gui.treeNode("hpts")) {
                        for (auto hpt : part->entity->hpts) {
                            text(gui, fmt("%d - %.3f %.3f %.3f", hpt->id, hpt->x, hpt->y, hpt->z));
                        }
                        gui.treePop();
                    }
                    gui.treePop();
                }
                gui.treePop();
            }
        }
        gui.treePop();
    }
    if (gui.treeNode("Mission Actors")) {
        for (auto actor : this->strike_->current_mission->actors) {
            std::string node = fmt("Actor %d##actor%p", actor->actor_id, (void *)actor);
            if (gui.treeNode(node.c_str())) {
                this->uiActorDetails(gui, actor);
                gui.treePop();
            }
        }
        gui.treePop();
    }
    if (gui.treeNode("Casting")) {
        for (auto cast : mission->mission_data.casting) {
            std::string node = fmt("Actor %s##cast%p", cast->actor.c_str(), (void *)cast);
            if (gui.treeNode(node.c_str())) {
                if (cast->profile != nullptr) {
                    this->uiProfile(gui, cast->profile, false, nullptr);
                }
                gui.treePop();
            }
        }
        gui.treePop();
    }
}
