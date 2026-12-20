#include "PSCameraDirector.h"
#include "PSCameras.h"
#include "../strike_commander/SCSequenceCamera.h"

void PSCameraDirector::init(RSWorld *world, SCMissionActors *player_entity) {
    this->world = world;
    this->player_entity = player_entity;
    for (size_t i = 0; i < world->cameras.size(); i++) {
        const RSCameraDef *def = &world->cameras[i];
        SCProceduralCamera *camera = this->createProceduralCamera(def);
        if (camera != nullptr) {
            this->procedural_cameras.push_back(camera);
        }
        if (def->typeCode == RSCAM_VICT && def->params.size() >= PSVictimCamera::PARAM_TOTAL) {
            this->victim_camera = new PSVictimCamera(def, this->strike_area);
            this->procedural_cameras.push_back(this->victim_camera);
        }
        if (def->typeCode == RSCAM_WEAP && def->params.size() >= SCWeaponCamera::PARAM_TOTAL) {
            this->weapon_camera = new PSWeaponCamera(def, this->strike_area);
            this->procedural_cameras.push_back(this->weapon_camera);
        }
    }
    for (size_t i = 0; i < world->cameraSequences.size(); i++) {
        this->procedural_cameras.push_back(new SCSequenceCamera(&world->cameraSequences[i]));
    }
    printf("CAMERA: Pacific Strike, %zu cameras, victime %s, arme %s\n", this->procedural_cameras.size(), this->victim_camera != nullptr ? "presente" : "absente", this->weapon_camera != nullptr ? "presente" : "absente");
}

SCProceduralCamera *PSCameraDirector::createProceduralCamera(const RSCameraDef *def) const {
    switch (def->typeCode) {
    case RSCAM_CHAS:
        return new PSPursuitCamera(def, this->strike_area);
    case RSCAM_ROTA:
        return new PSExternalCamera(def, this->strike_area);
    default:
        return SCCameraDirector::createProceduralCamera(def);
    }
}
