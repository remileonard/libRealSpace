//
//  WOGBrain.h
//  libRealSpace
//
//  IA de Wings of Glory (strike_commander_re/analysis/wings/WOG_IA.md, IMPL_WOG_IA.md).
//
#pragma once
#include "../strike_commander/SCAIBrain.h"

class WOGIntel;

// SCAIBrain avec l'altitude plancher d'INTEL.IFF et le masque de réaction d'EGLORY.EXE. Les vitesses (champ 31 de
// JDYN, vitesse de poursuite d'INTEL.IFF) sont rangées dans la structure JDYN de l'avion par WOGMission::applyIntel.
class WOGBrain : public SCAIBrain {
public:
    WOGBrain(SCMissionActors *owner);

protected:
    WOGIntel *intel();
    int skillClass();
    float floorAltitude() override;
    bool tooLow() override;
};
