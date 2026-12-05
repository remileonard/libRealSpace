//
//  WOGBrain.cpp
//  libRealSpace
//
//  IA de Wings of Glory (strike_commander_re/analysis/wings/WOG_IA.md, IMPL_WOG_IA.md).
//
#include "../strike_commander/precomp.h"
#include "WOGBrain.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGProf.h"

namespace {
// AI_LoadIntelTables_7CC68 : [ia+144h] = 7 si FL < 6, sinon 3 ; masque testé contre un compteur par le code de décision
// (7B854), comme retarget.mask de SCAIBrain (Strike Commander : 15, 7 ou 3)
const uint8_t MASK_FLYING_LIMIT = 6;
const uint8_t MASK_LOW_SKILL = 7;
const uint8_t MASK_HIGH_SKILL = 3;
} // namespace

WOGBrain::WOGBrain(SCMissionActors *owner)
    : SCAIBrain(owner) {
    if (owner->profile == nullptr) {
        return;
    }
    if (owner->profile->ai.atrb.FL < MASK_FLYING_LIMIT) {
        this->retarget.mask = MASK_LOW_SKILL;
    } else {
        this->retarget.mask = MASK_HIGH_SKILL;
    }
}

WOGIntel *WOGBrain::intel() {
    return WOGMission::intelOf(this->owner->mission);
}

int WOGBrain::skillClass() {
    return WOGProf::skillClassOf(this->owner->profile);
}

// altitude plancher de la classe (INTEL.IFF, octets 28 à 33) au-dessus du sol
float WOGBrain::floorAltitude() {
    WOGIntel *wogIntel = this->intel();
    if (wogIntel == nullptr) {
        return SCAIBrain::floorAltitude();
    }
    return this->owner->plane->groundlevel + (float)wogIntel->floor_altitude[this->skillClass()];
}

// manœuvre PullUp d'EGLORY.EXE (8471C) : l'avion est trop bas sous l'altitude plancher
bool WOGBrain::tooLow() {
    WOGIntel *wogIntel = this->intel();
    if (wogIntel == nullptr) {
        return SCAIBrain::tooLow();
    }
    return this->owner->plane->y < this->floorAltitude();
}
