//
//  SCJetVirtualCockpit.cpp
//  libRealSpace
//
#include "precomp.h"

const JetCockpitLayout &SCJetVirtualCockpit::f16Layout() {
    static const JetCockpitLayout layout = {
        // hud
        {{5.8f, 2.0f, -1.22f}, {5.8f, 2.0f, 1.35f}, {6.0f, -0.8f, 1.35f}, {6.0f, -0.8f, -1.22f}},
        // mfd_right
        {{6.2f, -2.5f, -3.0f}, {6.2f, -2.5f, -1.15f}, {6.1f, -4.4f, -1.15f}, {6.1f, -4.4f, -3.0f}},
        // mfd_left
        {{6.2f, -2.5f, 1.15f}, {6.2f, -2.5f, 3.0f}, {6.1f, -4.4f, 3.0f}, {6.1f, -4.4f, 1.15f}},
        // raws
        {{6.2f, -1.38f, -2.10f}, {6.2f, -1.38f, -1.15f}, {6.1f, -2.45f, -1.15f}, {6.1f, -2.45f, -2.10f}},
        // alti
        {{6.1f, -3.15f, 0.020f}, {6.1f, -3.15f, 0.90f}, {5.7f, -3.92f, 0.90f}, {5.7f, -3.92f, 0.020f}},
        // speed
        {{6.1f, -3.15f, -0.90f}, {6.1f, -3.15f, -0.020f}, {5.7f, -3.92f, -0.020f}, {5.7f, -3.92f, -0.90f}},
        // comm
        {{6.1f, -0.95f, -1.90f}, {6.1f, -0.95f, 2.020f}, {6.1f, -1.10f, 2.020f}, {6.1f, -1.10f, -1.90f}},
        // mouse
        {{6.05f, -1.10f, -1.0f}, {6.05f, -1.10f, 1.0f}, {6.05f, -2.10f, 1.0f}, {6.05f, -2.10f, -1.0f}},
        // mfd_center: none in the F-16 cockpit
        {},
        // master_warning
        {{6.21f, -0.993f, -2.156f}, {6.21f, -0.993f, -1.300f}, {6.21f, -1.391f, -1.300f}, {6.21f, -1.391f, -2.156f}},
    };
    return layout;
}

const JetCockpitLayout &SCJetVirtualCockpit::f22Layout() {
    static const JetCockpitLayout layout = {
        // hud
        {{6.75f, 2.0f, -1.22f}, {6.75f, 2.0f, 1.35f}, {6.95f, -0.8f, 1.35f}, {6.95f, -0.8f, -1.22f}},
        // mfd_right
        {{7.135f, -2.593f, 1.307f}, {7.120f, -2.603f, 2.978f}, {7.149f, -4.261f, 3.028f}, {7.123f, -4.257f, 1.314f}},
        // mfd_left
        {{7.095f, -2.588f, -2.840f}, {7.135f, -2.593f, -1.198f}, {7.123f, -4.256f, -1.198f}, {7.110f, -4.256f, -2.845f}},
        // raws
        {{7.144f, -1.173f, -0.658f}, {7.144f, -1.173f, 0.818f}, {7.136f, -2.324f, 0.818f}, {7.136f, -2.317f, -0.658f}},
        // alti, speed: no analog gauges in the F-22 cockpit
        {},
        {},
        // comm
        {{6.1f, -0.95f, -1.90f}, {6.1f, -0.95f, 2.020f}, {6.1f, -1.10f, 2.020f}, {6.1f, -1.10f, -1.90f}},
        // mouse
        {{6.05f, -1.10f, -1.0f}, {6.05f, -1.10f, 1.0f}, {6.05f, -2.10f, 1.0f}, {6.05f, -2.10f, -1.0f}},
        // mfd_center
        {{7.135f, -2.490f, -1.094f}, {7.135f, -2.505f, 1.221f}, {7.122f, -4.395f, 1.221f}, {7.123f, -4.361f, -1.094f}},
        // master_warning
        {{7.15f, -1.086f, -2.223f}, {7.15f, -1.086f, -1.389f}, {7.15f, -1.471f, -1.389f}, {7.15f, -1.471f, -2.223f}},
    };
    return layout;
}

SCJetVirtualCockpit::SCJetVirtualCockpit(SCCockpit *cockpit, const JetCockpitLayout &layout)
    : SCVirtualCockpit(cockpit), layout(layout) {}

SCJetVirtualCockpit::~SCJetVirtualCockpit() {
    delete this->mfd_center_framebuffer;
    this->mfd_center_framebuffer = nullptr;
}

void SCJetVirtualCockpit::renderMFDCenter() {
    if (this->mfd_center_framebuffer == nullptr) {
        this->mfd_center_framebuffer = new FrameBuffer(this->cockpit->mfd_right_framebuffer->width, this->cockpit->mfd_right_framebuffer->height);
        printf("VCOCKPIT: MFD central %dx%d (armes), MFD gauche radar ou communications, MFD droit camera ou degats\n", this->mfd_center_framebuffer->width, this->mfd_center_framebuffer->height);
    }
    this->cockpit->RenderMFDSWeapon({0, 0}, this->mfd_center_framebuffer);
}

void SCJetVirtualCockpit::renderMFDCameraOrDamage() {
    if (this->cockpit->show_cam) {
        this->cockpit->RenderMFDSCamera({0, 0}, this->cockpit->mfd_right_framebuffer);
    } else {
        this->cockpit->RenderMFDSDamage({0, 0}, this->cockpit->mfd_right_framebuffer);
    }
}

void SCJetVirtualCockpit::addGauge(const VirtualCockpitContext &ctx, FrameBuffer *fb, const std::vector<Vector3D> &quad) {
    Vector3D ajustement = {0.0f, -(float)ctx.eye_y, 0.0f};
    std::vector<Vector3D> model_quad;
    for (const Vector3D &corner : quad) {
        model_quad.push_back(corner - ajustement);
    }
    this->addLitPanel(fb, model_quad, ajustement);
}

void SCJetVirtualCockpit::updateInstruments(const VirtualCockpitContext &ctx) {
    this->cockpit->updateRadarMode();
    this->renderHUD(ctx);
    if (this->cockpit->hud != nullptr) {
        this->addPanel(this->cockpit->hud_framebuffer, this->layout.hud);
    }
    if (this->cockpit->cockpit->MONI.SHAP.data != nullptr && this->cockpit->mfd_right_framebuffer != nullptr &&
        this->cockpit->mfd_left_framebuffer != nullptr) {
        if (this->layout.mfd_center.empty()) {
            this->renderMFDRight();
        } else {
            this->renderMFDCameraOrDamage();
            this->renderMFDCenter();
            this->addGauge(ctx, this->mfd_center_framebuffer, this->layout.mfd_center);
        }
        this->addGauge(ctx, this->cockpit->mfd_right_framebuffer, this->layout.mfd_right);
        this->renderMFDLeft();
        this->addGauge(ctx, this->cockpit->mfd_left_framebuffer, this->layout.mfd_left);
    }
    if (this->cockpit->cockpit->MONI.INST.RAWS.NORM.data != nullptr && this->cockpit->raws_framebuffer != nullptr) {
        this->renderRAWS();
        this->addGauge(ctx, this->cockpit->raws_framebuffer, this->layout.raws);
    }
    this->addTargetCamera(ctx);
    if (!this->layout.alti.empty() && this->cockpit->alti_framebuffer != nullptr) {
        this->renderAlti();
        this->addGauge(ctx, this->cockpit->alti_framebuffer, this->layout.alti);
    }
    if (!this->layout.speed.empty() && this->cockpit->speed_framebuffer != nullptr) {
        this->renderSpeed();
        this->addGauge(ctx, this->cockpit->speed_framebuffer, this->layout.speed);
    }
    if (this->cockpit->comm_framebuffer != nullptr && this->renderComm()) {
        this->addPanel(this->cockpit->comm_framebuffer, this->layout.comm);
    }
    this->addMasterWarning(ctx);
    if (ctx.mouse_control) {
        this->renderMouse();
        this->addPanel(this->mouse_framebuffer, this->layout.mouse);
    }
}

// Voyant d'alerte (MWRN) : images de la vue agrandie (plaque 0, alerte IR 1, radar 2), comme le RAWS du cockpit virtuel.
void SCJetVirtualCockpit::addMasterWarning(const VirtualCockpitContext &ctx) {
    Moni &moni = this->cockpit->cockpit->MONI;
    const std::vector<Vector3D> &quad = this->layout.master_warning;
    if (quad.size() != 4 || moni.INST.MWRN.ARTS.GetNumImages() < 3) {
        return;
    }
    RLEShape *plate = moni.INST.MWRN.ARTS.GetShape(0);
    int width = plate->GetWidth();
    int height = plate->GetHeight();
    if (width <= 0 || height <= 0) {
        return;
    }
    if (this->mwrn_framebuffer == nullptr) {
        this->mwrn_framebuffer = new FrameBuffer(width, height);
    }
    this->mwrn_framebuffer->fillWithColor(0);
    this->cockpit->RenderMasterWarningShapes({0, 0}, this->mwrn_framebuffer, plate, 1, 2);
    if (!this->mwrn_traced) {
        this->mwrn_traced = true;
        printf("VCOCKPIT: voyant d'alerte %dx%d de (%.3f, %.3f, %.3f) a (%.3f, %.3f, %.3f)\n", width, height, quad[0].x, quad[0].y, quad[0].z, quad[2].x, quad[2].y, quad[2].z);
    }
    this->addGauge(ctx, this->mwrn_framebuffer, quad);
}
