#include "PSMissionActors.h"
#include "PSBrain.h"
#include "PSEntity.h"
#include "PSMission.h"

// Radio_SendMessage_EA0E forcé : envoyé même en silence radio
void PSMissionActors::forcedMessage(uint8_t message) {
    bool talkative = this->talkative;
    this->talkative = true;
    this->setMessage(message);
    this->talkative = talkative;
}

// AI_PlayerRadioCommand_E3CA : message_id = rang de l'ordre dans OPTS, lettre du chunk ASKS de PLAYER.IFF (d = 100 ... n = 110)
bool PSMissionActors::respondToRadioMessage(int message_id, SCMission *mission, SCMissionActors *sender) {
    if (message_id < 1 || message_id > (int)this->profile->radi.opts.size()) {
        return false;
    }
    char ask = this->profile->radi.opts[message_id - 1];
    PSBrain *brain = dynamic_cast<PSBrain *>(this->brain);
    printf("AI %s#%d ordre radio %d '%c'\n", this->actor_name.c_str(), this->actor_id, message_id, ask);
    if (brain == nullptr) {
        return false;
    }
    uint8_t status = brain->statusReply();
    bool unable = status == 4 || status == 29;
    switch (ask) {
    case 'd':
        this->forcedMessage(status);
        break;
    case 'g':
        if (brain->isFleeing()) {
            this->forcedMessage(8);
        } else if (!brain->enemiesActive()) {
            this->forcedMessage(1);
            brain->leaveFormation();
        } else if (unable) {
            this->forcedMessage(status);
        } else {
            brain->leaveFormation();
            this->forcedMessage(1);
        }
        break;
    case 'h':
        if (brain->isFleeing()) {
            this->forcedMessage(8);
        } else {
            this->forcedMessage(1);
            brain->joinFormation();
        }
        break;
    case 'i': {
        SCMissionActors *target = sender != nullptr ? sender->target : nullptr;
        if (brain->isFleeing()) {
            this->forcedMessage(8);
        } else if (unable) {
            this->forcedMessage(status);
        } else if (target != nullptr && target->plane == nullptr && target->team_id != this->team_id) {
            brain->ground_target = target;
            brain->objective_locked = true;
            brain->in_formation = false;
            this->forcedMessage(18);
            printf("AI %s#%d attaque la cible au sol %s#%d\n", this->actor_name.c_str(), this->actor_id, target->actor_name.c_str(), target->actor_id);
        } else if (target != nullptr && target->plane != nullptr && target->team_id != this->team_id) {
            brain->air_target = target;
            brain->objective_locked = true;
            brain->in_formation = false;
            this->forcedMessage(1);
            printf("AI %s#%d attaque l'avion %s#%d\n", this->actor_name.c_str(), this->actor_id, target->actor_name.c_str(), target->actor_id);
        } else {
            this->forcedMessage(0);
        }
        break;
    }
    case 'j':
        if (brain->lowFuel() || brain->seriouslyDamaged() || brain->unarmed()) {
            this->forcedMessage(8);
            brain->fleeHome();
        } else {
            this->forcedMessage(0);
        }
        break;
    case 'k':
        this->forcedMessage(14);
        break;
    case 'l':
        this->forcedMessage(1);
        this->talkative = false;
        break;
    case 'm':
        this->talkative = true;
        this->forcedMessage(1);
        break;
    default:
        this->forcedMessage(0);
        break;
    }
    return true;
}

// Goal_SetObjective_C2A8 : ordres refusés après un ordre radio ou en fuite ; OP_SET_OBJ_FOLLOW_ALLY ne change pas l'ordre
// en cours ; la réponse au script est celle de Goal_IsComplete_C73C sur l'ordre en cours
bool PSMissionActors::setObjective(prog_op command, uint8_t arg) {
    PSBrain *brain = dynamic_cast<PSBrain *>(this->brain);
    if (brain == nullptr) {
        return SCMissionActors::setObjective(command, arg);
    }
    if (brain->objective_locked) {
        brain->onObjectiveSet(false);
        return true;
    }
    if (command == OP_SET_OBJ_FLY_TO_AREA) {
        return false;
    }
    if (command != OP_SET_OBJ_FOLLOW_ALLY) {
        SCMissionActors::setObjective(command, arg);
    }
    bool in_progress = brain->orderInProgress();
    if (in_progress != this->last_in_progress) {
        printf("AI %s#%d ordre %d (%d) : %s\n", this->actor_name.c_str(), this->actor_id, (int)this->current_command, this->current_command_arg, in_progress ? "en cours" : "termine");
        this->last_in_progress = in_progress;
    }
    return in_progress;
}

// Swpn_TurretUpdate_403A8 : la tourelle se tait quand son porteur est détruit ou, pour un avion, que son pilote s'est
// éjecté.
bool PSMissionActorsTurret::parentActive() {
    SCMissionActors *owner = this->parent;
    bool active = owner->is_active || owner == this->mission->player;
    if (!active || owner->is_destroyed || !owner->object->alive) {
        return false;
    }
    if (owner->plane != nullptr) {
        return !owner->plane->ejected;
    }
    return true;
}

// Vecteur du repère du modèle du porteur (nez, haut, droite) vers le monde, avec l'orientation que le rendu donne à son
// objet : (360 - cap + 90) autour de Y, puis tangage autour de Z, puis -roulis autour de X.
Vector3D PSMissionActorsTurret::parentToWorld(Vector3D model) {
    MISN_PART *part = this->parent->object;
    float heading = (360.0f - (float)part->azymuth + 90.0f) * (float)M_PI / 180.0f;
    float pitch = (float)(int16_t)part->pitch * (float)M_PI / 180.0f;
    float roll = -(float)(int16_t)part->roll * (float)M_PI / 180.0f;
    Vector3D rolled = {
        model.x,
        model.y * cosf(roll) - model.z * sinf(roll),
        model.y * sinf(roll) + model.z * cosf(roll)
    };
    Vector3D pitched = {
        rolled.x * cosf(pitch) - rolled.y * sinf(pitch),
        rolled.x * sinf(pitch) + rolled.y * cosf(pitch),
        rolled.z
    };
    Vector3D world = {
        pitched.x * cosf(heading) + pitched.z * sinf(heading),
        pitched.y,
        -pitched.x * sinf(heading) + pitched.z * cosf(heading)
    };
    return world;
}

void PSMissionActorsTurret::onMissionUpdate(const MissionUpdateEvent &event) {
    bool active = this->parentActive();
    if (active != this->is_active) {
        printf("TURRET %s de %s#%d : %s\n", this->actor_name.c_str(), this->parent->actor_name.c_str(), this->parent->actor_id, active ? "active" : "inactive");
        this->is_active = active;
        if (!active) {
            this->target = nullptr;
        }
    }
    if (active) {
        Vector3D offset = {
            this->mount->z,
            this->mount->y,
            this->mount->x
        };
        this->object->position = this->parent->object->position + this->parentToWorld(offset);
        this->team_id = this->parent->team_id;
    }
    SCMissionActorsSwpn::onMissionUpdate(event);
    this->giveShotsToParent();
}

// Les tirs de la tourelle sont ceux de son porteur : c'est lui qui les simule et les dessine, l'avion dans weaps_object,
// un autre objet dans weapons_shooted. La tourelle reste le tireur (camp, coups portés).
void PSMissionActorsTurret::giveShotsToParent() {
    for (auto shot : this->weapons_shooted) {
        Vector3D delta = this->aiming_vector;
        printf("TURRET %s de %s#%d : tire sur %s, a %.0f m, %.0f m au-dessus de la tourelle, altitudes porteur %.1f tourelle %.1f cible %.1f, munitions %d\n", this->actor_name.c_str(), this->parent->actor_name.c_str(), this->parent->actor_id, this->target != nullptr ? this->target->actor_name.c_str() : "none", delta.Length(), delta.y, this->parent->object->position.y, this->object->position.y, this->object->position.y + this->aiming_vector.y, this->object->entity->swpn_data->weapons_round);
        if (this->parent->plane != nullptr) {
            this->parent->plane->weaps_object.push_back(shot);
        } else {
            this->parent->weapons_shooted.push_back(shot);
        }
    }
    this->weapons_shooted.clear();
}

// Swpn_TurretUpdate_403A8 et Swpn_TurretSlewClamp_40C5B : direction de la cible dans le repère du montage, élévation
// et gisement (positif vers la gauche) bornés par le chunk GARC ; un axe dont une borne atteint 180 ou -180 est libre.
// Axes du montage dans le modèle du porteur : lacet autour du haut, puis tangage autour de la droite ainsi tournée.
bool PSMissionActorsTurret::inFiringArc(const Vector3D &to_target) {
    PSEntity *entity = static_cast<PSEntity *>(this->object->entity);
    float yaw = this->mount->yaw * (float)M_PI / 180.0f;
    float pitch = this->mount->pitch * (float)M_PI / 180.0f;
    Vector3D yawed_forward = {
        cosf(yaw),
        0.0f,
        sinf(yaw)
    };
    Vector3D mount_right = {
        -sinf(yaw),
        0.0f,
        cosf(yaw)
    };
    Vector3D mount_forward = {
        yawed_forward.x * cosf(pitch),
        sinf(pitch),
        yawed_forward.z * cosf(pitch)
    };
    Vector3D mount_up = {
        -yawed_forward.x * sinf(pitch),
        cosf(pitch),
        -yawed_forward.z * sinf(pitch)
    };
    float forward = Vector3D::Dot(to_target, this->parentToWorld(mount_forward));
    float right = Vector3D::Dot(to_target, this->parentToWorld(mount_right));
    float up = Vector3D::Dot(to_target, this->parentToWorld(mount_up));
    float azimuth = atan2f(-right, forward) * 180.0f / (float)M_PI;
    float elevation = atan2f(up, sqrtf(forward * forward + right * right)) * 180.0f / (float)M_PI;
    bool elevation_free = entity->arc_elevation_max >= 180.0f || entity->arc_elevation_min <= -180.0f;
    bool azimuth_free = entity->arc_azimuth_max >= 180.0f || entity->arc_azimuth_min <= -180.0f;
    bool elevation_ok = elevation_free || (elevation <= entity->arc_elevation_max && elevation >= entity->arc_elevation_min);
    bool azimuth_ok = azimuth_free || (azimuth <= entity->arc_azimuth_max && azimuth >= entity->arc_azimuth_min);
    if (!elevation_ok || !azimuth_ok) {
        printf("TURRET %s de %s#%d : %s hors secteur, elevation %.1f [%.0f, %.0f], gisement %.1f [%.0f, %.0f], altitudes porteur %.1f tourelle %.1f cible %.1f, porteur cap %d tangage %d roulis %d\n", this->actor_name.c_str(), this->parent->actor_name.c_str(), this->parent->actor_id, this->target != nullptr ? this->target->actor_name.c_str() : "none", elevation, entity->arc_elevation_min, entity->arc_elevation_max, azimuth, entity->arc_azimuth_min, entity->arc_azimuth_max, this->parent->object->position.y, this->object->position.y, this->aiming_vector.y + this->object->position.y, (int)this->parent->object->azymuth, (int)(int16_t)this->parent->object->pitch, (int)(int16_t)this->parent->object->roll);
        return false;
    }
    return true;
}

struct ShipSystem {
    const char *zone;
    const char *name;
    float side;
};

static const ShipSystem HULL_SYSTEMS[] = {
    {
        "HRSID1",
        "HRSIDE1",
        1.0f
    },
    {
        "HRSID2",
        "HRSIDE2",
        1.0f
    },
    {
        "HRSID3",
        "HRSIDE3",
        1.0f
    },
    {
        "HLSID1",
        "HLSIDE1",
        -1.0f
    },
    {
        "HLSID2",
        "HLSIDE2",
        -1.0f
    },
    {
        "HLSID3",
        "HLSIDE3",
        -1.0f
    }
};

void PSMissionActorsShip::initSystems() {
    if (this->systems_ready) {
        return;
    }
    this->systems_ready = true;
    PSEntity *entity = static_cast<PSEntity *>(this->object->entity);
    for (auto &zone : entity->sysm) {
        for (auto &system : zone.second) {
            this->systems[zone.first][system.first] = system.second;
        }
    }
    this->ship = entity->ship_data;
    this->surface = this->object->position.y;
}

bool PSMissionActorsShip::systemLost(const std::string &zone, const std::string &name) {
    auto found = this->systems.find(zone);
    if (found == this->systems.end()) {
        return false;
    }
    auto system = found->second.find(name);
    return system != found->second.end() && system->second == 0;
}

void PSMissionActorsShip::burnAt(const std::string &zone) {
    const std::string bridge = "SBRIDGE";
    RSEntity *entity = this->object->entity;
    float center[3] = {
        0.0f,
        0.0f,
        0.0f
    };
    bool has_bridge = false;
    for (auto &box : entity->hit_boxes) {
        if (box.zone == zone) {
            center[0] = (box.minimum[0] + box.maximum[0]) / 2.0f;
            center[1] = (box.minimum[1] + box.maximum[1]) / 2.0f;
        }
        if (box.zone == bridge && !has_bridge) {
            center[2] = box.minimum[2];
            has_bridge = true;
        }
    }
    if (!has_bridge) {
        return;
    }
    Vector3D origin;
    Vector3D right;
    Vector3D up;
    Vector3D back;
    SCSimulatedObject::modelFrame(this, origin, right, up, back);
    Vector3D position = origin + right * center[0] - back * center[1] + up * center[2];
    if (entity->explos != nullptr && entity->explos->objct != nullptr) {
        this->mission->explosions.push_back(new SCExplosion(entity->explos->objct, position));
    }
    dynamic_cast<PSMission *>(this->mission)->addSmoke(position, this->object->azymuth);
    printf("NAVIRE: %s#%d brule sur %s, fumee en (%.0f, %.0f, %.0f)\n", this->actor_name.c_str(), this->actor_id, zone.c_str(), position.x, position.y, position.z);
}

void PSMissionActorsShip::checkSystems() {
    std::string burning;
    for (const ShipSystem &hull : HULL_SYSTEMS) {
        if (!this->systemLost(hull.zone, hull.name)) {
            continue;
        }
        if (std::find(this->lost_systems.begin(), this->lost_systems.end(), hull.name) != this->lost_systems.end()) {
            continue;
        }
        this->lost_systems.push_back(hull.name);
        burning = hull.zone;
        this->list += hull.side * this->ship.list_step;
        this->depth += this->ship.depth_step;
        printf("NAVIRE: %s#%d perd le flanc %s, gite %.0f degres, enfoncement %.0f m\n", this->actor_name.c_str(), this->actor_id, hull.name, this->list, this->depth);
    }
    if (!burning.empty()) {
        this->burnAt(burning);
    }
    if (!this->ship.present || this->state != SHIP_AFLOAT) {
        return;
    }
    if (!this->lost_systems.empty() && this->depth >= this->ship.sink_level) {
        this->state = SHIP_SINKING;
        printf("NAVIRE: %s#%d coule, %zu flancs perdus\n", this->actor_name.c_str(), this->actor_id, this->lost_systems.size());
    } else if (fabsf(this->list) >= this->ship.list_limit) {
        this->state = SHIP_CAPSIZING;
        printf("NAVIRE: %s#%d chavire, gite %.0f degres\n", this->actor_name.c_str(), this->actor_id, this->list);
    }
}

bool PSMissionActorsShip::takeZoneDamage(SCSimulatedObject *weapon, int points) {
    this->initSystems();
    if (points > 0) {
        PSDamage::apply(this->object->entity, this->systems, weapon->hit_zone, points);
    }
    this->health = PSDamage::total(this->systems);
    printf("DEGATS: %s#%d recoit %d points de %s sur %s, reste %d\n", this->actor_name.c_str(), this->actor_id, points, weapon->obj->name.c_str(), weapon->hit_zone.c_str(), this->health);
    this->checkSystems();
    this->placeHull();
    if (!this->ship.present) {
        return this->health <= 0;
    }
    return this->state != SHIP_AFLOAT;
}

void PSMissionActorsShip::placeHull() {
    this->object->position.y = this->surface - this->depth;
    this->object->roll = (uint16_t)(((int)lroundf(-this->list) % 360 + 360) % 360);
    this->object->pitch = (uint16_t)(((int)lroundf(this->nose_up) % 360 + 360) % 360);
}

void PSMissionActorsShip::onMissionUpdate(const MissionUpdateEvent &event) {
    PSMissionActors::onMissionUpdate(event);
    if (this->state != SHIP_SINKING && this->state != SHIP_CAPSIZING) {
        return;
    }
    const float sink_factor = 40.0f;
    const float capsize_factor = 10.0f;
    const float original_frames = 25.0f;
    const float overturned = 180.0f;
    float seconds = event.delta_time;
    if (this->state == SHIP_SINKING) {
        this->depth += this->ship.sink_rate * sink_factor * seconds;
        this->nose_up = (std::min)(this->nose_up + this->ship.pitch_step * original_frames * seconds, this->ship.pitch_limit);
        if (this->depth >= this->ship.sink_depth) {
            this->state = SHIP_GONE;
        }
    } else {
        if (this->depth < this->ship.capsize_depth) {
            this->depth += this->ship.capsize_depth_rate * capsize_factor * seconds;
        }
        this->list += copysignf(this->ship.capsize_list_rate * capsize_factor * seconds, this->list);
        if (fabsf(this->list) >= overturned) {
            this->state = SHIP_GONE;
        }
    }
    this->placeHull();
    if (this->state == SHIP_GONE) {
        this->is_hidden = true;
        printf("NAVIRE: %s#%d a disparu sous l'eau\n", this->actor_name.c_str(), this->actor_id);
    }
}
