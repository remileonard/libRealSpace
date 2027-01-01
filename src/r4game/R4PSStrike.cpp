//
//  R4PSStrike.cpp
//  libRealSpace
//
#include "R4PSStrike.h"
#include "R4Renderer.h"

#include "pacific_strike/PSCockpitDef.h"
#include "pacific_strike/PSEntity.h"

#include <cstdio>
#include <functional>

// SCMission(): PSMission loads the mission, then R4Mission makes its graph
R4PSMission::R4PSMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache) : SCMission(), PSMission(missionName, objCache), R4Mission(missionName, objCache) {
    this->placeTurrets();
}

void R4PSMission::placeTurrets() {
    const float turret_distance = 10000.0f;
    const r4::Vec3 nose(1.0f, 0.0f, 0.0f);
    const r4::Vec3 up(0.0f, 1.0f, 0.0f);
    const r4::Vec3 right(0.0f, 0.0f, 1.0f);
    R4Renderer *renderer = R4Renderer::current();
    if (renderer == nullptr || !renderer->active()) {
        return;
    }
    turret_layer_ = r4::scene::make<r4::scene::Group>();
    turret_layer_->setName("turrets");
    this->world()->addChild(turret_layer_);
    for (SCMissionActors *carrier : this->actors) {
        PSEntity *entity = dynamic_cast<PSEntity *>(carrier->object->entity);
        if (entity == nullptr) {
            continue;
        }
        for (const RSEntity::CHLD *mount : entity->turret_mounts) {
            if (mount->objct->vertices.empty()) {
                continue;
            }
            const r4::scene::NodePtr model = renderer->modelOf(mount->objct);
            if (!model) {
                continue;
            }
            auto place = std::make_unique<TurretPlace>();
            place->carrier = carrier;
            place->entity = entity;
            place->rest = r4::translate({mount->z, mount->y, mount->x}) * r4::rotate(r4::radians(mount->pitch), right) * r4::rotate(r4::radians(mount->roll), nose) * r4::rotate(r4::radians(mount->yaw), up);
            for (PSMissionActorsTurret *turret : this->turrets) {
                if (turret->parent == carrier && turret->mount == mount) {
                    place->turret = turret;
                }
            }
            auto range = r4::scene::make<r4::scene::LOD>();
            range->setRanges({0, turret_distance});
            range->addChild(model);
            place->node = r4::scene::make<r4::scene::Group>();
            place->node->setName("turret of " + carrier->actor_name);
            place->node->addChild(range);
            place->node->setAppCallbacks(std::bind(&R4PSMission::updateTurret, this, place.get(), std::placeholders::_1));
            turret_layer_->addChild(place->node);
            turret_places_.push_back(std::move(place));
        }
    }
    std::printf("[R4PSMission] %zu turrets shown on their carriers\n", turret_places_.size());
}

r4::Mat4 R4PSMission::carrierMatrix(const SCMissionActors *carrier) {
    const r4::Vec3 nose(1.0f, 0.0f, 0.0f);
    const r4::Vec3 up(0.0f, 1.0f, 0.0f);
    const r4::Vec3 right(0.0f, 0.0f, 1.0f);
    r4::Vec3 position(carrier->object->position.x, carrier->object->position.y, carrier->object->position.z);
    float heading = r4::radians(360.0f - (float)carrier->object->azymuth + 90.0f);
    float pitch = r4::radians((float)carrier->object->pitch);
    float roll = r4::radians(-(float)carrier->object->roll);
    if (carrier->plane != nullptr) {
        position = r4::Vec3(carrier->plane->x, carrier->plane->y, carrier->plane->z);
        heading = tenthOfDegreeToRad(carrier->plane->yaw + 900);
        pitch = tenthOfDegreeToRad(carrier->plane->pitch);
        roll = -tenthOfDegreeToRad(carrier->plane->roll);
    }
    return r4::translate(position) * r4::rotate(heading, up) * r4::rotate(pitch, right) * r4::rotate(roll, nose);
}

void R4PSMission::updateTurret(TurretPlace *place, r4::scene::Node &node) {
    const r4::Vec3 up(0.0f, 1.0f, 0.0f);
    const r4::Vec3 right(0.0f, 0.0f, 1.0f);
    const SCMissionActors *carrier = place->carrier;
    const bool is_player = carrier == this->player;
    if ((carrier->is_hidden && !is_player) || carrier->object->entity != place->entity) {
        node.setMask(0);
        return;
    }
    node.setMask(is_player ? (uint32_t)LAYER_PLAYER : (uint32_t)LAYER_ACTORS);
    r4::Mat4 aim(1.0f);
    if (place->turret != nullptr) {
        aim = r4::rotate(r4::radians(place->turret->azimuth), up) * r4::rotate(r4::radians(place->turret->elevation), right);
    }
    place->node->setMatrix(carrierMatrix(carrier) * place->rest * aim);
}

// the height of the game: its origin on the ground (getY, which gives the ground of R4nkine); the hulls of the ships and the
// foundations of the buildings of Pacific Strike go under their origin
void R4PSMission::placeOnGround(MISN_PART *part) {
}

SCMission *R4PSStrike::createMission(char const *missionName) {
    R4Renderer *r = R4Renderer::current();
    if (r != nullptr && r->active()) {
        r->useArea(nullptr);
        printf("R4PSStrike: carte du renderer remise a zero avant %s\n", missionName);
    }
    return new R4PSMission(missionName, &object_cache);
}

// the model of the 3D cockpit of Pacific Strike, about the eye: no shadow
void R4PSStrike::runFrame() {
    R4Renderer *r = R4Renderer::current();
    PSCockpit *cockpit = dynamic_cast<PSCockpit *>(this->cockpit);
    if (r && r->active() && cockpit && cockpit->definition()) {
        r->noShadows(cockpit->definition()->REAL.OBJS);
    }
    R4Strike::runFrame();
}

void R4PSStrike::afterCameraPlaced() {
    PSStrike::afterCameraPlaced();
    R4Strike::afterCameraPlaced();
}

void R4PSStrike::renderWorld() {
    R4Strike::renderWorld();
    this->renderLandingOfficers();
}
