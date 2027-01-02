//
//  WOGPilot.cpp
//  libRealSpace

#include "WOGPilot.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGPlane.h"
#include "WOGProf.h"
#include "../engine/gametimer.h"
#include <algorithm>

bool WOGPilot::CmdRollTo(float bank_deg, float deadzone_deg) {
    if (this->actor != nullptr) {
        WOGIntel *intel = WOGMission::intelOf(this->actor->mission);
        if (intel != nullptr) {
            float limit = (float)intel->bank_deg[WOGProf::skillClassOf(this->actor->profile)];
            bank_deg = (std::clamp)(bank_deg, -limit, limit);
        }
    }
    return SCPilot::CmdRollTo(bank_deg, deadzone_deg);
}

float WOGPilot::rollStickFromError(float error, float dt) {
    float max_rate = this->plane->maxRollRate();
    if (max_rate == 0.0f) {
        return 0.0f;
    }
    float rate = -(float)this->plane->roll_speed;
    float target = rate + ROLL_RESPONSE_PER_S * ROLL_RESPONSE_PER_S * error - 2.0f * ROLL_RESPONSE_PER_S * rate;
    target = (std::clamp)(target, -max_rate, max_rate);
    return 16.0f * target / max_rate;
}

// tir à la mitrailleuse demandé par WOGBrain, appliqué à chaque image jusqu'à releaseGun
void WOGPilot::aimGun(SCMissionActors *target, float turn_rate_dps, bool trigger) {
    this->gun_target = target;
    this->gun_turn_rate_dps = turn_rate_dps;
    this->gun_trigger = trigger;
}

void WOGPilot::releaseGun() {
    this->gun_target = nullptr;
    this->gun_trigger = false;
}

// direction du point à viser : position de la cible quand la balle y arrive, la balle part avec la vitesse de l'avion
Vector3D WOGPilot::gunLead(SCMissionActors *target) {
    Vector3D direction = target->plane->position - this->plane->position;
    float speed = 0.0f;
    for (auto weap : this->plane->weaps_load) {
        if (weap != nullptr && weap->nb_weap > 0 && weap->objct->wdat->weapon_id == GUN_WEAPON_ID) {
            speed = WOGPlane::bulletSpeed(weap->objct);
            break;
        }
    }
    if (speed <= 0.0f) {
        return direction;
    }
    Vector3D relative = target->plane->worldVelocity() - this->plane->worldVelocity();
    return direction + relative * (direction.Length() / speed);
}

void WOGPilot::turnNoseTo(Vector3D direction, float max_angle_deg) {
    direction.Normalize();
    Vector3D nose = this->plane->forward;
    float angle = nose.AngleBetween(direction);
    if (angle > max_angle_deg) {
        nose = nose + (direction - nose) * (max_angle_deg / angle);
        nose.Normalize();
    } else {
        nose = direction;
    }
    Vector3D span(this->plane->ptw.v[0][0], this->plane->ptw.v[0][1], this->plane->ptw.v[0][2]);
    PlaneAttitudeEvent event;
    event.plane = this->plane;
    AttitudeFromAxes(nose, span, event.yaw, event.pitch, event.roll);
    MessageBus::getInstance().publish(std::make_unique<PlaneAttitudeEvent>(event));
}

void WOGPilot::FlyTo() {
    SCPilot::FlyTo();
    if (this->gun_target == nullptr || this->plane == nullptr || !this->plane->object->alive || !this->gun_target->plane->object->alive) {
        return;
    }
    this->turnNoseTo(this->gunLead(this->gun_target), this->gun_turn_rate_dps * GameTimer::getInstance().getDeltaTime());
    if (this->gun_trigger) {
        this->Fire(GUN_MASK, this->gun_target);
    }
}
