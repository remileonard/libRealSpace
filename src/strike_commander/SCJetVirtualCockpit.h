//
//  SCJetVirtualCockpit.h
//  libRealSpace
//
//  Virtual cockpit of the Strike Commander jets (F-16, F-22): same instruments,
//  only their position in the cockpit changes.
//
#pragma once
#ifndef __libRealSpace__SCJetVirtualCockpit__
#define __libRealSpace__SCJetVirtualCockpit__

#include "precomp.h"

/**
 * @brief Instrument quads in the cockpit frame. An empty quad means the
 *        instrument is not displayed in this cockpit.
 */
struct JetCockpitLayout {
    std::vector<Vector3D> hud;
    std::vector<Vector3D> mfd_right;
    std::vector<Vector3D> mfd_left;
    std::vector<Vector3D> raws;
    std::vector<Vector3D> alti;
    std::vector<Vector3D> speed;
    std::vector<Vector3D> comm;
    std::vector<Vector3D> mouse;
    std::vector<Vector3D> mfd_center;
    std::vector<Vector3D> master_warning;
};

class SCJetVirtualCockpit : public SCVirtualCockpit {
public:
    static const JetCockpitLayout &f16Layout();
    static const JetCockpitLayout &f22Layout();

    SCJetVirtualCockpit(SCCockpit *cockpit, const JetCockpitLayout &layout);
    ~SCJetVirtualCockpit() override;

protected:
    const JetCockpitLayout &layout;
    void updateInstruments(const VirtualCockpitContext &ctx) override;
    void addMasterWarning(const VirtualCockpitContext &ctx);
    void addGauge(const VirtualCockpitContext &ctx, FrameBuffer *fb, const std::vector<Vector3D> &quad);
    void renderMFDCenter();
    void renderMFDCameraOrDamage();
    bool mwrn_traced{false};
    FrameBuffer *mfd_center_framebuffer{nullptr};
};

#endif
