//
//  WOGVirtualCockpit.cpp
//  libRealSpace
//
#include "WOGVirtualCockpit.h"

WOGVirtualCockpit::WOGVirtualCockpit(WOGCockpit *cockpit) : SCVirtualCockpit(cockpit) {
    this->wog_cockpit = cockpit;
}

WOGVirtualCockpit::~WOGVirtualCockpit() {
    for (auto &entry : this->instrument_framebuffers) {
        delete entry.second;
    }
    this->instrument_framebuffers.clear();
    Renderer.setModelAnimated(this->gun_model, true);
}

// Cockpit_Update_50728 : modèle à la position de l'avion + REAL / INFO, caméra à la position de l'avion + œil de la vue ;
// décalage du modèle par rapport à l'œil, dans le repère du modèle (x = nez, y = haut, z = envergure)
Vector3D WOGVirtualCockpit::modelOffset(const VirtualCockpitContext &ctx) {
    WOGCockpitDef *def = this->wog_cockpit->definition();
    if (def == nullptr || def->views.empty()) {
        return Vector3D(0.0f, 0.0f, 0.0f);
    }
    Vector3D eye = def->views[0].eye;
    float nose = -(def->model_offset.z - eye.z);
    float up = def->model_offset.y - eye.y;
    float span = def->model_offset.x - eye.x;
    return Vector3D(nose, up, span);
}

void WOGVirtualCockpit::drawModel(const VirtualCockpitContext &ctx) {
    WOGCockpitDef *def = this->wog_cockpit->definition();
    if (def == nullptr || def->REAL.OBJS == nullptr) {
        return;
    }
    bool firing = this->wog_cockpit->is_shooting && ctx.plane->object->alive;
    if (firing != this->gun_firing) {
        printf("WOGVirtualCockpit: animation des mitrailleuses %s\n", firing ? "en marche" : "arretee");
        this->gun_firing = firing;
    }
    this->gun_model = def->REAL.OBJS;
    Renderer.setModelAnimated(this->gun_model, firing);
    Renderer.drawModel(def->REAL.OBJS, Renderer.lodLevel, this->cockpit_pos, this->cockpit_rot, this->modelOffset(ctx));
}

// comme PSVirtualCockpit::updateInstruments : 3SPC = envergure, nez, haut, largeur, hauteur (÷ 256), dans le repère du
// modèle (x = nez, y = haut, z = envergure)
void WOGVirtualCockpit::updateInstruments(const VirtualCockpitContext &ctx) {
    WOGCockpitDef *def = this->wog_cockpit->definition();
    if (def == nullptr) {
        return;
    }
    Vector3D offset = this->modelOffset(ctx);
    for (auto instrument : def->instruments) {
        if (!instrument->has_space || instrument->SHAP.GetNumImages() == 0) {
            continue;
        }
        FrameBuffer *fb = nullptr;
        auto found = this->instrument_framebuffers.find(instrument);
        if (found == this->instrument_framebuffers.end()) {
            int width = instrument->right - instrument->left + 1;
            int height = instrument->bottom - instrument->top + 1;
            fb = new FrameBuffer(width, height);
            this->instrument_framebuffers[instrument] = fb;
        } else {
            fb = found->second;
        }
        this->wog_cockpit->RenderInstrument3D(instrument, fb);
        float span = (float)instrument->space[0] / 256.0f;
        float nose = (float)instrument->space[1] / 256.0f;
        float up = (float)instrument->space[2] / 256.0f;
        float width = (float)instrument->space[3] / 256.0f;
        float height = (float)instrument->space[4] / 256.0f;
        std::vector<Vector3D> quad;
        quad.push_back(Vector3D(offset.x + nose, offset.y + up, offset.z + span));
        quad.push_back(Vector3D(offset.x + nose, offset.y + up, offset.z + span + width));
        quad.push_back(Vector3D(offset.x + nose, offset.y + up - height, offset.z + span + width));
        quad.push_back(Vector3D(offset.x + nose, offset.y + up - height, offset.z + span));
        if (!this->traced) {
            printf("WOGVirtualCockpit: instrument %d, texture %d x %d, coin (nez %.3f, haut %.3f, envergure %.3f), %.3f x %.3f\n", (int)instrument->type, fb->width, fb->height, quad[0].x, quad[0].y, quad[0].z, width, height);
        }
        this->addPanel(fb, quad);
    }
    bool has_comm = this->cockpit->comm_framebuffer != nullptr && this->renderComm();
    if (has_comm) {
        std::vector<Vector3D> comm;
        comm.push_back(Vector3D(3.0f, -0.467f, -0.964f));
        comm.push_back(Vector3D(3.0f, -0.467f, 0.964f));
        comm.push_back(Vector3D(3.0f, -0.545f, 0.964f));
        comm.push_back(Vector3D(3.0f, -0.545f, -0.964f));
        this->addPanel(this->cockpit->comm_framebuffer, comm);
    }
    if (has_comm != this->comm_shown) {
        printf("WOGVirtualCockpit: message radio %s\n", has_comm ? "affiche" : "retire");
        this->comm_shown = has_comm;
    }
    if (!this->traced) {
        printf("WOGVirtualCockpit: decalage du modele par rapport a l'oeil (nez %.3f, haut %.3f, envergure %.3f) m\n", offset.x, offset.y, offset.z);
        printf("WOGVirtualCockpit: modele REAL a (%.3f, %.3f, %.3f) m de l'avion, oeil de la vue 0 a (%.3f, %.3f, %.3f) m\n", def->model_offset.x, def->model_offset.y, def->model_offset.z, def->views.empty() ? 0.0f : def->views[0].eye.x, def->views.empty() ? 0.0f : def->views[0].eye.y, def->views.empty() ? 0.0f : def->views[0].eye.z);
    }
    this->traced = true;
}
