#include "PSTorpedo.h"
#include "PSEntity.h"
#include "PSArea.h"

bool PSTorpedo::overWater() {
    return this->mission->area->vertexTypeAt(this->x, this->z) <= 0;
}

void PSTorpedo::startRun() {
    PSEntity *entity = static_cast<PSEntity *>(this->obj);
    float horizontal = sqrtf(this->vx * this->vx + this->vz * this->vz);
    if (horizontal <= 0.0f) {
        horizontal = 1.0f;
    }
    this->vx = this->vx / horizontal * entity->torpedo_speed_ms;
    this->vz = this->vz / horizontal * entity->torpedo_speed_ms;
    this->vy = 0.0f;
    this->run_left = entity->torpedo_run_seconds;
    this->running = true;
    Vector3D position(this->x, this->y, this->z);
    this->mission->playEffect(SoundEffectIds::WATER_SPLASH, position);
    printf("TORPILLE: a l'eau en (%.0f, %.0f), course de %.0f s a %.0f m/s\n", this->x, this->z, this->run_left, entity->torpedo_speed_ms);
}

void PSTorpedo::run(int tps) {
    const float running_height = 1.0f;
    float seconds = 1.0f / (float)(std::max)(tps, 1);
    this->tps = tps;
    this->run_left -= seconds;
    this->last_px = this->x;
    this->last_py = running_height;
    this->last_pz = this->z;
    this->x += this->vx * seconds;
    this->y = running_height;
    this->z += this->vz * seconds;
    this->elevationf = 0.0f;
    if (this->run_left <= 0.0f || !this->overWater()) {
        this->alive = false;
        printf("TORPILLE: fin de course, %s\n", this->run_left <= 0.0f ? "temps ecoule" : "terre");
        return;
    }
    for (auto actor : this->mission->actors) {
        if (this->CheckCollision(actor)) {
            this->blast(actor);
            return;
        }
    }
}

void PSTorpedo::Simulate(int tps) {
    if (!this->alive) {
        return;
    }
    if (this->running) {
        this->run(tps);
        return;
    }
    float seconds = 1.0f / (float)(std::max)(tps, 1);
    float surface = this->mission->area->RSArea::getY(this->x, this->z);
    if (this->y + this->vy * seconds <= surface + 1.0f && this->overWater()) {
        this->startRun();
        return;
    }
    GunSimulatedObject::Simulate(tps);
}
