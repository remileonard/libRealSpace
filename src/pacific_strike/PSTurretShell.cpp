#include "PSTurretShell.h"

void PSTurretShell::Simulate(int tps) {
    if (!this->alive) {
        return;
    }
    this->life -= 1.0f / (float)(std::max)(tps, 1);
    if (this->life > 0.0f) {
        GunSimulatedObject::Simulate(tps);
        return;
    }
    if (!this->bursts || this->obj->explos == nullptr) {
        this->alive = false;
        return;
    }
    Vector3D position(this->x, this->y, this->z);
    if (this->obj->explos->objct != nullptr) {
        this->mission->explosions.push_back(new SCExplosion(this->obj->explos->objct, position));
    }
    this->mission->playEffect(SoundEffectIds::GUN_HIT, position);
    this->blast();
}
