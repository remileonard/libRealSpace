//
//  WOGCockpit.h
//  libRealSpace
//
//  Cockpit 2D de Wings of Glory : image ARTP de la vue, instruments du FORM INST, flammes des mitrailleuses (GUNF).
//  Cockpit_Render_503D4, Cockpit_DrawPanel_50034 et les méthodes des instruments d'EGLORY.EXE (WOG_COCKPIT.md).
//
#pragma once
#include "../strike_commander/precomp.h"
#include "WOGCockpitDef.h"
#include "WOGCockpitSides.h"

class WOGCockpit : public SCCockpit {
protected:
    WOGCockpitDef *wog_cockpit{ nullptr };
    // facteurs posés en C91Ch à C94Ah : mètres vers pieds, m/s vers nœuds
    float feet_per_meter{ 3.277f };
    float knots_per_ms{ 1.941f };
    // couleur de l'aiguille (méthode 16 des instruments : 10)
    static const uint8_t NEEDLE_COLOR = 10;
    // compte-tours (fonction 789ECh) : valeur de départ 65, cible = cran x 15 + 50, 40 unités par seconde
    float tach_value{ 65.0f };
    uint32_t tach_ticks{ 0 };
    // état de la flamme GUNF (octet 632) : 2 au tir, puis 1, 3, 0
    uint8_t gun_flame_state{ 0 };

    std::map<size_t, WOGCockpitSides> view_sides;

    size_t viewIndex(CockpitFace face);
    std::vector<RLEShape *> viewShapes(size_t view);
    void buildViewSides(const std::string &name, CockpitFace face);
    void updateTachometer();
    bool needleAngle(WOGCockpitInstrument *instrument, float &angle);
    float heading();
    float bankAngle();
    void drawImage(FrameBuffer *fb, RLEShape *shape, int x, int y);
    void drawNeedle(FrameBuffer *fb, int center_x, int center_y, int length_x, int length_y, float angle_deg);
    void drawInstrument(WOGCockpitInstrument *instrument, FrameBuffer *fb);
    void drawGunFlame(FrameBuffer *fb);
    // hauteur du fond des messages (images SHAP de PLAQUES.IFF) et place du texte dedans
    static constexpr int MESSAGE_BAR_HEIGHT = 18;
    static constexpr int MESSAGE_TEXT_TOP = 4;
    static constexpr int MESSAGE_LINE_HEIGHT = 10;
    static constexpr int MESSAGE_MAX_LINES = 2;
    RSFont *plaqueFont();
    std::vector<std::string> messageLines(FrameBuffer *fb, RSFont *font, std::string text, int width);
    void drawMessageBar(FrameBuffer *fb, int x, int y, int width, int extra_height);
    static constexpr int ORDER_MENU_X = 85;
    static constexpr int ORDER_MENU_Y = 40;

public:
    static constexpr int ORDER_MENU_WIDTH = 150;
    static constexpr int ORDER_MENU_HEIGHT = MESSAGE_BAR_HEIGHT + MESSAGE_LINE_HEIGHT;
    WOGCockpit() = default;
    void RenderOrderMenu(FrameBuffer *fb, int x, int y);
    void SetCommActorTarget(int target) override;
    void init() override;
    void Render(CockpitFace face) override;
    WOGCockpitDef *definition();
    // dessin de l'instrument dans son image propre (méthode 24, cockpit 3D) ; fb a la taille du rectangle INFO
    void RenderInstrument3D(WOGCockpitInstrument *instrument, FrameBuffer *fb);
    // comme SCCockpit::RenderCommMessages, avec la police large de PLAQUES.IFF : Wings of Glory n'en a qu'une (WIDE)
    bool RenderCommMessages(Point2D pmfd_text, FrameBuffer *fb) override;
};
