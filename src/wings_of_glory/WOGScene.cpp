//
//  WOGScene.cpp
//  libRealSpace

#include "WOGScene.h"

std::vector<SCZone *> *WOGScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    std::vector<SCZone *> *zones = SCScene::init(gf, sc_opts, onclick);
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
    this->updateZones();
    SCScene::Render();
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
