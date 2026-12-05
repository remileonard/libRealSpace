//
//  WOGProf.h
//  libRealSpace
//
//  Profil d'un pilote de Wings of Glory, INTEL\<nom>.IFF (strike_commander_re/analysis/wings/WOG_IA.md § 4).
//
#pragma once
#include "../strike_commander/precomp.h"

// RSProf avec le dixième octet d'ATRB (PilotProfile_ReadATRB_85814 d'EGLORY.EXE : chunk de 10 octets, octet 10 ≤ 3)
// et la classe d'habileté qui choisit la colonne des tables d'INTEL.IFF (WOGIntel).
class WOGProf : public RSProf {
public:
    // dixième octet d'ATRB ([ia+278]) : comparé à 3 par la fonction 39BB8 ; rôle non établi
    uint8_t atrb_extra{ 0 };

    // méthode 859C8 : FL ≤ 6 → 0, FL ≤ 12 → 1, au-delà → 2 ; FL après la remise à l'échelle par la difficulté
    int skillClass();
    // classe d'un profil quelconque : 0 s'il n'est pas de Wings of Glory
    static int skillClassOf(RSProf *profile);

protected:
    void parsePROF__AI_ATRB(uint8_t *data, size_t size) override;
};
