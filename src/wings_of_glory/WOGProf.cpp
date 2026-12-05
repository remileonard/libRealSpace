//
//  WOGProf.cpp
//  libRealSpace
//
//  Profil d'un pilote de Wings of Glory (strike_commander_re/analysis/wings/WOG_IA.md § 4).
//
#include "WOGProf.h"

namespace {
// méthode 859C8 : cmp al, 0Ch / cmp al, 6
const uint8_t SKILL_CLASS_1_ABOVE = 6;
const uint8_t SKILL_CLASS_2_ABOVE = 12;
// taille du chunk ATRB de Wings of Glory (cmp [esi+7Ch], 0Ah)
const size_t WOG_ATRB_SIZE = 10;
} // namespace

// copie de RSProf::parsePROF__AI_ATRB (privée dans RSProf), plus le dixième octet
void WOGProf::parsePROF__AI_ATRB(uint8_t *data, size_t size) {
    if (data == nullptr) {
        return;
    }
    if (size == 1) {
        this->ai.atrb.TH = 8;
        this->ai.atrb.CN = 8;
        this->ai.atrb.VB = 8;
        this->ai.atrb.LY = 8;
        this->ai.atrb.FL = 10;
        this->ai.atrb.AG = 10;
        this->ai.atrb.AA = 10;
        this->ai.atrb.SM = 8;
        this->ai.atrb.AR = 8;
        this->ai.atrb_file = this->ai.atrb;
        return;
    }
    ByteStream stream;
    stream.Set(data, size);
    this->ai.atrb.TH = stream.ReadByte();
    this->ai.atrb.CN = stream.ReadByte();
    this->ai.atrb.VB = stream.ReadByte();
    this->ai.atrb.LY = stream.ReadByte();
    this->ai.atrb.FL = stream.ReadByte();
    this->ai.atrb.AG = stream.ReadByte();
    this->ai.atrb.AA = stream.ReadByte();
    this->ai.atrb.SM = stream.ReadByte();
    this->ai.atrb.AR = stream.ReadByte();
    this->ai.atrb_file = this->ai.atrb;
    if (size >= WOG_ATRB_SIZE) {
        this->atrb_extra = stream.ReadByte();
    }
}

int WOGProf::skillClass() {
    uint8_t flying = this->ai.atrb.FL;
    if (flying > SKILL_CLASS_2_ABOVE) {
        return 2;
    }
    if (flying > SKILL_CLASS_1_ABOVE) {
        return 1;
    }
    return 0;
}

int WOGProf::skillClassOf(RSProf *profile) {
    WOGProf *wogProfile = dynamic_cast<WOGProf *>(profile);
    if (wogProfile == nullptr) {
        return 0;
    }
    return wogProfile->skillClass();
}
