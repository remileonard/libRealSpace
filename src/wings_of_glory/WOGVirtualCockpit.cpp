//
//  WOGVirtualCockpit.cpp
//  libRealSpace
//
#include "WOGVirtualCockpit.h"

static const WOGInstrumentPlace INSTRUMENT_PLACES[] = {
    {
        "PUPPIT",
        WOG_INST_ALTI,
        0.326f,
        0.326f,
        -0.724f,
        -1.248f,
        0.293f,
        0.799f
    },
    {
        "PUPPIT",
        WOG_INST_AIRS,
        0.326f,
        0.326f,
        -0.910f,
        -1.460f,
        -1.201f,
        -0.605f
    },
    {
        "PUPPIT",
        WOG_INST_COMP,
        0.326f,
        0.326f,
        -0.986f,
        -1.340f,
        -0.309f,
        0.047f
    },
    {
        "PUPPIT",
        WOG_INST_TACH,
        0.321f,
        0.312f,
        -1.042f,
        -1.462f,
        0.923f,
        1.421f
    },
    {
        "PUPPIT",
        WOG_INST_BANK,
        0.324f,
        0.313f,
        -1.356f,
        -1.460f,
        0.272f,
        0.797f
    },
    {
        "CAMLPITG",
        WOG_INST_ALTI,
        1.328f,
        1.282f,
        -2.399f,
        -2.908f,
        -0.768f,
        -0.188f
    },
    {
        "CAMLPITG",
        WOG_INST_AIRS,
        1.326f,
        1.277f,
        -2.433f,
        -2.952f,
        0.631f,
        1.236f
    },
    {
        "CAMLPITG",
        WOG_INST_COMP,
        1.338f,
        1.314f,
        -2.287f,
        -2.551f,
        0.109f,
        0.404f
    },
    {
        "CAMLPITG",
        WOG_INST_TACH,
        1.320f,
        1.283f,
        -2.488f,
        -2.902f,
        -1.442f,
        -0.932f
    },
    {
        "CAMLPITG",
        WOG_INST_BANK,
        1.290f,
        1.281f,
        -2.811f,
        -2.918f,
        0.008f,
        0.511f
    },
    {
        "SE5APIT",
        WOG_INST_ALTI,
        1.641f,
        1.643f,
        -2.251f,
        -2.860f,
        -1.117f,
        -0.525f
    },
    {
        "SE5APIT",
        WOG_INST_AIRS,
        1.635f,
        1.623f,
        -2.603f,
        -3.270f,
        0.934f,
        1.620f
    },
    {
        "SE5APIT",
        WOG_INST_COMP,
        1.644f,
        1.640f,
        -3.069f,
        -3.244f,
        1.696f,
        2.057f
    },
    {
        "SE5APIT",
        WOG_INST_TACH,
        1.654f,
        1.643f,
        -2.563f,
        -3.090f,
        -0.215f,
        0.365f
    },
    {
        "SE5APIT",
        WOG_INST_BANK,
        1.646f,
        1.647f,
        -3.013f,
        -3.127f,
        -0.946f,
        -0.370f
    },
    {
        "SPADPIT",
        WOG_INST_ALTI,
        1.645f,
        1.607f,
        -2.184f,
        -2.765f,
        -0.308f,
        0.319f
    },
    {
        "SPADPIT",
        WOG_INST_AIRS,
        1.606f,
        1.545f,
        -2.568f,
        -3.165f,
        0.916f,
        1.572f
    },
    {
        "SPADPIT",
        WOG_INST_COMP,
        1.651f,
        1.620f,
        -2.220f,
        -2.638f,
        -1.146f,
        -0.681f
    },
    {
        "SPADPIT",
        WOG_INST_TACH,
        1.602f,
        1.543f,
        -2.695f,
        -3.202f,
        -1.976f,
        -1.409f
    },
    {
        "SPADPIT",
        WOG_INST_BANK,
        1.588f,
        1.577f,
        -2.964f,
        -3.127f,
        -0.465f,
        0.476f
    },
    {
        "DR1CP18G",
        WOG_INST_ALTI,
        1.619f,
        1.619f,
        -2.495f,
        -3.109f,
        -0.231f,
        0.361f
    },
    {
        "DR1CP18G",
        WOG_INST_AIRS,
        1.619f,
        1.619f,
        -2.505f,
        -3.129f,
        0.841f,
        1.494f
    },
    {
        "DR1CP18G",
        WOG_INST_COMP,
        1.619f,
        1.619f,
        -3.018f,
        -3.190f,
        -1.818f,
        -1.380f
    },
    {
        "DR1CP18G",
        WOG_INST_TACH,
        1.619f,
        1.619f,
        -2.517f,
        -3.046f,
        -1.315f,
        -0.776f
    },
    {
        "DR1CP18G",
        WOG_INST_BANK,
        1.619f,
        1.619f,
        -2.141f,
        -2.254f,
        -0.242f,
        0.334f
    }
};

WOGVirtualCockpit::WOGVirtualCockpit(WOGCockpit *cockpit) : SCVirtualCockpit(cockpit) {
    this->wog_cockpit = cockpit;
}

WOGVirtualCockpit::~WOGVirtualCockpit() {
    for (auto &entry : this->instrument_framebuffers) {
        delete entry.second;
    }
    this->instrument_framebuffers.clear();
    delete this->order_framebuffer;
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
    this->lightCockpitModel(def->REAL.OBJS);
    Renderer.drawModel(def->REAL.OBJS, Renderer.lodLevel, this->cockpit_pos, this->cockpit_rot, this->modelOffset(ctx));
}

const WOGInstrumentPlace *WOGVirtualCockpit::instrumentPlace(WOGInstrumentType type) {
    WOGCockpitDef *def = this->wog_cockpit->definition();
    for (const WOGInstrumentPlace &place : INSTRUMENT_PLACES) {
        if (place.type == type && def->model_name == place.model) {
            return &place;
        }
    }
    return nullptr;
}

void WOGVirtualCockpit::updateInstruments(const VirtualCockpitContext &ctx) {
    WOGCockpitDef *def = this->wog_cockpit->definition();
    if (def == nullptr) {
        return;
    }
    Vector3D offset = this->modelOffset(ctx);
    for (auto instrument : def->instruments) {
        if (instrument->SHAP.GetNumImages() == 0) {
            continue;
        }
        const WOGInstrumentPlace *place = this->instrumentPlace(instrument->type);
        if (place == nullptr) {
            if (!this->traced) {
                printf("WOGVirtualCockpit: instrument %d sans place sur le modele %s\n", (int)instrument->type, def->model_name.c_str());
            }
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
        std::vector<Vector3D> quad;
        quad.push_back(Vector3D(place->nose_top, place->up_top, place->span_left));
        quad.push_back(Vector3D(place->nose_top, place->up_top, place->span_right));
        quad.push_back(Vector3D(place->nose_bottom, place->up_bottom, place->span_right));
        quad.push_back(Vector3D(place->nose_bottom, place->up_bottom, place->span_left));
        if (!this->traced) {
            printf("WOGVirtualCockpit: instrument %d sur %s, texture %d x %d, haut gauche (nez %.3f, haut %.3f, envergure %.3f), bas droite (nez %.3f, haut %.3f, envergure %.3f)\n", (int)instrument->type, place->model, fb->width, fb->height, quad[0].x, quad[0].y, quad[0].z, quad[2].x, quad[2].y, quad[2].z);
        }
        this->addLitPanel(fb, quad, offset);
    }
    bool has_comm = this->cockpit->comm_framebuffer != nullptr && this->renderComm();
    if (has_comm) {
        std::vector<Vector3D> comm;
        comm.push_back(Vector3D(3.0f, -0.376f, -0.964f));
        comm.push_back(Vector3D(3.0f, -0.376f, 0.964f));
        comm.push_back(Vector3D(3.0f, -0.545f, 0.964f));
        comm.push_back(Vector3D(3.0f, -0.545f, -0.964f));
        this->addPanel(this->cockpit->comm_framebuffer, comm);
    }
    if (this->cockpit->show_comm) {
        if (this->order_framebuffer == nullptr) {
            this->order_framebuffer = new FrameBuffer(WOGCockpit::ORDER_MENU_WIDTH, WOGCockpit::ORDER_MENU_HEIGHT);
        }
        this->wog_cockpit->RenderOrderMenu(this->order_framebuffer, 0, 0);
        std::vector<Vector3D> orders;
        orders.push_back(Vector3D(3.0f, 0.449f, -0.452f));
        orders.push_back(Vector3D(3.0f, 0.449f, 0.452f));
        orders.push_back(Vector3D(3.0f, 0.280f, 0.452f));
        orders.push_back(Vector3D(3.0f, 0.280f, -0.452f));
        this->addPanel(this->order_framebuffer, orders);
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
