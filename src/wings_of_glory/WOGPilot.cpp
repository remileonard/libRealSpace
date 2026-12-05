//
//  WOGPilot.cpp
//  libRealSpace
//
//  Pilote de l'IA de Wings of Glory (strike_commander_re/analysis/wings/WOG_IA.md § 3, IMPL_WOG_IA.md).
//
#include "WOGPilot.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGProf.h"
#include <algorithm>

// commandes de l'IA (7D888 d'EGLORY.EXE) : inclinaison visée de 45, 60 ou 80° selon la classe
bool WOGPilot::CmdRollTo(float bank_deg, float deadzone_deg) {
    if (this->actor != nullptr) {
        WOGIntel *intel = WOGMission::intelOf(this->actor->mission);
        if (intel != nullptr) {
            float limit = (float)intel->bank_deg[WOGProf::skillClassOf(this->actor->profile)];
            bank_deg = (std::clamp)(bank_deg, -limit, limit);
        }
    }
    return SCPilot::CmdRollTo(bank_deg, deadzone_deg);
}
