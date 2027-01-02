//
//  WOGAirshipModel.cpp
//  libRealSpace

#include "WOGAirshipModel.h"

namespace {
const float SAME_ALTITUDE = 0.01f;
const float HULL_HALF_LENGTH = 200.0f;
const float HULL_KEEL = 12.0f;
const float HULL_RADIUS = 45.0f;
const float HULL_SMOKE_HEIGHT = 20.0f;
const float HULL_SMOKE_SCALE = 0.75f;
const float WRECK_SECONDS = 15.0f;
const float WRECK_TIP_BACK = 5.0f;
const int AIR_PUFFS = 6;
const int GROUND_PUFFS = 18;

float noseAngle(float x, float z) {
    return radToDegree(atan2f(x, -z));
}
} // namespace

void WOGAirshipModel::start(Vector3D where, float cap, float speed) {
    this->position = where;
    this->heading = cap;
    this->pitch = 0.0f;
    this->velocity = Vector3D(sinf(degreeToRad(cap)) * speed, 0.0f, -cosf(degreeToRad(cap)) * speed);
}

float WOGAirshipModel::groundSpeed() {
    return sqrtf(this->velocity.x * this->velocity.x + this->velocity.z * this->velocity.z);
}

void WOGAirshipModel::move(float dt) {
    this->position = this->position + this->velocity * dt;
    if (this->groundSpeed() > 0.0f) {
        this->heading = noseAngle(this->velocity.x, this->velocity.z);
    }
}

float WOGAirshipModel::approach(float value, float wanted, float step) {
    if (value < wanted) {
        return (std::min)(value + step, wanted);
    }
    return (std::max)(value - step, wanted);
}

WOGZeppelinModel::WOGZeppelinModel(const WOGZEPD &data) {
    this->data = data;
}

void WOGZeppelinModel::changeSpeed(float wanted, float dt) {
    float speed = this->groundSpeed();
    float angle = degreeToRad(this->heading);
    if (speed > 0.0f) {
        angle = degreeToRad(noseAngle(this->velocity.x, this->velocity.z));
    }
    speed = approach(speed, wanted, this->data.acceleration * dt);
    this->velocity.x = sinf(angle) * speed;
    this->velocity.z = -cosf(angle) * speed;
}

void WOGZeppelinModel::turnTowards(Vector3D destination, float dt) {
    float speed = this->groundSpeed();
    if (speed == 0.0f) {
        return;
    }
    float angle = noseAngle(this->velocity.x, this->velocity.z);
    float turn = noseAngle(destination.x - this->position.x, destination.z - this->position.z) - angle;
    if (turn > 180.0f) {
        turn -= 360.0f;
    } else if (turn < -180.0f) {
        turn += 360.0f;
    }
    angle = degreeToRad(approach(angle, angle + turn, this->data.turn_rate * dt));
    this->velocity.x = sinf(angle) * speed;
    this->velocity.z = -cosf(angle) * speed;
}

// Altitude tenue tant qu'il reste de la portance, enfoncement au-delà
void WOGZeppelinModel::settle(float damage, float dt) {
    float lift = this->data.lift - this->data.lift_loss * damage;
    if (lift >= 0.0f) {
        this->velocity.y = approach(this->velocity.y, 0.0f, this->data.damping * dt);
    } else {
        this->velocity.y = approach(this->velocity.y, lift, this->data.sink_rate * damage * dt);
    }
}

// Zeppelin::climb (0x485A0) et Zeppelin::steer (0x483B4) : pleine vitesse seulement sans aucun dégât
void WOGZeppelinModel::flyTo(Vector3D destination, float damage, float dt) {
    this->changeSpeed(damage > 0.0f ? 0.0f : this->data.max_speed, dt);
    float lift = this->data.lift - this->data.lift_loss * damage;
    float climb = destination.y - this->position.y;
    if (fabsf(climb) < SAME_ALTITUDE || (climb > 0.0f && lift <= 0.0f)) {
        this->settle(damage, dt);
    } else if (climb > 0.0f) {
        this->velocity.y = approach(this->velocity.y, lift, this->data.damping * damage * dt);
    } else {
        this->velocity.y = approach(this->velocity.y, -this->data.lift_loss, this->data.sink_rate * dt);
    }
    this->turnTowards(destination, dt);
    this->move(dt);
}

// Zeppelin::limitSpeed (0x48ABC)
void WOGZeppelinModel::hold(float damage, float dt) {
    this->changeSpeed(0.0f, dt);
    this->settle(damage, dt);
    this->move(dt);
}

WOGBalloonModel::WOGBalloonModel(const WOGBLND &data) {
    this->data = data;
}

// Balloon::climb (0x34C9C) : droit vers le point, arrêt à moins d'une seconde de vol
void WOGBalloonModel::flyTo(Vector3D destination, float damage, float dt) {
    Vector3D way = destination - this->position;
    float climb = way.y;
    way.y = 0.0f;
    float distance = way.Length();
    this->velocity = Vector3D(0.0f, 0.0f, 0.0f);
    if (distance >= this->data.speed) {
        this->velocity = way * (this->data.speed / distance);
    }
    float lift = this->data.lift - this->data.sink * damage;
    if (fabsf(climb) < SAME_ALTITUDE) {
        this->velocity.y = (std::min)(lift, 0.0f);
    } else if (climb > 0.0f) {
        this->velocity.y = lift;
    } else {
        this->velocity.y = -this->data.sink;
    }
    this->move(dt);
}

void WOGBalloonModel::hold(float damage, float dt) {
    (void)damage;
    (void)dt;
    this->velocity = Vector3D(0.0f, 0.0f, 0.0f);
}

// DeadZeppelin::setUp (0x49554) : inclinaison finale de 30 à 75 degrés, vitesse de bascule tirée au hasard
WOGWreckModel::WOGWreckModel(const WOGDZPD &data) {
    this->data = data;
    this->stop_pitch = -30.0f - (float)(std::rand() % 46);
    this->tilt = -(float)(std::max)(std::rand() % 51, 25) / 50.0f;
    this->time_left = WRECK_SECONDS;
}

void WOGWreckModel::flyTo(Vector3D destination, float damage, float dt) {
    (void)destination;
    this->hold(damage, dt);
}

void WOGWreckModel::hold(float damage, float dt) {
    (void)damage;
    this->position = this->position + this->velocity * dt;
}

float WOGWreckModel::restAltitude(float ground) {
    return ground + HULL_HALF_LENGTH * sinf(degreeToRad(fabsf(this->pitch))) - HULL_KEEL;
}

// DeadZeppelin::fall (0x48F6C) : chute et bascule ; au sol, la coque se redresse, puis brûle pendant la durée de l'épave
void WOGWreckModel::fall(float ground, float dt) {
    this->smoking = false;
    if (!this->landed && this->position.y <= this->restAltitude(ground)) {
        this->landed = true;
        printf("EPAVE: au sol, tangage %.0f degres\n", this->pitch);
    }
    if (this->landed) {
        this->velocity = Vector3D(0.0f, 0.0f, 0.0f);
        this->tilt = this->pitch < 0.0f ? WRECK_TIP_BACK : 0.0f;
    } else if (-this->velocity.y < this->data.max_speed) {
        float kept = powf(0.5f, dt / ORIGINAL_FRAME_SECONDS);
        this->velocity.y = (std::max)(this->velocity.y - this->data.acceleration * dt, -this->data.max_speed);
        this->velocity.x *= kept;
        this->velocity.z *= kept;
    }
    this->hold(0.0f, dt);
    if (!this->landed && this->pitch <= this->stop_pitch) {
        return;
    }
    float step = this->tilt * this->data.pitch_rate * dt;
    this->pitch += step;
    if (step < 0.0f) {
        return;
    }
    if (this->landed) {
        this->pitch = (std::min)(this->pitch, 0.0f);
        this->position.y = this->restAltitude(ground);
    }
    this->smoking = true;
    if (step > 0.0f && this->pitch < 0.0f) {
        return;
    }
    this->time_left -= dt;
}

bool WOGWreckModel::isSmoking() {
    return this->smoking;
}

bool WOGWreckModel::isFinished() {
    return this->time_left < 0.0f;
}

int WOGWreckModel::smokePuffs() {
    return this->landed ? GROUND_PUFFS : AIR_PUFFS;
}

Vector3D WOGWreckModel::smokePoint() {
    float along = 0.0f;
    if (this->landed) {
        float spread = (std::max)(this->pitch + 90.0f, 9.0f) / 90.0f;
        along = 190.0f - (float)(std::rand() % 401) * spread;
    } else {
        float spread = (WRECK_SECONDS - this->time_left) / WRECK_SECONDS;
        along = (float)(std::rand() % 401 - 200) * spread;
    }
    float radius = HULL_RADIUS * HULL_SMOKE_SCALE * (1.0f - fabsf(along) / HULL_HALF_LENGTH);
    float angle = degreeToRad((float)(std::rand() % 360));
    return Vector3D(along, radius * sinf(angle) + HULL_SMOKE_HEIGHT, radius * cosf(angle));
}
