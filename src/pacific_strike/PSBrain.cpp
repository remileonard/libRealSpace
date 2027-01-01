#include "../strike_commander/precomp.h"
#include "PSBrain.h"
#include "PSEntity.h"
#include "PSPlane.h"
#include "PSManeuvers.h"
#include "../strike_commander/SCManeuvers.h"

// AI_FleeHome_E8E5 : vitesse voulue (125, 100, 0) en axes asm
static const Vector3D PS_FLEE_VELOCITY(125.0f, 0.0f, -100.0f);

PSBrain::PSBrain(SCMissionActors *owner) : SCAIBrain(owner) {
    for (uint8_t value : owner->profile->ai.goal) {
        if ((PSGoalSelector)value == PS_GOAL_FORMATION_TARGETING) {
            this->formation_targeting = true;
        }
    }
}

// AI_TopLevelThink_B0C4 : au sol Goal_ExecuteObjective_C9E4, en vol les gestionnaires GOAL du profil
bool PSBrain::runGoalSelectors() {
    if (owner->plane->on_ground) {
        if (!this->orderInProgress()) {
            this->decide("au sol, ordre termine");
            return false;
        }
        this->decide("au sol");
        return this->executeGoalAction();
    }
    for (uint8_t rawSelector : owner->profile->ai.goal) {
        size_t mark = strlen(decision);
        bool acted = false;
        switch ((PSGoalSelector)rawSelector) {
        case PS_GOAL_EXECUTE_OBJECTIVE:
            if (!this->orderInProgress()) {
                this->decide("GOAL %d ordre termine", rawSelector);
                break;
            }
            this->decide("GOAL %d action", rawSelector);
            acted = this->executeGoalAction();
            break;
        case PS_GOAL_WANDER_RANDOM:
            this->decide("GOAL %d errance", rawSelector);
            acted = this->tryWanderRandom();
            break;
        case PS_GOAL_BEHAVIOR_STATE_MACHINE:
            this->decide("GOAL %d combat", rawSelector);
            acted = this->combatStep(false);
            break;
        case PS_GOAL_MORALE_REACTION:
            this->decide("GOAL %d moral", rawSelector);
            acted = this->moraleReaction();
            break;
        case PS_GOAL_FOLLOW_LEADER_IN_FORMATION:
            this->decide("GOAL %d chef en formation", rawSelector);
            acted = this->followLeaderInFormation();
            break;
        case PS_GOAL_FOLLOW_LEADER:
            this->decide("GOAL %d chef", rawSelector);
            acted = this->followLeader();
            break;
        default:
            continue;
        }
        if (acted) {
            return true;
        }
        decision[mark] = '\0';
        this->decide("GOAL %d sans effet", rawSelector);
    }
    return false;
}

// Goal_FollowLeaderInFormation_C91C
bool PSBrain::followLeaderInFormation() {
    if (!in_formation) {
        return false;
    }
    return this->followLeader();
}

// Goal_FollowLeader_C93E : chef = allié par défaut du PART (ordre 179 passé au chargement)
bool PSBrain::followLeader() {
    MISN_PART *part = owner->object;
    if (part != nullptr && part->follow_ally != formation.leader_arg) {
        formation.leader_arg = part->follow_ally;
        formation.leader = nullptr;
        if (part->follow_ally != 255) {
            for (auto actor : owner->mission->actors) {
                if (actor != owner && actor->actor_id == part->follow_ally) {
                    formation.leader = actor;
                    break;
                }
            }
        }
        printf("AI %s#%d chef %s (allié par défaut %d)\n", owner->actor_name.c_str(), owner->actor_id, formation.leader != nullptr ? formation.leader->actor_name.c_str() : "aucun", part->follow_ally);
    }
    SCMissionActors *leader = formation.leader;
    if (leader == nullptr) {
        this->decide("pas de chef");
        return false;
    }
    if (leader->is_destroyed) {
        printf("AI %s#%d chef %s#%d détruit, effacé\n", owner->actor_name.c_str(), owner->actor_id, leader->actor_name.c_str(), leader->actor_id);
        formation.leader = nullptr;
        this->decide("chef détruit");
        return false;
    }
    if (this->behaviorRunning()) {
        this->decide("%s en cours", this->behaviorLabel().c_str());
        this->tickBehavior();
        return true;
    }
    this->formationFlight(leader);
    return true;
}

// Goal_FormationFlight_D2AC
void PSBrain::formationFlight(SCMissionActors *leader) {
    SCPlane *lead = leader->plane;
    if (lead == nullptr) {
        return;
    }
    if (lead->y - lead->groundlevel > 333.0f) {
        this->decide("vers le chef %s#%d : manoeuvre 7", leader->actor_name.c_str(), leader->actor_id);
        this->applyManeuver(7, leader, REACT_NONE);
        return;
    }
    Vector3D point = lead->position + Vector3D(0.0f, 1000.0f, 0.0f);
    Vector3D velocity = lead->forward * 200.0f + lead->worldVelocity();
    this->decide("vers le chef %s#%d : 1000 m au-dessus", leader->actor_name.c_str(), leader->actor_id);
    this->applyNavigation(point, velocity, 2.0f);
}

// Goal_MoraleReaction_B712 : seule la fuite, renvoie toujours 0
bool PSBrain::moraleReaction() {
    if (mood.timer > 0.0f) {
        return false;
    }
    mood.timer = 5.0f;
    if (morale != 5) {
        return false;
    }
    int roll = std::rand() % 36;
    if (roll != 1) {
        this->decide("panique, tirage %d", roll);
        return false;
    }
    if (formation.leader_state == 2) {
        return false;
    }
    owner->setMessage(8);
    this->fleeHome();
    return false;
}

// AI_FleeHome_E8E5
void PSBrain::fleeHome() {
    in_formation = false;
    objective_locked = true;
    owner->target = nullptr;
    designated_target = nullptr;
    formation.leader_state = 2;
    mood.fleeing = true;
    mood.destination = mood.home;
    mood.destination.y += 1000.0f;
    this->abandonBehavior();
    this->applyNavigation(mood.destination, PS_FLEE_VELOCITY, 2.0f);
    printf("AI %s#%d moral %d : fuite vers (%.0f, %.0f, %.0f)\n", owner->actor_name.c_str(), owner->actor_id, morale, mood.destination.x, mood.destination.y, mood.destination.z);
}

// Targeting_AcquireTarget_FF8B : un avion qui n'est pas un chasseur, en formation avec le GOAL 9, rompt la formation
bool PSBrain::acquireBestThreat(bool allow_new_target) {
    if (!this->isFighter() && formation_targeting && in_formation && this->canTargetAircraft()) {
        in_formation = false;
        owner->setMessage(18);
        printf("AI %s#%d touché en formation : quitte la formation\n", owner->actor_name.c_str(), owner->actor_id);
        this->decide("quitte la formation");
        return false;
    }
    return SCAIBrain::acquireBestThreat(allow_new_target);
}

// Targeting_MayAcquireTarget_FF05
bool PSBrain::canTargetAircraft() {
    bool formation_rule = formation_targeting && in_formation;
    if (this->isFighter()) {
        return !formation_rule;
    }
    if (just_hit && formation_rule) {
        return true;
    }
    if (just_hit && this->seriouslyDamaged()) {
        return true;
    }
    return false;
}

bool PSBrain::engageAttackerReaction() {
    if (!this->canTargetAircraft()) {
        if (reaction_level == REACT_ENGAGED) {
            reaction_level = REACT_NONE;
        }
        return false;
    }
    return SCAIBrain::engageAttackerReaction();
}

bool PSBrain::isFighter() {
    return (PSCombatClass)owner->object->entity->combat_class == PS_COMBAT_CLASS_FIGHTER;
}

// DamageSys_IsSeriouslyDamaged_41612 : systèmes 0, 4 et 3 du chunk SYSN d'EXTENTS.IFF
bool PSBrain::seriouslyDamaged() {
    return static_cast<PSPlane *>(owner->plane)->seriouslyDamaged();
}

int PSBrain::systemDamagePercent(const std::string &name) {
    return static_cast<PSPlane *>(owner->plane)->systemDamagePercent(name);
}

// [entité+178] : niveau du pilote d'après l'octet 5 d'ATRB (FL)
int PSBrain::pilotLevel() {
    int flying = owner->profile->ai.atrb.FL;
    if (flying > 12) {
        return 2;
    }
    if (flying > 6) {
        return 1;
    }
    return 0;
}

// sub_9C3D : manette 1, 8 ou 10 selon l'écart de vitesse
void PSBrain::speedThrottle(float wanted) {
    int error = (int)wanted - (int)owner->plane->worldVelocity().Length();
    PSSpeedState measured = PS_SPEED_MUCH_TOO_FAST;
    if (error > 20) {
        measured = PS_SPEED_MUCH_TOO_SLOW;
    } else if (error > 1) {
        measured = PS_SPEED_TOO_SLOW;
    } else if (error >= 0) {
        measured = PS_SPEED_ON_TARGET;
    } else if (error > -2) {
        measured = PS_SPEED_SLIGHTLY_FAST;
    } else if (error > -21) {
        measured = PS_SPEED_TOO_FAST;
    }
    PSSpeedState previous = speed_state;
    speed_state = this->nextSpeedState(measured, previous);
    int throttle = -1;
    switch (speed_state) {
    case PS_SPEED_MUCH_TOO_FAST:
    case PS_SPEED_TOO_FAST:
        throttle = 1;
        break;
    case PS_SPEED_MUCH_TOO_SLOW:
    case PS_SPEED_TOO_SLOW:
        throttle = 10;
        break;
    case PS_SPEED_SLIGHTLY_FAST:
    case PS_SPEED_ON_TARGET:
        throttle = 8;
        break;
    default:
        break;
    }
    if (speed_state != previous) {
        printf("AI %s#%d vitesse voulue %.0f m/s, écart %d : état %d -> %d, manette %d\n", owner->actor_name.c_str(), owner->actor_id, wanted, error, previous, speed_state, throttle);
    }
    if (throttle >= 0) {
        owner->pilot->CmdThrottle(throttle);
    }
}

// sub_97D3 : selon l'état précédent, l'état mesuré le remplace ou non (maintien de la manette)
PSSpeedState PSBrain::nextSpeedState(PSSpeedState measured, PSSpeedState previous) {
    switch (previous) {
    case PS_SPEED_NONE:
        return measured;
    case PS_SPEED_MUCH_TOO_FAST:
        switch (measured) {
        case PS_SPEED_MUCH_TOO_SLOW:
        case PS_SPEED_TOO_SLOW:
        case PS_SPEED_ON_TARGET:
            return measured;
        case PS_SPEED_SLIGHTLY_FAST:
            return PS_SPEED_TOO_FAST;
        default:
            return previous;
        }
    case PS_SPEED_MUCH_TOO_SLOW:
        switch (measured) {
        case PS_SPEED_MUCH_TOO_FAST:
        case PS_SPEED_TOO_FAST:
        case PS_SPEED_SLIGHTLY_FAST:
            return measured;
        case PS_SPEED_ON_TARGET:
            return PS_SPEED_TOO_SLOW;
        default:
            return previous;
        }
    case PS_SPEED_TOO_FAST:
        switch (measured) {
        case PS_SPEED_MUCH_TOO_FAST:
        case PS_SPEED_MUCH_TOO_SLOW:
        case PS_SPEED_TOO_SLOW:
        case PS_SPEED_ON_TARGET:
            return measured;
        default:
            return previous;
        }
    case PS_SPEED_TOO_SLOW:
        switch (measured) {
        case PS_SPEED_MUCH_TOO_FAST:
        case PS_SPEED_MUCH_TOO_SLOW:
        case PS_SPEED_TOO_FAST:
        case PS_SPEED_SLIGHTLY_FAST:
            return measured;
        default:
            return previous;
        }
    default:
        return measured;
    }
}

bool PSBrain::isFleeing() {
    return formation.leader_state == 2;
}

// AI_JoinFormation_E36E
void PSBrain::joinFormation() {
    in_formation = true;
    formation.leader_state = 0;
    objective_locked = false;
    owner->target = nullptr;
    designated_target = nullptr;
    printf("AI %s#%d rejoint la formation\n", owner->actor_name.c_str(), owner->actor_id);
}

// AI_LeaveFormation_E39C
void PSBrain::leaveFormation() {
    in_formation = false;
    formation.leader_state = 0;
    objective_locked = false;
    owner->target = nullptr;
    designated_target = nullptr;
    printf("AI %s#%d quitte la formation\n", owner->actor_name.c_str(), owner->actor_id);
}

// AI_FuelPercent_EFF3 : moins de 55 %
bool PSBrain::lowFuel() {
    float capacity = (float)owner->object->entity->jdyn->fuel_capacity;
    if (capacity <= 0.0f) {
        return false;
    }
    return 100.0f * owner->plane->GetFuel() / capacity < 55.0f;
}

// AI_StatusReportMessage_EDC7 : la dernière condition vraie l'emporte
uint8_t PSBrain::statusReply() {
    uint8_t reply = 2;
    if (this->seriouslyDamaged()) {
        reply = 29;
    }
    if (this->lowFuel()) {
        reply = 4;
    }
    if (this->isFleeing()) {
        reply = 8;
    }
    return reply;
}

bool PSBrain::enemiesActive() {
    return mood.enemies_active;
}

bool PSBrain::unarmed() {
    return this->loadedWeaponMask() == 0;
}

// Goal_IsComplete_C73C : l'ordre en cours est-il encore à exécuter
bool PSBrain::orderInProgress() {
    SCMissionActors *target = owner->target;
    std::vector<SPOT *> &spots = owner->mission->mission->mission_data.spots;
    switch (owner->current_command) {
    case OP_SET_OBJ_TAKE_OFF:
        return this->isRunning(BEHAVIOR_TAKEOFF) || owner->plane == nullptr || owner->plane->on_ground || !owner->taken_off;
    case OP_SET_OBJ_LAND:
        return last_finished_behavior != 0x12;
    case OP_SET_OBJ_FLY_TO_WP: {
        if (owner->plane == nullptr || owner->current_command_arg >= spots.size()) {
            return false;
        }
        Vector3D delta = spots[owner->current_command_arg]->position - owner->plane->position;
        delta.y = 0.0f;
        return delta.Length() > 500.0f;
    }
    case OP_SET_OBJ_DESTROY_TARGET:
    case OP_SET_OBJ_DEFEND_TARGET:
        return target != nullptr && !target->is_destroyed;
    case OP_SET_OBJ_DEFEND_AREA:
        return this->opposingCampAlive() == 0;
    case OP_SET_OBJ_FOLLOW_ALLY:
        return false;
    case OP_SET_OBJ_PATROL_POSITION:
        return true;
    default:
        return !owner->current_command_executed;
    }
}

// GroundAttack_PhaseDispatch_13C9B : le sol est-il au-dessus du point où sera l'avion dans 40 s en ligne droite
bool PSBrain::groundAhead() {
    Vector3D ahead = owner->plane->position + owner->plane->worldVelocity() * 40.0f;
    float ground = owner->plane->area->getY(ahead.x, ahead.z);
    return ground >= ahead.y;
}

int PSBrain::scoreGroundTarget(SCMissionActors *candidate) {
    RSEntity *entity = candidate->object->entity;
    float distance = (candidate->object->position - owner->plane->position).Length();
    int score = 5;
    if (!this->isFighter()) {
        score += 20;
    }
    if (entity->entity_type == EntityType::swpn && entity->swpn_data != nullptr && entity->swpn_data->weapons_round > 0 && distance < (float)entity->swpn_data->effective_range) {
        score += 20;
    }
    if (distance < 5000.0f) {
        score += 5;
    }
    if (candidate == ground_target) {
        score += 10;
    }
    if (candidate == owner->target) {
        score += 40;
    }
    return score;
}

int PSBrain::scoreAircraftTarget(SCMissionActors *candidate) {
    Vector3D delta = candidate->plane->position - owner->plane->position;
    float distance = delta.Length();
    int score = 0;
    if ((PSCombatClass)candidate->object->entity->combat_class == PS_COMBAT_CLASS_FIGHTER) {
        score += 25;
        if (distance < 2000.0f) {
            score += 10;
            if (this->headingBetween(candidate->plane->forward, -delta) < 30.0f) {
                score += 50;
            }
        }
    }
    PSBrain *other = dynamic_cast<PSBrain *>(candidate->brain);
    if (other != nullptr && other->isFleeing()) {
        score -= 25;
    }
    if (!this->isFighter()) {
        if (this->headingDelta(delta) > 90.0f) {
            score -= 50;
        }
        if ((PSCombatClass)owner->object->entity->combat_class != PS_COMBAT_CLASS_DIVE_BOMBER) {
            score -= 40;
        }
    } else if (candidate == this->playerActor()) {
        score += (std::max)(0, std::rand() % 10 - 5);
    }
    if (distance < 4000.0f) {
        score += 2;
    }
    if (distance < 45000.0f) {
        score += 2;
    }
    if (candidate == last_attacker) {
        score += 10;
    }
    if (candidate == air_target) {
        score += 15;
    }
    if (candidate == owner->target) {
        score += 25;
    }
    return score;
}

SCMissionActors *PSBrain::chooseTarget() {
    bool armed = static_cast<PSPlane *>(owner->plane)->hardpointForMask(119) >= 0;
    int best_score = -1000;
    SCMissionActors *best = nullptr;
    for (auto actor : owner->mission->actors) {
        if (actor == owner || actor->is_destroyed || (!actor->is_active && actor != owner->mission->player)) {
            continue;
        }
        if (actor->team_id == owner->team_id || actor->team_id == 0 || actor->object == nullptr || actor->object->entity == nullptr) {
            continue;
        }
        int score = 0;
        if (actor->object->entity->target_type == 2) {
            if (!armed) {
                continue;
            }
            score = this->scoreGroundTarget(actor);
        } else if (actor->plane != nullptr && !actor->plane->ejected) {
            if (this->pilotLevel() != 2 && this->headingDelta(actor->plane->position - owner->plane->position) > 140.0f) {
                continue;
            }
            score = this->scoreAircraftTarget(actor);
        } else {
            continue;
        }
        if (score > best_score) {
            best_score = score;
            best = actor;
        }
    }
    if (best == nullptr && owner->team_id == 255) {
        best = this->playerActor();
    }
    if (best != nullptr && best != air_target && best != ground_target) {
        printf("AI %s#%d choisit la cible %s#%d (note %d)\n", owner->actor_name.c_str(), owner->actor_id, best->actor_name.c_str(), best->actor_id, best_score);
    }
    return best;
}

// Bomb::start (STR1379.CPP) : classe kamikaze, ou ordre qui demande l'attaque suicide
bool PSBrain::suicideAttack(SCMissionActors *target) {
    return (PSCombatClass)owner->object->entity->combat_class == PS_COMBAT_CLASS_KAMIKAZE || (this->dive_target != nullptr && this->dive_target == target);
}

bool PSBrain::inFinalDive() {
    if (!this->behaviorRunning() || this->maneuverId() != 19) {
        return false;
    }
    return this->maneuverFor(19)->phase == 7;
}

bool PSPilot::limitElevation(float &e, float p) {
    PSBrain *brain = this->actor != nullptr ? dynamic_cast<PSBrain *>(this->actor->brain) : nullptr;
    if (brain != nullptr && brain->inFinalDive()) {
        return false;
    }
    return SCPilot::limitElevation(e, p);
}

bool PSBrain::groundOrderHolds() {
    if (owner->current_command != OP_SET_OBJ_DESTROY_TARGET || reaction_level == REACT_ENGAGED || (just_hit && this->canTargetAircraft())) {
        return false;
    }
    SCMissionActors *target = owner->target;
    if (target == nullptr || target->is_destroyed || target->object == nullptr || target->object->entity == nullptr || target->object->entity->target_type != 2) {
        return false;
    }
    PSPlane *plane = static_cast<PSPlane *>(owner->plane);
    return plane->hardpointForMask(119) >= 0 || this->suicideAttack(target);
}

void PSBrain::setCombatTarget(SCMissionActors *target) {
    air_target = nullptr;
    ground_target = nullptr;
    if (target == nullptr) {
        return;
    }
    if (target->object->entity->target_type == 2) {
        ground_target = target;
    } else {
        air_target = target;
    }
}

bool PSBrain::behaviorStateMachine() {
    if (this->behaviorRunning()) {
        this->decide("%s en cours", this->behaviorLabel().c_str());
        this->tickBehavior();
        return true;
    }
    if (designated_target != nullptr && designated_target->is_destroyed) {
        designated_target = nullptr;
    }
    if (designated_target != nullptr) {
        this->setCombatTarget(designated_target);
    } else if (this->groundOrderHolds()) {
        this->setCombatTarget(owner->target);
    } else {
        this->setCombatTarget(this->chooseTarget());
    }
    if (air_target == nullptr && ground_target == nullptr) {
        this->decide("aucune cible");
        return false;
    }
    bool won = this->runTournament();
    if (won) {
        this->decide("tournoi : ID %d (%s)", this->maneuverId(), tournament_scores);
    } else {
        this->decide("tournoi sans gagnant (%s)", tournament_scores);
    }
    return won;
}

// les ordres du script (Goal_ExecuteObjective_C9E4, cas 167) et les réactions passent par le GOAL 4 de Pacific Strike
bool PSBrain::combatStep(bool ground_allowed) {
    return this->behaviorStateMachine();
}

// plancher de hauteur selon le niveau du pilote [entité+178] (word_7C804 : 250, 200, 150 m)
float PSBrain::levelFloor() {
    static const float floor_by_level[3] = {
        250.0f,
        200.0f,
        150.0f
    };
    return floor_by_level[this->pilotLevel()];
}

// AI_TopLevelThink_B0C4 : réflexes 14 et 15 avant le reste de la réflexion, même si un comportement tourne
void PSBrain::topLevelThink() {
    if (this->pacificReflexes()) {
        return;
    }
    SCAIBrain::topLevelThink();
}

// les réflexes de Strike Commander (manœuvres 14 et 15 de SCAIBrain) sont remplacés par pacificReflexes
bool PSBrain::runReflexes() {
    return false;
}

// AI_TopLevelThink_B0C4 : sous 1000 m, hors attaque au sol, sol devant (40 s en ligne droite) : nœud 14 ; sinon
// décrochage : nœud 15. Le comportement en cours est abandonné et la réflexion s'arrête pour ce tick.
bool PSBrain::pacificReflexes() {
    if (owner->plane->on_ground || owner->plane->ejected) {
        return false;
    }
    float height = owner->plane->y - owner->plane->groundlevel;
    int id = 0;
    if (height < 1000.0f && !(this->maneuverId() == 19 && this->behaviorRunning()) && this->groundAhead()) {
        id = 14;
    } else if (this->stallCondition()) {
        id = 15;
    }
    if (id == 0) {
        return false;
    }
    if (this->maneuverId() == id && this->behaviorRunning()) {
        current->timer = id == 14 ? 4.0f : 8.0f;
        this->tickManeuver();
    } else {
        printf("AI %s#%d reflexe %d : hauteur %.0f m, vitesse %.0f m/s, assiette %.0f, vitesse verticale %.1f\n", owner->actor_name.c_str(), owner->actor_id, id, height, owner->plane->worldVelocity().Length(), owner->pilot->NosePitch(), owner->plane->worldVelocity().y);
        this->abandonBehavior();
        this->startRecovery(id);
    }
    this->decide("reflexe %d", id);
    return true;
}

// sub_A215 : monte plus lentement que le champ 24 du JDYN
bool PSBrain::stallCondition() {
    float speed = owner->plane->worldVelocity().Length();
    return (float)owner->object->entity->jdyn->ai_speed_min > speed && owner->pilot->NosePitch() > 0.0f;
}

// sub_10B1B / sub_10BD2 (fonctions pas encore nommées) : lancement des nœuds 14 (4 s) et 15 (8 s), puis le tick
void PSBrain::startRecovery(int id) {
    uint8_t level = id == 14 ? REACT_GROUND_AVOID : REACT_STALL_RECOVERY;
    this->applyManeuver(id, nullptr, level);
    reaction_level = level;
    current->timer = id == 14 ? 4.0f : 8.0f;
    this->tickManeuver();
}

// sub_A58C (fonction pas encore nommée) : réplique 9 envoyée même en silence radio, puis éjection
void PSBrain::ejectPilot() {
    bool talkative = owner->talkative;
    owner->talkative = true;
    owner->setMessage(9);
    owner->talkative = talkative;
    owner->plane->ejected = true;
    owner->plane->object->alive = false;
    printf("AI %s#%d s'ejecte (hauteur %.0f m, serieusement endommage)\n", owner->actor_name.c_str(), owner->actor_id, owner->plane->y - owner->plane->groundlevel);
}

// Math_HeadingDelta_A41D : écart de cap horizontal entre deux vecteurs, en degrés (0 à 180)
float PSBrain::headingBetween(Vector3D a, Vector3D b) {
    return std::fabs(signed180(a.Azimuth() - b.Azimuth()));
}

// byte_7C7FB : valeur de manche des manœuvres 5 et 6 selon le niveau du pilote (14, 15, 16)
int PSBrain::combatStick() {
    static const int stick_by_level[3] = {
        14,
        15,
        16
    };
    return stick_by_level[this->pilotLevel()];
}

// sub_FBE7 (fonction pas encore nommée) : collision à moins de 50 m (même camp) ou 25 m (ennemi), ou passage à moins de
// 50 m dans les 4 s ; sub_BD4C : évitement = écart × vitesse de l'autre × 4, sans descendre sous 600 m d'altitude,
// puis le nœud 20 pendant 2 s
bool PSBrain::collisionCourse(SCMissionActors *other) {
    Vector3D away = owner->plane->position - other->plane->position;
    float distance = away.Length();
    Vector3D other_velocity = other->plane->worldVelocity();
    Vector3D closing = other_velocity - owner->plane->worldVelocity();
    float closing_speed = closing.Length();
    float immediate = other->team_id == owner->team_id ? 50.0f : 25.0f;
    bool collision = distance < immediate;
    if (!collision && closing_speed > 0.0f) {
        float angle = closing.AngleBetween(away);
        if (angle < 90.0f) {
            float miss = distance * sinf(degreeToRad(angle));
            float along = distance * cosf(degreeToRad(angle));
            collision = miss < 50.0f && along <= 4.0f * closing_speed;
        }
    }
    if (!collision) {
        return false;
    }
    Vector3D side = Vector3D::Cross(away, other_velocity * 4.0f);
    if (owner->plane->y < 600.0f && side.y < 0.0f) {
        side.y = 0.0f;
    }
    this->abandonBehavior();
    SCManeuverSteer *steer = static_cast<SCManeuverSteer *>(this->maneuverFor(20));
    steer->segment = side;
    steer->segment_timer = 2.0f;
    this->applyManeuver(20, nullptr, REACT_COLLISION);
    reaction_level = REACT_COLLISION;
    printf("AI %s#%d evitement de collision avec %s#%d, d %.0f m, seuil %.0f m\n", owner->actor_name.c_str(), owner->actor_id, other->actor_name.c_str(), other->actor_id, distance, immediate);
    this->tickManeuver();
    return true;
}

// sub_10839 (fonction pas encore nommée) : celui de SCAIBrain, avec la vitesse voulue = champ 23 du JDYN tant que le
// pilote automatique n'est pas engagé
void PSBrain::tickNavigation() {
    nav.timer -= TICK_DURATION;
    owner->pilot->target_waypoint = nav.point;
    if (!owner->pilot->autopilotActive()) {
        this->speedThrottle((float)owner->object->entity->jdyn->ai_speed_max);
        if (std::fabs(owner->pilot->NosePitch()) < 15.0f) {
            owner->pilot->engageAutopilot(nav.point, nav.velocity);
        } else {
            owner->pilot->SetPitchCommand(0.0f, 5.0f);
        }
    }
    nav.reached = owner->pilot->autopilotReached();
    if (nav.timer < 0.0f || nav.reached) {
        owner->pilot->disengageAutopilot();
        this->endBehavior(BEHAVIOR_NAVIGATION, true);
    }
}

// GroundAttack_CanEngage_137A1 : la cible au sol, sinon celle de l'ordre du script si elle est au sol
SCMissionActors *PSBrain::groundAttackTarget() {
    if (ground_target != nullptr && !ground_target->is_destroyed) {
        return ground_target;
    }
    SCMissionActors *target = owner->target;
    if (target != nullptr && !target->is_destroyed && target->object != nullptr && target->object->entity != nullptr && target->object->entity->target_type == 2) {
        return target;
    }
    return nullptr;
}

void PSBrain::fireHardpoint(int hardpoint, SCMissionActors *target) {
    if (hardpoint < 0) {
        return;
    }
    PlaneFireEvent fire;
    fire.plane = owner->plane;
    fire.hardpoint = hardpoint;
    fire.target = target;
    fire.mission = owner->mission;
    MessageBus::getInstance().publish(std::make_unique<PlaneFireEvent>(fire));
}

// la fabrique de Pacific Strike (Pilot::makeControl d'OV7310) ; les autres numéros (20 : évitement de collision) sont
// ceux de Strike Commander
SCManeuver *PSBrain::makeManeuver(int id) {
    switch (id) {
        case 3:
            return new PSManeuverJink(this);
        case 4:
            return new PSManeuverClimbAway(this);
        case 5:
            return new PSManeuverImmelmann(this);
        case 6:
            return new PSManeuverSplitS(this);
        case 7:
            return new PSManeuverFollow(this);
        case 14:
            return new PSManeuverGroundAvoid(this);
        case 15:
            return new PSManeuverStallRecovery(this);
        case 19:
            return new PSManeuverGroundAttack(this);
        case 22:
            return new PSManeuverGunAttack(this);
        default:
            return SCAIBrain::makeManeuver(id);
    }
}

// Pilot::loadProfile d'OV7310 : 19, 22, 14, 15 et 7 aux 5 premières places (poids 0), puis les manœuvres 3 à 6 du MVRS avec
// leur poids ; les autres numéros ne prennent pas de place ; 10 places au plus
void PSBrain::loadManeuvers() {
    if (maneuvers_loaded) {
        return;
    }
    maneuvers_loaded = true;
    static const int fixed_ids[5] = {
        19,
        22,
        14,
        15,
        7
    };
    for (int i = 0; i < 5; i++) {
        slots.push_back(SCManeuverSlot{this->makeManeuver(fixed_ids[i]), 0});
    }
    for (auto &entry : owner->profile->ai.mvrs) {
        if (slots.size() >= 10) {
            break;
        }
        if (entry.node_id < 3 || entry.node_id > 6) {
            continue;
        }
        slots.push_back(SCManeuverSlot{this->makeManeuver(entry.node_id), entry.value});
    }
    std::string list;
    for (auto &slot : slots) {
        list += std::to_string(slot.maneuver->id) + ":" + std::to_string(slot.weight) + " ";
    }
    printf("AI %s#%d places du tirage (numero:poids) %s\n", owner->actor_name.c_str(), owner->actor_id, list.c_str());
}

// le tirage de Pacific Strike ne fait pas de tick à l'image du démarrage : les manœuvres qui en font un le font dans leur
// démarrage
bool PSBrain::tickOnTournamentStart() {
    return false;
}

// les regles de la radio de Strike Commander (SCAIBrain::say) ne sont pas etablies pour Pacific Strike : le message part tel quel
bool PSBrain::say(uint8_t message, bool urgent) {
    return owner->setMessage(message);
}

// les evenements radio de Strike Commander ne sont pas etablis pour ce jeu
void PSBrain::noteHit(SCSimulatedObject *weapon, SCMissionActors *shooter) {
}

void PSBrain::radioEvents() {
}

void PSBrain::abandonPlane(float damage) {
    SCMissionActors *player = this->playerActor();
    if (player != nullptr && player->team_id == owner->team_id) {
        this->say(9, true);
    }
    printf("AI %s#%d ejects (damage %.0f%%)\n", owner->actor_name.c_str(), owner->actor_id, damage * 100.0f);
    owner->plane->ejected = true;
    owner->plane->object->alive = false;
}
