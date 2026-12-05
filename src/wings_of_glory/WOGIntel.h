//
//  WOGIntel.h
//  libRealSpace
//
//  INTEL\INTEL.IFF de Wings of Glory (strike_commander_re/analysis/wings/WOG_IA.md § 3, IMPL_WOG_IA.md).
//
#pragma once
#include "../strike_commander/precomp.h"

// FORM INTL : VERS (6) puis NUMS de 50 octets, lus par AI_LoadIntelTables_7CC68 d'EGLORY.EXE. Les 7 premiers entiers
// sont le bloc de distances de NUMS de Strike Commander (mêmes champs que RSIntel, en mètres entiers) ; suivent 5
// tables à une colonne par classe d'habileté (WOGProf::skillClass).
class WOGIntel {
public:
    static const int SKILL_CLASSES = 3;
    // valeur attendue du chunk VERS ; sinon le fichier est ignoré et les valeurs par défaut restent
    static const uint8_t VERSION = 6;
    // taille du chunk NUMS
    static const size_t NUMS_SIZE = 50;

    // octets 0 à 27 : distances (m), dans l'ordre des champs de RSIntel
    int32_t range_gun{ 150 };
    int32_t range_medium{ 50 };
    int32_t range_far{ 100 };
    int32_t range_close{ 10 };
    int32_t range_long{ 20 };
    int32_t range_ground{ 1500 };
    int32_t unknown_range{ 3100 };
    // octets 28 à 33 : altitude plancher (m) ; PullUp sous cette altitude
    uint16_t floor_altitude[SKILL_CLASSES];
    // octets 34 à 36 : débattement du manche en profondeur (sur 16)
    uint8_t pitch_stick[SKILL_CLASSES];
    // octets 37 à 39 : débattement du manche latéral (sur 16)
    uint8_t roll_stick[SKILL_CLASSES];
    // octets 40 à 42 : inclinaison visée en virage (°)
    uint8_t bank_deg[SKILL_CLASSES];
    // octets 43 à 48 : vitesse visée en poursuite (m/s)
    uint16_t pursuit_speed[SKILL_CLASSES];
    // octet 49 : rangé dans l'objet IA ([ia+632]) ; même place que status_flag dans le NUMS de Strike Commander
    uint8_t last_byte{ 1 };
    bool loaded{ false };

    WOGIntel();
    void InitFromRAM(uint8_t *data, size_t size);
    // remplit le RSIntel lu par SCAIBrain : distances de ce fichier ; en-tête (formation…) de Strike Commander
    void fillStrikeIntel(RSIntel &intel);

private:
    uint8_t version{ 0 };
    void parseINTL(uint8_t *data, size_t size);
    void parseINTL_VERS(uint8_t *data, size_t size);
    void parseINTL_NUMS(uint8_t *data, size_t size);
};
