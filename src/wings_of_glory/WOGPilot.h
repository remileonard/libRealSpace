//
//  WOGPilot.h
//  libRealSpace
//
//  Pilote de l'IA de Wings of Glory (strike_commander_re/analysis/wings/WOG_IA.md § 3, IMPL_WOG_IA.md).
//
#pragma once
#include "../strike_commander/precomp.h"

// SCPilot avec l'inclinaison visée bornée par la classe d'habileté (INTEL.IFF, octets 40 à 42).
class WOGPilot : public SCPilot {
public:
    bool CmdRollTo(float bank_deg, float deadzone_deg) override;
};
