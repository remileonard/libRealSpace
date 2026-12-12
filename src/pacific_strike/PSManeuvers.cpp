//
//  PSManeuvers.cpp
//  libRealSpace
//
#include "../strike_commander/precomp.h"
#include "PSBrain.h"
#include "PSEntity.h"
#include "PSPlane.h"
#include "PSManeuvers.h"

PSManeuver::PSManeuver(PSBrain *brain, int id) : SCManeuver(brain, id) {
    this->ps = brain;
}

PSManeuverFollow::PSManeuverFollow(PSBrain *brain) : PSManeuver(brain, 7) {
}

// sub_A1A8 (fonction pas encore nommée), note du nœud 7 : 5 si la cible est un avion
int PSManeuverFollow::check(SCMissionActors *target) {
    if (target == nullptr || target->plane == nullptr || target->is_destroyed) {
        return 0;
    }
    return 5;
}

// MVRS_ID7_ApplyFollowLeader_108DD : vers le chef, 2 s
void PSManeuverFollow::start(SCMissionActors *target, uint8_t level) {
    this->ps->beginManeuver(this, target, level);
    if (target == nullptr || target->plane == nullptr) {
        return;
    }
    SCMissionActors *leader = target;
    SCMissionActors *owner = this->ps->owner;
    this->timer = 2.0f;
    owner->pilot->BeginManual();
    Vector3D direction = leader->plane->position - owner->plane->position;
    int distance = (int)direction.Length();
    float leader_speed = leader->plane->worldVelocity().Length();
    float wanted = (float)owner->object->entity->jdyn->ai_speed_max;
    if ((int)this->ps->headingDelta(direction) < 30) {
        if (2000 / 3 > distance && this->ps->pilotLevel() != 0) {
            wanted = leader_speed;
        } else {
            wanted = leader_speed + 30.0f;
        }
    }
    owner->pilot->target_waypoint = leader->plane->position;
    owner->pilot->CmdGuidance(direction);
    this->ps->speedThrottle(wanted);
    printf("AI %s#%d manoeuvre 7 vers %s#%d : distance %d m, chef %.0f m/s, vitesse voulue %.0f m/s\n", owner->actor_name.c_str(), owner->actor_id, leader->actor_name.c_str(), leader->actor_id, distance, leader_speed, wanted);
}

// MVRS_ID7_TickFollowLeader_109A4
bool PSManeuverFollow::update() {
    SCMissionActors *owner = this->ps->owner;
    this->timer -= SCAIBrain::TICK_DURATION;
    SCMissionActors *leader = this->target;
    if (leader != nullptr && leader->plane != nullptr) {
        owner->pilot->BeginManual();
        Vector3D direction = leader->plane->position - owner->plane->position;
        int distance = (int)direction.Length();
        float leader_speed = leader->plane->worldVelocity().Length();
        float wanted = (float)owner->object->entity->jdyn->ai_speed_max;
        if ((int)this->ps->headingDelta(leader->plane->forward) < 90) {
            if (2000 / 2 > distance) {
                if (this->ps->pilotLevel() != 0) {
                    wanted = leader_speed;
                } else {
                    wanted = leader_speed + 30.0f;
                }
            } else {
                wanted = leader_speed + 25.0f;
            }
        }
        owner->pilot->target_waypoint = leader->plane->position;
        owner->pilot->CmdGuidance(direction);
        this->ps->speedThrottle(wanted);
        this->ps->decide("manoeuvre 7 : d %d m, chef %.0f m/s, voulue %.0f m/s", distance, leader_speed, wanted);
    }
    if (leader == nullptr || this->timer < 0.0f) {
        this->end_reason = leader == nullptr ? "sans chef" : "minuteur";
        this->ps->endManeuver(true);
        owner->pilot->ClearGuidance();
        return false;
    }
    return true;
}

PSManeuverGunAttack::PSManeuverGunAttack(PSBrain *brain) : PSManeuver(brain, 22) {
}

// MVRS_ID22_AimQuality_1125E : error = angle entre la direction voulue et le nez ; pendant la note, la direction voulue
// est le nez (MVRS_SetupOwnState_9578), l'écart vaut 0
int PSManeuverGunAttack::gunAimQuality(SCMissionActors *target, float error) {
    SCMissionActors *owner = this->ps->owner;
    if (target == nullptr || target->plane == nullptr) {
        return 0;
    }
    Vector3D delta = target->plane->position - owner->plane->position;
    float distance = delta.Length();
    float off_nose = owner->plane->forward.AngleBetween(delta);
    int quality = 0;
    if (distance < 2000.0f) {
        quality = 100 - (int)(error * error);
    } else if (distance < 4000.0f && error <= 1.0f) {
        quality = 15;
    }
    if (this->gun_bursts != 0) {
        quality += (off_nose > 30.0f ? 20 : 10) - this->gun_bursts;
    }
    if (distance < 500.0f) {
        quality += (int)((500.0f - distance) / 20.0f);
    }
    quality += owner->profile->ai.atrb.TH;
    return (std::max)(quality, 0);
}

// MVRS_ID22_ScoreGunAttack_10C89 : attaque au canon contre un avion
int PSManeuverGunAttack::check(SCMissionActors *target) {
    SCMissionActors *owner = this->ps->owner;
    const char *refused = nullptr;
    float height = owner->plane->y - owner->plane->groundlevel;
    if (target == nullptr || target->plane == nullptr || target->is_destroyed) {
        refused = "pas de cible avion";
    } else if (owner->pilot->NosePitch() < 0.0f && height < this->ps->levelFloor()) {
        refused = "pique trop bas";
    } else if (static_cast<PSPlane *>(owner->plane)->gunHardpoint() < 0) {
        refused = "pas de canon charge";
    }
    if (refused != nullptr) {
        if (refused != this->last_gun_refusal) {
            printf("AI %s#%d manoeuvre 22 notee 0 : %s (hauteur %.0f m, assiette %.0f)\n", owner->actor_name.c_str(), owner->actor_id, refused, height, owner->pilot->NosePitch());
            this->last_gun_refusal = refused;
        }
        return 0;
    }
    this->last_gun_refusal = nullptr;
    this->gun_bursts = 0;
    int quality = this->gunAimQuality(target, 0.0f) + 2 * owner->profile->ai.atrb.AR;
    int score = quality >= 100 ? 10 : quality / 10;
    printf("AI %s#%d manoeuvre 22 : distance %.0f m, qualite %d, note %d\n", owner->actor_name.c_str(), owner->actor_id, (target->plane->position - owner->plane->position).Length(), quality, score);
    return score;
}

// MVRS_ID22_ApplyGunAttack_10D3C : 2 s d'attaque, compteur de rafales à 0
void PSManeuverGunAttack::start(SCMissionActors *target, uint8_t level) {
    this->ps->beginManeuver(this, target, level);
    this->timer = 2.0f;
    this->gun_bursts = 0;
    this->update();
}

// MVRS_ID22_TickGunAttack_10D82 : visée de libRealSpace (gunSnap, sinon vers la cible), vitesses de Pacific Strike,
// tir au canon quand la qualité de visée dépasse 75
bool PSManeuverGunAttack::update() {
    SCMissionActors *owner = this->ps->owner;
    this->timer -= SCAIBrain::TICK_DURATION;
    SCMissionActors *target = this->target;
    bool has_target = target != nullptr && target->plane != nullptr && !target->is_destroyed;
    if (has_target) {
        SCPilot *pilot = owner->pilot;
        pilot->BeginManual();
        Vector3D delta = target->plane->position - owner->plane->position;
        int distance = (int)delta.Length();
        pilot->target_waypoint = target->plane->position;
        if (!this->ps->gunSnap(target)) {
            pilot->CmdGuidance(delta);
        }
        float target_speed = target->plane->worldVelocity().Length();
        float wanted = (float)owner->object->entity->jdyn->ai_speed_max;
        if ((int)this->ps->headingDelta(target->plane->forward) < 90 && 2000 / 2 > distance) {
            wanted = this->ps->pilotLevel() != 0 ? target_speed : target_speed + 30.0f;
        }
        this->ps->speedThrottle(wanted);
        int quality = this->gunAimQuality(target, owner->plane->forward.AngleBetween(delta));
        if (quality > 75) {
            int hardpoint = static_cast<PSPlane *>(owner->plane)->gunHardpoint();
            if (hardpoint >= 0) {
                PlaneFireEvent fire;
                fire.plane = owner->plane;
                fire.hardpoint = hardpoint;
                fire.target = target;
                fire.mission = owner->mission;
                MessageBus::getInstance().publish(std::make_unique<PlaneFireEvent>(fire));
            }
            this->gun_bursts++;
        }
        this->ps->decide("manoeuvre 22 : d %d m, visee %d, rafales %d", distance, quality, this->gun_bursts);
    }
    if (!has_target || this->timer < 0.0f) {
        this->end_reason = has_target ? "minuteur" : "sans cible";
        printf("AI %s#%d manoeuvre 22 finie (%s), %d rafales\n", owner->actor_name.c_str(), owner->actor_id, this->end_reason, this->gun_bursts);
        this->ps->endManeuver(true);
        owner->pilot->ClearGuidance();
        return false;
    }
    return true;
}

std::string PSManeuverGunAttack::describe() {
    return "rafales " + std::to_string(this->gun_bursts);
}

PSManeuverRecovery::PSManeuverRecovery(PSBrain *brain, int id) : PSManeuver(brain, id) {
}

// sub_10B52 / sub_10C09 (fonctions pas encore nommées) : nez à +20° (14) ou +5° (15), ailes à plat, vitesse du champ
// 23 du JDYN ; à moins de 200 m et sérieusement endommagé : éjection (sub_A58C)
bool PSManeuverRecovery::update() {
    SCMissionActors *owner = this->ps->owner;
    this->timer -= SCAIBrain::TICK_DURATION;
    float height = owner->plane->y - owner->plane->groundlevel;
    if (height < 200.0f && this->ps->seriouslyDamaged() && !owner->plane->ejected) {
        this->ps->ejectPilot();
    }
    float pitch = this->id == 14 ? 20.0f : 5.0f;
    Vector3D direction(owner->plane->forward.x, 0.0f, owner->plane->forward.z);
    direction.Normalize();
    direction.y = tanf(degreeToRad(pitch));
    owner->pilot->SetGuidanceDirection(direction);
    this->ps->speedThrottle((float)owner->object->entity->jdyn->ai_speed_max);
    this->ps->decide("manoeuvre %d : hauteur %.0f m, assiette %.0f, reste %.1f s", this->id, height, owner->pilot->NosePitch(), this->timer);
    if (this->timer < 0.0f) {
        this->end_reason = "minuteur";
        printf("AI %s#%d manoeuvre %d finie, hauteur %.0f m\n", owner->actor_name.c_str(), owner->actor_id, this->id, height);
        this->ps->endManeuver(true);
        owner->pilot->ClearGuidance();
        return false;
    }
    return true;
}

PSManeuverGroundAvoid::PSManeuverGroundAvoid(PSBrain *brain) : PSManeuverRecovery(brain, 14) {
}

// sub_A1BA (fonction pas encore nommée) : note du nœud 14
int PSManeuverGroundAvoid::check(SCMissionActors *target) {
    SCMissionActors *owner = this->ps->owner;
    if (this->ps->last_finished_behavior == 19 || owner->pilot->autopilotActive()) {
        return 0;
    }
    float height = owner->plane->y - owner->plane->groundlevel;
    if (height <= this->ps->levelFloor() && owner->pilot->NosePitch() < 0.0f) {
        return 10;
    }
    return 0;
}

PSManeuverStallRecovery::PSManeuverStallRecovery(PSBrain *brain) : PSManeuverRecovery(brain, 15) {
}

// sub_A215 (fonction pas encore nommée) : note du nœud 15
int PSManeuverStallRecovery::check(SCMissionActors *target) {
    SCMissionActors *owner = this->ps->owner;
    if (owner->pilot->autopilotActive()) {
        return 0;
    }
    return this->ps->stallCondition() ? 10 : 0;
}

PSManeuverCombat::PSManeuverCombat(PSBrain *brain, int id) : PSManeuver(brain, id) {
}

// lancements sub_1047B (3), sub_114E1 (4), sub_105C1 (5), sub_1157B (6) : 2 s pour 3 et 4, 8 s pour 5 et 6 ;
// la manœuvre 3 tire sa variante, parmi 5 sous le plancher, sinon parmi 8
void PSManeuverCombat::start(SCMissionActors *target, uint8_t level) {
    this->ps->beginManeuver(this, target, level);
    SCMissionActors *owner = this->ps->owner;
    this->timer = this->id <= 4 ? 2.0f : 8.0f;
    this->phase = 0;
    if (this->id == 3) {
        float height = owner->plane->y - owner->plane->groundlevel;
        this->phase = std::rand() % (height < this->ps->levelFloor() ? 5 : 8);
    }
    printf("AI %s#%d manoeuvre %d lancee, phase %d\n", owner->actor_name.c_str(), owner->actor_id, this->id, this->phase);
    this->update();
}

// ticks sub_10503 (3), sub_1151D (4), sub_105FE (5), sub_115B7 (6)
bool PSManeuverCombat::update() {
    SCMissionActors *owner = this->ps->owner;
    static const float jink_pitch[8] = {
        30.0f,
        30.0f,
        30.0f,
        0.0f,
        0.0f,
        -30.0f,
        -30.0f,
        -30.0f
    };
    static const float jink_turn[8] = {
        -30.0f,
        0.0f,
        30.0f,
        -30.0f,
        -30.0f,
        -30.0f,
        0.0f,
        30.0f
    };
    this->timer -= SCAIBrain::TICK_DURATION;
    SCPilot *pilot = owner->pilot;
    JDYN *jdyn = owner->object->entity->jdyn;
    float pitch = pilot->NosePitch();
    int phase_before = this->phase;
    bool finished = false;
    float wanted_speed = (float)jdyn->ai_speed_max;
    Vector3D level(owner->plane->forward.x, 0.0f, owner->plane->forward.z);
    level.Normalize();
    if (this->id == 3) {
        Vector3D direction = level.RotateAzimuth(jink_turn[this->phase]);
        direction.y = tanf(degreeToRad(jink_pitch[this->phase]));
        pilot->SetGuidanceDirection(direction);
    } else if (this->id == 4) {
        float climb = (float)jdyn->ai_speed_min > owner->plane->worldVelocity().Length() ? 0.0f : 30.0f;
        Vector3D direction = level;
        direction.y = tanf(degreeToRad(climb));
        pilot->SetGuidanceDirection(direction);
    } else if (this->id == 5) {
        pilot->BeginManual();
        if (this->phase == 0) {
            pilot->CmdRollTo(0.0f, 5.0f);
            if (std::fabs(pilot->BankAngle()) < 20.0f) {
                this->phase = 1;
            }
        } else if (this->phase == 1) {
            pilot->CmdRollTo(0.0f, 5.0f);
            pilot->CmdPitchStick((float)this->ps->combatStick());
            if (pitch > 35.0f) {
                this->phase = 2;
            }
        } else if (this->phase == 2) {
            pilot->CmdPitchStick((float)this->ps->combatStick());
            if (pitch < 30.0f) {
                this->phase = 3;
            }
        } else {
            pilot->CmdPitchTo(0.0f, 5.0f);
            finished = pitch < 15.0f;
        }
    } else {
        pilot->BeginManual();
        if (this->phase == 0) {
            pilot->CmdRollTo(180.0f, 5.0f);
            if (std::fabs(pilot->BankAngle()) > 160.0f) {
                this->phase = 1;
            }
        } else if (this->phase == 1) {
            wanted_speed = (float)(2 * jdyn->ai_speed_min);
            pilot->CmdRollTo(180.0f, 5.0f);
            pilot->CmdPitchStick((float)this->ps->combatStick());
            if (pitch < -35.0f) {
                this->phase = 2;
            }
        } else if (this->phase == 2) {
            wanted_speed = (float)(2 * jdyn->ai_speed_min);
            pilot->CmdPitchStick((float)this->ps->combatStick());
            if (pitch > -35.0f) {
                this->phase = 3;
            }
        } else {
            pilot->CmdPitchTo(0.0f, 5.0f);
        }
    }
    this->ps->speedThrottle(wanted_speed);
    if (this->id >= 5 && this->phase != phase_before) {
        printf("AI %s#%d manoeuvre %d phase %d -> %d (assiette %.0f, roulis %.0f)\n", owner->actor_name.c_str(), owner->actor_id, this->id, phase_before, this->phase, pitch, pilot->BankAngle());
    }
    this->ps->decide("manoeuvre %d phase %d : assiette %.0f, reste %.1f s", this->id, this->phase, pitch, this->timer);
    if (finished || this->timer < 0.0f) {
        this->end_reason = finished ? "fin de la manoeuvre" : "minuteur";
        printf("AI %s#%d manoeuvre %d finie (%s)\n", owner->actor_name.c_str(), owner->actor_id, this->id, this->end_reason);
        this->ps->endManeuver(true);
        pilot->ClearGuidance();
        return false;
    }
    return true;
}

PSManeuverJink::PSManeuverJink(PSBrain *brain) : PSManeuverCombat(brain, 3) {
}

// sub_A03C (fonction pas encore nommée) : note de la manœuvre 3, esquive contre une cible derrière qui vise l'avion
int PSManeuverJink::check(SCMissionActors *target) {
    SCMissionActors *owner = this->ps->owner;
    if (target == nullptr || target->plane == nullptr || target->is_destroyed) {
        return 0;
    }
    Vector3D delta = target->plane->position - owner->plane->position;
    float distance = delta.Length();
    float aspect = this->ps->headingBetween(target->plane->forward, -delta);
    if (aspect > 20.0f || this->ps->headingDelta(delta) < 150.0f || distance > 2000.0f) {
        return 0;
    }
    if (this->ps->pilotLevel() == 2) {
        if (this->ps->last_finished_behavior == 3 || distance >= 1000.0f) {
            return 0;
        }
        return 4;
    }
    return distance < 1000.0f ? 5 : 4;
}

PSManeuverClimbAway::PSManeuverClimbAway(PSBrain *brain) : PSManeuverCombat(brain, 4) {
}

// sub_A277 (fonction pas encore nommée) : note de la manœuvre 4, dégagement en montée
int PSManeuverClimbAway::check(SCMissionActors *target) {
    SCMissionActors *owner = this->ps->owner;
    if (target == nullptr || target->plane == nullptr || target->is_destroyed) {
        return 0;
    }
    float height = owner->plane->y - owner->plane->groundlevel;
    if (height > 8333.0f) {
        return 0;
    }
    if (this->ps->last_finished_behavior == 6) {
        return 9;
    }
    Vector3D delta = target->plane->position - owner->plane->position;
    float distance = delta.Length();
    float aspect = this->ps->headingBetween(target->plane->forward, -delta);
    if (this->ps->headingDelta(delta) < 90.0f) {
        return 0;
    }
    if (aspect < 90.0f && distance < 2000.0f) {
        return 0;
    }
    int score = 0;
    if (this->ps->last_finished_behavior == 4) {
        if (height < 1000.0f) {
            return 9;
        }
        score += 3;
    }
    score += aspect < 155.0f ? 1 : 3;
    if (height < this->ps->levelFloor()) {
        score += 4;
    } else if (height < 1000.0f) {
        score += 2;
    }
    return (std::min)(score, 8);
}

PSManeuverImmelmann::PSManeuverImmelmann(PSBrain *brain) : PSManeuverCombat(brain, 5) {
}

// sub_A0BD (fonction pas encore nommée) : note de la manœuvre 5, Immelmann
int PSManeuverImmelmann::check(SCMissionActors *target) {
    SCMissionActors *owner = this->ps->owner;
    if (target == nullptr || target->plane == nullptr || target->is_destroyed) {
        return 0;
    }
    float height = owner->plane->y - owner->plane->groundlevel;
    float speed = owner->plane->worldVelocity().Length();
    float pitch = owner->pilot->NosePitch();
    JDYN *jdyn = owner->object->entity->jdyn;
    if (height > 8333.0f || (float)(jdyn->ai_speed_max / 2 + 2 * jdyn->ai_speed_min) > speed || pitch < -10.0f || pitch > 20.0f) {
        return 0;
    }
    if (this->ps->systemDamagePercent("ENGINE") + this->ps->systemDamagePercent("ELEVATOR") + this->ps->systemDamagePercent("AILERON") > 0) {
        return 0;
    }
    Vector3D delta = target->plane->position - owner->plane->position;
    float off_nose = this->ps->headingDelta(delta);
    if (delta.Length() < 200.0f && off_nose < 20.0f && this->ps->headingDelta(target->plane->forward) > 160.0f) {
        return 7;
    }
    int score = 0;
    if (height < 1000.0f) {
        score += 3;
    }
    if (off_nose > 150.0f) {
        score += 3;
    } else if (off_nose > 90.0f) {
        score += 1;
    }
    return score;
}

PSManeuverSplitS::PSManeuverSplitS(PSBrain *brain) : PSManeuverCombat(brain, 6) {
}

// sub_A333 (fonction pas encore nommée) : note de la manœuvre 6, split-S, après un vol vers la cible (7)
int PSManeuverSplitS::check(SCMissionActors *target) {
    SCMissionActors *owner = this->ps->owner;
    if (target == nullptr || target->plane == nullptr || target->is_destroyed) {
        return 0;
    }
    Vector3D delta = target->plane->position - owner->plane->position;
    float distance = delta.Length();
    float aspect = this->ps->headingBetween(target->plane->forward, -delta);
    float pitch = owner->pilot->NosePitch();
    float height = owner->plane->y - owner->plane->groundlevel;
    if (aspect > 30.0f || distance > 1800.0f || pitch < -12.0f || pitch > 20.0f || this->ps->last_finished_behavior != 7 || height < 2.0f * this->ps->levelFloor()) {
        return 0;
    }
    JDYN *jdyn = owner->object->entity->jdyn;
    int score = 0;
    if ((float)(2 * jdyn->ai_speed_min) > owner->plane->worldVelocity().Length()) {
        score += 2;
    }
    if (this->ps->headingDelta(delta) > 135.0f) {
        score += 2;
    }
    if (distance < 4000.0f) {
        score += 4;
    }
    if (jdyn->ai_unknown_8a >= 3) {
        score += 1;
    }
    if (jdyn->ai_decision_weight >= 3) {
        score -= 1;
    }
    return (std::min)(score, 8);
}

PSManeuverGroundAttack::PSManeuverGroundAttack(PSBrain *brain) : PSManeuver(brain, 19) {
}

// GroundAttack_CanEngage_137A1 : navire, bombe / torpille / roquette 9, canon 7 ; à terre, arme autre que canon et
// torpille 9, canon 7, sinon 1 ; sans arme, 10 pour un kamikaze
int PSManeuverGroundAttack::check(SCMissionActors *air_target) {
    SCMissionActors *target = this->ps->groundAttackTarget();
    SCMissionActors *owner = this->ps->owner;
    if (target == nullptr || target->object == nullptr || target->object->entity == nullptr || target->object->entity->target_type != 2) {
        return 0;
    }
    PSPlane *plane = static_cast<PSPlane *>(owner->plane);
    bool kamikaze = (PSCombatClass)owner->object->entity->combat_class == PS_COMBAT_CLASS_KAMIKAZE;
    bool ship = target->object->entity->entity_type == EntityType::ship || target->object->entity->entity_type == EntityType::carr;
    if (ship) {
        if (plane->hardpointForMask(31) >= 0) {
            return 9;
        }
        if (plane->hardpointForMask(64) >= 0) {
            return 7;
        }
        return kamikaze ? 10 : 0;
    }
    if (plane->hardpointForMask(119) < 0) {
        return kamikaze ? 10 : 0;
    }
    if (plane->hardpointForMask(183) >= 0) {
        return 9;
    }
    if (plane->hardpointForMask(64) >= 0) {
        return 7;
    }
    return 1;
}

void PSManeuverGroundAttack::setGroundPhase(int phase, float timer) {
    SCMissionActors *owner = this->ps->owner;
    if (phase != this->phase) {
        printf("AI %s#%d attaque au sol : phase %d -> %d, %.0f s\n", owner->actor_name.c_str(), owner->actor_id, this->phase, phase, timer);
    }
    this->phase = phase;
    this->timer = timer;
}

// GroundAttack_Start_13956 : phase d'après l'arme et le rôle ; altitude d'approche
void PSManeuverGroundAttack::start(SCMissionActors *air_target, uint8_t level) {
    SCMissionActors *target = this->ps->groundAttackTarget();
    this->ps->beginManeuver(this, target, level);
    SCMissionActors *owner = this->ps->owner;
    PSPlane *plane = static_cast<PSPlane *>(owner->plane);
    PSCombatClass role = (PSCombatClass)owner->object->entity->combat_class;
    bool ship = target->object->entity->entity_type == EntityType::ship || target->object->entity->entity_type == EntityType::carr;
    this->phase = -1;
    float my_y = owner->plane->y;
    float target_y = target->object->position.y;
    float above = my_y - target_y;
    this->approach_altitude = my_y;
    this->ground_hardpoint = plane->hardpointForMask(ship ? 31 : 183);
    if (this->ground_hardpoint < 0) {
        this->ground_hardpoint = plane->hardpointForMask(64);
    }
    uint8_t mask = plane->hardpointMask(this->ground_hardpoint);
    if (role == PS_COMBAT_CLASS_KAMIKAZE || this->ground_hardpoint < 0) {
        this->setGroundPhase(role == PS_COMBAT_CLASS_KAMIKAZE ? 6 : 9, 4.0f);
    } else if (mask == 64) {
        this->approach_altitude = target_y + 500.0f;
        this->setGroundPhase(0, 2.0f);
    } else if (mask == 16) {
        this->setGroundPhase(1, 2.0f);
    } else if (mask == 8) {
        if (above > 350.0f) {
            this->approach_altitude = target_y + 350.0f;
        } else if (above < 250.0f) {
            this->approach_altitude = target_y + 250.0f;
        }
        this->setGroundPhase(5, 3.0f);
    } else {
        bool dive = false;
        if (role == PS_COMBAT_CLASS_DIVE_BOMBER) {
            this->approach_altitude = above < 3300.0f ? target_y + 3300.0f : my_y;
            dive = this->approach_altitude - 500.0f <= my_y;
        }
        if (dive) {
            this->setGroundPhase(3, 2.0f);
        } else {
            this->approach_altitude = above < 500.0f ? target_y + 500.0f : my_y;
            this->setGroundPhase(2, 3.0f);
        }
    }
    printf("AI %s#%d attaque au sol de %s#%d : point d'emport %d (masque %d), phase %d, altitude d'approche %.0f m\n", owner->actor_name.c_str(), owner->actor_id, target->actor_name.c_str(), target->actor_id, this->ground_hardpoint, mask, this->phase, this->approach_altitude);
    this->update();
}

// GroundAttack_PhaseDispatch_13C9B et ses phases
bool PSManeuverGroundAttack::update() {
    SCMissionActors *owner = this->ps->owner;
    SCPilot *pilot = owner->pilot;
    JDYN *jdyn = owner->object->entity->jdyn;
    SCMissionActors *target = this->target;
    this->timer -= SCAIBrain::TICK_DURATION;
    if (this->phase != 4 && this->phase != 7 && this->phase != 10 && this->ps->groundAhead()) {
        this->setGroundPhase(10, 4.0f);
    }
    if (this->timer < 0.0f) {
        if (this->phase == 3 || this->phase == 4 || this->phase == 5 || this->phase == 7) {
            this->timer = 5.0f;
        } else {
            this->phase = 9;
        }
    }
    bool has_target = target != nullptr && !target->is_destroyed && target->object != nullptr;
    if (!has_target && this->phase != 9 && this->phase != 10 && this->phase != 11) {
        this->setGroundPhase(10, 3.0f);
    }
    Vector3D delta(0.0f, 0.0f, 0.0f);
    float distance = 0.0f;
    if (has_target) {
        delta = target->object->position - owner->plane->position;
        distance = delta.Length();
    }
    float height = owner->plane->y - owner->plane->groundlevel;
    float off_nose = owner->plane->forward.AngleBetween(delta);
    Vector3D level(owner->plane->forward.x, 0.0f, owner->plane->forward.z);
    level.Normalize();
    float max_speed = (float)jdyn->ai_speed_max;
    switch (this->phase) {
    case 0:
    case 1: {
        float range = 2500.0f;
        float close = this->phase == 0 ? 600.0f : 1000.0f;
        if (off_nose < 5.0f) {
            pilot->SetGuidanceDirection(delta);
            if (distance <= range) {
                this->ps->fireHardpoint(this->ground_hardpoint, target);
                this->timer = 2.0f;
            }
            if (distance < close) {
                this->setGroundPhase(10, 10.0f);
            }
        } else if (off_nose > 35.0f && distance < (this->phase == 0 ? 2000.0f : 2500.0f)) {
            Vector3D away(-delta.x, 0.0f, -delta.z);
            away.Normalize();
            away.y = 0.3f;
            pilot->SetGuidanceDirection(away);
        } else {
            pilot->SetGuidanceDirection(delta);
        }
        this->ps->speedThrottle(owner->plane->worldVelocity().Length());
        break;
    }
    case 2:
    case 5: {
        Vector3D approach(delta.x, this->approach_altitude - owner->plane->y, delta.z);
        pilot->SetGuidanceDirection(approach);
        this->ps->speedThrottle((float)jdyn->ai_speed_cruise);
        if (this->ps->headingDelta(delta) >= 70.0f) {
            break;
        }
        bool release = false;
        if (this->phase == 5) {
            release = distance >= 700.0f && distance <= 1525.0f;
        } else if (this->ground_hardpoint >= 0) {
            Vector3D impact = this->ps->predictBombImpact(owner->plane->weaps_load[this->ground_hardpoint]->objct);
            Vector3D miss = impact - target->object->position;
            miss.y = 0.0f;
            release = miss.Length() < 20.0f + owner->plane->worldVelocity().Length() * SCAIBrain::TICK_DURATION;
        }
        if (release) {
            printf("AI %s#%d largage %s a %.0f m de %s#%d\n", owner->actor_name.c_str(), owner->actor_id, this->phase == 5 ? "torpille" : "bombe", distance, target->actor_name.c_str(), target->actor_id);
            this->ps->fireHardpoint(this->ground_hardpoint, target);
            this->setGroundPhase(10, this->phase == 5 ? 2.0f : 4.0f);
        }
        break;
    }
    case 3:
    case 6: {
        Vector3D horizontal(delta.x, 0.0f, delta.z);
        float above = owner->plane->y - target->object->position.y;
        Vector3D approach(delta.x, this->approach_altitude - owner->plane->y, delta.z);
        pilot->SetGuidanceDirection(approach);
        this->ps->speedThrottle((float)jdyn->ai_speed_cruise);
        if (this->ps->headingDelta(delta) < 5.0f && horizontal.Length() <= above) {
            this->setGroundPhase(this->phase == 3 ? 4 : 7, 25.0f);
        }
        break;
    }
    case 4:
    case 7:
        pilot->SetGuidanceDirection(delta);
        this->ps->speedThrottle(max_speed);
        if (this->phase == 4 && height < 666.0f) {
            printf("AI %s#%d largage en pique a %.0f m du sol\n", owner->actor_name.c_str(), owner->actor_id, height);
            this->ps->fireHardpoint(this->ground_hardpoint, target);
            this->setGroundPhase(10, height < 600.0f ? 8.0f : 15.0f);
        }
        break;
    case 10: {
        Vector3D climb = level;
        climb.y = tanf(degreeToRad(8.0f));
        pilot->SetGuidanceDirection(climb);
        this->ps->speedThrottle(max_speed);
        break;
    }
    case 11: {
        Vector3D away(-delta.x, 0.0f, -delta.z);
        pilot->SetGuidanceDirection(away);
        this->ps->speedThrottle(max_speed);
        break;
    }
    default:
        break;
    }
    this->ps->decide("attaque au sol phase %d : d %.0f m, hauteur %.0f m, reste %.1f s", this->phase, distance, height, this->timer);
    if (this->phase == 9 || (this->phase == 10 && this->timer < 0.0f)) {
        this->end_reason = "attaque au sol terminee";
        printf("AI %s#%d attaque au sol finie\n", owner->actor_name.c_str(), owner->actor_id);
        this->ps->endManeuver(true);
        pilot->ClearGuidance();
        return false;
    }
    return true;
}

std::string PSManeuverGroundAttack::describe() {
    char text[96];
    snprintf(text, sizeof(text), "point d'emport %d, altitude d'approche %.0f m", this->ground_hardpoint, this->approach_altitude);
    return text;
}
