#include "PSMission.h"
#include "PSMissionParser.h"
#include "PSArea.h"
#include "PSBrain.h"
#include "PSMissionActors.h"
#include "PSEntity.h"
#include "PSPlane.h"
#include "PSProg.h"
#include "PSState.h"
#include "PSDamage.h"
#include "PSCameraDirector.h"
#include "../strike_commander/SCAIBrain.h"

PSMission::PSMission() {
    delete this->camera_director;
    this->camera_director = new PSCameraDirector();
    this->last_time = SDL_GetTicks();
    this->last_tick = 0;
    this->tick_counter = 0;
    this->tps = 0;
    this->digital_fx = Config::getInstance().getBool("Sound", "digital_fx", false);
}
PSMission::PSMission(std::string mission_name, std::unordered_map<std::string, RSEntity *> *objCache) {
    delete this->camera_director;
    this->camera_director = new PSCameraDirector();
    this->mission_name = mission_name;
    this->obj_cache = objCache;
    this->last_time = SDL_GetTicks();
    this->last_tick = 0;
    this->tick_counter = 0;
    this->tps = 0;
    this->loadMission();
    this->digital_fx = Config::getInstance().getBool("Sound", "digital_fx", false);
    subscription_id = this->messageBus.subscribeEvent(std::bind(&PSMission::onEvent, this, std::placeholders::_1));
}

bool PSMission::applyFlightOptions() {
    PSState &state = PSState::getInstance();
    bool music = state.flightOption(PSState::OPTION_MUSIC, false) != 0;
    bool effects = state.flightOption(PSState::OPTION_SOUND_EFFECTS, false) != 0;
    bool speech = state.flightOption(PSState::OPTION_SPEECH, false) != 0;
    bool engine = state.flightOption(PSState::OPTION_ENGINE_SOUND, false) != 0;
    bool effects_changed = effects != this->synth_fx || speech != this->speech_on;
    this->difficulty = state.flightOption(PSState::OPTION_ENEMY_AI, true);
    this->applyDifficulty();
    this->easy_gun_hits = state.flightOption(PSState::OPTION_EASY_GUN_HITS, false) != 0;
    this->midair_collisions = state.flightOption(PSState::OPTION_MIDAIR_COLLISIONS, false) != 0;
    this->effects_by_option = true;
    this->digital_fx = effects;
    this->synth_fx = effects;
    this->speech_on = speech;
    this->engine_on = engine;
    if (music != this->music_on) {
        this->music_on = music;
        if (music) {
            this->resumeMusic();
        } else {
            this->Mixer.stopMusic(true);
        }
    }
    printf("PSMission: tir facilite %d, collisions du joueur %d\n", this->easy_gun_hits, this->midair_collisions);
    printf("PSMission: musique %d, effets %d, voix %d, moteur %d, IA ennemie %d\n", music, effects, speech, engine, this->difficulty);
    return effects_changed;
}

int PSMission::shellPointsOnPlane(int points, int flight_model) {
    if (flight_model == PSPlane::FLIGHT_MODEL_ACE) {
        return points;
    }
    return points / 2;
}

int PSMission::shellPointsOnShip(int points, int flight_model) {
    int divisor = 4;
    if (flight_model == PSPlane::FLIGHT_MODEL_ACE) {
        divisor = 2;
    } else if (flight_model == PSPlane::FLIGHT_MODEL_ROOKIE) {
        divisor = 16;
    }
    return (std::max)(points / divisor, 1);
}

int PSMission::blastPoints(int points, int flight_model) {
    if (flight_model == PSPlane::FLIGHT_MODEL_ACE) {
        points *= 2;
    } else if (flight_model == PSPlane::FLIGHT_MODEL_ROOKIE) {
        points /= 2;
    }
    return (std::max)(points, 1);
}

std::string PSMission::selectHitZone(const std::vector<std::string> &zones) {
    return PSDamage::selectZone(zones);
}

bool PSMission::isShip(SCMissionActors *actor) {
    return dynamic_cast<PSMissionActorsShip *>(actor) != nullptr;
}

bool PSMission::usesHitBoxes(SCSimulatedObject *weapon, SCMissionActors *victim) {
    (void)weapon;
    RSEntity *entity = victim->object->entity;
    if (entity == nullptr || entity->extent_radius <= 0.0f || entity->hit_boxes.empty()) {
        return false;
    }
    return victim->plane != nullptr || PSMission::isShip(victim);
}

bool PSMission::usesZoneDamage(SCMissionActors *victim) {
    return victim->plane != nullptr || PSMission::isShip(victim);
}

bool PSMission::usesBlast(SCSimulatedObject *weapon) {
    return weapon->obj->entity_type != EntityType::tracer && weapon->obj->explos != nullptr && weapon->obj->explos->x > 0;
}

bool PSMission::blastZone(SCSimulatedObject *weapon, SCMissionActors *victim, float radius, std::string &zone) {
    zone = "BIGSPHER";
    RSEntity *entity = victim->object->entity;
    if (!this->usesHitBoxes(weapon, victim)) {
        return true;
    }
    Vector3D origin;
    Vector3D right;
    Vector3D up;
    Vector3D back;
    SCSimulatedObject::modelFrame(victim, origin, right, up, back);
    Vector3D delta(weapon->x - origin.x, weapon->y - origin.y, weapon->z - origin.z);
    float center[3];
    center[0] = delta.DotProduct(&right);
    center[1] = -delta.DotProduct(&back);
    center[2] = delta.DotProduct(&up);
    std::vector<std::string> zones;
    for (auto &box : entity->hit_boxes) {
        float squared = 0.0f;
        for (int axis = 0; axis < 3; axis++) {
            float nearest = (std::clamp)(center[axis], box.minimum[axis], box.maximum[axis]);
            squared += (center[axis] - nearest) * (center[axis] - nearest);
        }
        if (squared <= radius * radius) {
            zones.push_back(box.zone);
        }
    }
    zone = PSDamage::selectZone(zones);
    return !zone.empty();
}

bool PSMission::detonate(SCSimulatedObject *weapon, SCMissionActors *touched) {
    RSEntity *bomb = weapon->obj;
    Vector3D position(weapon->x, weapon->y, weapon->z);
    float radius = (float)bomb->explos->x;
    float power = (float)bomb->explos->y;
    printf("BOMBE: %s explose a (%.0f, %.0f, %.0f), touche %s, choc %d, souffle %.0f sur %.0f m\n", bomb->name.c_str(), position.x, position.y, position.z, touched != nullptr ? touched->actor_name.c_str() : "rien", (int)bomb->contact_damage, power, radius);
    if (touched != nullptr) {
        if (bomb->explos->objct != nullptr) {
            this->explosions.push_back(new SCExplosion(bomb->explos->objct, position));
        }
        this->playEffect(SoundEffectIds::EXPLOSION_1, position);
        if (bomb->contact_damage > 0) {
            weapon->hit_points = bomb->contact_damage;
            touched->hasBeenHit(weapon, weapon->shooter);
        }
    }
    for (auto actor : this->actors) {
        if (actor->object == nullptr || actor->object->entity == nullptr || actor->is_destroyed || !actor->object->alive) {
            continue;
        }
        if (!actor->is_active && actor != this->player) {
            continue;
        }
        Vector3D center = actor->object->position;
        if (actor->plane != nullptr) {
            center = Vector3D(actor->plane->x, actor->plane->y, actor->plane->z);
        }
        float distance = (std::max)(0.0f, (center - position).Length() - actor->object->entity->extent_radius);
        if (distance >= radius) {
            continue;
        }
        std::string zone;
        if (!this->blastZone(weapon, actor, radius, zone)) {
            continue;
        }
        weapon->hit_zone = zone;
        weapon->hit_points = (int)(power * (radius - distance) / radius);
        actor->hasBeenHit(weapon, weapon->shooter);
    }
    return true;
}

PSEntity *PSMission::impactEntity(RSEntity *plane) {
    std::unique_ptr<PSEntity> &impact = this->impact_entities[plane];
    if (impact == nullptr) {
        impact = std::make_unique<PSEntity>();
        impact->initImpact(plane, CONTACT_POINTS);
    }
    return impact.get();
}

void PSMission::planeStrikesShip(SCMissionActors *pilot, SCMissionActors *ship) {
    printf("IMPACT: %s#%d percute %s#%d\n", pilot->actor_name.c_str(), pilot->actor_id, ship->actor_name.c_str(), ship->actor_id);
    SCSimulatedObject impact;
    impact.obj = this->impactEntity(pilot->object->entity);
    impact.shooter = pilot;
    impact.mission = this;
    impact.x = pilot->plane->x;
    impact.y = pilot->plane->y;
    impact.z = pilot->plane->z;
    Vector3D velocity = pilot->plane->worldVelocity();
    impact.vx = velocity.x;
    impact.vy = velocity.y;
    impact.vz = velocity.z;
    this->detonate(&impact, ship);
}

bool PSMission::damageByZone(SCMissionActors *victim, SCSimulatedObject *weapon, int points) {
    PSMissionActorsShip *ship = dynamic_cast<PSMissionActorsShip *>(victim);
    if (ship != nullptr) {
        return ship->takeZoneDamage(weapon, points);
    }
    PSPlane *plane = static_cast<PSPlane *>(victim->plane);
    if (points > 0) {
        plane->takeZoneDamage(weapon->hit_zone, points);
    }
    victim->health = plane->systemsLeft();
    int percent = plane->damagePercent();
    int limit = (int)victim->object->entity->damage_loss_percent;
    printf("DEGATS: %s recoit %d points de %s sur %s, degats %d %%, perte a %d %%, pilote tue %d\n", victim->actor_name.c_str(), points, weapon->obj->name.c_str(), weapon->hit_zone.c_str(), percent, limit, plane->isPilotKilled() ? 1 : 0);
    return percent >= limit;
}

int PSMission::hitPoints(SCMissionActors *victim, SCSimulatedObject *weapon) {
    const int player_side = 1;
    int points = weapon->hit_points >= 0 ? weapon->hit_points : SCMission::hitPoints(victim, weapon);
    EntityType type = victim->object->entity->entity_type;
    bool ship = type == EntityType::ship || type == EntityType::carr;
    bool shell = weapon->obj->entity_type == EntityType::tracer;
    if (victim->plane == nullptr && !ship && victim->object->entity->indestructible) {
        return 0;
    }
    if (ship && shell && victim->team_id != player_side) {
        return (std::max)(points / 2, 1);
    }
    if (victim->team_id != player_side || (victim->plane == nullptr && !ship)) {
        return points;
    }
    int flight_model = PSState::getInstance().flightOption(PSState::OPTION_FLIGHT_MODEL, true);
    int received = points;
    if (!shell) {
        received = PSMission::blastPoints(points, flight_model);
    } else if (ship) {
        received = PSMission::shellPointsOnShip(points, flight_model);
    } else {
        received = PSMission::shellPointsOnPlane(points, flight_model);
    }
    printf("DEGATS: %s touche par %s, %d points au lieu de %d, modele de vol %d\n", victim->actor_name.c_str(), weapon->obj->name.c_str(), received, points, flight_model);
    return received;
}

bool PSMission::canCollide(SCMissionActors *actor) {
    if (actor->plane == nullptr || actor->is_destroyed || !actor->object->alive) {
        return false;
    }
    if (actor != this->player && (!actor->is_active || actor->is_hidden)) {
        return false;
    }
    return !actor->plane->ejected && !actor->plane->crached;
}

bool PSMission::collisionZones(SCMissionActors *first, SCMissionActors *second, float seconds, std::string &first_zone, std::string &second_zone) {
    Vector3D first_position(first->plane->x, first->plane->y, first->plane->z);
    Vector3D second_position(second->plane->x, second->plane->y, second->plane->z);
    Vector3D first_velocity = first->plane->worldVelocity();
    Vector3D second_velocity = second->plane->worldVelocity();
    Vector3D gap = second_position - first_position;
    Vector3D closing = second_velocity - first_velocity;
    float reach = first->object->entity->extent_radius + second->object->entity->extent_radius;
    if (gap.Length() > reach + closing.Length() * seconds) {
        return false;
    }
    float closest = 0.0f;
    float speed_squared = closing.DotProduct(&closing);
    if (speed_squared > 0.0f) {
        closest = std::clamp(-gap.DotProduct(&closing) / speed_squared, 0.0f, seconds);
    }
    const float moments[] = {
        0.0f,
        closest,
    };
    for (float moment : moments) {
        std::vector<PlaneBox> first_boxes = this->planeBoxes(first, first_position + first_velocity * moment);
        std::vector<PlaneBox> second_boxes = this->planeBoxes(second, second_position + second_velocity * moment);
        std::vector<std::string> first_zones;
        std::unordered_map<std::string, std::string> second_zones;
        for (auto &first_box : first_boxes) {
            std::vector<std::string> touched;
            for (auto &second_box : second_boxes) {
                if (boxesTouch(first_box, second_box)) {
                    touched.push_back(second_box.zone);
                }
            }
            std::string zone = this->selectHitZone(touched);
            if (!zone.empty()) {
                first_zones.push_back(first_box.zone);
                second_zones[first_box.zone] = zone;
            }
        }
        first_zone = this->selectHitZone(first_zones);
        if (!first_zone.empty()) {
            second_zone = second_zones[first_zone];
            return true;
        }
    }
    return false;
}

void PSMission::collidePlane(SCMissionActors *victim, SCMissionActors *other, const std::string &zone) {
    const int player_side = 1;
    int points = CONTACT_POINTS;
    if (victim->team_id == player_side) {
        points = PSMission::blastPoints(points, PSState::getInstance().flightOption(PSState::OPTION_FLIGHT_MODEL, true));
    }
    victim->last_hit_by = other;
    if (victim == this->player) {
        this->player_hit = true;
    }
    if (victim->brain != nullptr) {
        victim->brain->just_hit = true;
        victim->brain->last_attacker = other;
        victim->brain->noteHit(nullptr, other);
    }
    PSPlane *plane = static_cast<PSPlane *>(victim->plane);
    plane->spawnDebris();
    plane->takeZoneDamage(zone, points);
    victim->health = plane->systemsLeft();
    int percent = plane->damagePercent();
    int limit = (int)victim->object->entity->damage_loss_percent;
    printf("COLLISION: %s recoit %d points de %s sur %s, degats %d %%, perte a %d %%\n", victim->actor_name.c_str(), points, other->actor_name.c_str(), zone.c_str(), percent, limit);
    if (percent < limit) {
        return;
    }
    this->noteDestroyed(victim, nullptr, other);
    victim->object->alive = false;
    if (victim->brain != nullptr) {
        victim->brain->planeDestroyed();
    }
    if (victim->object->entity->explos != nullptr) {
        this->explosions.push_back(new SCExplosion(victim->object->entity->explos->objct, victim->object->position));
        this->playEffect(SoundEffectIds::EXPLOSION_1, victim->object->position);
    }
    other->score += 100;
    other->plane_down += 1;
}

void PSMission::checkMidairCollisions(float seconds) {
    if (this->player == nullptr) {
        return;
    }
    for (size_t i = 0; i < this->actors.size(); i++) {
        SCMissionActors *first = this->actors[i];
        for (size_t j = i + 1; j < this->actors.size() && this->canCollide(first); j++) {
            SCMissionActors *second = this->actors[j];
            if (!this->canCollide(second)) {
                continue;
            }
            bool with_player = first == this->player || second == this->player;
            if (with_player && !this->midair_collisions) {
                continue;
            }
            std::string first_zone;
            std::string second_zone;
            if (!this->collisionZones(first, second, seconds, first_zone, second_zone)) {
                continue;
            }
            printf("COLLISION: %s#%d (%s) et %s#%d (%s)\n", first->actor_name.c_str(), first->actor_id, first_zone.c_str(), second->actor_name.c_str(), second->actor_id, second_zone.c_str());
            this->collidePlane(first, second, first_zone);
            this->collidePlane(second, first, second_zone);
        }
    }
}

PSMission::~PSMission() {
    for (auto turret : this->turrets) {
        delete turret;
    }
    this->turrets.clear();
}

// Un enfant SWPN d'un avion ou d'un navire devient une tourelle qui suit son porteur. Montage dans le repère du modèle
// (nez = z, haut = y, droite = x du chunk CHLD), angles du chunk (axe X = tangage, axe Y = roulis, axe vertical = lacet).
void PSMission::createTurrets(SCMissionActors *actor) {
    if (actor->object->entity == nullptr) {
        return;
    }
    for (auto child : static_cast<PSEntity *>(actor->object->entity)->turret_mounts) {
        if (child->objct->swpn_data == nullptr) {
            continue;
        }
        MISN_PART *part = new MISN_PART();
        this->added_parts.push_back(part);
        part->id = actor->object->id;
        part->member_name = child->objct->name;
        part->entity = child->objct;
        part->position = actor->object->position;
        PSMissionActorsTurret *turret = new PSMissionActorsTurret();
        turret->parent = actor;
        turret->actor_name = child->name;
        turret->actor_id = actor->actor_id;
        turret->object = part;
        turret->creation_part = *part;
        turret->health = child->objct->health;
        turret->team_id = actor->team_id;
        turret->mission = this;
        turret->is_active = false;
        turret->mount = child;
        PSEntity *entity = static_cast<PSEntity *>(child->objct);
        printf("PSMission: tourelle %s sur %s#%d, decalage nez %.3f haut %.3f droite %.3f m, tangage %.1f roulis %.1f lacet %.1f, secteur %s elevation [%.0f, %.0f] gisement [%.0f, %.0f], munitions %d, portee %d\n", child->name.c_str(), actor->actor_name.c_str(), actor->actor_id, child->z, child->y, child->x, child->pitch, child->roll, child->yaw, entity->has_gun_arc ? "GARC" : "absent", entity->arc_elevation_min, entity->arc_elevation_max, entity->arc_azimuth_min, entity->arc_azimuth_max, child->objct->swpn_data->weapons_round, child->objct->swpn_data->effective_range);
        this->turrets.push_back(turret);
    }
}

RSEntity *PSMission::createEntity() {
    return new PSEntity();
}

SCPilot *PSMission::createPilot() {
    return new PSPilot();
}

SCPlane *PSMission::createPlane(MISN_PART *part) {
    return new PSPlane(this->area, part);
}

// Un navire se pose sur l'eau, jamais sur son propre pont.
float PSMission::groundUnder(SCMissionActors *actor) {
    if (isShip(actor)) {
        return this->area->RSArea::getY(actor->object->position.x, actor->object->position.z);
    }
    return SCMission::groundUnder(actor);
}

// Avion d'un objet de mission : copie de SCMission::createAiPlane, avec un PSPlane.
void PSMission::createAiPlane(SCMissionActors *actor) {
    MISN_PART *part = actor->object;
    actor->pilot = this->createPilot();
    actor->pilot->actor = actor;
    actor->plane = this->createPlane(part);
    actor->plane->yaw = (360 - part->azymuth) * 10.0f;
    for (auto &sys : actor->object->entity->sysm) {
        for (auto &subsys : sys.second) {
            actor->plane->system_health[sys.first][subsys.first] = subsys.second;
        }
    }
    part->weapon_load.shrink_to_fit();
    if (part->weapon_load.size() > 0) {
        std::string weapon_path_name = Assets.object_root_path + part->weapon_load + ".IFF";
        std::transform(weapon_path_name.begin(), weapon_path_name.end(), weapon_path_name.begin(), ::toupper);
        TreEntry *weapon_entry = Assets.GetEntryByName(weapon_path_name.c_str());
        part->entity->weaps.clear();
        part->entity->weaps.shrink_to_fit();
        static_cast<PSEntity *>(part->entity)->loadWeaponLoad(weapon_entry->data, weapon_entry->size);
    }
    actor->plane->InitLoadout();
    actor->plane->pilot = actor;
    // Un objet placé dans une zone n'a ici que son décalage : le centre de la zone est ajouté à l'activation. Au sol
    // ou en vol, manette et vitesse se décident à la position réelle (le jeu ne crée l'objet qu'à l'activation, à sa
    // position finale : PartEntry_ResolveSpawnPositionAndActivate_5313D).
    Vector3D spawn = part->position;
    bool in_area = part->placement == 0 && part->area_id < this->mission->mission_data.areas.size();
    if (in_area) {
        spawn += this->mission->mission_data.areas[part->area_id]->position;
    }
    float spawn_ground = this->area->getY(spawn.x, spawn.z);
    if (!in_area && abs(spawn_ground - part->position.y) <= 10) {
        part->position.y = spawn_ground;
    }
    actor->plane->on_ground = part->speed == 0;
    if (spawn.y < spawn_ground) {
        actor->plane->on_ground = true;
    }
    if (actor->plane->on_ground) {
        if (actor->plane->GetWheel() == 0) {
            actor->plane->SetWheel();
        }
    }
    if (!actor->plane->on_ground) {
        actor->plane->SetThrottle(100);
        actor->pilot->target_climb = (int)(spawn.y);
        actor->plane->vz = -20;
        float spawn_yaw = tenthOfDegreeToRad(actor->plane->yaw);
        float spawn_speed = (float)part->speed;
        actor->plane->velocity = Vector3D(-sinf(spawn_yaw) * spawn_speed, 0.0f, -cosf(spawn_yaw) * spawn_speed);
        actor->pilot->target_azimut = actor->plane->azimuthf / 10.0f;
        actor->pilot->target_speed = -20;
    } else {
        actor->plane->SetThrottle(0);
        actor->pilot->target_climb = 0;
        actor->plane->vz = 0;
        actor->pilot->target_azimut = actor->plane->azimuthf / 10.0f;
        actor->pilot->target_speed = 0;
    }
    actor->pilot->plane = actor->plane;
    printf("PSMission: avion de %s#%d, decalage (%.1f, %.1f, %.1f), position reelle (%.1f, %.1f, %.1f), sol %.1f, cap %d, vitesse %d, %s\n", actor->actor_name.c_str(), actor->actor_id, part->position.x, part->position.y, part->position.z, spawn.x, spawn.y, spawn.z, spawn_ground, part->azymuth, part->speed, actor->plane->on_ground ? "au sol" : "en vol");
}

// Pistes des missions de Pacific Strike : RWAYS, RWAYM1, RWAYM2, RWAYN et RUNWAYZ n'ont pas de fichier objet.
bool PSMission::isRunwayName(const std::string &name) {
    return name.rfind("RWAY", 0) == 0 || name.rfind("RUNWAY", 0) == 0;
}

// Entité de type piste sans modèle ; sa boîte est calculée à l'activation depuis la région de piste du terrain qui
// contient l'objet (SCMissionActors::activateTarget).
RSEntity *PSMission::createRunwayEntity(MISN_PART *part) {
    RSEntity *runway_entity = this->ownEntity(this->createEntity());
    runway_entity->name = part->member_name;
    runway_entity->entity_type = EntityType::rnwy;
    runway_entity->health = 50;
    runway_entity->bb.min.x = -1.0f;
    runway_entity->bb.min.y = -1.0f;
    runway_entity->bb.min.z = -1.0f;
    runway_entity->bb.max.x = 1.0f;
    runway_entity->bb.max.y = 1.0f;
    runway_entity->bb.max.z = 1.0f;
    Vector3D position = part->position;
    if (part->placement == 0 && part->area_id < this->mission->mission_data.areas.size()) {
        position += this->mission->mission_data.areas[part->area_id]->position;
    }
    bool inside = false;
    for (auto &runway : this->area->objectOverlay) {
        if (position.x >= runway.lx && position.x <= runway.hx && position.z >= runway.ly && position.z <= runway.hy) {
            inside = true;
            printf("PSMission: piste %d %s a (%.1f, %.1f, %.1f), dans la region X %d a %d, Z %d a %d\n", part->id, part->member_name.c_str(), position.x, position.y, position.z, runway.lx, runway.hx, runway.ly, runway.hy);
            break;
        }
    }
    if (!inside) {
        printf("PSMission: piste %d %s a (%.1f, %.1f, %.1f), dans aucune des %zu regions de piste du terrain\n", part->id, part->member_name.c_str(), position.x, position.y, position.z, this->area->objectOverlay.size());
    }
    return runway_entity;
}

void PSMission::applyCampaign(const PSMissionParser::Campaign &campaign) {
    if (!campaign.present) {
        printf("PSMission: %s sans chunk CAMP\n", this->mission_name.c_str());
        return;
    }
    if (PSState::getInstance().getFlag(PSState::FLAG_MISSION_EDITED) != 0) {
        printf("PSMission: drapeau %d pose, chunk CAMP non applique\n", PSState::FLAG_MISSION_EDITED);
        return;
    }
    if (campaign.sets_plane_stock) {
        for (size_t i = 0; i < campaign.plane_stock.size(); i++) {
            this->setGameFlag((uint16_t)(PSState::VAR_PLANE_STOCK + i), campaign.plane_stock[i]);
            printf("PSMission: CAMP, variable %zu = %d\n", PSState::VAR_PLANE_STOCK + i, campaign.plane_stock[i]);
        }
    }
    for (size_t i = 0; i < campaign.wingmen.size(); i++) {
        this->setGameFlag((uint16_t)(PSState::VAR_WINGMEN + i), campaign.wingmen[i]);
        printf("PSMission: CAMP, ailier %zu, variable %zu = %d\n", i + 1, PSState::VAR_WINGMEN + i, campaign.wingmen[i]);
    }
    this->setGameFlag(PSState::VAR_CAMP_71, campaign.variable_71);
    printf("PSMission: CAMP, variable %d = %d\n", PSState::VAR_CAMP_71, campaign.variable_71);
    for (size_t i = 0; i < campaign.variables_150.size(); i++) {
        this->setGameFlag((uint16_t)(PSState::VAR_CAMP_150 + i), campaign.variables_150[i]);
        printf("PSMission: CAMP, variable %zu = %d\n", PSState::VAR_CAMP_150 + i, campaign.variables_150[i]);
    }
    this->setGameFlag(PSState::FLAG_CAMP_6975, campaign.flag_6975);
    printf("PSMission: CAMP, drapeau %d = %d\n", PSState::FLAG_CAMP_6975, campaign.flag_6975);
}

void PSMission::loadLaunchWeapons(const PSLaunchPlan &plan) {
    RSEntity *entity = this->player->object->entity;
    entity->weaps.clear();
    for (const PSLaunchPlan::Load &load : plan.loads) {
        RSEntity::WEAPS *weapon = new RSEntity::WEAPS();
        weapon->name = load.name;
        weapon->nb_weap = load.count;
        weapon->objct = this->LoadEntity(load.name);
        entity->addWeapon(weapon);
    }
    this->player->plane->InitLoadout();
    printf("PSMission: %zu armes du depart chargees sur %s\n", plan.loads.size(), this->player->object->member_name.c_str());
}

RSEntity *PSMission::loadListEntity(uint16_t rank) {
    return this->scriptEntity(this->mission->mission_data.load[rank]->name);
}

// objet créé par un script de la mission, lu une seule fois
RSEntity *PSMission::scriptEntity(const std::string &name) {
    auto found = this->script_entities.find(name);
    if (found != this->script_entities.end()) {
        return found->second;
    }
    RSEntity *entity = this->LoadEntity(name);
    this->script_entities[name] = entity;
    return entity;
}

void PSMission::loadForPlanning(const std::string &name) {
    this->mission_name = name;
    std::string mission_file = Assets.mission_root_path + name;
    std::transform(mission_file.begin(), mission_file.end(), mission_file.begin(), ::toupper);
    TreEntry *mission_entry = Assets.GetEntryByName(mission_file.c_str());
    PSMissionParser *parser = new PSMissionParser();
    this->mission = parser;
    this->mission->InitFromRAM(mission_entry->data, mission_entry->size);
    this->mission->mission_data.flags.assign(FLAG_COUNT, 0);
    for (auto &flag : PSState::getInstance().flags) {
        this->mission->mission_data.flags[flag.first] = flag.second;
    }
    this->applyCampaign(parser->campaign);

    int16_t script = this->mission->mission_data.scenes[0]->on_is_activated;
    if (script < 0 || script >= (int16_t)this->mission->mission_data.prog.size()) {
        return;
    }
    PSMissionActors *player = new PSMissionActors();
    player->actor_name = "PLAYER";
    player->actor_id = 255;
    player->mission = this;
    this->actors.push_back(player);
    SCProg *opening = this->createProg(player, *this->mission->mission_data.prog[script], (uint8_t)script);
    opening->scene_script = true;
    opening->execute();
    delete opening;
}

// Copie de SCMission::loadMission, avec ce qui change pour Pacific Strike : lecture des scripts (PSMissionParser),
// terrain compressé et régions de pistes (PSArea), avions (createAiPlane).
void PSMission::loadMission() {
    this->difficulty = PSState::getInstance().flightOption(PSState::OPTION_ENEMY_AI, true);
    std::string miss_file_name = Assets.mission_root_path + this->mission_name;
    std::transform(miss_file_name.begin(), miss_file_name.end(), miss_file_name.begin(), ::toupper);
    TreEntry *mission_tre = Assets.GetEntryByName(miss_file_name.c_str());
    PSMissionParser *parser = new PSMissionParser();
    this->mission = parser;
    this->mission->InitFromRAM(mission_tre->data, mission_tre->size);
    const PSLaunchPlan &launch_plan = PSState::getInstance().launch_plan;
    bool launched = launch_plan.active && launch_plan.mission_name == this->mission_name;
    if (launched) {
        launch_plan.applyTo(parser);
    }
    const std::optional<PSInstantPlan> &instant_plan = PSState::getInstance().instant_plan;
    if (instant_plan.has_value() && instant_plan->mission_name == this->mission_name) {
        instant_plan->applyTo(parser);
    }

    TreEntry *intel_tre = Assets.GetEntryByName(Assets.intel_root_path + "INTEL.IFF");
    if (intel_tre != nullptr) {
        this->intel.InitFromRAM(intel_tre->data, intel_tre->size);
    }

    std::string area_filename = Assets.mission_root_path + this->mission->mission_data.world_filename + ".IFF";
    std::transform(area_filename.begin(), area_filename.end(), area_filename.begin(), ::toupper);
    this->world = new RSWorld();
    TreEntry *treEntry = Assets.GetEntryByName(area_filename.c_str());
    if (treEntry != NULL) {
        this->world->InitFromRAM(treEntry->data, treEntry->size);
    }
    if (this->world->has_light) {
        Renderer.setObjectLight(this->world->light_ambient_weight, this->world->light_weight, this->world->light_direction[0], this->world->light_direction[1], this->world->light_direction[2]);
    }
    std::string area_fn = "..\\..\\DATA\\TERRAIN\\" + this->world->tera + ".ZIP";
    std::transform(area_fn.begin(), area_fn.end(), area_fn.begin(), ::toupper);
    this->area = new PSArea();
    this->area->InitFromZipFileName(area_fn);
    this->area->craters_enabled = Config::getInstance().getBool("Game", "craters", true);

    Renderer.InvalidateAABBCache();
    Renderer.PrecomputeAABBs(this->area, 0, 1);
    // Drapeaux de la mission : un par numéro de 2 octets, pour qu'aucune lecture ni écriture d'un script ne tombe hors
    // de la table ; ils partent des drapeaux de la partie (PSState), posés par le déroulement et les missions précédentes.
    this->mission->mission_data.flags.assign(FLAG_COUNT, 0);
    for (auto &flag : PSState::getInstance().flags) {
        this->mission->mission_data.flags[flag.first] = flag.second;
    }
    this->setGameFlag(PSState::FLAG_MISSION_COMPLETE, 0);
    this->setGameFlag(PSState::VAR_SHIP_KILLED, 0);
    this->applyCampaign(parser->campaign);
    for (auto &area_entity : this->area->objects) {
        area_entity.entity = LoadEntity(area_entity.name);
    }
    for (auto scene : this->mission->mission_data.scenes) {
        this->scenes.push_back(new SCMissionScene(this, scene));
    }
    printf("PSMission: %s, monde %s, terrain %s, %zu zones, %zu scenes, %zu objets, %zu programmes, %zu SPOT\n", this->mission_name.c_str(), this->mission->mission_data.world_filename.c_str(), area_fn.c_str(), this->mission->mission_data.areas.size(), this->scenes.size(), this->mission->mission_data.parts.size(), this->mission->mission_data.prog.size(), this->mission->mission_data.spots.size());
    size_t prog_count = this->mission->mission_data.prog.size();
    int cpt_actor = 0;
    for (auto part : mission->mission_data.parts) {
        int search_id = 0;
        if (part->entity == nullptr) {
            part->entity = LoadEntity(part->member_name);
        }
        if (part->entity == nullptr && isRunwayName(part->member_name)) {
            part->entity = this->createRunwayEntity(part);
        }
        if (part->entity == nullptr) {
            // Entité vide : l'objet existe pour les scripts et les scènes, sans modèle ni avion.
            part->entity = this->ownEntity(this->createEntity());
            part->entity->name = part->member_name;
            part->entity->entity_type = EntityType::ornt;
            part->entity->health = 50;
            printf("PSMission: objet %d %s sans fichier objet, entite vide\n", part->id, part->member_name.c_str());
        }
        for (auto cast : mission->mission_data.casting) {
            if (part->id == search_id) {
                SCMissionActors *actor = nullptr;
                if (cast->actor == "PLAYER") {
                    actor = new SCMissionActorsPlayer();
                    if (part->area_id != 255 && part->placement == 0) {
                        Vector3D correction = this->mission->mission_data.areas[part->area_id]->position;
                        part->position.x += correction.x;
                        part->position.y += correction.y;
                        part->position.z += correction.z;
                    }
                } else if (cast->actor == "STRIBASE") {
                    actor = new SCMissionActorsStrikeBase();
                } else if (part->entity != nullptr && part->entity->entity_type == EntityType::swpn) {
                    actor = new SCMissionActorsSwpn();
                } else if (part->entity != nullptr && (part->entity->entity_type == EntityType::ship || part->entity->entity_type == EntityType::carr)) {
                    actor = new PSMissionActorsShip();
                } else {
                    actor = new PSMissionActors();
                }
                if (cast->actor == "TEAM0") {
                    cast->actor = GameState.wingman;
                }
                actor->team_id = part->team;
                actor->actor_name = cast->actor;
                actor->actor_id = part->id;
                actor->object = part;
                actor->creation_part = *part;
                if (part->entity == nullptr) {
                    actor->health = 50;
                } else {
                    actor->health = part->entity->health;
                }
                actor->profile = this->LoadProfile(cast->actor);
                if (actor->profile != nullptr) {
                    this->profiles.push_back(actor->profile);
                }
                actor->mission = this;
                if (actor->object->on_is_activated != 255 && actor->object->on_is_activated < prog_count) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_is_activated]) {
                        actor->on_is_activated.push_back(op);
                    }
                }
                if (actor->object->on_is_destroyed != 255 && actor->object->on_is_destroyed < prog_count) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_is_destroyed]) {
                        actor->on_is_destroyed.push_back(op);
                    }
                }
                if (actor->object->on_missions_init != 255 && actor->object->on_missions_init < prog_count) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_missions_init]) {
                        actor->on_mission_start.push_back(op);
                    }
                }
                if (actor->object->on_mission_update != 255 && actor->object->on_mission_update < prog_count) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_mission_update]) {
                        actor->on_update.push_back(op);
                    }
                }
                printf("PSMission: objet %d %s (%s), zone %d, placement %d, position (%.1f, %.1f, %.1f), cap %d, camp %d, scripts %d %d %d %d\n", part->id, cast->actor.c_str(), part->member_name.c_str(), part->area_id, part->placement, part->position.x, part->position.y, part->position.z, part->azymuth, part->team, part->on_is_activated, part->on_mission_update, part->on_is_destroyed, part->on_missions_init);
                bool has_plane_data = actor->object->entity != nullptr && actor->object->entity->jdyn != nullptr;
                if (actor->profile != nullptr && actor->profile->ai.isAI && cast->actor != "PLAYER") {
                    actor->brain = new PSBrain(actor);
                    if (actor->profile->ai.goal.size() > 0 && has_plane_data) {
                        this->createAiPlane(actor);
                    }
                    this->actors.push_back(actor);
                } else if (actor->profile != nullptr && cast->actor == "PLAYER") {
                    this->createPlayer(actor);
                    if (launched) {
                        this->loadLaunchWeapons(launch_plan);
                    }
                } else {
                    this->actors.push_back(actor);
                }
                cpt_actor++;
                break;
            }
            search_id++;
        }
    }
    for (auto actor : this->actors) {
        this->createTurrets(actor);
    }
    // Un script désigne un objet par le numéro de son PART, pas par son rang : les objets du terrain prennent des
    // numéros au-dessus du plus grand numéro de PART.
    int terrain_id = 0;
    for (auto part : mission->mission_data.parts) {
        if (part->id >= terrain_id) {
            terrain_id = part->id + 1;
        }
    }
    for (auto area_actor : this->area->objects) {
        if (area_actor.entity == nullptr) {
            continue;
        }
        SCMissionActors *actor = nullptr;
        if (area_actor.entity->entity_type == EntityType::swpn) {
            actor = new SCMissionActorsSwpn();
        } else {
            actor = new SCMissionActors();
        }
        MISN_PART *part = new MISN_PART();
        this->added_parts.push_back(part);
        part->id = terrain_id++;
        part->member_name = area_actor.name;
        part->member_name_destroyed = area_actor.destroyedName;
        part->entity = area_actor.entity;
        part->position = area_actor.position;
        actor->actor_name = area_actor.name;
        actor->health = area_actor.entity->health;
        actor->plane = nullptr;
        actor->pilot = nullptr;
        actor->actor_id = part->id;
        actor->object = part;
        actor->profile = nullptr;
        actor->is_active = true;
        actor->is_hidden = false;
        actor->team_id = 255;
        actor->mission = this;
        if (actor->object->entity->entity_type == EntityType::rnwy) {
            for (auto runway : this->area->objectOverlay) {
                Vector3D pos = actor->object->position;
                if (pos.x >= runway.lx && pos.x <= runway.hx && pos.z >= runway.ly && pos.z <= runway.hy) {
                    float width = std::abs(runway.lx - runway.hx);
                    float length = std::abs(runway.ly - runway.hy);
                    float angle = std::atan2(runway.ly - runway.hy, runway.lx - runway.hx);
                    actor->object->entity->bb.min.x = -width / 2.0f;
                    actor->object->entity->bb.max.x = width / 2.0f;
                    actor->object->entity->bb.min.y = -5;
                    actor->object->entity->bb.max.y = 5;
                    actor->object->entity->bb.min.z = -length / 2.0f;
                    actor->object->entity->bb.max.z = length / 2.0f;
                    actor->object->azymuth = angle * 180.0f / M_PI;
                    break;
                }
            }
        }
        this->actors.push_back(actor);
    }
    PSArea *ps_area = static_cast<PSArea *>(this->area);
    ps_area->carriers.clear();
    for (auto actor : this->actors) {
        if (actor->object == nullptr || actor->object->entity == nullptr || actor->object->entity->entity_type != EntityType::carr) {
            continue;
        }
        if (static_cast<PSEntity *>(actor->object->entity)->has_carrier_deck) {
            ps_area->carriers.push_back(actor);
            printf("PSMission: porte-avions %s#%d donne a la carte, position (%.1f, %.1f, %.1f), cap %d\n", actor->actor_name.c_str(), actor->actor_id, actor->object->position.x, actor->object->position.y, actor->object->position.z, actor->object->azymuth);
        }
    }
    for (auto member : this->mission->mission_data.team) {
        MISN_PART *part = this->mission->mission_data.parts[member];
        int id = part->id;
        for (auto actor : this->actors) {
            if (actor->actor_id == id) {
                this->friendlies.push_back(actor);
            }
            if (actor->object == part) {
                this->team.push_back(actor);
            }
        }
    }
    for (auto enemis : this->actors) {
        if (std::find(this->friendlies.begin(), this->friendlies.end(), enemis) == this->friendlies.end()) {
            this->enemies.push_back(enemis);
        }
    }
    this->applyDifficulty();
    if (this->player->on_is_activated.size() > 0) {
        SCProg *p = this->createProg(this->player, this->player->on_is_activated, this->player->object->on_is_activated);
        p->execute();
        delete p;
    }
    if (this->player->on_mission_start.size() > 0 && this->player->prog_executed == false) {
        SCProg *p = this->createProg(this->player, this->player->on_mission_start, this->player->object->on_missions_init);
        p->execute();
        delete p;
        this->player->prog_executed = true;
    }
    for (auto spot : this->mission->mission_data.spots) {
        spot->origin = Vector3D(spot->position.x, spot->position.y, spot->position.z);
        // AreaRelPos_ToWorld_50EEB : zone absente ou hors liste -> décalage absolu.
        if (spot->area_id >= 0 && (size_t)spot->area_id < this->mission->mission_data.areas.size()) {
            AREA *ar = this->mission->mission_data.areas[spot->area_id];
            spot->position += ar->position;
        }
    }
    if (this->player != nullptr && this->player->plane != nullptr) {
        this->camera_director->useStrikeCameras(this->area);
        this->camera_director->init(this->world, this->player);
    }
    this->startScenes();
    printf("PSMission: %zu acteurs, scene globale %s, scene courante %s\n", this->actors.size(), this->global_scene != nullptr ? "presente" : "absente", this->current_scene != nullptr ? "presente" : "absente");
}
void PSMission::update() {
    for (auto &smoke : this->placed_smokes) {
        smoke.part->position.y = smoke.height;
    }
    SCMission::update();
    this->stopInactiveEngines();
    this->createSmokes();
}

void PSMission::stopInactiveEngines() {
    for (auto actor : this->actors) {
        if (actor == this->player || actor->is_active) {
            continue;
        }
        PSPlane *plane = dynamic_cast<PSPlane *>(actor->plane);
        if (plane != nullptr) {
            plane->updateEngineSound();
        }
    }
}

void PSMission::addSmoke(Vector3D position, uint16_t azymuth) {
    PendingSmoke smoke;
    smoke.position = position;
    smoke.azymuth = azymuth;
    this->pending_smokes.push_back(smoke);
}

void PSMission::createSmokes() {
    if (this->pending_smokes.empty()) {
        return;
    }
    if (this->smoke_entity == nullptr) {
        this->smoke_entity = this->LoadEntity("SMOKEGEN");
    }
    std::vector<PendingSmoke> smokes;
    smokes.swap(this->pending_smokes);
    if (this->smoke_entity == nullptr) {
        printf("PSMission: SMOKEGEN introuvable\n");
        return;
    }
    for (auto &smoke : smokes) {
        MISN_PART *part = new MISN_PART();
        this->added_parts.push_back(part);
        part->member_name = "SMOKEGEN";
        part->entity = this->smoke_entity;
        part->position = smoke.position;
        part->azymuth = smoke.azymuth;
        part->alive = false;
        SCMissionActors *actor = new SCMissionActors();
        actor->actor_name = "SMOKEGEN";
        actor->actor_id = SMOKE_ACTOR_ID;
        actor->object = part;
        actor->mission = this;
        actor->is_active = false;
        actor->is_destroyed = true;
        actor->is_hidden = false;
        actor->startSmokeGenerator();
        this->actors.push_back(actor);
        PlacedSmoke placed;
        placed.part = part;
        placed.height = smoke.position.y;
        this->placed_smokes.push_back(placed);
    }
}

SCProg *PSMission::createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id) {
    return new PSProg(actor, prog, this, prog_id);
}

// Fin de mission, ordre de PACIFIC.EXE (sub_BE97E de ovr344, pas encore nommée) : script de sortie de la scène courante,
// puis celui de la scène globale.
void PSMission::finishScenes() {
    if (this->current_scene != nullptr && this->current_scene != this->global_scene) {
        this->current_scene->runLeaving();
    }
    if (this->global_scene != nullptr) {
        this->global_scene->runLeaving();
    }
}

// Music_ScanNearbyEnemies_5B962 : objets du camp 255 à moins de 18 520 m du joueur ; bit 0 = avion dont le pilote est à
// bord, bit 1 = autre objet (catégories 1, 19, 20, 21, 23, 24 : décor ORNT, SWPN, sol, XMIT, navires).
uint8_t PSMission::musicScanEnemies(SCMissionActors *excluded) {
    uint8_t flags = 0;
    Vector3D player_position = this->player->plane->position;
    for (auto actor : this->actors) {
        if (actor == excluded || actor == this->player || !actor->is_active || actor->is_destroyed) {
            continue;
        }
        if (actor->object == nullptr || actor->object->entity == nullptr || !actor->object->alive || actor->team_id != 255) {
            continue;
        }
        Vector3D position = actor->plane != nullptr ? actor->plane->position : actor->object->position;
        if ((position - player_position).Length() >= 18520.0f) {
            continue;
        }
        EntityType type = actor->object->entity->entity_type;
        if (actor->plane != nullptr && type == EntityType::jet && !actor->plane->ejected) {
            flags |= 1;
        }
        if (type == EntityType::ornt || type == EntityType::swpn || type == EntityType::ground || type == EntityType::xmit || type == EntityType::ship || type == EntityType::carr) {
            flags |= 2;
        }
    }
    return flags;
}

// Music_CombatIntensitySelector_5BBF8 (table off_5BD55) : pendant ces pistes, le combat ne passe pas à 9 ou 1 et ne
// revient pas à la piste de la mission.
bool PSMission::musicTuneLocked() {
    int current = (int)this->Mixer.getMusicID();
    return current == 4 || current == 11 || current == 12 || current == 15 || current == 16 || current == 19;
}

// Music_TargetWithinRange_5B85C : la cible du joueur est un avion, pilote à bord, à moins de 1 500 m.
bool PSMission::musicTargetWithinRange() {
    SCMissionActors *target = this->player->target;
    if (target == nullptr || target->plane == nullptr || target->plane->ejected) {
        return false;
    }
    return (target->plane->position - this->player->plane->position).Length() < 1500.0f;
}

// Music_CombatIntensitySelector_5BBF8, pistes de Pacific Strike.
void PSMission::onMusicUpdate() {
    SCPlane *player_plane = this->player->plane;
    if (player_plane->ejected || player_plane->crached || !this->player->object->alive) {
        return;
    }
    if (this->Mixer.getMusicID() == 20 || this->Mixer.getRequestedMusicID() != this->Mixer.getMusicID()) {
        return;
    }
    uint8_t flags = this->musicScanEnemies(nullptr);
    this->music_enemy_flags = flags;
    bool locked = this->musicTuneLocked();
    if (flags == 0) {
        if (this->musicFallback() || locked) {
            return;
        }
        int mission_tune = (int)this->mission->mission_data.tune;
        if ((uint32_t)mission_tune != this->Mixer.getMusicID()) {
            this->musicRequest(mission_tune, "aucun ennemi, piste de la mission");
        }
        return;
    }
    this->music_combat_happened = true;
    int tune = -1;
    const char *reason = "";
    if (this->player_tail_threat != nullptr) {
        tune = 13;
        reason = "un ennemi attaque le joueur";
    } else if (this->musicTargetWithinRange()) {
        tune = 18;
        reason = "cible du joueur a moins de 1500 m";
    } else if (static_cast<PSPlane *>(player_plane)->criticallyDamaged()) {
        tune = 2;
        reason = "moteur, ailerons ou profondeur > 90 %";
    } else if (static_cast<PSPlane *>(player_plane)->seriouslyDamaged()) {
        tune = 10;
        reason = "gravement endommage";
    } else if (!locked) {
        tune = (flags & 1) ? 9 : 1;
        reason = (flags & 1) ? "avion ennemi proche" : "menaces au sol seules";
    }
    if (tune >= 0 && (uint32_t)tune != this->Mixer.getMusicID()) {
        this->musicRequest(tune, reason);
    }
}

// Music_SelectTuneCandidate_5BB21, étape de fin de combat : 17 si la condition de mission est remplie, sinon 3 après
// un combat (le combat est alors oublié).
bool PSMission::musicFallback() {
    if (this->mission_over && this->mission_won) {
        this->musicRequest(17, "fin de combat, condition de mission remplie");
        return true;
    }
    if (this->music_combat_happened) {
        this->music_combat_happened = false;
        this->musicRequest(3, "fin de combat");
        return true;
    }
    return false;
}

// Ponctuations de victoire du joueur : 16 (avion), 12 (décor, défense fixe, objet au sol), 15 (autres).
bool PSMission::musicIsPunctuation(int tune) {
    return tune == 12 || tune == 15 || tune == 16;
}

// World_OnObjectDestroyed_553B6, partie musique.
void PSMission::setGameFlag(uint16_t number, int16_t value) {
    PSState &state = PSState::getInstance();
    state.setFlag(number, value);
    this->mission->mission_data.flags[number] = state.getFlag(number);
}

bool PSMission::countsAsKill(EntityType type) {
    switch (type) {
    case EntityType::ornt:
    case EntityType::jet:
    case EntityType::swpn:
    case EntityType::ground:
    case EntityType::xmit:
    case EntityType::ship:
    case EntityType::carr:
        return true;
    default:
        return false;
    }
}

int PSMission::killPoints(SCMissionActors *actor) {
    EntityType type = actor->object->entity->entity_type;
    bool ally = actor->team_id == 1;
    bool enemy = actor->team_id == 255;
    if (type == EntityType::ship || type == EntityType::carr) {
        int points = 50;
        switch (static_cast<PSEntity *>(actor->object->entity)->kind) {
        case PS_KIND_CARRIERS:
            points = 1000;
            break;
        case PS_KIND_BATTLESHIPS:
            points = 800;
            break;
        case PS_KIND_LIGHT_SHIPS:
            points = 400;
            break;
        case PS_KIND_TRANSPORTS:
            points = 200;
            break;
        case PS_KIND_CRUISERS:
            points = 600;
            break;
        default:
            break;
        }
        if (ally) {
            return -3 * points;
        }
        return enemy ? points : 0;
    }
    if (type == EntityType::jet) {
        if (ally) {
            return -150;
        }
        return enemy ? 70 : 0;
    }
    if (type == EntityType::ornt) {
        if (ally) {
            return -100;
        }
        return enemy ? 50 : 20;
    }
    if (type == EntityType::swpn || type == EntityType::xmit) {
        if (ally) {
            return -100;
        }
        return enemy ? 50 : 25;
    }
    return 0;
}

float PSMission::optionsFactor() {
    PSState &state = PSState::getInstance();
    int factor = 256;
    if (state.flightOption(PSState::OPTION_MIDAIR_COLLISIONS, false) == 0) {
        factor -= 7;
    }
    if (state.flightOption(PSState::OPTION_UNLIMITED_AMMO, false) != 0) {
        factor -= 76;
    }
    if (state.flightOption(PSState::OPTION_EASY_GUN_HITS, false) != 0) {
        factor -= 12;
    }
    int enemy_ai = state.flightOption(PSState::OPTION_ENEMY_AI, true);
    if (enemy_ai == 1) {
        factor -= 25;
    } else if (enemy_ai == 2) {
        factor -= 51;
    }
    int flight_model = state.flightOption(PSState::OPTION_FLIGHT_MODEL, true);
    if (flight_model == 1) {
        factor -= 25;
    } else if (flight_model == 2) {
        factor -= 51;
    }
    if (state.flightOption(PSState::OPTION_PALETTE_EFFECTS, false) == 0) {
        factor -= 5;
    }
    if (state.flightOption(PSState::OPTION_UNNAMED_49, false) == 0) {
        factor -= 2;
    }
    return (float)(std::max)(factor, 0) / 256.0f;
}

void PSMission::markKilledPilot(SCMissionActors *actor) {
    int pilot = PSState::getInstance().pilotIndex(actor->actor_name);
    uint16_t death_flag = PSState::pilotDeathFlag(pilot);
    if (death_flag == 0) {
        return;
    }
    this->setGameFlag(PSState::pilotStatusVariable(pilot), PSState::PILOT_KILLED);
    this->setGameFlag(death_flag, 1);
    this->setGameFlag(PSState::FLAG_WINGMAN_KILLED, 1);
    printf("PSMission: %s tue en vol, variable %d = %d, drapeaux %d et %d poses\n", actor->actor_name.c_str(), PSState::pilotStatusVariable(pilot), PSState::PILOT_KILLED, death_flag, PSState::FLAG_WINGMAN_KILLED);
}

void PSMission::countDestroyed(SCMissionActors *actor) {
    if (actor == this->player || actor->object == nullptr || actor->object->entity == nullptr) {
        return;
    }
    EntityType type = actor->object->entity->entity_type;
    if (!countsAsKill(type)) {
        return;
    }
    if (actor->plane != nullptr && !actor->plane->ejected) {
        this->markKilledPilot(actor);
    }
    SCMissionActors *killer = actor->last_hit_by;
    if (killer == nullptr) {
        return;
    }
    bool in_team = std::find(this->team.begin(), this->team.end(), killer) != this->team.end();
    if (in_team && killer->team_id != actor->team_id) {
        PSState::FlightKills &kills = this->flight_kills[killer];
        if (type == EntityType::jet) {
            kills.air++;
        } else if (type == EntityType::ship || type == EntityType::carr) {
            kills.ships++;
        } else {
            kills.ground++;
        }
        printf("PSMission: victoire de %s sur %s#%d, %d air %d sol %d navires\n", killer->actor_name.c_str(), actor->actor_name.c_str(), actor->actor_id, kills.air, kills.ground, kills.ships);
    }
    if (killer != this->player) {
        return;
    }
    int points = killPoints(actor);
    float factor = optionsFactor();
    this->flight_score += (float)points * factor;
    printf("PSMission: %s#%d (camp %d) detruit par le joueur, %d points x %.3f, score du vol %.0f\n", actor->actor_name.c_str(), actor->actor_id, actor->team_id, points, factor, this->flight_score);
    if (type == EntityType::carr && actor->team_id == 255 && PSState::getInstance().getFlag(PSState::FLAG_CARRIER_MEDAL_GIVEN) == 0) {
        this->setGameFlag(PSState::FLAG_CARRIER_SUNK, 1);
        printf("PSMission: porte-avions ennemi coule par le joueur, drapeau %d pose\n", PSState::FLAG_CARRIER_SUNK);
    }
}

void PSMission::playerEjected(int wound) {
    this->flight_score -= 150.0f;
    printf("PSMission: ejection du joueur, blessure %d %%, score du vol %.0f\n", wound, this->flight_score);
    if (wound > 0 && PSState::getInstance().getFlag(PSState::FLAG_WOUND_MEDAL_GIVEN) == 0) {
        this->setGameFlag(PSState::FLAG_PLAYER_WOUNDED, 1);
        printf("PSMission: joueur blesse, drapeau %d pose\n", PSState::FLAG_PLAYER_WOUNDED);
    }
}

MissionReport PSMission::buildReport(const std::string &report_name) {
    PSState &state = PSState::getInstance();
    PSState::FlightReport &flight = state.report;
    flight = PSState::FlightReport();
    flight.exit_code = this->exit_code;
    flight.mission_name = report_name;
    for (size_t i = 0; i < flight.results.size(); i++) {
        auto found = this->gameflow_registers.find((uint16_t)i);
        if (found != this->gameflow_registers.end()) {
            flight.results[i] = found->second;
        }
    }
    for (auto member : this->team) {
        PSState::FlightKills kills = this->flight_kills[member];
        kills.pilot = member->actor_name;
        kills.player = member == this->player;
        flight.kills.push_back(kills);
        printf("PSMission: compte rendu, %s, %d air %d sol %d navires, detruit %d\n", kills.pilot.c_str(), kills.air, kills.ground, kills.ships, member->object->alive ? 0 : 1);
    }
    if (std::find(this->team.begin(), this->team.end(), this->player) == this->team.end()) {
        printf("PSMission: le joueur n'est pas dans TEAM (%zu participants)\n", this->team.size());
    }
    uint16_t victory_flag = (uint16_t)(256 + state.getFlag(PSState::VAR_VICTORY_FLAG));
    bool victory = state.getFlag(victory_flag) != 0;
    if (victory) {
        this->flight_score += 350.0f;
    }
    bool complete = state.getFlag(PSState::FLAG_MISSION_COMPLETE) != 0;
    bool penalty = flight.results[7] != 0 || !complete;
    if (penalty) {
        this->flight_score -= 100.0f;
    }
    flight.score = (int)(std::max)(this->flight_score, 0.0f);
    if (flight.exit_code == PSState::EXIT_KILLED) {
        this->setGameFlag(PSState::FLAG_PLAYER_KILLED, 1);
    }
    printf("PSMission: compte rendu de %s, sortie %d, drapeau %d = %d (+350), mission menee a son terme %d, penalite %d (-100), score %d\n", report_name.c_str(), flight.exit_code, victory_flag, victory ? 1 : 0, complete ? 1 : 0, penalty ? 1 : 0, flight.score);
    MissionReport report;
    report.exit_code = flight.exit_code;
    report.mission_name = report_name;
    return report;
}

void PSMission::onActorDestroyed(SCMissionActors *actor) {
    this->countDestroyed(actor);
    SCPlane *player_plane = this->player->plane;
    if (actor == this->player || player_plane->crached || !this->player->object->alive) {
        return;
    }
    if (actor->plane != nullptr && actor->plane->ejected) {
        return;
    }
    if (actor->object == nullptr || actor->object->entity == nullptr) {
        return;
    }
    EntityType type = actor->object->entity->entity_type;
    if (type != EntityType::ornt && type != EntityType::jet && type != EntityType::swpn && type != EntityType::ground && type != EntityType::xmit && type != EntityType::ship && type != EntityType::carr) {
        return;
    }
    printf("MUSIC destroyed %s#%d team=%d by=%s\n", actor->actor_name.c_str(), actor->actor_id, actor->team_id, actor->last_hit_by != nullptr ? actor->last_hit_by->actor_name.c_str() : "none");
    if (actor->team_id == 255) {
        uint8_t before = this->music_enemy_flags;
        uint8_t after = this->musicScanEnemies(actor);
        this->music_enemy_flags = after;
        bool changed = false;
        if (after != 0 && (before & 1) && !(after & 1)) {
            this->musicRequest(1, "dernier avion ennemi abattu");
            changed = true;
        } else if (after == 0 && before != 0) {
            changed = this->musicFallback();
        }
        if (changed || actor->last_hit_by != this->player) {
            return;
        }
        int punctuation = 15;
        if (type == EntityType::jet) {
            punctuation = 16;
        } else if (type == EntityType::ornt || type == EntityType::swpn || type == EntityType::ground) {
            punctuation = 12;
        }
        if (std::rand() % 100 < 11) {
            punctuation = 15;
        }
        this->music_resume_tune = (int)this->Mixer.getMusicID();
        this->musicRequest(punctuation, "victoire du joueur");
        return;
    }
    if (actor->team_id == 1) {
        int tune = (std::rand() % 2 == 1) ? 19 : 4;
        this->musicRequest(tune, "objet allie detruit");
    }
}
