//
//  WOGVirtualCockpit.h
//  libRealSpace
//
//  Cockpit 3D de Wings of Glory : modèle REAL / OBJS et instruments dessinés dans leur image propre
//  (Instruments_DrawToImages_518E4), posés sur les cadrans peints du modèle.
//
#pragma once
#include "../strike_commander/precomp.h"
#include "WOGCockpit.h"

struct WOGInstrumentPlace {
    const char *model;
    WOGInstrumentType type;
    float nose_top;
    float nose_bottom;
    float up_top;
    float up_bottom;
    float span_left;
    float span_right;
};

class WOGVirtualCockpit : public SCVirtualCockpit {
public:
    explicit WOGVirtualCockpit(WOGCockpit *cockpit);
    ~WOGVirtualCockpit() override;

protected:
    WOGCockpit *wog_cockpit{ nullptr };
    std::unordered_map<WOGCockpitInstrument *, FrameBuffer *> instrument_framebuffers;
    // fenêtre des ordres aux ailiers
    FrameBuffer *order_framebuffer{ nullptr };
    bool traced{ false };
    bool comm_shown{ false };
    RSEntity *gun_model{ nullptr };
    bool gun_firing{ false };

    Vector3D modelOffset(const VirtualCockpitContext &ctx);
    const WOGInstrumentPlace *instrumentPlace(WOGInstrumentType type);
    void drawModel(const VirtualCockpitContext &ctx) override;
    void updateInstruments(const VirtualCockpitContext &ctx) override;
};
