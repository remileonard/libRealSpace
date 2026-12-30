#include "precomp.h"
#include "SCAIBrain.h"
#include "SCManeuvers.h"

float SCAIBrain::referenceSpeed() {
    return owner->pilot->ReferenceSpeed();
}

// AI_InterceptSpeedControlLaw_5F9B : vitesse de la cible le long de mon nez (au moins la minimale) ; au-dela du seuil,
// vers la maximale selon la distance le long du nez (pleine a seuil + 3000 m) ; en deca, vers dword_72039
void SCAIBrain::interceptSpeed(SCMissionActors *target, float threshold) {
    JDYN *jdyn = owner->object->entity->jdyn;
    Vector3D nose = owner->plane->forward;
    Vector3D target_velocity = target->plane->worldVelocity();
    float closing = (std::max)(target_velocity.DotProduct(&nose), (float) jdyn->ai_speed_min);
    Vector3D delta = target->plane->position - owner->plane->position;
    float along = std::fabs(delta.DotProduct(&nose));
    float wanted;
    if (along > threshold) {
        float maximum = (float) jdyn->ai_speed_max;
        wanted = maximum > closing ? closing + (std::min)((along - threshold) / 3000.0f, 1.0f) * (maximum - closing) : maximum;
    } else {
        float reference = this->referenceSpeed();
        wanted = (closing - reference) * along / threshold + reference;
    }
    this->speedThrottle(wanted);
}

// AI_ManeuverSolution_Major : recalage de visee au canon ; W (direction de tir) = mon nez
bool SCAIBrain::gunSnap(SCMissionActors *target) {
    SCPilot *pilot = owner->pilot;
    Vector3D nose = owner->plane->forward;
    Vector3D direction = target->plane->position - owner->plane->position;
    float distance = direction.Length();
    direction.Normalize();
    float e = direction.Elevation() - nose.Elevation();
    float h = nose.Azimuth() - direction.Azimuth();
    float error = sqrtf(e * e + h * h);
    int roll_draw = 1 + std::rand() % 6 + std::rand() % 6 + std::rand() % 6;
    bool skilled = owner->profile->ai.atrb.AA >= roll_draw;
    float bearing = pilot->BearingToRef(direction);
    float window = (std::max)(7.0f * cosf(degreeToRad(std::fabs(bearing) / 4.0f)), 1.0f);
    if (!(std::fabs(h) < window && std::fabs(e) < window && distance < owner->mission->intel.range_gun && skilled)) {
        return error == 0.0f;
    }
    // nez <- nez + D - W (= D), Matrix_OrthonormalizeKeepRow1_57660
    Vector3D span(owner->plane->ptw.v[0][0], owner->plane->ptw.v[0][1], owner->plane->ptw.v[0][2]);
    PlaneAttitudeEvent event;
    event.plane = owner->plane;
    SCPilot::AttitudeFromAxes(direction, span, event.yaw, event.pitch, event.roll);
    MessageBus::getInstance().publish(std::make_unique<PlaneAttitudeEvent>(event));
    // roulis : vers la cible si |h| > fenetre / 2, sinon ailes a plat ; pas borne a JDYN+0x71 / 4 * dt
    float bank = std::fabs(h) > window / 2.0f ? bearing : -pilot->BankAngle();
    float step = (float) owner->object->entity->jdyn->max_turn_rate_dps / 4.0f * TICK_DURATION;
    if (std::fabs(bank) >= step) {
        bank = bank > 0.0f ? bank - step : bank + step;
    }
    pilot->CmdRollTo(bank, 5.0f);
    pilot->CmdPitchStick(0.0f);
    return true;
}

// AI_InterceptDispatcher_6F5C
bool SCAIBrain::interceptDispatcher(SCMissionActors *target) {
    this->interceptSpeed(target, owner->mission->intel.range_gun / 4.0f);
    if (this->gunSnap(target)) {
        return true;
    }
    return owner->pilot->CmdGuidance(target->plane->position - owner->plane->position);
}

float SCAIBrain::floorAltitude() {
    return owner->plane->groundlevel + 200.0f;
}

bool SCAIBrain::tooSlow() {
    return owner->plane->wing_stall > 0 || owner->plane->indicatedAirspeed() <= this->referenceSpeed();
}

bool SCAIBrain::tooLow() {
    return owner->plane->y < owner->plane->groundlevel + 4.0f * 200.0f;
}

int SCAIBrain::decisionWeight() {
    int value = owner->object->entity->jdyn->ai_decision_weight;
    if (value >= 2) {
        return (value - 2) * 3 / 2 + 3;
    }
    return -((2 - value) * 3 / 2 + 3);
}

void SCAIBrain::buildCombatContext(SCMissionActors *target) {
    JDYN *jdyn = owner->object->entity->jdyn;
    ctx.aircraft = owner->plane != nullptr;
    Vector3D own_velocity = owner->plane->worldVelocity();
    ctx.my_speed = own_velocity.Length();
    ctx.cruise = (float) jdyn->ai_speed_cruise;
    ctx.min_speed = (float) jdyn->ai_speed_min;
    ctx.ias = owner->plane->indicatedAirspeed();
    ctx.target = target;
    ctx.behind = false;
    ctx.head_on = false;
    if (target == nullptr || target->plane == nullptr) {
        ctx.dist = 0.0f;
        return;
    }
    Vector3D forward = owner->plane->forward;
    Vector3D target_velocity = target->plane->worldVelocity();
    ctx.D = target->plane->position - owner->plane->position;
    ctx.dist = ctx.D.Length();
    ctx.future_rel = (target->plane->position + target_velocity * 3.0f) - (owner->plane->position + own_velocity * 3.0f);
    ctx.nose_angle = forward.AngleBetween(ctx.D);
    ctx.future_angle = forward.AngleBetween(ctx.future_rel);
    ctx.target_vel_angle = ctx.D.AngleBetween(target_velocity);
    ctx.aspect = 180.0f - ctx.target_vel_angle;
    ctx.target_speed = target_velocity.Length();
    ctx.side = signed180(forward.Azimuth() - ctx.D.Azimuth());
    Vector3D direction = ctx.D;
    direction.Normalize();
    float los_speed = std::fabs(target_velocity.x * direction.x + target_velocity.y * direction.y + target_velocity.z * direction.z);
    bool close = ctx.dist < 3.0f * los_speed;
    if (ctx.nose_angle >= 100.0f && (ctx.future_angle <= 80.0f || (ctx.aspect < 50.0f && close))) {
        ctx.behind = true;
    } else if (ctx.nose_angle <= 60.0f && ctx.aspect < 60.0f && close) {
        ctx.head_on = true;
    }
}

// la fabrique des manœuvres de Strike Commander (Pilot::makeControl) ; 8 à 12, 21 et les numéros inconnus : la manœuvre sans
// effet de la classe de base
SCManeuver *SCAIBrain::makeManeuver(int id) {
    switch (id) {
        case 1:
            return new SCManeuverReacquire(this);
        case 2:
            return new SCManeuverBreak(this);
        case 3:
            return new SCManeuverJink(this);
        case 4:
            return new SCManeuverDefensiveTurn(this);
        case 5:
            return new SCManeuverVerticalReversal(this);
        case 6:
            return new SCManeuverSplitS(this);
        case 7:
            return new SCManeuverPursuit(this);
        case 13:
            return new SCManeuverZoomClimb(this);
        case 14:
            return new SCManeuverGroundAvoid(this);
        case 15:
            return new SCManeuverStallRecovery(this);
        case 16:
            return new SCManeuverRegainSpeed(this);
        case 19:
            return new SCManeuverGroundAttack(this);
        case 20:
            return new SCManeuverSteer(this);
        default:
            return new SCManeuver(this, id);
    }
}

// la note d'une manœuvre par son numéro (réflexes, ordres, débogueur) : celle de son objet
int SCAIBrain::checkManeuver(int id, SCMissionActors *target) {
    return this->maneuverFor(id)->check(target);
}

// début commun du démarrage d'une manœuvre
void SCAIBrain::beginManeuver(SCManeuver *chosen, SCMissionActors *target, uint8_t level) {
    chosen->target = target;
    chosen->level = level;
    chosen->timer = 2.0f;
    chosen->phase = 0;
    chosen->end_reason = "";
    owner->pilot->disengageAutopilot();
    this->pushBehavior(BEHAVIOR_MANEUVER);
    this->buildCombatContext(target);
}

// début commun du tick de la manœuvre en cours ; rend vrai si la cible est là
bool SCAIBrain::beginManeuverTick() {
    SCPilot *pilot = owner->pilot;
    pilot->BeginManual();
    current->timer -= TICK_DURATION;
    SCMissionActors *target = current->target;
    bool has_target = target != nullptr && target->plane != nullptr && !target->is_destroyed;
    this->buildCombatContext(has_target ? target : nullptr);
    if (has_target) {
        pilot->target_waypoint = target->plane->position;
    }
    return has_target;
}

// fin commune du tick : fin de la manœuvre, ou trace toutes les 25 images
bool SCAIBrain::finishManeuverTick(bool running) {
    SCPilot *pilot = owner->pilot;
    if (!running) {
        this->endManeuver(true);
        pilot->ClearGuidance();
    } else if (debug_ticks % 25 == 0) {
        printf("AI %s#%d maneuver %d phase=%d timer=%.1f bank=%.0f pitch=%.0f\n", owner->actor_name.c_str(), owner->actor_id, current->id, current->phase, current->timer, pilot->BankAngle(), pilot->NosePitch());
    }
    return running;
}

int SCAIBrain::maneuverId() {
    return current != nullptr ? current->id : 0;
}

bool SCAIBrain::tickOnTournamentStart() {
    return true;
}

// la table des places du tirage, construite une fois : les 8 manœuvres fixes avec un poids 0, puis le chunk MVRS du profil
// (le poids d'une manœuvre fixe est remplacé, une autre manœuvre ajoute une place, 25 places au plus)
void SCAIBrain::loadManeuvers() {
    if (maneuvers_loaded) {
        return;
    }
    maneuvers_loaded = true;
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
    for (int i = 0; i < 8; i++) {
        slots.push_back(SCManeuverSlot{this->makeManeuver(fixed_ids[i]), 0});
    }
    for (auto &entry : owner->profile->ai.mvrs) {
        // Pilot::loadProfile : la lecture s'arrête à la 25e place, poids des manœuvres fixes compris
        if (slots.size() >= 25) {
            break;
        }
        bool fixed = false;
        for (int i = 0; i < 8; i++) {
            if (fixed_ids[i] == entry.node_id) {
                slots[i].weight = entry.value;
                fixed = true;
            }
        }
        if (!fixed) {
            slots.push_back(SCManeuverSlot{this->makeManeuver(entry.node_id), entry.value});
        }
    }
    std::string list;
    for (auto &slot : slots) {
        list += std::to_string(slot.maneuver->id) + ":" + std::to_string(slot.weight) + " ";
    }
    printf("AI %s#%d places du tirage (numero:poids) %s\n", owner->actor_name.c_str(), owner->actor_id, list.c_str());
}

// la manœuvre d'un numéro : la première place qui le porte, sinon une manœuvre gardée à part (réflexes, ordres, débogueur)
SCManeuver *SCAIBrain::maneuverFor(int id) {
    this->loadManeuvers();
    for (auto &slot : slots) {
        if (slot.maneuver->id == id) {
            return slot.maneuver;
        }
    }
    for (SCManeuver *extra : extra_maneuvers) {
        if (extra->id == id) {
            return extra;
        }
    }
    SCManeuver *made = this->makeManeuver(id);
    extra_maneuvers.push_back(made);
    printf("AI %s#%d manoeuvre %d hors du tirage\n", owner->actor_name.c_str(), owner->actor_id, id);
    return made;
}

bool SCAIBrain::runTournament() {
    tournament_scores[0] = '\0';
    this->loadManeuvers();
    int best = -1000;
    SCManeuver *best_maneuver = nullptr;
    for (auto &slot : slots) {
        int score = slot.maneuver->check(air_target);
        if (score == 0) {
            continue;
        }
        int total = score + slot.weight + ((std::rand() & 1) ? 1 : -1);
        size_t used = strlen(tournament_scores);
        snprintf(tournament_scores + used, sizeof(tournament_scores) - used, "%s%d:%d", used > 0 ? " " : "", slot.maneuver->id, total);
        // pickManoeuvre : le meilleur provisoire dépassé et les manœuvres battues repartent de 0
        if (total > best) {
            if (best_maneuver != nullptr) {
                best_maneuver->uses = 0;
            }
            best = total;
            best_maneuver = slot.maneuver;
        } else {
            slot.maneuver->uses = 0;
        }
    }
    if (best_maneuver == nullptr) {
        return false;
    }
    this->startManeuver(best_maneuver, air_target, REACT_NONE);
    printf("AI %s#%d maneuver %d wins (score %d) candidates %s\n", owner->actor_name.c_str(), owner->actor_id, best_maneuver->id, best, tournament_scores);
    if (!this->tickOnTournamentStart()) {
        return true;
    }
    return this->tickManeuver();
}

void SCAIBrain::applyManeuver(int id, SCMissionActors *target, uint8_t level) {
    this->startManeuver(this->maneuverFor(id), target, level);
}

// pilot->ctrl = this du jeu : la manœuvre devient la manœuvre en cours, puis démarre
void SCAIBrain::startManeuver(SCManeuver *chosen, SCMissionActors *target, uint8_t level) {
    current = chosen;
    chosen->start(target, level);
}

void SCAIBrain::endManeuver(bool finished) {
    if (current == nullptr) {
        return;
    }
    printf("AI %s#%d maneuver %d ends (%s, %s)\n", owner->actor_name.c_str(), owner->actor_id, current->id, finished ? "finie" : "abandonnee", current->end_reason);
    if (current->level != REACT_NONE && reaction_level == current->level) {
        reaction_level = REACT_NONE;
    }
    if (current->id == 19) {
        this->resetGroundAttack(finished);
    }
    last_finished_behavior = current->id;
    current = nullptr;
    this->endBehavior(BEHAVIOR_MANEUVER, finished);
}

void SCAIBrain::maneuverSpeed(float wanted) {
    float speed = owner->plane->worldVelocity().Length();
    SCMissionActors *target = current != nullptr ? current->target : nullptr;
    if (target != nullptr && target->plane != nullptr) {
        if (ctx.dist < 1800.0f) {
            wanted = wanted * (3600.0f - ctx.dist) / 1800.0f;
        }
        if (this->skillCheck(owner->profile->ai.atrb.FL, 0) && speed <= ctx.target_speed) {
            wanted = wanted / 2.0f;
        }
    } else {
        wanted = (float) owner->object->entity->jdyn->ai_speed_cruise;
    }
    this->speedThrottle(wanted);
}

// AI_ThrottleController_6250 : e = (vitesse voulue - ma vitesse) / 5 ; e >= 5 -> cran 10, e <= -5 -> cran -1,
// sinon cran = arrondi(e + 5)
void SCAIBrain::speedThrottle(float wanted) {
    float error = (wanted - owner->plane->worldVelocity().Length()) / 5.0f;
    float notch = error >= 5.0f ? 10.0f : error > -5.0f ? error + 5.0f : -1.0f;
    int command = (int) (notch < 0.0f ? floorf(notch - 0.5f) : floorf(notch + 0.5f));
    owner->pilot->CmdThrottle(std::clamp(command, -1, 10));
}

bool SCAIBrain::ejectDecision(int mode) {
    float current = 0.0f;
    float initial = 0.0f;
    for (auto &system : owner->object->entity->sysm) {
        auto health_system = owner->plane->system_health.find(system.first);
        for (auto &sub_system : system.second) {
            initial += (float) sub_system.second;
            if (health_system != owner->plane->system_health.end() && health_system->second.find(sub_system.first) != health_system->second.end()) {
                current += (float) health_system->second[sub_system.first];
            } else {
                current += (float) sub_system.second;
            }
        }
    }
    float damage = initial > 0.0f ? 1.0f - current / initial : 0.0f;
    bool stalled = owner->plane->wing_stall > 0;
    bool eject = damage > 0.8f || (mode == 2 && stalled) || (mode == 1 && stalled && owner->plane->y < this->floorAltitude());
    if (!eject) {
        return false;
    }
    this->abandonPlane(damage);
    return true;
}

void SCAIBrain::abandonPlane(float damage) {
    if (owner->object->entity->eject_seat.empty()) {
        this->say(10, true);
        return;
    }
    owner->mission->ejectPilot(owner);
    this->say(9, true);
    printf("AI %s#%d ejects (damage %.0f%%)\n", owner->actor_name.c_str(), owner->actor_id, damage * 100.0f);
    owner->plane->ejected = true;
    owner->plane->object->alive = false;
}

bool SCAIBrain::tickSegment(Vector3D direction, float &segment_timer) {
    owner->pilot->CmdThrottle(10);
    owner->pilot->CmdGuidance(direction);
    segment_timer -= TICK_DURATION;
    return segment_timer > 0.0f;
}

bool SCAIBrain::tickManeuver() {
    if (current == nullptr) {
        return false;
    }
    return current->update();
}

bool SCAIBrain::runReflexes() {
    if (this->maneuverId() != 0 || owner->plane->on_ground || owner->pilot->autopilotActive()) {
        return false;
    }
    if (reaction_level <= REACT_STALL_RECOVERY && this->checkManeuver(15, nullptr) > 0) {
        this->applyManeuver(15, nullptr, REACT_STALL_RECOVERY);
        reaction_level = REACT_STALL_RECOVERY;
        printf("AI %s#%d stall recovery reflex\n", owner->actor_name.c_str(), owner->actor_id);
        this->tickManeuver();
        return true;
    }
    if (reaction_level <= REACT_GROUND_AVOID && this->checkManeuver(14, nullptr) > 0) {
        this->applyManeuver(14, nullptr, REACT_GROUND_AVOID);
        reaction_level = REACT_GROUND_AVOID;
        printf("AI %s#%d ground avoid reflex\n", owner->actor_name.c_str(), owner->actor_id);
        this->tickManeuver();
        return true;
    }
    return false;
}

// AI_ScanCollisionThreats_DF99 : evitement de collision avec tous les avions, amis compris (niveau 3)
bool SCAIBrain::scanCollisionThreats() {
    if (this->behaviorRunning()) {
        if (reaction_level == REACT_COLLISION) {
            this->tickBehavior();
            return true;
        }
        return false;
    }
    if (reaction_level == REACT_COLLISION) {
        reaction_level = REACT_NONE;
    }
    for (auto actor : owner->mission->actors) {
        if (actor == owner || actor->plane == nullptr || actor->is_destroyed || actor->object->entity->target_type != 1) {
            continue;
        }
        if (this->collisionCourse(actor)) {
            return true;
        }
    }
    return false;
}

// AI_CollisionCourseTest_DD21 : a moins de 80 m, ou passage a moins de 80 m dans les 4 s
bool SCAIBrain::collisionCourse(SCMissionActors *other) {
    Vector3D away = owner->plane->position - other->plane->position;
    float distance = away.Length();
    Vector3D other_velocity = other->plane->worldVelocity();
    Vector3D closing = other_velocity - owner->plane->worldVelocity();
    float closing_speed = closing.Length();
    bool collision = distance < 80.0f;
    if (!collision && closing_speed > 0.0f) {
        float angle = closing.AngleBetween(away);
        if (angle < 90.0f) {
            float miss = distance * sinf(degreeToRad(angle));
            float along = distance * cosf(degreeToRad(angle));
            collision = miss < 80.0f && along <= 4.0f * closing_speed;
        }
    }
    if (!collision) {
        return false;
    }
    // AI_ProximityGeometricWarning_315B : ecart perpendiculaire a la visee et a sa trajectoire a 4 s,
    // score ID20 nul (< 5) -> vecteur inverse ; quasi nul -> Utility_Helper_55DB4 (5, 5, 1000) en axes asm
    Vector3D side = -Vector3D::Cross(away, other_velocity * 4.0f);
    if (side.Length() < 1.0f) {
        side = Vector3D(5.0f, 1000.0f, -5.0f);
    }
    this->abandonBehavior();
    SCManeuverSteer *steer = static_cast<SCManeuverSteer *>(this->maneuverFor(20));
    steer->segment = side;
    steer->segment_timer = 2.0f;
    this->applyManeuver(20, nullptr, REACT_COLLISION);
    reaction_level = REACT_COLLISION;
    printf("AI %s#%d collision avoidance with %s d=%.0f\n", owner->actor_name.c_str(), owner->actor_id, other->actor_name.c_str(), distance);
    this->tickManeuver();
    return true;
}

// pilotThink (bloc d'engagement, STR0814) : hors réaction, si gunThreat désigne un ennemi, la manœuvre en cours est remise à
// zéro et la manœuvre fixe 4 part pour 3 s contre la cible d'attaque (le dernier attaquant devient la cible d'attaque s'il
// n'y en a pas) ; le verrou engaged ne retombe que quand plus aucune manœuvre ne tourne
void SCAIBrain::incomingThreatWarning() {
    if (threat_alerted) {
        if (this->maneuverId() == 0) {
            threat_alerted = false;
            printf("AI %s#%d alerte de menace : verrou retombe (aucune manoeuvre)\n", owner->actor_name.c_str(), owner->actor_id);
        }
        return;
    }
    if (owner->plane->on_ground || reaction_level > REACT_ENGAGED || owner->pilot->autopilotActive()) {
        return;
    }
    SCMissionActors *foe = this->gunThreat();
    if (foe == nullptr) {
        return;
    }
    if (air_target == nullptr && last_attacker != nullptr) {
        air_target = last_attacker;
    }
    this->endManeuver(false);
    this->applyManeuver(4, air_target, REACT_NONE);
    current->timer = 3.0f;
    this->decide("alerte de menace : ID 4 contre %s", air_target != nullptr ? air_target->actor_name.c_str() : "?");
    threat_alerted = true;
    printf("AI %s#%d threat warning from %s: defensive turn against %s (3 s)\n", owner->actor_name.c_str(), owner->actor_id, foe->actor_name.c_str(), air_target != nullptr ? air_target->actor_name.c_str() : "none");
}

// gunThreat (STR04F8, 0x5392) : habileté de 14 et plus et jet d'habileté ; l'ennemi examiné est la cible d'attaque, sinon le
// dernier attaquant ; il a le canon sélectionné, je suis à portée de canon et sa ligne de tir passe à moins de 6 fois ma
// taille apparente (atan(rayon / distance))
SCMissionActors *SCAIBrain::gunThreat() {
    int skill = owner->profile->ai.atrb.FL;
    if (skill <= 13 || !this->skillCheck(skill, 0)) {
        return nullptr;
    }
    SCMissionActors *foe = nullptr;
    if (air_target != nullptr && air_target->team_id != owner->team_id) {
        foe = air_target;
    } else if (last_attacker != nullptr && last_attacker->team_id != owner->team_id) {
        foe = last_attacker;
    }
    if (foe == nullptr || foe->plane == nullptr || foe->is_destroyed || !this->gunSelected(foe)) {
        return nullptr;
    }
    Vector3D rel = owner->plane->position - foe->plane->position;
    float distance = rel.Length();
    if (distance > owner->mission->intel.range_gun) {
        return nullptr;
    }
    float angle = foe->plane->forward.AngleBetween(rel);
    float limit = 90.0f;
    if (distance > 0.0f) {
        limit = radToDegree(atanf(owner->object->entity->model_radius / distance));
    }
    if (angle > 6.0f * limit) {
        return nullptr;
    }
    printf("AI %s#%d gunThreat : %s canon braque, d %.0f m, angle %.1f <= %.1f\n", owner->actor_name.c_str(), owner->actor_id, foe->actor_name.c_str(), distance, angle, 6.0f * limit);
    return foe;
}

// le poste sélectionné de l'ennemi est le canon : l'arme choisie par son cerveau (IA), le point d'emport sélectionné (joueur)
bool SCAIBrain::gunSelected(SCMissionActors *foe) {
    if (foe == owner->mission->player) {
        SCWeaponLoadoutHardPoint *station = foe->plane->weaps_load[foe->plane->selected_weapon];
        return station != nullptr && station->objct != nullptr && station->objct->wdat != nullptr && station->objct->wdat->weapon_id == ID_20MM;
    }
    return foe->brain != nullptr && foe->brain->weapon_mask == 0x800;
}
