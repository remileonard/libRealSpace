//
//  SCVirtualCockpit.cpp
//  libRealSpace
//
#include "precomp.h"

SCVirtualCockpit::SCVirtualCockpit(SCCockpit *cockpit) : cockpit(cockpit) {
    this->mouse_framebuffer = new FrameBuffer(320, 200);
}

SCVirtualCockpit::~SCVirtualCockpit() {
    this->releaseTextures();
    if (this->lit_model != nullptr) {
        Renderer.setCockpitModel(this->lit_model, false);
    }
    delete this->mouse_framebuffer;
    this->mouse_framebuffer = nullptr;
    delete this->mwrn_framebuffer;
    this->mwrn_framebuffer = nullptr;
}

void SCVirtualCockpit::beginFrame() {
    this->instruments_dirty = true;
}

void SCVirtualCockpit::releaseTextures() {
    this->panels.clear();
    for (auto &entry : this->textures) {
        delete entry.second;
    }
    this->textures.clear();
    this->outside_messages = nullptr;
    this->instruments_dirty = true;
}

bool SCVirtualCockpit::prepareOutsideMessages() {
    this->outside_messages = nullptr;
    if (this->cockpit->comm_framebuffer != nullptr && this->renderComm()) {
        this->outside_messages = this->uploadFramebuffer(this->cockpit->comm_framebuffer);
    }
    bool shown = this->outside_messages != nullptr;
    if (shown != this->outside_messages_shown) {
        printf("VR: message %s en vue exterieure\n", shown ? "affiche" : "retire");
        this->outside_messages_shown = shown;
    }
    return shown;
}

void SCVirtualCockpit::renderOutsideMessages(Camera *camera) {
    if (this->outside_messages == nullptr) {
        return;
    }
    const float distance = 4.0f;
    const float drop = 1.05f;
    const float half_width = 1.28f;
    const float half_height = half_width * (float)this->cockpit->comm_framebuffer->height / (float)this->cockpit->comm_framebuffer->width;
    Vector3D right = camera->getRight();
    Vector3D up = camera->getUp();
    Vector3D center = camera->getForward() * distance - up * drop;
    std::vector<Vector3D> quad;
    quad.push_back(center - right * half_width + up * half_height);
    quad.push_back(center + right * half_width + up * half_height);
    quad.push_back(center + right * half_width - up * half_height);
    quad.push_back(center - right * half_width - up * half_height);
    Vector3D position = {
        camera->getPosition().x,
        camera->getPosition().y,
        camera->getPosition().z
    };
    Renderer.clearDepth();
    Renderer.drawTexturedQuad(position, {0.0f, 0.0f, 0.0f}, quad, this->outside_messages);
}

void SCVirtualCockpit::render(const VirtualCockpitContext &ctx) {
    if (this->cockpit == nullptr || this->cockpit->cockpit == nullptr || ctx.camera == nullptr || ctx.plane == nullptr) {
        return;
    }
    const Vector3D camPos = {
        ctx.camera->getPosition().x,
        ctx.camera->getPosition().y,
        ctx.camera->getPosition().z
    };
    Renderer.pushMatrix();
    Renderer.translateMatrix(camPos.x, camPos.y, camPos.z);

    this->cockpit_pos = {0.0f, 0.0f, 0.0f};
    this->cockpit_rot = {(ctx.plane->azimuthf + 900) / 10.0f,
                         ctx.plane->elevationf / 10.0f,
                         -ctx.plane->twist / 10.0f};

    this->drawModel(ctx);
    if (this->instruments_dirty) {
        this->panels.clear();
        this->updateInstruments(ctx);
        this->instruments_dirty = false;
    }
    for (const Panel &panel : this->panels) {
        this->drawPanel(panel, ctx);
    }

    Renderer.popMatrix();
}

void SCVirtualCockpit::lightCockpitModel(RSEntity *model) {
    if (this->lit_model != nullptr && this->lit_model != model) {
        Renderer.setCockpitModel(this->lit_model, false);
    }
    this->lit_model = model;
    Renderer.setCockpitModel(model, true);
}

void SCVirtualCockpit::drawModel(const VirtualCockpitContext &ctx) {
    Vector3D ajustement = {0.0f, -(float)ctx.eye_y, 0.0f};
    this->panel_shift = {0.0f, 0.0f, 0.0f};
    this->lightCockpitModel(this->cockpit->cockpit->REAL.OBJS);
    if (ctx.camera->isUsingCustomMatrices()) {
        const float cockpitScale = 1.0f; // ajuste: 0.7 .. 0.95
        ajustement = {-0.55f, -(float)ctx.eye_y, 0.0f};
        this->panel_shift = {-0.55f, 0.0f, 0.0f};
        Renderer.drawModel(this->cockpit->cockpit->REAL.OBJS, Renderer.lodLevel, this->cockpit_pos, this->cockpit_rot, ajustement, cockpitScale);
    } else {
        Renderer.drawModel(this->cockpit->cockpit->REAL.OBJS, Renderer.lodLevel, this->cockpit_pos, this->cockpit_rot, ajustement);
    }
}

void SCVirtualCockpit::renderHUD(const VirtualCockpitContext &ctx) {
    this->cockpit->cannonAngularOffset = ctx.gunsight_hud_offset;
    CockpitFace prev_face = this->cockpit->face;
    this->cockpit->face = CockpitFace::CP_BIG;
    this->cockpit->RenderHUD();
    this->cockpit->face = prev_face;
}

void SCVirtualCockpit::renderMFDRight() {
    if (this->cockpit->show_cam) {
        this->cockpit->RenderMFDSCamera({0, 0}, this->cockpit->mfd_right_framebuffer);
    } else if (this->cockpit->show_damage) {
        this->cockpit->RenderMFDSDamage({0, 0}, this->cockpit->mfd_right_framebuffer);
    } else {
        this->cockpit->RenderMFDSWeapon({0, 0}, this->cockpit->mfd_right_framebuffer);
    }
}

void SCVirtualCockpit::renderMFDLeft() {
    if (this->cockpit->show_comm) {
        this->cockpit->mfd_left_framebuffer->fillWithColor(0);
        this->cockpit->RenderMFDSComm({0, 0}, this->cockpit->comm_target, this->cockpit->mfd_left_framebuffer);
    } else {
        this->cockpit->RenderMFDSRadar({0, 0}, this->cockpit->radar_zoom * 20000.0f, this->cockpit->radar_mode, this->cockpit->mfd_left_framebuffer);
    }
}

void SCVirtualCockpit::renderRAWS() {
    this->cockpit->raws_framebuffer->fillWithColor(0);
    this->cockpit->RenderRAWSBig({0, 0}, this->cockpit->raws_framebuffer);
}

void SCVirtualCockpit::renderAlti() {
    this->cockpit->alti_framebuffer->fillWithColor(0);
    this->cockpit->RenderAlti({0, 0}, this->cockpit->alti_framebuffer);
}

void SCVirtualCockpit::renderSpeed() {
    this->cockpit->speed_framebuffer->fillWithColor(0);
    this->cockpit->RenderSpeedOmetter({0, 0}, this->cockpit->speed_framebuffer);
}

bool SCVirtualCockpit::renderComm() {
    this->cockpit->comm_framebuffer->fillWithColor(0);
    return this->cockpit->RenderCommMessages({0, (int)this->cockpit->comm_framebuffer->height}, this->cockpit->comm_framebuffer);
}

void SCVirtualCockpit::renderMouse() {
    this->mouse_framebuffer->fillWithColor(0);
    this->mouse_framebuffer->line(160, 0, 160, 200, 223);
    this->mouse_framebuffer->line(0, 100, 320, 100, 223);
    this->mouse_framebuffer->rect_slow(1, 1, 319, 199, 223);
    Point2D cursorPos = Mouse.position;
    cursorPos.x -= 4;
    cursorPos.y -= 4;
    Mouse.appearances[SCMouse::CURSOR]->SetPosition(&cursorPos);
    this->mouse_framebuffer->drawShape(Mouse.appearances[SCMouse::CURSOR]);
}

Texture *SCVirtualCockpit::uploadFramebuffer(FrameBuffer *fb) {
    RSImage image;
    image.name[0] = '\0';
    image.flags = 0;
    image.palette = &this->cockpit->palette;
    image.data = fb->framebuffer;
    image.width = fb->width;
    image.height = fb->height;

    Texture *&texture = this->textures[fb];
    if (texture != nullptr && (texture->width != (size_t)fb->width || texture->height != (size_t)fb->height)) {
        delete texture;
        texture = nullptr;
    }
    if (texture == nullptr) {
        texture = new Texture();
        texture->animated = true;
        texture->set(&image);
    }
    texture->updateContent(&image);
    // A new texture is sent to the GPU by its first drawTexturedQuad.
    if (texture->initialized) {
        Renderer.uploadTextureContentToGPU(texture);
    }
    // The pixels belong to the framebuffer, not to the image.
    image.data = nullptr;
    return texture;
}

void SCVirtualCockpit::addPanel(FrameBuffer *fb, const std::vector<Vector3D> &quad) {
    if (fb == nullptr || quad.size() != 4) {
        return;
    }
    this->panels.push_back({this->uploadFramebuffer(fb), PanelSpace::COCKPIT, quad});
}

void SCVirtualCockpit::addLitPanel(FrameBuffer *fb, const std::vector<Vector3D> &quad, Vector3D ajustement) {
    if (fb == nullptr || quad.size() != 4) {
        return;
    }
    this->panels.push_back({this->uploadFramebuffer(fb), PanelSpace::COCKPIT_LIT, quad, ajustement});
}

void SCVirtualCockpit::addTargetCamera(const VirtualCockpitContext &ctx) {
    FrameBuffer *fb = this->cockpit->target_framebuffer;
    if (fb == nullptr || ctx.camera->isUsingCustomMatrices()) {
        return;
    }
    fb->fillWithColor(255);
    this->cockpit->RenderTargetWithCam({0, 0}, fb);
    this->panels.push_back({this->uploadFramebuffer(fb), PanelSpace::CAMERA_BILLBOARD, {}});
}

void SCVirtualCockpit::drawPanel(const Panel &panel, const VirtualCockpitContext &ctx) {
    if (panel.space == PanelSpace::COCKPIT) {
        // The panels stay on the instrument panel of the model when the model is shifted.
        std::vector<Vector3D> quad = panel.quad;
        for (Vector3D &corner : quad) {
            corner = corner + this->panel_shift;
        }
        Renderer.drawTexturedQuad(this->cockpit_pos, this->cockpit_rot, quad, panel.texture);
        return;
    }
    if (panel.space == PanelSpace::COCKPIT_LIT) {
        Renderer.drawLitTexturedQuad(this->cockpit_pos, this->cockpit_rot, panel.ajustement + this->panel_shift, panel.quad, panel.texture);
        return;
    }
    // Billboard in front of the camera of the current view.
    Vector3D right = ctx.camera->getRight();
    Vector3D up = ctx.camera->getUp();
    Vector3D quadPos = ctx.camera->getPosition() + ctx.camera->getForward() * 8.0f;

    const float width = 4.92f;
    const float height = 3.22f;
    // Compensates the vertical projection offset of the view.
    const float projectionYOffset = -1.5f;
    Vector3D center = quadPos + up * projectionYOffset;

    Renderer.drawTexturedQuad({0, 0, 0}, {0, 0, 0}, {
        center + (up * height) - (right * width),
        center + (up * height) + (right * width),
        center - (up * height) + (right * width),
        center - (up * height) - (right * width)
    }, panel.texture);
}
