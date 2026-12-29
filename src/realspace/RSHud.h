#pragma once

#include "precomp.h"


struct CHUD_SHAPE {
    RSImageSet *SHAPSET;
    RLEShape *SHAP;
    RLEShape *SHP2;
    std::vector<uint8_t> INFO;
    int16_t x{0};
    int16_t y{0};
    int16_t width{0};
    int16_t height{0};
    int16_t step{0};
};
struct SHINF {
    int16_t color{0};
    int16_t center_x{0};
    int16_t center_y{0};
    int16_t left{0};
    int16_t top{0};
    int16_t right{0};
    int16_t bottom{0};
    std::string font;
};
struct SLADD {
    std::vector<uint8_t> INFO;
    CHUD_SHAPE *VECT;
    int16_t ladd_height{0};
    int16_t ladd_text_spacer{0};
    int16_t ladd_half_width{0};
    int16_t ladd_tick_height{0};
    int16_t ladd_space_in_line{0};
};
struct HUD_POS {
    int16_t z;
    int16_t x;
    int16_t y;
};
struct STTAG {
    HUD_POS CLSR;
    HUD_POS TARG;
    HUD_POS NUMW;
    HUD_POS HUDM;
    HUD_POS IRNG;
    HUD_POS GFRC;
    HUD_POS MAXG;
    HUD_POS MACH;
    HUD_POS WAYP;
    HUD_POS RALT;
    HUD_POS LNDG;
    HUD_POS FLAP;
    HUD_POS SPDB;
    HUD_POS THRO;
    HUD_POS CALA;
};
struct MISD_CIRC {
    int16_t x;
    int16_t y;
    int16_t radius;
};
struct CHUD {
    uint8_t type;
    SHINF *HINF;
    CHUD_SHAPE *ASPD;
    CHUD_SHAPE *ALTI;
    SLADD *LADD;
    CHUD_SHAPE *HEAD;
    CHUD_SHAPE *COLL;
    CHUD_SHAPE *STAL;
    CHUD_SHAPE *FUEL;
    CHUD_SHAPE *LCOS;
    CHUD_SHAPE *TARG;
    CHUD_SHAPE *MISD;
    MISD_CIRC *CIRC;
    CHUD_SHAPE *CROS;
    CHUD_SHAPE *CCIP;
    CHUD_SHAPE *CCRP;
    CHUD_SHAPE *STRF;
    STTAG *TTAG;
};


class RSHud {
    void parseREAL(uint8_t* data, size_t size);
    void parseREAL_CHUD(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG(uint8_t* data, size_t size);
    void parseREAL_CHUD_SMAL(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_HINF(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_HINF_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_ASPD(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_ASPD_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_ASPD_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_ALTI(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_ALTI_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_ALTI_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_ALTI_SHP2(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LADD(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LADD_VECT(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LADD_VECT_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LADD_VECT_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LADD_LADD(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LADD_LADD_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_HEAD(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_HEAD_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_HEAD_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_HEAD_SHP2(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_COLL(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_COLL_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_COLL_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_STAL(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_STAL_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_STAL_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_FUEL(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_FUEL_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_FUEL_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LCOS(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LCOS_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_LCOS_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TARG(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TARG_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TARG_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_MISD(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_MISD_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_MISD_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CIRC(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CIRC_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CROS(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CROS_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CROS_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CCIP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CCIP_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CCIP_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CCRP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CCRP_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_CCRP_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_STRF(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_STRF_INFO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_STRF_SHAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_CLSR(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_TARG(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_NUMW(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_HUDM(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_IRNG(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_GFRC(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_MAXG(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_MACH(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_WAYP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_RALT(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_LNDG(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_FLAP(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_SPDB(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_THRO(uint8_t* data, size_t size);
    void parseREAL_CHUD_LARG_TTAG_CALA(uint8_t* data, size_t size);

    CHUD *tmp_hud{nullptr};
    std::vector<uint8_t *> buffers;
    std::vector<PakArchive *> archives;
    uint8_t *newBuffer(size_t size);
    PakArchive *newArchive();
    std::vector<RLEShape *> shapes;
    std::vector<RSImageSet *> image_sets;
    RLEShape *newShape();
    RSImageSet *newImageSet();
    void releaseHud(CHUD *hud);
public:
    CHUD *small_hud{nullptr};
    CHUD *large_hud{nullptr};
    RSHud();
    ~RSHud();
    void InitFromRam(uint8_t* data, size_t size);
};