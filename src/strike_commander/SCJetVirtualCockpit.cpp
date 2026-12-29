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

// Voyant d'alerte (MWRN) : images de la vue agrandie (plaque 0, alerte IR 1, radar 2), comme le RAWS du cockpit virtuel. Sa place
// est celle qu'il a dans la vue agrandie du cockpit 2D par rapport au RAWS, reportée sur le panneau du RAWS.
void SCJetVirtualCockpit::addMasterWarning(const VirtualCockpitContext &ctx) {
    Moni &moni = this->cockpit->cockpit->MONI;
    RAWSShape &raws = moni.INST.RAWS;
    if (this->layout.raws.size() != 4 || moni.INST.MWRN.ARTS.GetNumImages() < 3 || raws.ZOOM.data == nullptr) {
        return;
    }
    RLEShape *plate = moni.INST.MWRN.ARTS.GetShape(0);
    int width = plate->GetWidth();
    int height = plate->GetHeight();
    int raws_width = raws.ZOOM.GetWidth();
    int raws_height = raws.ZOOM.GetHeight();
    if (width <= 0 || height <= 0 || raws_width <= 0 || raws_height <= 0) {
        return;
    }
    if (this->mwrn_framebuffer == nullptr) {
        this->mwrn_framebuffer = new FrameBuffer(width, height);
    }
    this->mwrn_framebuffer->fillWithColor(0);
    this->cockpit->RenderMasterWarningShapes({0, 0}, this->mwrn_framebuffer, plate, 1, 2);
    // coin haut gauche de la plaque dans la vue agrandie (ancre en bas à droite, comme RenderMasterWarning) ; RAWS en (84, 112)
    // sans position propre, comme RenderRAWSBig
    int raws_x = raws.zoom_x != 0 && raws.zoom_y != 0 ? raws.zoom_x : 84;
    int raws_y = raws.zoom_x != 0 && raws.zoom_y != 0 ? raws.zoom_y : 112;
    float left = (float)(moni.INST.MWRN.zoom_x - width + 1 - raws_x) / (float)raws_width;
    float top = (float)(moni.INST.MWRN.zoom_y - height + 1 - raws_y) / (float)raws_height;
    if (!this->mwrn_traced) {
        this->mwrn_traced = true;
        printf("VCOCKPIT: voyant d'alerte %dx%d en (%d, %d), RAWS %dx%d en (%d, %d) : panneau (%.2f, %.2f) a (%.2f, %.2f) du RAWS\n", width, height, moni.INST.MWRN.zoom_x - width + 1, moni.INST.MWRN.zoom_y - height + 1, raws_width, raws_height, raws_x, raws_y, left, top, left + (float)width / (float)raws_width, top + (float)height / (float)raws_height);
    }
    float right = left + (float)width / (float)raws_width;
    float bottom = top + (float)height / (float)raws_height;
    const std::vector<Vector3D> &q = this->layout.raws;
    Vector3D across = q[1] - q[0];
    Vector3D down = q[3] - q[0];
    std::vector<Vector3D> quad;
    quad.push_back(q[0] + across * left + down * top);
    quad.push_back(q[0] + across * right + down * top);
    quad.push_back(q[0] + across * right + down * bottom);
    quad.push_back(q[0] + across * left + down * bottom);
    this->addGauge(ctx, this->mwrn_framebuffer, quad);
}
