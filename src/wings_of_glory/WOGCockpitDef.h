//
//  WOGCockpitDef.h
//  libRealSpace
//
//  Fichier de cockpit de Wings of Glory (OBJECTS\<cockpit>.IFF, FORM CKPT), lu par Cockpit_Load_4EF9F d'EGLORY.EXE.
//  strike_commander_re/analysis/wings/WOG_COCKPIT.md.
//
#pragma once
#include "../strike_commander/precomp.h"

// Instruments du FORM INST (Cockpit_LoadInstruments_51A88).
enum WOGInstrumentType : uint8_t {
    WOG_INST_ALTI,
    WOG_INST_AIRS,
    WOG_INST_COMP,
    WOG_INST_TACH,
    WOG_INST_VASI,
    WOG_INST_FUEL,
    WOG_INST_BANK,
    WOG_INST_PROP
};

// Un instrument (Instrument_Load_544A0) : INFO, SHAP, XSHP (BALL pour BANK), 3SPC.
struct WOGCockpitInstrument {
    WOGInstrumentType type{ WOG_INST_ALTI };
    // INFO : rectangle sur l'écran 320 x 200, puis centre de l'aiguille
    int16_t left{ 0 };
    int16_t top{ 0 };
    int16_t right{ 0 };
    int16_t bottom{ 0 };
    int16_t center_x{ 0 };
    int16_t center_y{ 0 };
    RSImageSet SHAP;
    // XSHP : image posée sur l'aiguille ; BALL : la bille de BANK
    RSImageSet XSHP;
    bool has_overlay{ false };
    bool has_space{ false };
    int32_t space[5]{};
};

// Une vue du cockpit : enregistrement de 29 octets du chunk INFO (Cockpit_SetView_4E860).
struct WOGCockpitView {
    uint8_t key{ 0 };
    int16_t camera_angle{ 0 };
    int32_t camera_distance{ 0 };
    int16_t screen_center_x{ 0 };
    int16_t screen_center_y{ 0 };
    // angles de la tête en degrés, dans l'ordre du fichier
    int16_t head_angle[3]{};
    // position de l'œil, converties en mètres à la lecture (libRS.x = c0, libRS.y = c2, libRS.z = -c1)
    Vector3D eye = Vector3D(0.0f, 0.0f, 0.0f);
};

class WOGCockpitDef : public RSCockpit {
protected:
    void parseCKPT(uint8_t *data, size_t size) override;
    void parseWOGINFO(uint8_t *data, size_t size);
    void parseWOGARTP(uint8_t *data, size_t size);
    void parseLGNF(uint8_t *data, size_t size);
    void parseLDR1(uint8_t *data, size_t size);
    void parseLDR2(uint8_t *data, size_t size);
    void parseWOGINST(uint8_t *data, size_t size);
    void parseInstrument(WOGInstrumentType type, uint8_t *data, size_t size);
    void parseInstrumentINFO(WOGCockpitInstrument *instrument, uint8_t *data, size_t size);
    void parseInstrumentSHAP(WOGCockpitInstrument *instrument, uint8_t *data, size_t size);
    void parseInstrumentXSHP(WOGCockpitInstrument *instrument, uint8_t *data, size_t size);
    void parseInstrument3SPC(WOGCockpitInstrument *instrument, uint8_t *data, size_t size);
    void parseWOGFADE(uint8_t *data, size_t size);
    void parseWOGREAL(uint8_t *data, size_t size);
    void parseWOGREAL_OBJS(uint8_t *data, size_t size);
    void readImageSet(RSImageSet *set, const char *name, uint8_t *data, size_t size);
    void readRealInfo();

public:
    ~WOGCockpitDef();
    std::vector<WOGCockpitView> views;
    // ARTP : un jeu d'images par vue ; l'image n du jeu est GetShape(n + 1) (entrée 0 vide d'InitFromPakEntry)
    std::vector<RSImageSet *> view_images;
    RSImageSet LGNF;
    RSImageSet LDR1;
    RSImageSet LDR2;
    std::vector<WOGCockpitInstrument *> instruments;
    // REAL / INFO : position du modèle 3D par rapport à l'avion, en mètres (même conversion que l'œil)
    Vector3D model_offset = Vector3D(0.0f, 0.0f, 0.0f);
    std::string model_name;
    // FADE : rangé tel quel ; rôle non établi
    std::vector<uint8_t> fade_data;

    WOGCockpitInstrument *instrument(WOGInstrumentType type);
    RLEShape *viewImage(size_t view, size_t image);
};
