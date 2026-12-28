//
//  WOGVirtualCockpit.h
//  libRealSpace
//
//  Cockpit 3D de Wings of Glory : modèle REAL / OBJS et instruments dessinés dans leur image propre
//  (Instruments_DrawToImages_518E4), posés comme ceux de Pacific Strike (PSVirtualCockpit) d'après leur chunk 3SPC.
//
#pragma once
#include "../strike_commander/precomp.h"
#include "WOGCockpit.h"

class WOGVirtualCockpit : public SCVirtualCockpit {
public:
    explicit WOGVirtualCockpit(WOGCockpit *cockpit);
    ~WOGVirtualCockpit() override;

protected:
    WOGCockpit *wog_cockpit{ nullptr };
    std::unordered_map<WOGCockpitInstrument *, FrameBuffer *> instrument_framebuffers;
    bool traced{ false };
    bool comm_shown{ false };
    RSEntity *gun_model{ nullptr };
    bool gun_firing{ false };

    Vector3D modelOffset(const VirtualCockpitContext &ctx);
    void drawModel(const VirtualCockpitContext &ctx) override;
    void updateInstruments(const VirtualCockpitContext &ctx) override;
};
