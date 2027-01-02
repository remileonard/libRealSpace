//
//  WOGMissionActorsAirship.cpp
//  libRealSpace

#include "WOGMissionActorsAirship.h"
#include "WOGMission.h"

WOGMissionActorsAirship::~WOGMissionActorsAirship() {
    delete this->model;
    delete this->wreck;
}

void WOGMissionActorsAirship::setUp() {
    this->intact = static_cast<WOGEntity *>(this->object->entity);
    this->start_position = this->object->position;
    this->start_azymuth = this->object->azymuth;
    if (this->intact->airship == WOGEntity::AIRSHIP_ZEPPELIN) {
        this->model = new WOGZeppelinModel(this->intact->zepd);
    } else {
        this->model = new WOGBalloonModel(this->intact->blnd);
    }
}

bool WOGMissionActorsAirship::restsOnGround() {
    return false;
}

void WOGMissionActorsAirship::restore() {
    this->object->entity = this->intact;
    this->object->position = this->start_position;
    this->object->azymuth = this->start_azymuth;
    this->object->pitch = 0;
    this->flying = false;
    this->has_destination = false;
    this->wreck_done = false;
    delete this->wreck;
    this->wreck = nullptr;
    delete this->smoke;
    this->smoke = nullptr;
}

// ZeppelinType::hit (0x48168) et BalloonType::hit (0x34898) : destruction d'un coup, avec une chance sur 100 par point de dégât pour
// un Zeppelin, cinq pour un ballon
int WOGMissionActorsAirship::impactPoints(int points) {
    int chance = this->intact->airship == WOGEntity::AIRSHIP_ZEPPELIN ? points : points * 5;
    bool whole = std::rand() % 101 <= chance;
    printf("DIRIGEABLE: %s#%d touche, %d points, %s, reste %d avant l'impact\n", this->actor_name.c_str(), this->actor_id, points, whole ? "detruit d'un coup" : "degats simples", this->health);
    return whole ? this->intact->health : points;
}

float WOGMissionActorsAirship::damageFraction() {
    float full = (float)this->intact->health;
    return (std::clamp)((full - (float)this->health) / full, 0.0f, 1.0f);
}

// Zeppelin::notify (0x482CC) et Balloon::notify (0x349E4) : seul l'ordre d'aller à un point les fait voler
bool WOGMissionActorsAirship::setObjective(prog_op command, uint8_t arg) {
    bool changed = this->current_command != command || this->current_command_arg != arg;
    bool in_progress = SCMissionActors::setObjective(command, arg);
    if (command == OP_SET_OBJ_FLY_TO_AREA) {
        return in_progress;
    }
    this->has_destination = false;
    if (command != OP_SET_OBJ_FLY_TO_WP) {
        return in_progress;
    }
    this->destination = this->mission->mission->mission_data.spots[arg]->position;
    Vector3D way = this->destination - this->object->position;
    float height = fabsf(way.y);
    way.y = 0.0f;
    bool arrived = way.Length() < ARRIVAL_DISTANCE && height < ARRIVAL_HEIGHT;
    if (changed || arrived != this->current_command_executed) {
        printf("DIRIGEABLE: %s#%d point %d (%.0f, %.0f, %.0f), a %.0f m, ecart d'altitude %.0f m, %s\n", this->actor_name.c_str(), this->actor_id, arg, this->destination.x, this->destination.y, this->destination.z, way.Length(), height, arrived ? "atteint" : "en route");
    }
    this->current_command_executed = arrived;
    this->has_destination = !arrived;
    return !arrived;
}

int WOGMissionActorsAirship::getDistanceToSpot(uint8_t arg) {
    Vector3D way = this->mission->mission->mission_data.spots[arg]->position - this->object->position;
    return (int)way.Length() / 1000;
}

void WOGMissionActorsAirship::onMissionUpdate(const MissionUpdateEvent &event) {
    SCMissionActors::onMissionUpdate(event);
    if (!this->is_active) {
        this->flying = false;
        if (this->is_destroyed) {
            this->updateWreck(event.delta_time);
        }
        return;
    }
    if (this->is_destroyed) {
        return;
    }
    if (this->profile == nullptr) {
        this->runUpdateScript();
    }
    this->fly(event.delta_time);
}

// SCMissionActors::onMissionUpdate n'exécute le script que d'un objet qui a un profil ; GBALLOON n'en a pas
void WOGMissionActorsAirship::runUpdateScript() {
    if (this->on_update.empty()) {
        return;
    }
    SCProg *prog = this->mission->createProg(this, this->on_update, this->object->on_mission_update);
    prog->execute();
    delete prog;
}

void WOGMissionActorsAirship::place(WOGAirshipModel *source) {
    this->object->position = source->position;
    this->object->azymuth = (uint16_t)(((int)lroundf(source->heading) % 360 + 360) % 360);
    this->object->pitch = (uint16_t)(((int)lroundf(source->pitch) % 360 + 360) % 360);
}

void WOGMissionActorsAirship::fly(float dt) {
    if (!this->flying) {
        this->flying = true;
        this->model->start(this->object->position, (float)this->object->azymuth, (float)this->object->speed);
        printf("DIRIGEABLE: %s#%d %s en vol a %.0f m, cap %d, %d m/s, %d points de vie\n", this->actor_name.c_str(), this->actor_id, this->object->member_name.c_str(), this->object->position.y, this->object->azymuth, this->object->speed, this->health);
    }
    if (this->has_destination) {
        this->model->flyTo(this->destination, this->damageFraction(), dt);
    } else {
        this->model->hold(this->damageFraction(), dt);
    }
    this->place(this->model);
    if (this->object->alive && this->object->position.y < this->mission->groundUnder(this)) {
        printf("DIRIGEABLE: %s#%d touche le sol, detruit\n", this->actor_name.c_str(), this->actor_id);
        this->object->alive = false;
    }
}

// ObjType::destroy (0x40640) : l'épave du chunk DEST prend la place de l'objet, avec 60 % de sa vitesse
void WOGMissionActorsAirship::nextWreck() {
    const float kept_speed = 0.6f;
    WOGAirshipModel *previous = this->wreck != nullptr ? this->wreck : this->model;
    WOGEntity *entity = static_cast<WOGEntity *>(this->wreck != nullptr ? this->object->entity : this->intact);
    WOGEntity *next = dynamic_cast<WOGEntity *>(entity->destroyed_object);
    WOGWreckModel *fallen = nullptr;
    if (next != nullptr && next->airship == WOGEntity::AIRSHIP_WRECK) {
        fallen = new WOGWreckModel(next->dzpd);
        fallen->start(previous->position, previous->heading, 0.0f);
        fallen->velocity = previous->velocity * kept_speed;
        this->object->entity = next;
        printf("EPAVE: %s#%d devient %s a %.0f m\n", this->actor_name.c_str(), this->actor_id, entity->destroyed_object_name.c_str(), previous->position.y);
    } else {
        this->wreck_done = true;
        this->object->entity = this->mission->ownEntity(this->mission->createEntity());
        printf("EPAVE: %s#%d disparait, objet suivant %s absent\n", this->actor_name.c_str(), this->actor_id, entity->destroyed_object_name.c_str());
    }
    delete this->wreck;
    this->wreck = fallen;
}

void WOGMissionActorsAirship::updateWreck(float dt) {
    if (this->wreck_done) {
        if (this->smoke == nullptr || this->smoke->getParticles().empty()) {
            this->is_hidden = true;
        }
        return;
    }
    if (this->wreck == nullptr) {
        this->nextWreck();
        return;
    }
    this->wreck->fall(this->mission->groundUnder(this), dt);
    this->place(this->wreck);
    this->emitSmoke(dt);
    if (this->wreck->isFinished()) {
        dynamic_cast<WOGMission *>(this->mission)->explodeWreck(this);
        this->nextWreck();
    }
}

void WOGMissionActorsAirship::emitSmoke(float dt) {
    if (!this->wreck->isSmoking()) {
        return;
    }
    if (this->smoke == nullptr) {
        this->smoke = new SCSmokeSet();
        this->smoke->init(&RSSmokeSet::getInstance(), WRECK_SMOKE, (uint32_t)(uintptr_t)this);
    }
    this->smoke_wait -= dt;
    if (this->smoke_wait > 0.0f) {
        return;
    }
    this->smoke_wait = ORIGINAL_FRAME_SECONDS;
    Vector3D orientation = {
        degreeToRad(360.0f - this->wreck->heading + 90.0f),
        degreeToRad(this->wreck->pitch),
        0.0f
    };
    for (int i = 0; i < this->wreck->smokePuffs(); i++) {
        this->smoke->spawn(smokeEmissionPoint(this->wreck->position, orientation, this->wreck->smokePoint()), this->wreck->velocity);
    }
}
