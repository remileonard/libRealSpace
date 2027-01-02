//
//  WOGBrain.cpp
//  libRealSpace

#include "../strike_commander/precomp.h"
#include "WOGBrain.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGPilot.h"
#include "WOGProf.h"

namespace {
const uint8_t MASK_FLYING_LIMIT = 6;
const uint8_t MASK_LOW_SKILL = 7;
const uint8_t MASK_HIGH_SKILL = 3;
// réglages du tir, une valeur par classe d'habileté : débutant, moyen, as
const float GUN_RANGE[WOGIntel::SKILL_CLASSES] = {
    350.0f,
    300.0f,
    275.0f
};
// écart de visée permis = valeur / distance en mètres
const float GUN_ANGLE_RANGE[WOGIntel::SKILL_CLASSES] = {
    1500.0f,
    1000.0f,
    500.0f
};
const float AIM_TURN_RATE_DPS[WOGIntel::SKILL_CLASSES] = {
    10.0f,
    30.0f,
    60.0f
};
const float BURST_DURATION[WOGIntel::SKILL_CLASSES] = {
    0.5f,
    0.33f,
    0.25f
};
} // namespace

WOGBrain::WOGBrain(SCMissionActors *owner)
    : SCAIBrain(owner) {
    if (owner->profile == nullptr) {
        return;
    }
    if (owner->profile->ai.atrb.FL < MASK_FLYING_LIMIT) {
        this->retarget.mask = MASK_LOW_SKILL;
    } else {
        this->retarget.mask = MASK_HIGH_SKILL;
    }
}

WOGIntel *WOGBrain::intel() {
    return WOGMission::intelOf(this->owner->mission);
}

int WOGBrain::skillClass() {
    return WOGProf::skillClassOf(this->owner->profile);
}

float WOGBrain::floorAltitude() {
    WOGIntel *wogIntel = this->intel();
    if (wogIntel == nullptr) {
        return SCAIBrain::floorAltitude();
    }
    return this->owner->plane->groundlevel + (float)wogIntel->floor_altitude[this->skillClass()];
}

bool WOGBrain::tooLow() {
    WOGIntel *wogIntel = this->intel();
    if (wogIntel == nullptr) {
        return SCAIBrain::tooLow();
    }
    return this->owner->plane->y < this->floorAltitude();
}

// les regles de la radio de Strike Commander (SCAIBrain::say) ne sont pas etablies pour Wings of Glory : le message part tel quel
bool WOGBrain::say(uint8_t message, bool urgent) {
    return owner->setMessage(message);
}

// les evenements radio de Strike Commander ne sont pas etablis pour ce jeu
void WOGBrain::noteHit(SCSimulatedObject *weapon, SCMissionActors *shooter) {
}

void WOGBrain::radioEvents() {
}

void WOGBrain::abandonPlane(float damage) {
    SCMissionActors *player = this->playerActor();
    if (player != nullptr && player->team_id == owner->team_id) {
        this->say(9, true);
    }
    printf("AI %s#%d ejects (damage %.0f%%)\n", owner->actor_name.c_str(), owner->actor_id, damage * 100.0f);
    owner->plane->ejected = true;
    owner->plane->object->alive = false;
}

WOGPilot *WOGBrain::wogPilot() {
    return static_cast<WOGPilot *>(this->owner->pilot);
}

// une attaque interrompue par un réflexe ou une autre réaction est abandonnée
void WOGBrain::topLevelThink() {
    this->wogPilot()->releaseGun();
    SCAIBrain::topLevelThink();
    if (this->gun_attack && !this->selector_ran) {
        this->endGunAttack("interrompue");
    }
}

bool WOGBrain::receiveWingOrder(WOGWingOrder order, SCMissionActors *from) {
    if (this->leaderActor() != from) {
        return false;
    }
    float distance = (from->plane->position - owner->plane->position).Length();
    if (order == WING_ORDER_ATTACK) {
        this->breakAndAttack(from);
    } else {
        this->formUp();
    }
    printf("AI %s#%d ordre %d recu a %.0f m, etat d'ailier %d\n", owner->actor_name.c_str(), owner->actor_id, (int)order, distance, formation.leader_state);
    return true;
}

void WOGBrain::breakAndAttack(SCMissionActors *leader) {
    if (!this->attack_ordered) {
        this->nav_before_order = nav;
    }
    this->attack_ordered = true;
    this->abandonBehavior();
    nav.reference = leader;
    nav.radius = SEARCH_RADIUS;
    nav.altitude = SEARCH_ALTITUDE;
    nav.speed = SEARCH_SPEED;
    formation.leader_state = 1;
    objective_locked = true;
}

void WOGBrain::formUp() {
    this->endAttackOrder();
    this->abandonBehavior();
    owner->target = nullptr;
    formation.leader_state = 0;
    objective_locked = false;
}

void WOGBrain::endAttackOrder() {
    if (!this->attack_ordered) {
        return;
    }
    this->attack_ordered = false;
    nav.reference = this->nav_before_order.reference;
    nav.radius = this->nav_before_order.radius;
    nav.altitude = this->nav_before_order.altitude;
    nav.speed = this->nav_before_order.speed;
}

// ordre d'attaquer : combat, sinon retour vers le chef, sinon recherche autour de lui
bool WOGBrain::searchAndDestroy() {
    this->followAllyExec(this->followLeader());
    objective_locked = true;
    this->decide("ordre du chef : rompre et attaquer");
    if (!this->combatStep(true) && !this->navSolutionToPoint()) {
        this->wander();
    }
    return true;
}

// avec l'ordre de détruire, une manœuvre en cours n'empêche pas d'attaquer à la mitrailleuse
bool WOGBrain::runGoalSelectors() {
    if (this->attack_ordered && owner->current_command == OP_SET_OBJ_FOLLOW_ALLY && formation.leader_state == 1) {
        return this->searchAndDestroy();
    }
    this->endAttackOrder();
    bool target_alive = this->owner->target != nullptr && this->owner->target->plane != nullptr && this->owner->target->plane->object->alive;
    bool engaged = this->air_target != nullptr && this->air_target->plane != nullptr && this->air_target->plane->object->alive;
    if (!this->owner->plane->on_ground && this->owner->current_command == OP_SET_OBJ_DESTROY_TARGET && target_alive && engaged && this->isRunning(BEHAVIOR_MANEUVER)) {
        return this->combatStep(false);
    }
    return SCAIBrain::runGoalSelectors();
}

bool WOGBrain::canStartGunAttack(float range, float angle) {
    if (range > ATTACK_RANGE || angle > ATTACK_ANGLE_DEG) {
        return false;
    }
    return !this->tooLow() && (this->loadedWeaponMask() & WOGPilot::GUN_MASK) != 0;
}

void WOGBrain::startGunAttack(float range, float angle) {
    this->gun_attack = true;
    this->attack_time = ATTACK_DURATION;
    this->burst_time = 0.0f;
    printf("AI %s#%d attaque mitrailleuse sur %s : %.0f m, ecart %.1f deg, classe %d\n", owner->actor_name.c_str(), owner->actor_id, air_target->actor_name.c_str(), range, angle, this->skillClass());
}

void WOGBrain::endGunAttack(const char *reason) {
    this->gun_attack = false;
    this->wogPilot()->releaseGun();
    printf("AI %s#%d fin d'attaque mitrailleuse (%s), rafale %.2f s\n", owner->actor_name.c_str(), owner->actor_id, reason, this->burst_time);
}

// attaque à la mitrailleuse : le nez tourne vers le point à viser, puis une courte rafale ; vrai tant que l'attaque dure
bool WOGBrain::behaviorSelector() {
    if (air_target == nullptr || air_target->plane == nullptr || !air_target->plane->object->alive) {
        return false;
    }
    WOGPilot *pilot = this->wogPilot();
    int skill = this->skillClass();
    float range = (air_target->plane->position - owner->plane->position).Length();
    Vector3D lead = pilot->gunLead(air_target);
    float angle = owner->plane->forward.AngleBetween(lead);
    if (!this->gun_attack) {
        if (!this->canStartGunAttack(range, angle)) {
            return false;
        }
        this->startGunAttack(range, angle);
    }
    selector_ran = true;
    bool on_target = range < GUN_RANGE[skill] && angle * range < GUN_ANGLE_RANGE[skill];
    bool expert = owner->profile->ai.atrb.FL > EXPERT_FLYING;
    float turn_rate = expert ? EXPERT_TURN_RATE_DPS : AIM_TURN_RATE_DPS[skill];
    if (on_target && !expert) {
        turn_rate /= ON_TARGET_TURN_DIVISOR;
    }
    bool trigger = on_target || this->burst_time > 0.0f;
    if (trigger && this->burst_time == 0.0f) {
        printf("AI %s#%d tire sur %s : %.0f m, ecart %.1f deg\n", owner->actor_name.c_str(), owner->actor_id, air_target->actor_name.c_str(), range, angle);
    }
    pilot->BeginManual();
    if (angle > WINGS_LEVEL_ANGLE_DEG) {
        pilot->CmdGuidance(lead);
    } else {
        pilot->CmdRollTo(0.0f, WINGS_LEVEL_DEADZONE_DEG);
    }
    this->speedThrottle(air_target->plane->worldVelocity().Length() + (skill == 0 ? NOVICE_EXTRA_SPEED : 0.0f));
    pilot->aimGun(air_target, turn_rate, trigger);
    this->attack_time -= TICK_DURATION;
    if (trigger) {
        this->burst_time += TICK_DURATION;
    }
    if (this->burst_time >= BURST_DURATION[skill]) {
        this->gun_attack = false;
    } else if (this->attack_time <= 0.0f) {
        this->endGunAttack("2 s sans rafale complete");
    }
    return true;
}
