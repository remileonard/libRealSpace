#include "precomp.h"
#include "SCSimulatedObject.h"
#define GRAVITY 9.8f
#define DRAG_COEFFICIENT 0.010f  // Coefficient de traînée
#define CROSS_SECTIONAL_AREA 0.10f  // Section transversale (m^2)

SCSimulatedObject::SCSimulatedObject() {             

    this->elevationf = 0.0f;
    this->vx = 0.0f;
    this->vy = 0.0f;
    this->vz = 0.0f;

    this->azimuthf = 0.0f;
    this->elevationf = 0.0f;

    this->smoke_set.init(&RSSmokeSet::getInstance(), 0, (uint32_t)(uintptr_t)this);
}
SCSimulatedObject::~SCSimulatedObject() {

}

void SCSimulatedObject::Render() {

    Vector3D position = { this->x, this->y, this->z };
    Vector3D orientaton = { this->azimuthf, this->elevationf, 0.0f };
    
    Renderer.drawModel(this->obj, position, orientaton);

    this->smoke_set.render(Renderer.camera.getPosition());
}

// Weapon_OnTerrainContact_A089D : une arme qui touche le sol, sauf le canon de 20 mm, laisse un cratère du rayon de son chunk EXPL
// (une seule fois par arme).
void SCSimulatedObject::makeCrater(Vector3D position) {
    if (this->crater_made || this->obj == nullptr || this->obj->wdat == nullptr || this->obj->explos == nullptr) {
        return;
    }
    this->crater_made = true;
    if (this->obj->entity_type == EntityType::tracer || this->obj->wdat->weapon_id == ID_20MM || this->obj->explos->x <= 0) {
        return;
    }
    this->mission->area->addCrater(position, (float)this->obj->explos->x, this->obj->wdat->weapon_id);
}

// Un missile qui touche directement un objectif au sol (pas un avion) laisse aussi son cratère.
void SCSimulatedObject::craterOnGroundTarget(SCMissionActors *entity, Vector3D position) {
    if (entity == nullptr || entity->plane != nullptr || this->obj->entity_type != EntityType::missiles) {
        return;
    }
    printf("CRATER: missile sur %s\n", entity->actor_name.c_str());
    this->makeCrater(position);
}

// Le chercheur se met à jour toutes les 5 images de l'original (0,2 s) : vrai quand c'est le moment.
bool SCSimulatedObject::seekerDue(int tps) {
    this->seeker_delay -= 1.0f / (float)(std::max)(tps, 1);
    if (this->seeker_delay > 0.0f) {
        return false;
    }
    this->seeker_delay = (std::max)(this->seeker_delay + 5.0f * ORIGINAL_FRAME_SECONDS, 0.0f);
    return true;
}

void SCSimulatedObject::GetPosition(Vector3D *position) {
    position->x = this->x;
    position->y = this->y;
    position->z = this->z;
}
// Fonction pour convertir les coordonnées polaires en coordonnées cartésiennes
Vector3D polarToCartesian(float speed, float phi, float theta) {
    Vector3D v;
    v.x = speed * sinf(theta) * cosf(phi);
    v.y = speed * sinf(theta) * sinf(phi);
    v.z = speed * cosf(theta);
    return v;
}
#define EPSILON 1e-10 // Tolérance pour les très petits nombres
// Fonction pour convertir les coordonnées cartésiennes en coordonnées polaires
void cartesianToPolar(Vector3D v, float *phi, float *theta) {
    *phi = atan2f(v.x, v.z);
    *theta = acosf(v.y / sqrtf(v.x * v.x + v.y * v.y + v.z * v.z));
}

// Calcul de la norme d'un vecteur

std::tuple<Vector3D, Vector3D> SCSimulatedObject::ComputeTrajectory(int tps) {
    this->tps = tps;
    float deltaTime = 1.0f / (float)tps;
    Vector3D position = {this->x, this->y, this->z};
    Vector3D velocity = {this->vx * tps, this->vy * tps, this->vz * tps};
    Vector3D world_up = {0.0f, 1.0f, 0.0f};

    auto *miss = this->obj->dynn_miss;
    float phi = 0.0f;
    float theta = 0.0f;
    if (this->run_iterations == 0) {
        cartesianToPolar(velocity, &phi, &theta);
        this->azimuthf = phi - (float)M_PI_2;
        this->elevationf = (float)M_PI_2 - theta;
        this->missile_roll = 0.0f;
        if (this->shooter->plane == nullptr) {
            velocity = {0.0f, 0.0f, 0.0f};
        }
    }
    float heading = this->azimuthf + (float)M_PI_2;
    Vector3D nose = {cosf(this->elevationf) * sinf(heading), sinf(this->elevationf),
                     cosf(this->elevationf) * cosf(heading)};
    Vector3D level_right = nose.CrossProduct(&world_up);
    level_right.Normalize();
    Vector3D level_up = level_right.CrossProduct(&nose);
    Vector3D up = level_up * cosf(this->missile_roll) + level_right * sinf(this->missile_roll);
    Vector3D right = nose.CrossProduct(&up);

    bool has_target = this->target != nullptr || this->decoy_target != nullptr;
    if (has_target && this->guidance) {
        Vector3D aim;
        Vector3D aim_velocity;
        if (this->target != nullptr) {
            aim = this->target->object->position;
            if (this->target->plane != nullptr) {
                aim_velocity = this->target->plane->worldVelocity();
            }
        } else {
            aim = {this->decoy_target->x, this->decoy_target->y, this->decoy_target->z};
            aim_velocity = Vector3D(this->decoy_target->vx, this->decoy_target->vy, this->decoy_target->vz) * (float)tps;
        }
        Vector3D delta = aim - position;
        float dist = delta.Length();
        float speed = velocity.Length();
        float lead = 1.0f;
        if (speed != 0.0f) {
            lead = dist / speed;
        }
        if (lead > 1.0f) {
            lead = 1.0f;
        }
        delta = delta + aim_velocity * lead;

        float roll = atan2f(delta.DotProduct(&right), delta.DotProduct(&up));
        up = up * cosf(roll) + right * sinf(roll);
        right = nose.CrossProduct(&up);

        float forward = delta.DotProduct(&nose);
        float normal = delta.DotProduct(&up);
        float pitch = (float)M_PI_2;
        if (forward != 0.0f) {
            pitch = atanf(normal / forward);
        } else if (normal < 0.0f) {
            pitch = (float)-M_PI_2;
        }
        if (forward < 0.0f) {
            pitch = (float)M_PI - std::fabs(pitch);
        }
        float max_pitch = miss->turn_degre_per_sec * deltaTime * (float)M_PI / 180.0f;
        if (pitch > max_pitch) {
            pitch = max_pitch;
        }
        Vector3D old_nose = nose;
        nose = nose * cosf(pitch) + up * sinf(pitch);
        up = up * cosf(pitch) - old_nose * sinf(pitch);
        nose.Normalize();
        right = nose.CrossProduct(&up);
        up = right.CrossProduct(&nose);
        up.Normalize();
        right.Normalize();
    }

    Vector3D cruise = right * miss->cruise_lateral + nose * miss->velovity_m_per_sec + up * miss->cruise_normal;
    if (!this->no_thrust) {
        if (velocity.Length() < miss->velovity_m_per_sec) {
            float along = velocity.DotProduct(&nose) + miss->acceleration * deltaTime;
            velocity = nose * along;
        } else {
            velocity = cruise;
            this->no_thrust = true;
        }
    } else if (has_target) {
        velocity = cruise;
    } else {
        velocity.y -= GRAVITY * deltaTime;
        nose = velocity;
        nose.Normalize();
        right = nose.CrossProduct(&up);
        up = right.CrossProduct(&nose);
        up.Normalize();
    }

    cartesianToPolar(nose, &phi, &theta);
    this->azimuthf = phi - (float)M_PI_2;
    this->elevationf = (float)M_PI_2 - theta;
    level_right = nose.CrossProduct(&world_up);
    level_right.Normalize();
    level_up = level_right.CrossProduct(&nose);
    this->missile_roll = atan2f(up.DotProduct(&level_right), up.DotProduct(&level_up));

    if (!this->is_simulated && this->run_iterations % tps == 0) {
        printf("MISSILE %s t=%.1fs speed=%.1f %s target=%s\n", this->obj->name.c_str(),
               this->elapsed, velocity.Length(), this->no_thrust ? "cruise" : "boost",
               this->target != nullptr ? this->target->actor_name.c_str() : (this->decoy_target != nullptr ? "decoy" : "none"));
    }
    this->run_iterations++;
    this->elapsed += 1.0f / (float)(std::max)(tps, 1);
    Vector3D step = velocity * deltaTime;
    position = position + step;
    return {position, step};
}

bool SCSimulatedObject::usesHitBoxes(SCMissionActors *entity) {
    return this->mission->usesHitBoxes(this, entity);
}

void SCSimulatedObject::modelFrame(SCMissionActors *entity, Vector3D &position, Vector3D &right, Vector3D &up, Vector3D &back) {
    if (entity->plane != nullptr) {
        SCPlane *plane = entity->plane;
        position = Vector3D(plane->x, plane->y, plane->z);
        right = Vector3D(plane->ptw.v[0][0], plane->ptw.v[0][1], plane->ptw.v[0][2]);
        up = Vector3D(plane->ptw.v[1][0], plane->ptw.v[1][1], plane->ptw.v[1][2]);
        back = Vector3D(plane->ptw.v[2][0], plane->ptw.v[2][1], plane->ptw.v[2][2]);
        return;
    }
    MISN_PART *part = entity->object;
    Matrix orientation;
    orientation.Identity();
    orientation.rotateM(degreeToRad(450.0f - (float)part->azymuth), 0, 1, 0);
    orientation.rotateM(degreeToRad((float)part->pitch), 0, 0, 1);
    orientation.rotateM(degreeToRad(-(float)part->roll), 1, 0, 0);
    position = part->position;
    right = Vector3D(orientation.v[2][0], orientation.v[2][1], orientation.v[2][2]);
    up = Vector3D(orientation.v[1][0], orientation.v[1][1], orientation.v[1][2]);
    back = Vector3D(-orientation.v[0][0], -orientation.v[0][1], -orientation.v[0][2]);
}

bool SCSimulatedObject::touchesHitBoxes(SCMissionActors *entity) {
    RSEntity *target_entity = entity->object->entity;
    SCPlane *plane = entity->plane;
    float seconds = 1.0f / (float)(std::max)(this->tps, 1);
    Vector3D origin;
    Vector3D right;
    Vector3D up;
    Vector3D back;
    this->modelFrame(entity, origin, right, up, back);
    Vector3D target_step(0.0f, 0.0f, 0.0f);
    if (plane != nullptr) {
        target_step = plane->worldVelocity() * seconds;
    }
    Vector3D end(this->x - origin.x, this->y - origin.y, this->z - origin.z);
    Vector3D start(this->last_px - origin.x + target_step.x, this->last_py - origin.y + target_step.y, this->last_pz - origin.z + target_step.z);
    Vector3D path = end - start;
    float length_squared = path.x * path.x + path.y * path.y + path.z * path.z;
    float along = 0.0f;
    if (length_squared > 0.0f) {
        along = -(start.x * path.x + start.y * path.y + start.z * path.z) / length_squared;
        along = (std::max)(0.0f, (std::min)(1.0f, along));
    }
    if ((start + path * along).Length() > target_entity->extent_radius) {
        return false;
    }
    SCMissionActors *player = this->mission->player;
    bool easy = false;
    if (plane != nullptr && this->mission->easy_gun_hits && this->shooter == player && player->target == entity) {
        Vector3D range(plane->x - player->plane->x, plane->y - player->plane->y, plane->z - player->plane->z);
        easy = range.Length() >= 500.0f * target_entity->extent_radius / 16.0f;
    }
    if (easy || target_entity->hit_boxes.empty()) {
        this->hit_zone = "BIGSPHER";
        return true;
    }
    float from[3];
    from[0] = start.DotProduct(&right);
    from[1] = -start.DotProduct(&back);
    from[2] = start.DotProduct(&up);
    float step[3];
    step[0] = path.DotProduct(&right);
    step[1] = -path.DotProduct(&back);
    step[2] = path.DotProduct(&up);
    std::vector<std::string> zones = this->zonesOnPath(target_entity, from, step);
    this->hit_zone = this->mission->selectHitZone(zones);
    return !this->hit_zone.empty();
}

std::vector<std::string> SCSimulatedObject::zonesOnPath(RSEntity *target_entity, const float from[3], const float step[3]) {
    std::vector<std::string> zones;
    for (auto &box : target_entity->hit_boxes) {
        float enter = 0.0f;
        float leave = 1.0f;
        for (int axis = 0; axis < 3; axis++) {
            if (fabsf(step[axis]) < 0.0001f) {
                if (from[axis] < box.minimum[axis] || from[axis] > box.maximum[axis]) {
                    leave = -1.0f;
                }
                continue;
            }
            float first = (box.minimum[axis] - from[axis]) / step[axis];
            float second = (box.maximum[axis] - from[axis]) / step[axis];
            enter = (std::max)(enter, (std::min)(first, second));
            leave = (std::min)(leave, (std::max)(first, second));
        }
        if (enter <= leave) {
            zones.push_back(box.zone);
        }
    }
    return zones;
}

bool SCSimulatedObject::isBlastWeapon() {
    return this->mission->usesBlast(this);
}

void SCSimulatedObject::blast(SCMissionActors *touched) {
    if (this->mission->detonate(this, touched)) {
        this->alive = false;
        return;
    }
    float radius = (float)this->obj->explos->x;
    for (auto entity : this->mission->actors) {
        if (entity->is_destroyed || !entity->object->alive || entity->object->entity == nullptr) {
            continue;
        }
        Vector3D delta(this->x - entity->object->position.x, this->y - entity->object->position.y, this->z - entity->object->position.z);
        if (delta.Length() - entity->object->entity->extent_radius >= radius) {
            continue;
        }
        auto hit_event = std::make_unique<MissionEventActorHit>();
        hit_event->attacker = this->shooter;
        hit_event->target = entity;
        hit_event->weapon = this;
        hit_event->mission = this->mission;
        MessageBus::getInstance().publish(std::move(hit_event));
    }
    this->alive = false;
}

void SCSimulatedObject::explode(Vector3D position) {
    this->alive = false;
    this->mission->explosions.push_back(new SCExplosion(this->obj->explos->objct, position));
    this->mission->playEffect(SoundEffectIds::EXPLOSION_1, position);
    float radius = (float)this->obj->explos->x;
    float power = (float)this->obj->explos->y;
    if (radius <= 0.0f || power <= 0.0f) {
        return;
    }
    for (auto entity : this->mission->actors) {
        if (entity->is_destroyed || !entity->object->alive || entity->object->entity == nullptr) {
            continue;
        }
        if (!entity->is_active && entity != this->mission->player) {
            continue;
        }
        Vector3D entity_position = entity->object->position;
        if (entity->plane != nullptr) {
            entity_position = {
                entity->plane->x,
                entity->plane->y,
                entity->plane->z
            };
        }
        Vector3D delta = entity_position - position;
        float gap = (std::max)(0.0f, delta.Length() - entity->object->entity->extent_radius);
        if (gap >= radius) {
            continue;
        }
        int points = (int)(power * (radius - gap) / radius);
        if (points <= 0) {
            continue;
        }
        std::string zone = entity->plane != nullptr ? this->explosionZone(entity, position) : "";
        printf("EXPLOSION: %s touche %s a %.1f m (ecart %.1f m), %d points, zone %s\n", this->obj->name.c_str(), entity->actor_name.c_str(), delta.Length(), gap, points, zone.c_str());
        auto hit_event = std::make_unique<MissionEventExplosionHit>();
        hit_event->attacker = this->shooter;
        hit_event->target = entity;
        hit_event->weapon = this;
        hit_event->mission = this->mission;
        hit_event->points = points;
        hit_event->zone = zone;
        MessageBus::getInstance().publish(std::move(hit_event));
    }
}

std::string SCSimulatedObject::explosionZone(SCMissionActors *entity, Vector3D position) {
    RSEntity *target_entity = entity->object->entity;
    if (target_entity->hit_boxes.empty()) {
        return "BIGSPHER";
    }
    Vector3D origin;
    Vector3D right;
    Vector3D up;
    Vector3D back;
    modelFrame(entity, origin, right, up, back);
    Vector3D offset = position - origin;
    float local[3];
    local[0] = offset.DotProduct(&right);
    local[1] = -offset.DotProduct(&back);
    local[2] = offset.DotProduct(&up);
    std::string best_zone = "BIGSPHER";
    float best_distance = 0.0f;
    bool found = false;
    for (const auto &box : target_entity->hit_boxes) {
        float squared = 0.0f;
        for (int axis = 0; axis < 3; axis++) {
            float outside = 0.0f;
            if (local[axis] < box.minimum[axis]) {
                outside = box.minimum[axis] - local[axis];
            } else if (local[axis] > box.maximum[axis]) {
                outside = local[axis] - box.maximum[axis];
            }
            squared += outside * outside;
        }
        if (!found || squared < best_distance) {
            found = true;
            best_distance = squared;
            best_zone = box.zone;
        }
    }
    return best_zone;
}

bool SCSimulatedObject::CheckCollision(SCMissionActors *entity) { 
    BoudingBox *bb{nullptr};
    Vector3D position = { this->x, this->y, this->z };
    Vector3D targetPos = {
        static_cast<float>(entity->object->position.x),
        static_cast<float>(entity->object->position.y),
        static_cast<float>(entity->object->position.z)
    };
    const float distanceThreshold = 50.0f; // Seuil de distance pour la collision
    if (entity->team_id == this->shooter->team_id) {
        return false;
    }
    if (entity == shooter) {
        return false;
    }
    if (entity->is_destroyed) {
        return false;
    }
    if (entity->object->alive == false) {
        return false;
    }
    if (this->usesHitBoxes(entity)) {
        return this->touchesHitBoxes(entity);
    }
    bb = entity->object->entity->GetBoudingBpx();
    if (bb != nullptr) {
        Vector3D origin;
        Vector3D right;
        Vector3D up;
        Vector3D back;
        modelFrame(entity, origin, right, up, back);
        Vector3D offset = position - origin;
        float local_x = -offset.DotProduct(&back);
        float local_y = offset.DotProduct(&up);
        float local_z = offset.DotProduct(&right);
        if (local_x >= bb->min.x && local_x <= bb->max.x && local_y >= bb->min.y && local_y <= bb->max.y && local_z >= bb->min.z && local_z <= bb->max.z) {
            // Collision detected: mark both objects as not alive and update score.
            return true;
        }
    }
    float distance = (targetPos - position).Length();
    if (distance < distanceThreshold) {
        return true;
    }
    return false;
}
void SCSimulatedObject::Simulate(int tps) {
    if (!this->alive) {
        return;
    }
    Vector3D position, velocity;
    if (this->obj->dynn_miss != nullptr) {
        Vector3D current = {this->x, this->y, this->z};
        if ((this->elapsed + 1.0f / (float)(std::max)(tps, 1)) >= (float)this->obj->missile_flight_time) {
            if (!this->is_simulated && this->mission->usesComponentDamage()) {
                printf("MISSILE: %s explose en fin de duree de vol (%d s)\n", this->obj->name.c_str(), this->obj->missile_flight_time);
                this->explode(current);
            } else if (!this->is_simulated) {
                this->mission->explosions.push_back(new SCExplosion(this->obj->explos->objct, current));
                this->mission->playEffect(SoundEffectIds::EXPLOSION_1, current);
            }
            this->alive = false;
            if (this->target != nullptr) {
                this->target->weapon_shooted_at_me = nullptr;
            }
            return;
        }
        bool target_active = this->target != nullptr && (this->target->is_active || this->target == this->mission->player);
        if (this->target != nullptr && (!target_active || !this->target->object->alive)) {
            this->target->weapon_shooted_at_me = nullptr;
            this->target = nullptr;
        }
        if (this->decoy_target != nullptr && !this->decoy_target->alive) {
            this->decoy_target = nullptr;
        }
        if (!this->is_simulated && this->obj->wdat->weapon_aspec != 0 && this->seekerDue(tps)) {
            float heading = this->azimuthf + (float)M_PI_2;
            Vector3D nose = {cosf(this->elevationf) * sinf(heading), sinf(this->elevationf),
                             cosf(this->elevationf) * cosf(heading)};
            Vector3D own_velocity = Vector3D(this->vx, this->vy, this->vz) * (float)tps;
            SCSimulatedObject *decoy = nullptr;
            SCMissionActors *chosen = SCPlane::SeekerChoose(this->obj, this->target, this->decoy_target, this->mission,
                                                            current, nose, own_velocity, &decoy);
            if (this->target != nullptr && this->target != chosen) {
                this->target->weapon_shooted_at_me = nullptr;
            }
            this->target = chosen;
            this->decoy_target = decoy;
            this->guidance = this->target != nullptr || this->decoy_target != nullptr;
        }
        if (this->decoy_target != nullptr && !this->is_simulated) {
            Vector3D decoy_position = {this->decoy_target->x, this->decoy_target->y, this->decoy_target->z};
            if ((decoy_position - current).Length() < (float)this->obj->missile_fuse_radius) {
                if (this->mission->usesComponentDamage()) {
                    printf("MISSILE: %s explose par la fusee de proximite pres d'un leurre\n", this->obj->name.c_str());
                    this->explode(current);
                    return;
                }
                this->mission->explosions.push_back(new SCExplosion(this->obj->explos->objct, current));
                this->mission->playEffect(SoundEffectIds::EXPLOSION_1, current);
                this->alive = false;
                return;
            }
        }
        if (this->target != nullptr && !this->is_simulated) {
            Vector3D target_position = {this->target->object->position.x, this->target->object->position.y,
                                        this->target->object->position.z};
            if ((target_position - current).Length() < (float)this->obj->missile_fuse_radius) {
                this->craterOnGroundTarget(this->target, current);
                if (this->isBlastWeapon()) {
                    this->blast(this->target);
                    return;
                }
                if (this->mission->usesComponentDamage()) {
                    printf("MISSILE: %s explose par la fusee de proximite pres de %s\n", this->obj->name.c_str(), this->target->actor_name.c_str());
                    this->target->weapon_shooted_at_me = nullptr;
                    this->explode(current);
                    return;
                }
                auto hit_event = std::make_unique<MissionEventActorHit>();
                hit_event->attacker = this->shooter;
                hit_event->target = this->target;
                hit_event->weapon = this;
                hit_event->mission = this->mission;
                MessageBus::getInstance().publish(std::move(hit_event));
                return;
            }
        }
    }
    std::tie(position, velocity) = this->ComputeTrajectory(tps);
    if (this->target != nullptr) {
        this->target->weapon_shooted_at_me = this;
        if (this->target->object->alive == false) {
            this->target->weapon_shooted_at_me = nullptr;
            this->target = nullptr;
        }
    }
    if (this->target != nullptr && !this->is_simulated) {
        if (this->CheckCollision(this->target)) {
            this->craterOnGroundTarget(this->target, position);
            if (this->isBlastWeapon()) {
                this->blast(this->target);
                return;
            }
            auto hit_event = std::make_unique<MissionEventActorHit>();
            hit_event->attacker = this->shooter;
            hit_event->target = this->target;
            hit_event->weapon = this;
            hit_event->mission = this->mission;
            MessageBus::getInstance().publish(std::move(hit_event));
            return;
        }
    } else {
        for (auto entity: this->mission->actors) {
            if (this->CheckCollision(entity)) {
                this->craterOnGroundTarget(entity, position);
                if (this->isBlastWeapon()) {
                    this->blast(entity);
                    return;
                }
                auto hit_event = std::make_unique<MissionEventActorHit>();
                hit_event->attacker = this->shooter;
                hit_event->target = entity;
                hit_event->weapon = this;
                hit_event->mission = this->mission;
                MessageBus::getInstance().publish(std::move(hit_event));
                this->alive = false;
                if (this->target != nullptr) {
                    this->target->weapon_shooted_at_me = nullptr;
                }
                if (this->mission->usesComponentDamage() && this->obj->entity_type == EntityType::missiles) {
                    printf("MISSILE: %s touche %s, choc puis explosion\n", this->obj->name.c_str(), entity->actor_name.c_str());
                    this->explode(position);
                } else if (entity->object->alive == true) {
                    this->mission->explosions.push_back(new SCExplosion(this->obj->explos->objct, position));
                    this->mission->playEffect(SoundEffectIds::EXPLOSION_1, position);
                }
                break;
            }
        }
    }
    float dist;
    Vector3D pos = {
        this->x,
        this->y,
        this->z
    };
    if (this->shooter->plane != nullptr) {
        dist = (this->shooter->plane->position - pos).Length();
    } else {
        dist = (this->shooter->object->position - pos).Length();
    }

    // Traînée du chunk SMOK, du point d'émission de cette image vers celui de l'image précédente.
    float dt = 1.0f / (float)tps;
    if (dist > 30 && this->no_thrust == false && this->obj->smoke.present) {
        if (this->smoke_set.getModel() != this->obj->smoke.type) {
            this->smoke_set.setModel(this->obj->smoke.type);
        }
        Vector3D orientation = {
            this->azimuthf,
            this->elevationf,
            0.0f
        };
        Vector3D local = {
            this->obj->smoke.x,
            this->obj->smoke.y,
            this->obj->smoke.z
        };
        this->smoke_set.spawnAlongSegment(smokeEmissionPoint(position, orientation, local),
                                          smokeEmissionPoint(pos, orientation, local), dt);
    }
    this->smoke_set.update(dt);

    float azimut = 0.0f;
    float elevation = 0.0f;
    if (this->obj->dynn_miss == nullptr) {
        cartesianToPolar(velocity, &azimut, &elevation);
        this->azimuthf = (float)(azimut - M_PI_2);
        this->elevationf = (float)(M_PI_2-elevation);
    }
    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->last_px = this->x;
    this->last_py = this->y;
    this->last_pz = this->z;
    this->x = position.x;
    this->y = position.y;
    this->z = position.z;

    Vector3D length_vect = { this->x - this->last_px, this->y - this->last_py, this->z - this->last_pz };
    this->distance += length_vect.Length();
    if (this->y < this->mission->area->getY(this->x, this->z)) {
        if (!this->is_simulated) {
            this->makeCrater(position);
            this->mission->explosions.push_back(new SCExplosion(this->obj->explos->objct, position));
            this->mission->playEffect(SoundEffectIds::EXPLOSION_1, position);
            if (this->isBlastWeapon()) {
                this->blast();
                return;
            }
            for (auto entity: this->mission->actors) {
                if (this->CheckCollision(entity)) {
                    auto hit_event = std::make_unique<MissionEventActorHit>();
                    hit_event->attacker = this->shooter;
                    hit_event->target = entity;
                    hit_event->weapon = this;
                    hit_event->mission = this->mission;
                    MessageBus::getInstance().publish(std::move(hit_event));
                }
            }
        }
        this->alive = false;
        if (this->target != nullptr) {
            this->target->weapon_shooted_at_me = nullptr;
        }
    }
}
std::tuple<Vector3D, Vector3D> GunSimulatedObject::ComputeTrajectory(int tps) {
    float deltaTime = 1.0f / static_cast<float>(tps);
    Vector3D position = { this->x, this->y, this->z };
    Vector3D velocity = { this->vx, this->vy, this->vz };

    // Calcul de la force de gravité (en utilisant la constante GRAVITY et le poids de l'objet)
    // 
    if (this->weight == 0) {
        this->weight = 0.2f;
    }
    Vector3D gravity_force = { 0.0f, -this->weight * GRAVITY , 0.0f };

    // Calcul de la force de frottement (drag) avec une densité d'air standard (1.225 kg/m^3)
    float speed = velocity.Length();
    Vector3D drag_force = { 0.0f, 0.0f, 0.0f };
    if (speed > EPSILON) {
        float air_density = 1.225f;
        float drag_magnitude = 0.005f * air_density * speed * speed * DRAG_COEFFICIENT * CROSS_SECTIONAL_AREA;
        drag_force = velocity * (-drag_magnitude / speed);
    }

    // Calcul de l'accélération à partir des forces appliquées (a = F/m)
    
    Vector3D acceleration = (gravity_force + drag_force) * (1.0f / this->weight);

    // Mise à jour de la vitesse et de la position en tenant compte du temps écoulé
    velocity = velocity + acceleration * deltaTime;
    position = position + velocity * deltaTime;
    this->run_iterations++;
    this->elapsed += 1.0f / (float)(std::max)(tps, 1);
    return { position, velocity };
}
std::tuple<Vector3D, Vector3D> GunSimulatedObject::ComputeTrajectoryUntilGround(int tps) {

    Vector3D position{0,0,0};
    Vector3D velocity{0,0,0};
    Vector3D oldpos{0,0,0};
    std::tie(position, velocity) = this->ComputeTrajectory(tps);
    int cpt_iteration = 0;
    while (position.y > this->mission->area->getY(position.x, position.z) == true && cpt_iteration<100000) {
        oldpos = position;
        std::tie(position, velocity) = this->ComputeTrajectory(tps);
        this->x = position.x;
        this->y = position.y;
        this->z = position.z;
        this->vx = velocity.x;
        this->vy = velocity.y;
        this->vz = velocity.z;
        if (oldpos.x == position.x && oldpos.y == position.y && oldpos.z == position.z && cpt_iteration>1000) {
            printf("should not happen\n");
            break;
        }
        cpt_iteration++;
    }
    return { position, velocity };
}
void GunSimulatedObject::Simulate(int tps) {
    if (!this->alive) {
        return;
    }
    // Actualisation des attributs de l'objet
    this->tps = tps;
    Vector3D position;
    Vector3D velocity;
    std::tie(position, velocity) = this->ComputeTrajectory(tps);
    float azimut = 0.0f;
    float elevation = 0.0f;
    cartesianToPolar(velocity, &azimut, &elevation);
    this->azimuthf = (float)(azimut - M_PI_2);
    this->elevationf = (float)(M_PI_2-elevation);
    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->last_px = this->x;
    this->last_py = this->y;
    this->last_pz = this->z;
    this->x = position.x;
    this->y = position.y;
    this->z = position.z;

    Vector3D length_vect = { this->x - this->last_px, this->y - this->last_py, this->z - this->last_pz };
    this->distance += length_vect.Length();
    if (this->distance > this->obj->wdat->effective_range * 10.0f && this->obj->entity_type == EntityType::tracer) {
        this->alive = false;
    }
    if (!this->is_simulated) {
        for (auto entity: this->mission->actors) {
            if (this->CheckCollision(entity)) {
                if (this->isBlastWeapon()) {
                    if (entity->plane == nullptr) {
                        this->makeCrater(position);
                    }
                    this->blast(entity);
                    return;
                }
                auto hit_event = std::make_unique<MissionEventActorHit>();
                hit_event->attacker = this->shooter;
                hit_event->target = entity;
                hit_event->weapon = this;
                hit_event->mission = this->mission;
                MessageBus::getInstance().publish(std::move(hit_event));
                // une bombe qui touche directement un objectif au sol laisse aussi son cratère
                if (entity->plane == nullptr && this->obj->entity_type == EntityType::bomb) {
                    printf("CRATER: bombe sur %s\n", entity->actor_name.c_str());
                    this->makeCrater(position);
                }
                break;
            }
        }
        if (this->y < this->mission->area->getY(this->x, this->z)) {
            this->makeCrater(position);
            if (this->isBlastWeapon()) {
                this->blast();
            } else if (this->obj->wdat->radius > 5 && (this->obj->entity_type == EntityType::bomb ||
                                                this->obj->entity_type == EntityType::torp ||
                                                this->obj->entity_type == EntityType::nplm)) {
                bool has_hit = false;
                for (auto entity : this->mission->actors) {
                    float distance = entity->object->position.Distance(&position);
                    if (!entity->object->alive) {
                        continue;
                    }
                    if (distance < this->obj->wdat->radius) {
                        auto hit_event = std::make_unique<MissionEventActorHit>();
                        hit_event->attacker = this->shooter;
                        hit_event->target = entity;
                        hit_event->weapon = this;
                        hit_event->mission = this->mission;
                        has_hit = true;
                        MessageBus::getInstance().publish(std::move(hit_event));
                    }
                }
                if (!has_hit) {
                    this->alive = false;
                }
                
            }
            if (this->obj->explos != nullptr && this->obj->explos->objct != nullptr) {
                SCExplosion *explosion = new SCExplosion(this->obj->explos->objct, position);
                this->mission->explosions.push_back(explosion);
                if (this->obj->entity_type != EntityType::tracer) {
                    this->mission->playEffect(SoundEffectIds::EXPLOSION_3, position);
                } else {
                    // Impact d'une traçante hors des objets (version CD-ROM, vers 4965A) : rang 31.
                    //printf("SOUND: traçante au sol, GUN_HIT\n");
                    this->mission->playEffect(SoundEffectIds::GUN_HIT, position);
                }
            }
        }
    }
}

void GunSimulatedObject::renderTracer(void) {
    Vector3D head = {
        this->x,
        this->y,
        this->z
    };
    Vector3D velocity = {
        this->vx,
        this->vy,
        this->vz
    };
    float speed = velocity.Length();
    if (speed <= 0.0f) {
        return;
    }
    Vector3D dir = velocity * (1.0f / speed);
    Vector3D shooter_position = this->shooter->object->position;
    if (this->shooter->plane != nullptr) {
        Vector3D muzzle = this->shooter->plane->hardpointOffset(0);
        shooter_position = {
            this->shooter->plane->x + muzzle.x,
            this->shooter->plane->y + muzzle.y,
            this->shooter->plane->z + muzzle.z
        };
    }
    Vector3D ahead = head - shooter_position;
    float ahead_distance = ahead.DotProduct(&dir);
    if (ahead_distance <= 0.0f) {
        return;
    }
    float length = (std::min)(speed * this->obj->tracer_info->shooter_speed_part, (std::min)(this->distance, ahead_distance));
    Texel *head_texel = Renderer.getPalette()->GetRGBColor(this->obj->tracer_head_color);
    Texel *tail_texel = Renderer.getPalette()->GetRGBColor(this->obj->tracer_tail_color);
    Vector3D head_color = {
        head_texel->r / 255.0f,
        head_texel->g / 255.0f,
        head_texel->b / 255.0f
    };
    Vector3D tail_color = {
        tail_texel->r / 255.0f,
        tail_texel->g / 255.0f,
        tail_texel->b / 255.0f
    };
    Point3D camera_point = Renderer.camera.getPosition();
    Vector3D camera_position = {
        camera_point.x,
        camera_point.y,
        camera_point.z
    };
    Vector3D forward = Renderer.camera.getForward();
    forward.Normalize();
    const float near_distance = 1.0f;
    Vector3D to_head = head - camera_position;
    float head_depth = to_head.DotProduct(&forward);
    float depth_rate = dir.DotProduct(&forward);
    float start = 0.0f;
    float end = length;
    if (depth_rate > 0.0f) {
        end = (std::min)(end, (head_depth - near_distance) / depth_rate);
    } else if (depth_rate < 0.0f) {
        start = (std::max)(start, (head_depth - near_distance) / depth_rate);
    } else if (head_depth < near_distance) {
        return;
    }
    if (end <= start) {
        return;
    }
    const int max_pieces = 64;
    int pieces = 0;
    float along = start;
    while (along < end && pieces < max_pieces) {
        Vector3D point = head - dir * along;
        Vector3D to_point = point - camera_position;
        float step = (std::max)(1.0f, 0.2f * to_point.Length());
        step = (std::min)(step, end - along);
        float middle = along + step * 0.5f;
        float t = middle / length;
        Vector3D center = head - dir * middle;
        Vector3D color = head_color * (1.0f - t) + tail_color * t;
        float alpha = 1.0f - 0.75f * t;
        Renderer.drawTracer(center, dir, step, 1.5f, color, alpha);
        along += step;
        pieces++;
    }
    if (this->mission->tracer_glow && start == 0.0f) {
        this->renderTracerGlow(head, camera_position, tail_color);
    }
}

EffectVertex GunSimulatedObject::glowVertex(Vector3D position, Vector3D color, float alpha) {
    EffectVertex vertex;
    vertex.x = position.x;
    vertex.y = position.y;
    vertex.z = position.z;
    vertex.u = 0.0f;
    vertex.v = 0.0f;
    vertex.r = color.x;
    vertex.g = color.y;
    vertex.b = color.z;
    vertex.a = alpha;
    return vertex;
}

void GunSimulatedObject::renderTracerGlow(Vector3D center, Vector3D camera_position, Vector3D color) {
    const int sides = 6;
    const float radius_pixels = 4.0f;
    const float center_alpha = 0.4f;
    const float rim_alpha = 0.15f;
    Vector3D look = camera_position - center;
    float distance = look.Length();
    if (distance <= 0.0f) {
        return;
    }
    look = look * (1.0f / distance);
    Vector3D world_up = {
        0.0f,
        1.0f,
        0.0f
    };
    Vector3D right = world_up.CrossProduct(&look);
    if (right.Length() <= 0.0001f) {
        world_up = {
            1.0f,
            0.0f,
            0.0f
        };
        right = world_up.CrossProduct(&look);
    }
    right.Normalize();
    Vector3D up = look.CrossProduct(&right);
    up.Normalize();
    float fov_radians = Renderer.fov * (float)M_PI / 180.0f;
    float radius = radius_pixels * distance * tanf(fov_radians * 0.5f) / ((float)Renderer.height * 0.5f);
    EffectVertex vertices[sides * 3];
    for (int i = 0; i < sides; i++) {
        float first_angle = (float)i * 2.0f * (float)M_PI / (float)sides;
        float second_angle = (float)(i + 1) * 2.0f * (float)M_PI / (float)sides;
        Vector3D first = center + right * (cosf(first_angle) * radius) + up * (sinf(first_angle) * radius);
        Vector3D second = center + right * (cosf(second_angle) * radius) + up * (sinf(second_angle) * radius);
        vertices[i * 3] = this->glowVertex(center, color, center_alpha);
        vertices[i * 3 + 1] = this->glowVertex(first, color, rim_alpha);
        vertices[i * 3 + 2] = this->glowVertex(second, color, rim_alpha);
    }
    Renderer.drawTriangles(vertices, sides * 3, 0, BlendMode::Additive, false);
}

void GunSimulatedObject::Render() {
    if (this->obj->vertices.size() == 0) {
        this->renderTracer();
    } else {
        Vector3D pos = {this->x, this->y, this->z};
        Vector3D orient = {this->azimuthf, this->elevationf, 0.0f};
        Renderer.drawModel(this->obj, pos, orient);
    }
}

void DumbSimulatedObject::Simulate(int tps) {
    Vector3D gravity_force = { 0.0f, -this->weight * GRAVITY, 0.0f };
    Vector3D acceleration = gravity_force * (1.0f / this->weight);
    Vector3D position = {
        this->x,
        this->y,
        this->z
    };
    Vector3D velocity= {
        this->vx,
        this->vy,
        this->vz
    };
    this->tps = tps;
    float deltaTime = 1.0f / (float)tps;
    velocity = (velocity + (acceleration * deltaTime));
    position = position + velocity;
    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->x = position.x;
    this->y = position.y;
    this->z = position.z;
    this->distance -= deltaTime;
    if (this->distance < 0) {
        this->alive = false;
    }
}

void DumbSimulatedObject::Render() {
    this->fps++;
    if (this->fps > 12) {
        this->fps = 0;
        this->current_frame = (this->current_frame + 1) % this->obj->animations.size();
    }
    Renderer.drawBillboard(
        {this->x, this->y, this->z},
        this->obj->animations[this->current_frame],
        1.0f
    );
}

void AgravSimulatedObject::Simulate(int tps) {
    this->tps = tps;
    float deltaTime = 1.0f / (float)tps;
    if (!this->airdens.isLoaded()) {
        TreEntry *airdens_entry = AssetManager::getInstance().GetEntryByName("..\\..\\DATA\\AIRDENS.TBL");
        if (airdens_entry != nullptr) {
            this->airdens.initFromRam(airdens_entry->data, airdens_entry->size);
        }
    }
    Vector3D velocity = {this->vx * tps, this->vy * tps, this->vz * tps};
    float speed = velocity.Length();
    Vector3D acceleration = {0.0f, -GRAVITY, 0.0f};
    if (speed > 0.0f) {
        float dynamic_pressure = 0.5f * this->airdens.densityAt(this->y) * speed * speed;
        Vector3D direction = velocity;
        direction.Normalize();
        acceleration = acceleration - direction * (this->obj->drag_coefficient * dynamic_pressure / this->obj->weight_in_kg);
    }
    velocity = velocity + acceleration * deltaTime;
    Vector3D step = velocity * deltaTime;
    this->last_px = this->x;
    this->last_py = this->y;
    this->last_pz = this->z;
    this->x += step.x;
    this->y += step.y;
    this->z += step.z;
    this->vx = step.x;
    this->vy = step.y;
    this->vz = step.z;
    this->lifetime_left -= deltaTime;
    if (this->lifetime_left <= 0.0f) {
        this->alive = false;
    }
}

int AgravSimulatedObject::seekerSignature(int aspec) {
    if (this->obj->radar_signature == nullptr) {
        return 0;
    }
    if (aspec == 3) {
        return this->obj->radar_signature->unknown3;
    }
    if (aspec == 4) {
        return this->obj->radar_signature->unknown2;
    }
    return (int)(this->obj->radar_signature->unknown1 * this->lifetime_left / this->obj->decoy_lifetime);
}

std::tuple<Vector3D, Vector3D> GuidedBombSimulatedObject::ComputeTrajectory(int tps) {
    this->tps = tps;
    float deltaTime = 1.0f / (float)tps;
    Vector3D position = {this->x, this->y, this->z};
    Vector3D velocity = {this->vx * tps, this->vy * tps, this->vz * tps};
    Vector3D right;
    if (this->run_iterations == 0) {
        this->nose = velocity;
        this->nose.Normalize();
        this->up = {0.0f, 1.0f, 0.0f};
        right = this->nose.CrossProduct(&this->up);
        right.Normalize();
        this->up = right.CrossProduct(&this->nose);
        if (!this->airdens.isLoaded()) {
            TreEntry *airdens_entry = AssetManager::getInstance().GetEntryByName("..\\..\\DATA\\AIRDENS.TBL");
            if (airdens_entry != nullptr) {
                this->airdens.initFromRam(airdens_entry->data, airdens_entry->size);
            }
        }
    }

    if (this->target != nullptr && this->guidance) {
        if (!this->launch_speed_set) {
            this->guided_speed = velocity.Length();
            this->launch_speed_set = true;
        }
        Vector3D delta = {this->target->object->position.x - position.x,
                          this->target->object->position.y - position.y,
                          this->target->object->position.z - position.z};
        float dist = delta.Length();
        float speed = velocity.Length();
        float lead = 1.0f;
        if (speed != 0.0f) {
            lead = dist / speed;
        }
        if (lead > 1.0f) {
            lead = 1.0f;
        }
        if (this->target->plane != nullptr) {
            delta = delta + this->target->plane->worldVelocity() * lead;
        }

        right = this->nose.CrossProduct(&this->up);
        float roll = atan2f(delta.DotProduct(&right), delta.DotProduct(&this->up));
        this->up = this->up * cosf(roll) + right * sinf(roll);

        float forward = delta.DotProduct(&this->nose);
        float normal = delta.DotProduct(&this->up);
        float pitch = atanf(normal / forward);
        if (forward < 0.0f) {
            pitch = (float)M_PI - std::fabs(pitch);
        }
        float max_pitch = this->obj->bomb_turn_rate * deltaTime * (float)M_PI / 180.0f;
        if (pitch > max_pitch) {
            pitch = max_pitch;
        }
        Vector3D old_nose = this->nose;
        this->nose = this->nose * cosf(pitch) + this->up * sinf(pitch);
        this->up = this->up * cosf(pitch) - old_nose * sinf(pitch);
        this->nose.Normalize();
        right = this->nose.CrossProduct(&this->up);
        this->up = right.CrossProduct(&this->nose);
        this->up.Normalize();

        velocity = this->nose * this->guided_speed;
    } else {
        float speed = velocity.Length();
        Vector3D acceleration = {0.0f, -GRAVITY, 0.0f};
        if (speed > 0.0f) {
            float dynamic_pressure = 0.5f * this->airdens.densityAt(position.y) * speed * speed;
            Vector3D direction = velocity;
            direction.Normalize();
            acceleration = acceleration - direction * (this->obj->drag_coefficient * dynamic_pressure / this->obj->weight_in_kg);
        }
        velocity = velocity + acceleration * deltaTime;
        this->nose = velocity;
        this->nose.Normalize();
        right = this->nose.CrossProduct(&this->up);
        this->up = right.CrossProduct(&this->nose);
        this->up.Normalize();
    }

    this->run_iterations++;
    this->elapsed += 1.0f / (float)(std::max)(tps, 1);
    Vector3D step = velocity * deltaTime;
    position = position + step;
    return {position, step};
}

void GuidedBombSimulatedObject::Simulate(int tps) {
    if (this->elapsed >= (float)this->obj->bomb_arming_delay) {
        SCSimulatedObject::Simulate(tps);
        return;
    }
    Vector3D position;
    Vector3D velocity;
    std::tie(position, velocity) = this->ComputeTrajectory(tps);
    float azimut = 0.0f;
    float elevation = 0.0f;
    cartesianToPolar(velocity, &azimut, &elevation);
    this->azimuthf = (float)(azimut - M_PI_2);
    this->elevationf = (float)(M_PI_2 - elevation);
    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->last_px = this->x;
    this->last_py = this->y;
    this->last_pz = this->z;
    this->x = position.x;
    this->y = position.y;
    this->z = position.z;
}

void AgmSimulatedObject::dropTarget(const char *reason) {
    printf("AGM %s t=%.2fs cible %s perdue : %s\n", this->obj->name.c_str(), this->elapsed,
           this->target->actor_name.c_str(), reason);
    this->target->weapon_shooted_at_me = nullptr;
    this->target = nullptr;
    this->guidance = false;
}

void AgmSimulatedObject::explode(Vector3D position) {
    this->mission->explosions.push_back(new SCExplosion(this->obj->explos->objct, position));
    this->mission->playEffect(SoundEffectIds::EXPLOSION_1, position);
}

// MissileBody_GuidanceTick_42A4E : poursuite avec anticipation (MissileBody_SteerToTarget_42738), propulsion jusqu'à la
// vitesse maximale (MissileBody_BoostPhase_42632) puis croisière dans l'axe du nez (MissileBody_SetCruiseVelocity_42A1B),
// vol balistique sans cible.
std::tuple<Vector3D, Vector3D> AgmSimulatedObject::ComputeTrajectory(int tps) {
    this->tps = tps;
    float deltaTime = 1.0f / (float)tps;
    Vector3D position = {
        this->x,
        this->y,
        this->z
    };
    Vector3D velocity = {
        this->vx * tps,
        this->vy * tps,
        this->vz * tps
    };
    Vector3D world_up = {
        0.0f,
        1.0f,
        0.0f
    };
    auto *miss = this->obj->dynn_miss;
    float phi = 0.0f;
    float theta = 0.0f;
    if (this->run_iterations == 0) {
        cartesianToPolar(velocity, &phi, &theta);
        this->azimuthf = phi - (float)M_PI_2;
        this->elevationf = (float)M_PI_2 - theta;
        this->missile_roll = 0.0f;
        printf("AGM %s lancement : vitesse %.1f m/s, vitesse maximale %.1f m/s -> %s, cible %s\n",
               this->obj->name.c_str(), velocity.Length(), miss->velovity_m_per_sec,
               velocity.Length() < miss->velovity_m_per_sec ? "propulsion" : "croisière immédiate",
               this->target != nullptr ? this->target->actor_name.c_str() : "aucune");
    }
    float heading = this->azimuthf + (float)M_PI_2;
    Vector3D nose = {
        cosf(this->elevationf) * sinf(heading),
        sinf(this->elevationf),
        cosf(this->elevationf) * cosf(heading)
    };
    Vector3D level_right = nose.CrossProduct(&world_up);
    level_right.Normalize();
    Vector3D level_up = level_right.CrossProduct(&nose);
    Vector3D up = level_up * cosf(this->missile_roll) + level_right * sinf(this->missile_roll);
    Vector3D right = nose.CrossProduct(&up);

    if (this->target != nullptr && this->guidance) {
        Vector3D delta = this->target->object->position - position;
        float dist = delta.Length();
        float speed = velocity.Length();
        float lead = 1.0f;
        if (speed != 0.0f) {
            lead = dist / speed;
        }
        if (lead > 1.0f) {
            lead = 1.0f;
        }
        if (this->target->plane != nullptr) {
            delta = delta + this->target->plane->worldVelocity() * lead;
        }
        float roll = atan2f(delta.DotProduct(&right), delta.DotProduct(&up));
        up = up * cosf(roll) + right * sinf(roll);
        right = nose.CrossProduct(&up);
        float forward = delta.DotProduct(&nose);
        float normal = delta.DotProduct(&up);
        float pitch = (float)M_PI_2;
        if (forward != 0.0f) {
            pitch = atanf(normal / forward);
        } else if (normal < 0.0f) {
            pitch = (float)-M_PI_2;
        }
        if (forward < 0.0f) {
            pitch = (float)M_PI - std::fabs(pitch);
        }
        float max_pitch = miss->turn_degre_per_sec * deltaTime * (float)M_PI / 180.0f;
        if (pitch > max_pitch) {
            pitch = max_pitch;
        }
        Vector3D old_nose = nose;
        nose = nose * cosf(pitch) + up * sinf(pitch);
        up = up * cosf(pitch) - old_nose * sinf(pitch);
        nose.Normalize();
        right = nose.CrossProduct(&up);
        up = right.CrossProduct(&nose);
        up.Normalize();
        right.Normalize();
    }

    Vector3D cruise = right * miss->cruise_lateral + nose * miss->velovity_m_per_sec + up * miss->cruise_normal;
    if (!this->no_thrust) {
        if (velocity.Length() < miss->velovity_m_per_sec) {
            float along = velocity.DotProduct(&nose) + miss->acceleration * deltaTime;
            velocity = nose * along;
        } else {
            velocity = cruise;
            this->no_thrust = true;
            printf("AGM %s t=%.2fs fin de la propulsion : croisière à %.1f m/s\n", this->obj->name.c_str(),
                   this->elapsed, miss->velovity_m_per_sec);
        }
    } else if (this->target != nullptr) {
        velocity = cruise;
    } else {
        velocity.y -= GRAVITY * deltaTime;
        nose = velocity;
        nose.Normalize();
        right = nose.CrossProduct(&up);
        up = right.CrossProduct(&nose);
        up.Normalize();
    }

    cartesianToPolar(nose, &phi, &theta);
    this->azimuthf = phi - (float)M_PI_2;
    this->elevationf = (float)M_PI_2 - theta;
    level_right = nose.CrossProduct(&world_up);
    level_right.Normalize();
    level_up = level_right.CrossProduct(&nose);
    this->missile_roll = atan2f(up.DotProduct(&level_right), up.DotProduct(&level_up));

    if (this->run_iterations % tps == 0 && this->target != nullptr) {
        Vector3D delta = this->target->object->position - position;
        printf("AGM %s t=%.1fs vitesse %.1f m/s %s cible %s à %.0f m, %.1f° du nez\n", this->obj->name.c_str(),
               this->elapsed, velocity.Length(), this->no_thrust ? "croisière" : "propulsion",
               this->target->actor_name.c_str(), delta.Length(), nose.AngleBetween(delta));
    }
    this->run_iterations++;
    this->elapsed += 1.0f / (float)(std::max)(tps, 1);
    Vector3D step = velocity * deltaTime;
    position = position + step;
    return { position, step };
}

// Missile_UpdateSeekerAndFuse_42458 : durée de vol, chercheur une image sur 5 (aspect 5 : cible gardée à target_range
// au plus et dans le cône tracking_cone du nez), touché ; traînée allumée pendant tout le vol
// (SmokeTrail_EnableIfModelHasSmok_3D566 au lancement).
void AgmSimulatedObject::Simulate(int tps) {
    if (!this->alive) {
        return;
    }
    this->tps = tps;
    Vector3D current = {
        this->x,
        this->y,
        this->z
    };
    if ((this->elapsed + 1.0f / (float)(std::max)(tps, 1)) >= (float)this->obj->missile_flight_time) {
        printf("AGM %s t=%.2fs fin de la durée de vol (%d s)\n", this->obj->name.c_str(),
               this->elapsed, this->obj->missile_flight_time);
        if (!this->is_simulated) {
            this->explode(current);
        }
        this->alive = false;
        if (this->target != nullptr) {
            this->target->weapon_shooted_at_me = nullptr;
        }
        return;
    }
    if (this->target != nullptr) {
        bool target_active = this->target->is_active || this->target == this->mission->player;
        if (!target_active) {
            this->dropTarget("cible inactive");
        } else if (!this->target->object->alive) {
            this->dropTarget("cible détruite");
        }
    }
    if (!this->is_simulated && this->target != nullptr && this->seekerDue(tps)) {
        float heading = this->azimuthf + (float)M_PI_2;
        Vector3D nose = {
            cosf(this->elevationf) * sinf(heading),
            sinf(this->elevationf),
            cosf(this->elevationf) * cosf(heading)
        };
        Vector3D own_velocity = Vector3D(this->vx, this->vy, this->vz) * (float)tps;
        SCSimulatedObject *decoy = nullptr;
        SCMissionActors *chosen =
            SCPlane::SeekerChoose(this->obj, this->target, nullptr, this->mission, current, nose, own_velocity, &decoy);
        if (chosen == nullptr) {
            Vector3D delta = this->target->object->position - current;
            char reason[160];
            snprintf(reason, sizeof(reason), "chercheur, %.0f m (portée %u m), %.1f° du nez (cône %u°)", delta.Length(),
                     this->obj->wdat->target_range, nose.AngleBetween(delta),
                     this->obj->wdat->tracking_cone);
            this->dropTarget(reason);
        }
    }
    this->guidance = this->target != nullptr;

    Vector3D position;
    Vector3D velocity;
    std::tie(position, velocity) = this->ComputeTrajectory(tps);
    if (this->target != nullptr) {
        this->target->weapon_shooted_at_me = this;
    }
    if (this->target != nullptr && !this->is_simulated) {
        if (this->CheckCollision(this->target)) {
            printf("AGM %s t=%.2fs touche %s\n", this->obj->name.c_str(), this->elapsed,
                   this->target->actor_name.c_str());
            this->craterOnGroundTarget(this->target, position);
            auto hit_event = std::make_unique<MissionEventActorHit>();
            hit_event->attacker = this->shooter;
            hit_event->target = this->target;
            hit_event->weapon = this;
            hit_event->mission = this->mission;
            MessageBus::getInstance().publish(std::move(hit_event));
            return;
        }
    } else {
        for (auto entity : this->mission->actors) {
            if (this->CheckCollision(entity)) {
                printf("AGM %s t=%.2fs touche %s (sans cible)\n", this->obj->name.c_str(),
                       this->elapsed, entity->actor_name.c_str());
                this->craterOnGroundTarget(entity, position);
                auto hit_event = std::make_unique<MissionEventActorHit>();
                hit_event->attacker = this->shooter;
                hit_event->target = entity;
                hit_event->weapon = this;
                hit_event->mission = this->mission;
                MessageBus::getInstance().publish(std::move(hit_event));
                this->alive = false;
                if (entity->object->alive == true) {
                    this->explode(position);
                }
                break;
            }
        }
    }
    float dist = (this->shooter->plane->position - current).Length();
    float dt = 1.0f / (float)tps;
    if (dist > 30 && this->obj->smoke.present) {
        if (this->smoke_set.getModel() != this->obj->smoke.type) {
            this->smoke_set.setModel(this->obj->smoke.type);
        }
        Vector3D orientation = {
            this->azimuthf,
            this->elevationf,
            0.0f
        };
        Vector3D local = {
            this->obj->smoke.x,
            this->obj->smoke.y,
            this->obj->smoke.z
        };
        this->smoke_set.spawnAlongSegment(smokeEmissionPoint(position, orientation, local),
                                          smokeEmissionPoint(current, orientation, local), dt);
    }
    this->smoke_set.update(dt);

    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->last_px = this->x;
    this->last_py = this->y;
    this->last_pz = this->z;
    this->x = position.x;
    this->y = position.y;
    this->z = position.z;
    Vector3D length_vect = {
        this->x - this->last_px,
        this->y - this->last_py,
        this->z - this->last_pz
    };
    this->distance += length_vect.Length();
    if (this->y < this->mission->area->getY(this->x, this->z)) {
        printf("AGM %s t=%.2fs impact au sol\n", this->obj->name.c_str(), this->elapsed);
        if (!this->is_simulated) {
            this->makeCrater(position);
            this->explode(position);
            for (auto entity : this->mission->actors) {
                if (this->CheckCollision(entity)) {
                    printf("AGM %s : %s dans le rayon de l'impact\n", this->obj->name.c_str(), entity->actor_name.c_str());
                    auto hit_event = std::make_unique<MissionEventActorHit>();
                    hit_event->attacker = this->shooter;
                    hit_event->target = entity;
                    hit_event->weapon = this;
                    hit_event->mission = this->mission;
                    MessageBus::getInstance().publish(std::move(hit_event));
                }
            }
        }
        this->alive = false;
        if (this->target != nullptr) {
            this->target->weapon_shooted_at_me = nullptr;
        }
    }
}

EjectionSeatSimulatedObject::EjectionSeatSimulatedObject() {
    AssetManager &Assets = AssetManager::getInstance();
    std::string path = "..\\..\\DATA\\OBJECTS\\EJECSEAT.IFF";
    TreEntry *smk = Assets.GetEntryByName(path.c_str());
    this->ejection_seat_obj = new RSEntity();
    this->ejection_seat_obj->InitFromRAM(smk->data, smk->size, "EJECSEAT.IFF");
    smk = Assets.GetEntryByName("..\\..\\DATA\\OBJECTS\\EJGUY.IFF");
    this->pilot_obj = new RSEntity();
    this->pilot_obj->InitFromRAM(smk->data, smk->size, "EJGUY.IFF");
    this->weight = 150.0f;
}

EjectionSeatSimulatedObject::~EjectionSeatSimulatedObject() {
    if (this->ejection_seat_obj != nullptr) {
        delete this->ejection_seat_obj;
        this->ejection_seat_obj = nullptr;
    }
    delete this->pilot_obj;
    this->pilot_obj = nullptr;
}

void EjectionSeatSimulatedObject::Simulate(int tps) {
    this->tps = tps;
    Vector3D position = {
        this->x,
        this->y,
        this->z
    };
    Vector3D velocity = {
        this->vx,
        this->vy,
        this->vz
    };
    Vector3D gravity_force = { 0.0f, -this->weight * GRAVITY, 0.0f };
    Vector3D ejection_force = { 0.0f, this->ejection_seat_velocity * this->weight, 0.0f };
    float deltaTime = 1.0f / (float)tps;
    this->ejection_seat_velocity -= 10.0f*deltaTime; // Décélération progressive de la poussée
    if (this->ejection_seat_velocity < 0.0f) {
        this->ejection_seat_velocity = 0.0f;
    }
    Vector3D total_force = gravity_force + ejection_force;
    Vector3D acceleration = total_force * (1.0f / this->weight);
    velocity = (velocity + (acceleration * deltaTime));
    position = position + velocity * deltaTime;
    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->x = position.x;
    this->y = position.y;
    this->z = position.z;
    if (this->y < this->mission->area->getY(this->x, this->z)) {
        this->alive = false;
    }
}
void EjectionSeatSimulatedObject::Render() {
    Vector3D position = { this->x, this->y, this->z };
    Vector3D orientation = { 0.0f, -1.5f, 0.0f };
    Renderer.drawModel(this->ejection_seat_obj, position, orientation);
    if (this->vy > 0.0f) {
        Renderer.drawModel(this->pilot_obj, position, orientation);
    }
}

void AIEjectedPilotSimulatedObject::Simulate(int tps) {
    this->tps = tps;
    float seconds = 1.0f / (float)tps;
    if (!this->airdens.isLoaded()) {
        TreEntry *table = AssetManager::getInstance().GetEntryByName("..\\..\\DATA\\AIRDENS.TBL");
        if (table != nullptr) {
            this->airdens.initFromRam(table->data, table->size);
        }
    }
    Vector3D velocity = {this->vx, this->vy, this->vz};
    float speed = velocity.Length();
    float resistance = 0.0f;
    if (speed > 0.0f) {
        float pressure = 0.5f * this->airdens.densityAt(this->y) * speed * speed;
        resistance = this->obj->drag_coefficient * pressure / this->obj->weight_in_kg / speed;
    }
    velocity.y -= GRAVITY * seconds;
    velocity = velocity * (1.0f / (1.0f + resistance * seconds));
    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->x += velocity.x * seconds;
    this->y += velocity.y * seconds;
    this->z += velocity.z * seconds;
    this->elapsed += seconds;
    float height = this->y - this->mission->area->getY(this->x, this->z);
    if (!this->released && this->released_obj != nullptr && this->elapsed >= this->obj->release_delay && height < this->obj->release_height) {
        this->released = true;
        this->obj = this->released_obj;
        printf("EJECTION: parachute ouvert a %.0f m du sol, %.0f m/s\n", height, speed);
    }
    if (height <= 0.0f) {
        this->alive = false;
        printf("EJECTION: pilote au sol\n");
    }
}

EjectedPilotSimulatedObject::EjectedPilotSimulatedObject() {
    AssetManager &Assets = AssetManager::getInstance();
    std::string path = "..\\..\\DATA\\OBJECTS\\CHUTE.IFF";
    TreEntry *smk = Assets.GetEntryByName(path.c_str());
    this->ejected_pilot_obj = new RSEntity();
    this->ejected_pilot_obj->InitFromRAM(smk->data, smk->size, "EJECSEAT.IFF");
    this->weight = 20.0f;
}

EjectedPilotSimulatedObject::~EjectedPilotSimulatedObject() {
    if (this->ejected_pilot_obj != nullptr) {
        delete this->ejected_pilot_obj;
        this->ejected_pilot_obj = nullptr;
    }
}

void EjectedPilotSimulatedObject::Simulate(int tps) {
    this->tps = tps;
    Vector3D position = {
        this->x,
        this->y,
        this->z
    };
    Vector3D velocity = {
        this->vx,
        this->vy,
        this->vz
    };
    Vector3D gravity_force = { 0.0f, -this->weight * GRAVITY*0.1f, 0.0f };
    
    float deltaTime = 1.0f / (float)tps;
    
    Vector3D total_force = gravity_force;
    Vector3D acceleration = total_force * (1.0f / this->weight);
    velocity = (velocity + (acceleration * deltaTime));
    position = position + velocity * deltaTime;
    this->vx = velocity.x;
    this->vy = velocity.y;
    this->vz = velocity.z;
    this->x = position.x;
    this->y = position.y;
    this->z = position.z;
    if (this->y < this->mission->area->getY(this->x, this->z)) {
        this->alive = false;
    }
}

void EjectedPilotSimulatedObject::Render() {
    Vector3D position = { this->x, this->y, this->z };
    Vector3D orientation = { 0.0f, -1.5f, 0.0f };
    Renderer.drawModel(this->ejected_pilot_obj, position, orientation);
}

void SCSimulatedObject::timeScaleChanged(float ratio) {
    this->vx *= ratio;
    this->vy *= ratio;
    this->vz *= ratio;
}

void GunSimulatedObject::timeScaleChanged(float ratio) {
    (void)ratio;
}

void EjectionSeatSimulatedObject::timeScaleChanged(float ratio) {
    (void)ratio;
}

void AIEjectedPilotSimulatedObject::timeScaleChanged(float ratio) {
    (void)ratio;
}

void EjectedPilotSimulatedObject::timeScaleChanged(float ratio) {
    (void)ratio;
}
