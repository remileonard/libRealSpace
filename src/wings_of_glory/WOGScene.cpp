//
//  WOGScene.cpp
//  libRealSpace
//
//  Écran du déroulement de Wings of Glory (IMPL_WOG_DEROULEMENT.md).
//
#include "WOGScene.h"

std::vector<SCZone *> *WOGScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    std::vector<SCZone *> *zones = SCScene::init(gf, sc_opts, onclick);
    // Fonds de WWISHPS.PAK : une image seule dans l'entrée, pas un PAK d'images comme dans OPTSHPS.PAK de Strike
    // Commander. RSImageSet::InitFromPakEntry met alors une image vide en tête et la séquence désigne cette image
    // vide ; SCScene l'enlève pour les figures (removeFirstEmptyShape), pas pour le fond.
    for (auto layer : this->layers) {
        layer->img->removeFirstEmptyShape();
    }
    // SCScene::Render joue le TUNE de la scène dans la banque 1 de RSMixer (GAMEFLOW.ADL de Strike Commander, absent de
    // Wings of Glory) ; ici la musique vient de SET_MUSIC, et le rôle du TUNE des scènes de WWIOPTS.IFF n'est pas établi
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

// Gameflow_TestRequ_A911 : résultat 1 au départ, indicateur « ou » à 0. OR_NOT_SET (2) et OR_SET (3) posent
// l'indicateur si leur condition est vraie ; REQUIRE_NOT_SET (0) et REQUIRE_SET (1) mettent le résultat à 0 si leur
// condition est fausse et que l'indicateur n'est pas posé, puis remettent l'indicateur à 0. Autre valeur : rien.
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
