//
//  SCManeuvers.cpp
//  libRealSpace
//
#include "precomp.h"
#include "SCAIBrain.h"
#include "SCManeuvers.h"

SCManeuverReacquire::SCManeuverReacquire(SCAIBrain *brain) : SCManeuver(brain, 1) {
}

int SCManeuverReacquire::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    float range = owner->mission->intel.range_gun;
    int flying = owner->profile->ai.atrb.FL;
    int uses = this->uses;
    bool has_target = target != nullptr && target->plane != nullptr;
    if (!has_target || ctx.aspect > 20.0f || this->brain->tooSlow() || this->brain->tooLow()) {
        return 0;
    }
    // menace de la cible (octet +0x52 de son modèle, combat_class) : 6 ou moins, pas candidate
    if (target->object->entity->combat_class <= 6) {
        return 0;
    }
    int score = 5 - uses / 2;
    if (ctx.aircraft && ctx.behind) {
        return 0;
    }
    if (ctx.aspect < 30.0f && ctx.nose_angle > 90.0f) {
        score += 2;
        if (ctx.nose_angle > 135.0f && ctx.dist < range) {
            score += 2;
        }
    } else {
        score -= ctx.aspect > 90.0f ? 10 : ctx.aspect > 45.0f ? 4
                                                              : 0;
        if (ctx.nose_angle < 90.0f) {
            score -= 3;
        }
        if (ctx.dist > range) {
            score -= 3;
        }
    }
    if (ctx.aircraft) {
        score -= flying / 2;
    }
    return (std::max)(0, (std::min)(9, score));
}

void SCManeuverReacquire::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->uses++;
    SCMissionActors *owner = this->brain->owner;
    float side = this->brain->ctx.side >= 0.0f ? 1.0f : -1.0f;
    Vector3D level_nose(owner->plane->forward.x, 0.0f, owner->plane->forward.z);
    level_nose.Normalize();
    this->segment = level_nose.RotateAzimuth(30.0f * side);
    this->segment_timer = 1.0f;
    this->segments = 4;
}

bool SCManeuverReacquire::update() {
    bool has_target = this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCMissionActors *target = this->target;
    if (!has_target && this->segments == 4 && this->segment_timer >= 1.0f) {
        this->end_reason = "sans cible";
        return this->brain->finishManeuverTick(false);
    }
    if (this->brain->tickSegment(this->segment, this->segment_timer)) {
        return this->brain->finishManeuverTick(true);
    }
    this->segments--;
    Vector3D level(owner->plane->forward.x, 0.0f, owner->plane->forward.z);
    float heading_gap = 180.0f;
    if (has_target) {
        Vector3D to_target = target->plane->position - owner->plane->position;
        heading_gap = std::fabs(signed180(level.Azimuth() - to_target.Azimuth()));
    }
    if (this->segments <= 0 || !has_target || heading_gap < 60.0f) {
        this->end_reason = !has_target ? "sans cible" : heading_gap < 60.0f ? "cible a moins de 60 deg de cap"
                                                                            : "4 segments faits";
        return this->brain->finishManeuverTick(false);
    }
    level.Normalize();
    this->segment = level.RotateAzimuth(-60.0f);
    this->segment_timer = 1.0f;
    return this->brain->finishManeuverTick(true);
}

SCManeuverBreak::SCManeuverBreak(SCAIBrain *brain) : SCManeuver(brain, 2) {
}

int SCManeuverBreak::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    float range = owner->mission->intel.range_gun;
    int uses = this->uses;
    bool has_target = target != nullptr && target->plane != nullptr;
    if (!has_target || ctx.aspect > 20.0f || this->brain->tooSlow() || this->brain->tooLow()) {
        return 0;
    }
    // menace de la cible (octet +0x52 de son modèle, combat_class) : 6 ou moins, pas candidate
    if (target->object->entity->combat_class <= 6) {
        return 0;
    }
    int score = 5 - uses / 2;
    if (ctx.aircraft) {
        return 0;
    }
    if (ctx.nose_angle > 135.0f && ctx.aspect < 30.0f && ctx.dist < range) {
        score += 7;
    } else {
        score -= ctx.aspect > 90.0f ? 10 : ctx.aspect > 45.0f ? 4
                                                              : 0;
        if (ctx.nose_angle < 90.0f) {
            score -= 3;
        }
        if (ctx.dist > range) {
            score -= 3;
        }
    }
    if (ctx.ias < ctx.min_speed) {
        score -= 6;
    }
    if (this->brain->skillCheck(owner->profile->ai.atrb.SM, 5)) {
        score += 3;
    }
    return (std::max)(0, (std::min)(9, score));
}

void SCManeuverBreak::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->uses++;
    float stick = this->brain->owner->pilot->RollStickValue();
    this->side = stick > 3.0f ? 1 : stick < -3.0f ? 0
                                                  : (std::rand() & 1);
}

bool SCManeuverBreak::update() {
    bool has_target = this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    if (this->timer < 0.0f) {
        this->end_reason = "minuteur";
        return this->brain->finishManeuverTick(false);
    }
    if (!has_target) {
        this->end_reason = "sans cible";
        return this->brain->finishManeuverTick(false);
    }
    Vector3D delta = -owner->plane->forward;
    Matrix &m = owner->plane->ptw;
    float up[3] = {
        m.v[1][0],
        m.v[1][1],
        m.v[1][2],
    };
    float d[3] = {
        delta.x,
        delta.y,
        delta.z,
    };
    int axis = 0;
    for (int i = 1; i < 3; i++) {
        if (std::fabs(d[i]) > std::fabs(d[axis])) {
            axis = i;
        }
    }
    bool same = (up[axis] >= 0.0f) == (d[axis] >= 0.0f);
    pilot->CmdPitchStick(same ? 16.0f : -8.0f);
    pilot->CmdRollStick(this->side == 1 ? 16.0f : -16.0f);
    this->brain->maneuverSpeed(this->brain->ctx.target_speed);
    return this->brain->finishManeuverTick(true);
}

SCManeuverJink::SCManeuverJink(SCAIBrain *brain) : SCManeuver(brain, 3) {
}

int SCManeuverJink::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    float range = owner->mission->intel.range_gun;
    int flying = owner->profile->ai.atrb.FL;
    bool has_target = target != nullptr && target->plane != nullptr;
    if (!has_target || ctx.aspect > 20.0f) {
        return 0;
    }
    // menace de la cible (octet +0x52 de son modèle, combat_class) : 6 ou moins, pas candidate
    if (target->object->entity->combat_class <= 6) {
        return 0;
    }
    int score = 5;
    if (ctx.nose_angle < 90.0f) {
        score -= 3;
    }
    if (ctx.nose_angle > 135.0f && ctx.dist <= range) {
        score += 3;
    }
    if (ctx.dist > range) {
        score -= 3;
    }
    if (ctx.aircraft) {
        score -= flying / 4;
    }
    return (std::max)(0, (std::min)(9, score));
}

void SCManeuverJink::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->uses++;
    this->timer = 4.0f;
}

bool SCManeuverJink::update() {
    this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    CombatContext &ctx = this->brain->ctx;
    float cruise = (float)owner->object->entity->jdyn->ai_speed_cruise;
    float flying = (float)owner->profile->ai.atrb.FL;
    float climb = 40.0f * flying * flying / 256.0f + 5.0f;
    bool running = true;
    if (this->phase == 1 && this->segment_timer > 0.0f) {
        this->timer += SCAIBrain::TICK_DURATION;
    } else if (this->timer < 0.0f && this->phase != 6) {
        this->phase = 6;
    }
    switch (this->phase) {
    case 0: {
        bool slow = this->brain->tooSlow();
        bool low = this->brain->tooLow();
        if (slow && !low) {
            this->phase = 2;
        } else if (slow && low) {
            this->phase = 1;
        } else if (!slow && low) {
            this->phase = 4;
        } else {
            int pick = std::rand() & 3;
            this->phase = pick == 1 ? 2 : pick == 2 ? 4
                                                    : 1;
        }
        this->segment_timer = 0.0f;
        break;
    }
    case 1: {
        if (this->segment_timer <= 0.0f) {
            float magnitude = (std::rand() & 0x20) != 0 ? 64.0f : 32.0f;
            if (this->jink_flip) {
                magnitude = -magnitude;
            }
            this->jink_flip = !this->jink_flip;
            Vector3D level(owner->plane->forward.x, 0.0f, owner->plane->forward.z);
            level.Normalize();
            this->segment = level.RotateAzimuth(magnitude);
            this->segment_timer = 1.0f;
            this->timer -= 1.0f;
        }
        if (!this->brain->tickSegment(this->segment, this->segment_timer)) {
            this->segment_timer = 0.0f;
            this->phase = 0;
        }
        break;
    }
    case 2:
        this->brain->speedThrottle(cruise);
        if (pilot->NosePitch() >= -30.0f) {
            this->phase = 3;
        }
        if (pilot->CmdRollTo(180.0f, 15.0f)) {
            pilot->CmdPitchStick(16.0f);
        }
        break;
    case 3:
        if (this->brain->tooLow() || ctx.ias >= cruise) {
            if (pilot->CmdPitchTo(5.0f, 10.0f)) {
                this->phase = 0;
            }
        } else {
            pilot->CmdPitchTo(-climb, 10.0f);
        }
        this->brain->speedThrottle(cruise);
        break;
    case 4:
        this->brain->speedThrottle(cruise);
        if (pilot->NosePitch() <= 30.0f) {
            this->phase = 5;
        }
        if (pilot->CmdRollTo(0.0f, 15.0f)) {
            pilot->CmdPitchStick(16.0f);
        }
        break;
    case 5:
        if (owner->plane->y > this->brain->floorAltitude() + 3.0f * 200.0f || this->brain->tooSlow()) {
            if (pilot->CmdPitchTo(-5.0f, 10.0f)) {
                this->phase = 0;
            }
        } else {
            pilot->CmdPitchTo(climb, 10.0f);
        }
        this->brain->speedThrottle(cruise);
        break;
    default:
        this->brain->speedThrottle(cruise);
        if (pilot->CmdPitchTo(0.0f, 5.0f)) {
            this->end_reason = "minuteur puis remise a plat";
            running = false;
        }
        break;
    }
    return this->brain->finishManeuverTick(running);
}

SCManeuverDefensiveTurn::SCManeuverDefensiveTurn(SCAIBrain *brain) : SCManeuver(brain, 4) {
}

int SCManeuverDefensiveTurn::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    float range = owner->mission->intel.range_gun;
    bool has_target = target != nullptr && target->plane != nullptr;
    if (!has_target || ctx.aspect > 20.0f || this->brain->tooSlow() || this->brain->tooLow() || (ctx.aircraft && ctx.behind)) {
        return 0;
    }
    // menace de la cible (octet +0x52 de son modèle, combat_class) : 6 ou moins, pas candidate
    if (target->object->entity->combat_class <= 6) {
        return 0;
    }
    int score = 5;
    if (ctx.nose_angle < 35.0f) {
        score += (ctx.future_angle > 135.0f && ctx.aspect < 45.0f) ? 4 : -10;
    } else if (ctx.aspect < 30.0f && ctx.nose_angle > 90.0f) {
        score += 2;
        if (ctx.nose_angle > 135.0f && ctx.dist < range) {
            score += 2;
        }
    } else {
        if (ctx.aspect > 45.0f) {
            score -= 2;
        }
        if (ctx.nose_angle < 90.0f) {
            score -= 2;
        }
        if (ctx.dist > 2.0f * range) {
            score -= 3;
        }
    }
    if (ctx.ias < ctx.min_speed) {
        score -= 8;
    } else if (ctx.ias < ctx.cruise) {
        score -= 2;
    }
    return (std::max)(0, (std::min)(9, score));
}

void SCManeuverDefensiveTurn::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->start_heading = this->brain->owner->plane->forward.Azimuth();
    this->uses++;
    this->side = this->brain->ctx.side >= 0.0f ? 1 : 0;
}

bool SCManeuverDefensiveTurn::update() {
    this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    float turned = std::fabs(signed180(owner->plane->forward.Azimuth() - this->start_heading));
    if (turned >= 90.0f || this->timer < 0.0f) {
        if (pilot->CmdPitchTo(10.0f, 10.0f)) {
            this->end_reason = turned >= 90.0f ? "cap tourne de 90 deg puis assiette +10" : "minuteur puis assiette +10";
            return this->brain->finishManeuverTick(false);
        }
        if (this->timer < -2.0f) {
            this->end_reason = "minuteur depasse de 2 s";
            return this->brain->finishManeuverTick(false);
        }
        return this->brain->finishManeuverTick(true);
    }
    float bank = this->brain->tooLow() ? 60.0f : 90.0f;
    float wanted = this->side == 1 ? bank : -bank;
    if (pilot->CmdRollTo(wanted, 30.0f)) {
        pilot->CmdRollTo(wanted, 5.0f);
        pilot->CmdPitchStick(16.0f);
    }
    return this->brain->finishManeuverTick(true);
}

SCManeuverVerticalReversal::SCManeuverVerticalReversal(SCAIBrain *brain) : SCManeuver(brain, 5) {
}

int SCManeuverVerticalReversal::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    RSIntel &intel = owner->mission->intel;
    float range = intel.range_gun;
    int uses = this->uses;
    bool has_target = target != nullptr && target->plane != nullptr;
    this->phase_hint = 3;
    if (!has_target || !ctx.aircraft) {
        return 0;
    }
    if (this->brain->tooSlow() || ctx.behind || ctx.ias < ctx.cruise) {
        return 0;
    }
    int score = 3 - uses * 2;
    float dz = ctx.future_rel.y;
    if (dz < -2500.0f) {
        score -= 7;
    } else if (dz >= 1250.0f) {
        score += 2;
    }
    if (ctx.nose_angle < 35.0f) {
        score += (ctx.future_angle > 145.0f && ctx.aspect < 45.0f) ? 4 : -10;
    } else if (ctx.nose_angle > 90.0f && ctx.aspect < 45.0f) {
        if (ctx.dist < 2.0f * range) {
            score += 7;
        } else {
            score -= 2;
        }
    }
    if (ctx.my_speed < ctx.target_speed / 2.0f) {
        score -= 4;
    } else if (ctx.my_speed < ctx.target_speed) {
        score -= 2;
    } else if (ctx.my_speed > 2.0f * ctx.target_speed) {
        score += 2;
    }
    score += this->brain->decisionWeight();
    if (this->brain->tooLow()) {
        score += 4;
    } else if (owner->plane->y > (float)intel.unknown_range) {
        score -= 6;
        this->phase_hint = 1;
    }
    return (std::max)(0, (std::min)(9, score));
}

void SCManeuverVerticalReversal::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->uses++;
    this->timer = 5.0f;
    this->phase = this->phase_hint;
}

// Escape::update du jeu : le minuteur écoulé termine la manœuvre, mais la phase de l'image s'exécute encore
bool SCManeuverVerticalReversal::update() {
    bool has_target = this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    CombatContext &ctx = this->brain->ctx;
    float cruise = (float)owner->object->entity->jdyn->ai_speed_cruise;
    bool expired = this->timer < 0.0f;
    // MVRS_ID5_TickVerticalReversal_1011F (loc_1025E) : vitesse max JDYN+0x80 en phases 2 a 4
    if (this->phase >= 2 && this->phase <= 4) {
        this->brain->speedThrottle((float)owner->object->entity->jdyn->ai_speed_max);
    } else {
        this->brain->speedThrottle(cruise);
    }
    Vector3D direction = has_target ? ctx.D : owner->plane->forward;
    int phase_before = this->phase;
    bool running = true;
    switch (this->phase) {
    case 1:
        if (owner->plane->y < (float)owner->mission->intel.unknown_range - 2500.0f) {
            this->phase = 2;
        } else {
            pilot->CmdPitchTo(-30.0f, 10.0f);
        }
        break;
    case 2:
        if (owner->plane->worldVelocity().Length() >= cruise) {
            this->phase = 3;
        } else if (this->brain->tooLow()) {
            pilot->CmdPitchTo(5.0f, 2.0f);
        } else {
            pilot->CmdPitchTo(-30.0f, 5.0f);
        }
        break;
    case 3:
        if (pilot->CmdPitchTo(0.0f, 5.0f) && pilot->CmdRollTo(0.0f, 5.0f)) {
            this->phase = 4;
        }
        break;
    case 4:
        if (pilot->CmdPitchTo(90.0f, 10.0f)) {
            this->phase = 5;
        }
        break;
    case 5: {
        // cap pris, et cible plus basse ou vitesse sous le décrochage
        float r = pilot->BearingToRef(direction);
        pilot->CmdRollTo(pilot->BankAngle() + r, 5.0f);
        if (std::fabs(r) < 5.0f && (direction.y < 0.0f || this->brain->tooSlow())) {
            this->phase = 6;
        }
        break;
    }
    case 6:
        pilot->CmdPitchStick(16.0f);
        if (pilot->NosePitch() <= 45.0f) {
            this->phase = 7;
        }
        break;
    case 7:
        if (pilot->CmdPitchTo(has_target ? direction.Elevation() : 0.0f, 10.0f)) {
            this->phase = 8;
        }
        break;
    case 8:
        if (pilot->CmdRollTo(0.0f, 10.0f)) {
            this->phase = 9;
        }
        break;
    default:
        this->end_reason = "ailes a plat (phase 8)";
        running = false;
        break;
    }
    // loc_10AA1 / loc_105B9 : minuteur remis a 10 s a chaque changement de phase
    if (this->phase != phase_before) {
        this->timer = 10.0f;
    }
    if (expired && running) {
        this->end_reason = "minuteur";
        running = false;
    }
    return this->brain->finishManeuverTick(running);
}

SCManeuverSplitS::SCManeuverSplitS(SCAIBrain *brain) : SCManeuver(brain, 6) {
}

int SCManeuverSplitS::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    float range = owner->mission->intel.range_gun;
    int uses = this->uses;
    bool has_target = target != nullptr && target->plane != nullptr;
    this->phase_hint = 3;
    if (!has_target || !ctx.aircraft) {
        return 0;
    }
    bool blocked = owner->plane->y < this->brain->floorAltitude() + 4000.0f || ctx.behind;
    if (blocked) {
        return 0;
    }
    int score = 3 - uses * 2;
    float dz = ctx.future_rel.y;
    if (dz > -2000.0f) {
        score -= 7;
    } else {
        score += 2;
    }
    if (ctx.nose_angle < 35.0f) {
        score += (ctx.future_angle > 145.0f && ctx.aspect < 45.0f) ? 4 : -10;
    } else if (ctx.nose_angle > 90.0f && ctx.aspect < 45.0f) {
        if (ctx.dist < 2.0f * range) {
            score += 7;
        } else {
            score -= 2;
        }
    }
    if (ctx.ias > ctx.cruise) {
        score -= 4;
        this->phase_hint = 2;
    } else if (this->brain->tooSlow()) {
        score += 6;
    }
    if (ctx.my_speed > 2.0f * ctx.target_speed) {
        score -= 6;
    } else if (ctx.my_speed > ctx.target_speed) {
        score -= 3;
    } else if (ctx.my_speed < ctx.target_speed) {
        score += 2;
    }
    return (std::max)(0, (std::min)(9, score));
}

void SCManeuverSplitS::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->uses++;
    this->timer = 5.0f;
    this->phase = this->phase_hint;
}

bool SCManeuverSplitS::update() {
    bool has_target = this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    CombatContext &ctx = this->brain->ctx;
    float cruise = (float)owner->object->entity->jdyn->ai_speed_cruise;
    if (this->timer <= 0.0f) {
        this->end_reason = "minuteur";
        return this->brain->finishManeuverTick(false);
    }
    this->brain->speedThrottle(cruise);
    Vector3D direction = has_target ? ctx.D : owner->plane->forward;
    int phase_before = this->phase;
    bool running = true;
    switch (this->phase) {
    case 1:
        if (pilot->CmdPitchTo(30.0f, 5.0f) && owner->plane->y > this->brain->floorAltitude() + 2000.0f) {
            this->phase = 2;
        } else if (owner->plane->y > this->brain->floorAltitude() + 2000.0f) {
            this->phase = 2;
        }
        break;
    case 2:
        this->brain->speedThrottle((float)owner->object->entity->jdyn->ai_speed_min);
        pilot->CmdPitchTo(20.0f, 5.0f);
        if (owner->plane->worldVelocity().Length() < cruise) {
            this->phase = 3;
        }
        break;
    case 3:
        if (pilot->CmdPitchTo(0.0f, 5.0f) && pilot->CmdRollTo(180.0f, 5.0f)) {
            this->phase = 4;
        }
        break;
    case 4:
        if (pilot->CmdPitchTo(-90.0f, 5.0f)) {
            this->phase = 5;
        }
        break;
    case 5: {
        float r = pilot->BearingToRef(direction);
        pilot->CmdRollTo(pilot->BankAngle() + r, 5.0f);
        if (std::fabs(r) < 5.0f || this->brain->tooSlow()) {
            this->phase = 6;
        }
        break;
    }
    case 6:
        pilot->CmdPitchStick(16.0f);
        if (pilot->NosePitch() >= -45.0f) {
            this->phase = 7;
        }
        break;
    case 7:
        if (pilot->CmdPitchTo(has_target ? direction.Elevation() : 0.0f, 5.0f)) {
            this->phase = 8;
        }
        break;
    default:
        if (pilot->CmdRollTo(0.0f, 5.0f)) {
            this->end_reason = "ailes a plat (phase 8)";
            running = false;
        }
        break;
    }
    // loc_10AA1 / loc_105B9 : minuteur remis a 10 s a chaque changement de phase
    if (this->phase != phase_before) {
        this->timer = 10.0f;
    }
    return this->brain->finishManeuverTick(running);
}

SCManeuverPursuit::SCManeuverPursuit(SCAIBrain *brain) : SCManeuver(brain, 7) {
}

int SCManeuverPursuit::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    float range = owner->mission->intel.range_gun;
    int flying = owner->profile->ai.atrb.FL;
    bool has_target = target != nullptr && target->plane != nullptr;
    this->bits = 0;
    // C228::check : la note est bornée de 1 à 9 dans tous les cas, sans cible aussi
    if (owner->plane->wing_stall > 0 || !has_target) {
        return 1;
    }
    int score = 5;
    if (flying > 13 || this->brain->skillCheck(flying, -7)) {
        if (ctx.aspect < 90.0f) {
            this->bits |= 1;
        }
        if (ctx.nose_angle > 110.0f) {
            this->bits |= 1;
            score -= 3;
        } else if (ctx.nose_angle < 50.0f) {
            score += 3;
        }
        if (ctx.target_vel_angle < 90.0f) {
            score += 4;
        }
        float elevation = ctx.D.Elevation();
        if (elevation > 45.0f) {
            score -= (int)((elevation - 20.0f) * 6.0f / 25.0f) + 4;
            score -= this->brain->tooSlow() ? 4 : 2;
        } else if (elevation < -30.0f) {
            score -= 4;
        } else {
            score += 4;
        }
        if (ctx.aircraft && ctx.behind) {
            this->point = ctx.future_rel;
            this->bits |= 2;
            score += 10;
        } else if (ctx.aircraft && ctx.head_on) {
            this->point = ctx.future_rel;
            this->bits |= 8;
            score += 10;
        }
    } else if ((ctx.nose_angle < 60.0f && ctx.target_vel_angle < 60.0f) || ctx.dist > range) {
        score += 2;
    } else {
        score -= 2;
    }
    return (std::max)(1, (std::min)(9, score));
}

void SCManeuverPursuit::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->timer = (this->bits & 1) ? 1.0f : 2.0f;
    if ((this->bits & 0x0A) != 0 && !this->brain->tooLow()) {
        this->timer = 4.0f;
    }
    this->bits &= ~0x14;
}

// MVRS_ID7_TickPursuit_10BD9
bool SCManeuverPursuit::update() {
    bool has_target = this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    CombatContext &ctx = this->brain->ctx;
    SCMissionActors *target = this->target;
    if (!has_target) {
        this->end_reason = "sans cible";
        return this->brain->finishManeuverTick(false);
    }
    bool running = true;
    // minuteur ecoule : Behavior_PopFinished_75612, le tick va quand meme au bout
    bool expired = this->timer < 0.0f;
    if (this->bits & 2) {
        this->pursuit_aspect = ctx.target_vel_angle;
    }
    if ((this->bits & 4) || ((this->bits & 2) && this->pursuit_aspect >= 80.0f)) {
        if (this->bits & 2) {
            this->bits = (this->bits & ~2) | 4;
        } else if (this->pursuit_aspect < 80.0f) {
            this->bits &= ~4;
        }
        // point decale memorise (horizontal), montee a 45 deg si pas trop lent
        Vector3D direction(this->point.x, 0.0f, this->point.z);
        if (!this->brain->tooSlow()) {
            direction.y = sqrtf(direction.x * direction.x + direction.z * direction.z);
        }
        pilot->CmdGuidance(direction);
        this->brain->speedThrottle(this->brain->referenceSpeed());
    } else if (this->bits & 0x10) {
        if (ctx.nose_angle <= 45.0f) {
            this->brain->interceptDispatcher(target);
            this->bits &= ~0x10;
        } else if (pilot->CmdGuidance(this->point)) {
            // l'original passe la position absolue memorisee comme direction (AI_GuidanceCmd_FromOwnPos)
            this->bits &= ~0x10;
        }
    } else if (this->brain->collisionCourse(target)) {
        // AI_CollisionCourseTest_DD21 : seul le tick s'arrete (jmp loc_11159), la poursuite continue
    } else if (this->bits & 8) {
        float threshold = 2.0f * ctx.target_speed * ctx.target_speed / 9.0f;
        if (ctx.dist <= threshold) {
            this->timer = 4.0f;
            this->bits = (this->bits | 0x10) & ~8;
            this->point = target->plane->position + target->plane->worldVelocity() * 4.0f;
        } else {
            this->brain->interceptDispatcher(target);
        }
    } else {
        if (ctx.nose_angle <= 60.0f && ctx.aspect < 60.0f) {
            this->bits |= 8;
            this->brain->interceptDispatcher(target);
        } else if (this->brain->interceptDispatcher(target)) {
            this->end_reason = "aligne ou recalage de visee";
            running = false;
        }
    }
    if (expired) {
        this->end_reason = "minuteur";
        running = false;
    }
    return this->brain->finishManeuverTick(running);
}

SCManeuverZoomClimb::SCManeuverZoomClimb(SCAIBrain *brain) : SCManeuver(brain, 13) {
}

int SCManeuverZoomClimb::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    CombatContext &ctx = this->brain->ctx;
    RSIntel &intel = owner->mission->intel;
    float range = intel.range_gun;
    int uses = this->uses;
    bool has_target = target != nullptr && target->plane != nullptr;
    if (!has_target || this->brain->tooSlow() || owner->plane->y >= owner->object->entity->jdyn->ai_engage_range) {
        return 0;
    }
    int score = 1 - 2 * uses;
    bool not_far_below = ctx.D.y > -400.0f;
    if (ctx.target_speed < ctx.my_speed && not_far_below && ctx.my_speed >= (ctx.cruise + this->brain->referenceSpeed()) / 2.0f && ctx.aircraft && (ctx.behind || ctx.head_on)) {
        if (ctx.target_speed <= ctx.min_speed) {
            score += 5;
        } else {
            score += (int)(5.0f * (ctx.my_speed - ctx.target_speed) / ctx.target_speed);
        }
    }
    if (ctx.dist > (float)intel.range_long && ctx.aspect < 30.0f) {
        score += 5;
    } else if (ctx.dist < range) {
        score -= 5;
        if (ctx.aspect < 20.0f) {
            score -= 5;
        }
    }
    // C1B0::check : (n - 2) + 1 si n vaut 2 ou plus, sinon -((2 - n) + 1)
    int weight = owner->object->entity->jdyn->ai_decision_weight;
    if (weight >= 2) {
        score += (weight - 2) + 1;
    } else {
        score -= (2 - weight) + 1;
    }
    if (this->brain->tooLow()) {
        score += 4;
    }
    return (std::max)(0, (std::min)(9, score));
}

void SCManeuverZoomClimb::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->uses++;
    this->timer = 4.0f;
    this->phase = 1;
}

bool SCManeuverZoomClimb::update() {
    bool has_target = this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    CombatContext &ctx = this->brain->ctx;
    float cruise = (float)owner->object->entity->jdyn->ai_speed_cruise;
    if (!has_target) {
        this->end_reason = "sans cible";
        return this->brain->finishManeuverTick(false);
    }
    float horizontal = sqrtf(ctx.D.x * ctx.D.x + ctx.D.z * ctx.D.z);
    // MVRS_ID13_TickZoomClimb_113FD
    if (this->phase == 1) {
        if (horizontal < (float)owner->mission->intel.range_long) {
            this->end_reason = "cible a moins de 17 700 m";
            return this->brain->finishManeuverTick(false);
        }
        // AI_GuidanceCmd_FromOwnPos(D horizontal, 0Ah) : le 0Ah n'est pas un cran de manette
        Vector3D direction = ctx.D;
        direction.y = 0.0f;
        if (pilot->CmdGuidance(direction)) {
            this->phase = 2;
        }
    } else if (this->phase == 2) {
        if (this->brain->tooSlow()) {
            if (pilot->CmdPitchTo(0.0f, 5.0f)) {
                pilot->CmdRollTo(0.0f, 5.0f);
            }
        } else {
            this->phase = 3;
        }
        pilot->CmdThrottle(10);
    } else if (this->phase == 3) {
        // sortie testee avant le second decompte du minuteur, sur la distance 3D
        if (this->timer < 0.0f || this->brain->tooSlow() || ctx.dist < (float)owner->mission->intel.range_long) {
            this->phase = 4;
        }
        this->timer -= SCAIBrain::TICK_DURATION;
        float angle = 30.0f;
        if (ctx.ias > cruise) {
            float min_speed = (float)owner->object->entity->jdyn->ai_speed_min;
            angle = (std::min)(60.0f, 30.0f + 30.0f * (ctx.ias - cruise) / min_speed);
        }
        if (pilot->CmdPitchTo(angle, 5.0f)) {
            pilot->CmdRollTo(0.0f, 5.0f);
        }
        pilot->CmdThrottle(10);
    } else {
        this->brain->speedThrottle(cruise);
        if (pilot->CmdPitchTo(0.0f, 5.0f)) {
            this->end_reason = "remise a plat (phase 4)";
            return this->brain->finishManeuverTick(false);
        }
    }
    return this->brain->finishManeuverTick(true);
}

SCManeuverGroundAvoid::SCManeuverGroundAvoid(SCAIBrain *brain) : SCManeuver(brain, 14) {
}

int SCManeuverGroundAvoid::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    bool has_target = target != nullptr && target->plane != nullptr;
    if (has_target || owner->pilot->autopilotActive()) {
        return 0;
    }
    int flying = owner->profile->ai.atrb.FL;
    float clear = (std::min)(9.0f * (float)(std::max)(flying, 8) / 32.0f, 5.0f);
    float height = owner->plane->y - owner->plane->groundlevel;
    float roll = owner->pilot->BankAngle();
    float vertical_speed = owner->plane->worldVelocity().y;
    if (height < clear * (1.0f + sinf(degreeToRad(roll / 2.0f)) / 2.0f)) {
        return 10;
    }
    if (owner->plane->y < this->brain->floorAltitude() && vertical_speed < 0.0f) {
        return 10;
    }
    return 0;
}

bool SCManeuverGroundAvoid::update() {
    this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    bool eject = this->brain->ejectDecision(2);
    if (eject || this->timer < 0.0f) {
        this->end_reason = eject ? "ejection" : "minuteur";
        return this->brain->finishManeuverTick(false);
    }
    float vertical_speed = owner->plane->worldVelocity().y;
    if (vertical_speed > 0.0f && owner->plane->y > this->brain->floorAltitude()) {
        pilot->CmdPitchTo(30.0f, 10.0f);
        pilot->CmdThrottle(10);
        this->end_reason = "en montee au-dessus du plancher";
        return this->brain->finishManeuverTick(false);
    }
    bool nose_down = pilot->NosePitch() < 0.0f;
    pilot->CmdThrottle(nose_down && this->brain->ctx.ias > this->brain->referenceSpeed() ? 1 : 10);
    pilot->CmdPitchTo(30.0f, 10.0f);
    return this->brain->finishManeuverTick(true);
}

SCManeuverStallRecovery::SCManeuverStallRecovery(SCAIBrain *brain) : SCManeuver(brain, 15) {
}

int SCManeuverStallRecovery::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    bool has_target = target != nullptr && target->plane != nullptr;
    if (has_target || owner->pilot->autopilotActive()) {
        return 0;
    }
    if (owner->plane->wing_stall > 0) {
        return 10;
    }
    if (this->brain->ctx.ias <= this->brain->ctx.min_speed && owner->pilot->NosePitch() > 30.0f) {
        return 10;
    }
    return 0;
}

bool SCManeuverStallRecovery::update() {
    this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    if (this->timer < 0.0f) {
        this->end_reason = "minuteur";
        return this->brain->finishManeuverTick(false);
    }
    if (this->brain->ejectDecision(1)) {
        this->end_reason = "ejection";
        return this->brain->finishManeuverTick(false);
    }
    bool stalled = owner->plane->wing_stall > 0;
    if ((!stalled || this->brain->ctx.ias > this->brain->referenceSpeed()) && pilot->NosePitch() <= 0.0f) {
        this->end_reason = "nez sous l'horizon";
        return this->brain->finishManeuverTick(false);
    }
    if (pilot->NosePitch() > 60.0f && stalled) {
        pilot->CmdThrottle(0);
    } else {
        pilot->CmdThrottle(10);
        if (!stalled) {
            pilot->CmdPitchTo(-30.0f, 10.0f);
        }
    }
    return this->brain->finishManeuverTick(true);
}

SCManeuverRegainSpeed::SCManeuverRegainSpeed(SCAIBrain *brain) : SCManeuver(brain, 16) {
}

int SCManeuverRegainSpeed::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    int flying = this->brain->owner->profile->ai.atrb.FL;
    return flying < 12 ? 1 : 0;
}

void SCManeuverRegainSpeed::start(SCMissionActors *target, uint8_t level) {
    this->brain->beginManeuver(this, target, level);
    this->timer = 1.5f;
}

bool SCManeuverRegainSpeed::update() {
    this->brain->beginManeuverTick();
    SCMissionActors *owner = this->brain->owner;
    SCPilot *pilot = owner->pilot;
    float cruise = (float)owner->object->entity->jdyn->ai_speed_cruise;
    if (this->timer < 0.0f || this->brain->ctx.ias >= (cruise + this->brain->referenceSpeed()) / 2.0f) {
        this->end_reason = this->timer < 0.0f ? "minuteur" : "vitesse atteinte";
        return this->brain->finishManeuverTick(false);
    }
    this->brain->speedThrottle((float)owner->object->entity->jdyn->ai_speed_max);
    pilot->CmdPitchTo(5.0f, 5.0f);
    return this->brain->finishManeuverTick(true);
}

SCManeuverGroundAttack::SCManeuverGroundAttack(SCAIBrain *brain) : SCManeuver(brain, 19) {
}

int SCManeuverGroundAttack::check(SCMissionActors *target) {
    this->brain->buildCombatContext(target);
    SCMissionActors *owner = this->brain->owner;
    SCMissionActors *candidate = this->brain->ground_target != nullptr ? this->brain->ground_target : owner->target;
    bool ground_ok = candidate != nullptr && !candidate->is_destroyed && candidate->object != nullptr && candidate->object->entity != nullptr && candidate->object->entity->target_type == 2;
    return (ground_ok && (this->brain->loadedWeaponMask() & 0xFC) != 0) ? 5 : 0;
}

bool SCManeuverGroundAttack::update() {
    this->brain->beginManeuverTick();
    SCPilot *pilot = this->brain->owner->pilot;
    if (this->brain->ground_target == nullptr) {
        this->end_reason = "sans cible au sol";
        return this->brain->finishManeuverTick(false);
    }
    pilot->ClearGuidance();
    this->brain->updateGroundAttack(this->brain->ground_target);
    bool running = this->brain->ground_attack_active;
    if (!running) {
        this->end_reason = "attaque au sol terminee";
    }
    return this->brain->finishManeuverTick(running);
}

SCManeuverSteer::SCManeuverSteer(SCAIBrain *brain) : SCManeuver(brain, 20) {
}

// MVRS_ID20_TickApplyGuidance_11A04 : direction memorisee, plein gaz, pendant le minuteur
bool SCManeuverSteer::update() {
    this->brain->beginManeuverTick();
    bool running = this->brain->tickSegment(this->segment, this->segment_timer);
    if (!running) {
        this->end_reason = "segment fini";
    }
    return this->brain->finishManeuverTick(running);
}

std::string SCManeuverReacquire::describe() {
    char text[160];
    snprintf(text, sizeof(text), "segments %d, minuterie du segment %.2f", this->segments, this->segment_timer);
    return text;
}

std::string SCManeuverBreak::describe() {
    char text[160];
    snprintf(text, sizeof(text), "cote %d", this->side);
    return text;
}

std::string SCManeuverJink::describe() {
    char text[160];
    snprintf(text, sizeof(text), "minuterie du segment %.2f, alternance %d", this->segment_timer, this->jink_flip);
    return text;
}

std::string SCManeuverDefensiveTurn::describe() {
    char text[160];
    snprintf(text, sizeof(text), "cote %d, cap initial %.1f", this->side, this->start_heading);
    return text;
}

std::string SCManeuverVerticalReversal::describe() {
    char text[160];
    snprintf(text, sizeof(text), "phase de depart %d", this->phase_hint);
    return text;
}

std::string SCManeuverSplitS::describe() {
    char text[160];
    snprintf(text, sizeof(text), "phase de depart %d", this->phase_hint);
    return text;
}

std::string SCManeuverPursuit::describe() {
    char text[160];
    snprintf(text, sizeof(text), "bits 0x%02X, point (%.0f, %.0f, %.0f), aspect poursuite %.1f", this->bits, this->point.x, this->point.y, this->point.z, this->pursuit_aspect);
    return text;
}

std::string SCManeuverSteer::describe() {
    char text[160];
    snprintf(text, sizeof(text), "direction (%.2f, %.2f, %.2f), minuterie du segment %.2f", this->segment.x, this->segment.y, this->segment.z, this->segment_timer);
    return text;
}
