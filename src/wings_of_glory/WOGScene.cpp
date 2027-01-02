//
//  WOGScene.cpp
//  libRealSpace

#include "WOGScene.h"

std::vector<SCZone *> *WOGScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    this->zone_action = onclick;
    std::vector<SCZone *> *zones = SCScene::init(gf, sc_opts, std::bind(&WOGScene::zoneClicked, this, std::placeholders::_1, std::placeholders::_2));
    for (auto zone : *zones) {
        SPRT *option = this->sceneOpts->foreground->sprites[zone->sprite->id];
        if (option->FLAG != 0) {
            zone->setEnable(false);
        }
        zone->sprite->full_frames = true;
        if (!option->full_sequence.empty()) {
            zone->sprite->frames = &option->full_sequence;
            zone->sprite->frameCounter = static_cast<uint8_t>(rand() % option->full_sequence.size());
            printf("WOG SCENE: sprite %d, animation de %zu images, depart a l'image %d\n", zone->sprite->id, option->full_sequence.size(), zone->sprite->frameCounter);
        }
    }
    for (auto layer : this->layers) {
        layer->img->removeFirstEmptyShape();
    }
    this->stopMusic();
    this->updateZones();
    return zones;
}

void WOGScene::updateZones(void) {
    for (auto zone : this->zones) {
        if (zone->sprite != nullptr && zone->sprite->requ != nullptr) {
            zone->active = testRequ(zone->sprite->requ);
        } else {
            zone->active = true;
        }
    }
}

void WOGScene::Render() {
    if (!this->zones_kept) {
        this->updateZones();
    }
    SCScene::Render();
}

// GameFlow::step (OPTHANDL.CPP) : la liste des personnages visibles n'est refaite qu'au chargement de l'écran.
void WOGScene::zoneClicked(std::vector<EFCT *> *script, uint8_t id) {
    this->zones_kept = true;
    printf("WOG SCENE: clic sur le sprite %d, ecran %d, personnages gardes\n", id, this->scene_id);
    this->zone_action(script, id);
}

std::vector<bool> WOGScene::zoneStates() {
    std::vector<bool> states;
    for (auto zone : this->zones) {
        states.push_back(zone->active);
    }
    return states;
}

void WOGScene::keepZones(const std::vector<bool> &states) {
    this->zones_kept = true;
    for (size_t i = 0; i < this->zones.size(); i++) {
        this->zones[i]->active = states[i];
    }
}

bool WOGScene::testRequ(std::vector<REQU *> *requ) {
    WOGState &state = WOGState::getInstance();
    bool result = true;
    bool orPassed = false;
    for (auto condition : *requ) {
        bool set = state.getVariable(condition->value) != 0;
        if (condition->op == 0) {
            if (set && !orPassed) {
                result = false;
            }
            orPassed = false;
        } else if (condition->op == 1) {
            if (!set && !orPassed) {
                result = false;
            }
            orPassed = false;
        } else if (condition->op == 2) {
            if (!set) {
                orPassed = true;
            }
        } else if (condition->op == 3) {
            if (set) {
                orPassed = true;
            }
        }
    }
    return result;
}
