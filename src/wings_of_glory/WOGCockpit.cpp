//
//  WOGCockpit.cpp
//  libRealSpace
//
#include "WOGCockpit.h"
#include "WOGBrain.h"
#include "WOGMission.h"
#include "WOGPlane.h"
#include "../engine/gametimer.h"

void WOGCockpit::init() {
    RSPalette palette;
    TreEntry *entries = (TreEntry *)Assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (entries != nullptr) {
        palette.initFromFileRam(entries->data, entries->size);
    }
    this->palette = *palette.GetColorPalette();
    this->cockpit = nullptr;
    this->wog_cockpit = nullptr;
    this->view_sides.clear();
    if (this->player_plane == nullptr || this->player_plane->object->entity == nullptr) {
        return;
    }
    std::string name = this->player_plane->object->entity->cockpit_name;
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    TreEntry *cockpit_def = Assets.GetEntryByName("..\\..\\DATA\\OBJECTS\\" + name + ".IFF");
    if (cockpit_def == nullptr) {
        printf("WOGCockpit: fichier de cockpit %s introuvable\n", name.c_str());
        return;
    }
    this->wog_cockpit = new WOGCockpitDef();
    this->wog_cockpit->InitFromRam(cockpit_def->data, cockpit_def->size);
    this->cockpit = this->wog_cockpit;
    this->buildViewSides(name, CockpitFace::CP_FRONT);
    this->buildViewSides(name, CockpitFace::CP_REAR);
    this->buildViewSides(name, CockpitFace::CP_LEFT);
    this->buildViewSides(name, CockpitFace::CP_RIGHT);
    this->debug_framebuffer = new FrameBuffer(320, 200);
    this->comm_framebuffer = new FrameBuffer(320, MESSAGE_BAR_HEIGHT + (MESSAGE_MAX_LINES - 1) * MESSAGE_LINE_HEIGHT);
    printf("WOGCockpit: %s charge, %zu vues, %zu instruments\n", name.c_str(), this->wog_cockpit->views.size(), this->wog_cockpit->instruments.size());
}

WOGCockpitDef *WOGCockpit::definition() {
    return this->wog_cockpit;
}

// vues du chunk INFO : 0 devant, 1 arrière (180), 2 à droite, 3 à gauche
size_t WOGCockpit::viewIndex(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_REAR:
        return 1;
    case CockpitFace::CP_RIGHT:
        return 2;
    case CockpitFace::CP_LEFT:
        return 3;
    default:
        return 0;
    }
}

// images de la vue, tête droite : vue 1, images 0, 1 et 8 ; vues 2 et 3, images 0 et 1 (tranches d'angle de Cockpit_DrawPanel_50034)
std::vector<RLEShape *> WOGCockpit::viewShapes(size_t view) {
    std::vector<size_t> images;
    images.push_back(0);
    if (view != 0) {
        images.push_back(1);
    }
    if (view == 1) {
        images.push_back(8);
    }
    std::vector<RLEShape *> shapes;
    for (size_t image : images) {
        RLEShape *shape = this->wog_cockpit->viewImage(view, image);
        if (shape != nullptr) {
            shapes.push_back(shape);
        }
    }
    return shapes;
}

void WOGCockpit::buildViewSides(const std::string &name, CockpitFace face) {
    size_t view = this->viewIndex(face);
    if (!this->view_sides[view].build(name, face, this->viewShapes(view))) {
        this->view_sides.erase(view);
    }
}

void WOGCockpit::updateTachometer() {
    uint32_t now = SDL_GetTicks();
    if (this->tach_ticks == 0) {
        this->tach_ticks = now;
    }
    float dt = (float)(now - this->tach_ticks) / 1000.0f;
    this->tach_ticks = now;
    int notch = this->player_plane->GetThrottle() / 10;
    WOGPlane *wog_plane = dynamic_cast<WOGPlane *>(this->player_plane);
    if (wog_plane != nullptr && wog_plane->outOfOil()) {
        notch = 0;
    }
    float target = (float)(notch * 15);
    if (target > 0.0f) {
        target += 50.0f;
    }
    float step = 40.0f * dt;
    if (this->tach_value < target) {
        this->tach_value = std::min(target, this->tach_value + step);
    } else {
        this->tach_value = std::max(target, this->tach_value - step);
    }
}

float WOGCockpit::heading() {
    float value = fmodf(360.0f - this->player_plane->yaw / 10.0f, 360.0f);
    if (value < 0.0f) {
        value += 360.0f;
    }
    return value;
}

float WOGCockpit::bankAngle() {
    float roll = this->player_plane->roll / 10.0f;
    if (roll > 20.0f) {
        roll = 20.0f;
    }
    if (roll < -20.0f) {
        roll = -20.0f;
    }
    return roll;
}

// angle de l'aiguille (méthode de mise à jour de chaque instrument, WOG_COCKPIT.md § 3.3)
bool WOGCockpit::needleAngle(WOGCockpitInstrument *instrument, float &angle) {
    switch (instrument->type) {
    case WOG_INST_ALTI: {
        float thousands = this->player_plane->y * this->feet_per_meter / 1000.0f;
        angle = 360.0f - (thousands * 22.5f + 11.25f);
        return true;
    }
    case WOG_INST_AIRS: {
        float knots = this->player_plane->worldVelocity().Length() * this->knots_per_ms;
        if (knots > 160.0f) {
            knots = 160.0f;
        }
        angle = knots * knots * 69.0f / 5120.0f;
        return true;
    }
    case WOG_INST_VASI: {
        float climb = this->player_plane->worldVelocity().y * this->feet_per_meter;
        int vertical = (int)(climb * (115.0f / 256.0f)) - 90;
        if (vertical < 0) {
            vertical += 360;
        }
        if (climb < 0.0f) {
            if (vertical < 90) {
                vertical = 90;
            }
        } else if (vertical > 90 && vertical < 270) {
            vertical = 90;
        }
        angle = (float)vertical;
        return true;
    }
    case WOG_INST_TACH:
        angle = 180.0f + std::min(this->tach_value * 307.0f / 256.0f, 312.0f);
        return true;
    case WOG_INST_FUEL: {
        WOGPlane *plane = dynamic_cast<WOGPlane *>(this->player_plane);
        if (plane == nullptr) {
            return false;
        }
        angle = plane->fuelFraction() * 360.0f;
        return true;
    }
    case WOG_INST_COMP:
        angle = floorf(this->heading());
        return true;
    default:
        return false;
    }
}

void WOGCockpit::drawImage(FrameBuffer *fb, RLEShape *shape, int x, int y) {
    if (shape == nullptr) {
        return;
    }
    Point2D position;
    position.x = x;
    position.y = y;
    shape->SetPosition(&position);
    fb->drawShape(shape);
}

// ligne du centre à (cx + lx sin a, cy - ly cos a) ; y vers le bas, angle 0 vers le haut
void WOGCockpit::drawNeedle(FrameBuffer *fb, int center_x, int center_y, int length_x, int length_y, float angle_deg) {
    float angle = angle_deg * (float)M_PI / 180.0f;
    int end_x = center_x + (int)((float)length_x * sinf(angle));
    int end_y = center_y - (int)((float)length_y * cosf(angle));
    fb->line(center_x, center_y, end_x, end_y, NEEDLE_COLOR);
}

// tableau 2D (méthode 16) : fond en (x1, y1), aiguille, image du dessus au centre ; bille de BANK en (cx - ly sin - 1, cy - ly cos)
void WOGCockpit::drawInstrument(WOGCockpitInstrument *instrument, FrameBuffer *fb) {
    int length_x = instrument->center_x - instrument->left - 2;
    int length_y = instrument->center_y - instrument->top - 2;
    if (instrument->type == WOG_INST_PROP) {
        if (instrument->SHAP.GetNumImages() > 0) {
            this->drawImage(fb, instrument->SHAP.GetShape((size_t)(rand() % 4)), instrument->left, instrument->top);
        }
        return;
    }
    if (instrument->SHAP.GetNumImages() > 0) {
        this->drawImage(fb, instrument->SHAP.GetShape(0), instrument->left, instrument->top);
    }
    if (instrument->type == WOG_INST_BANK) {
        float angle = this->bankAngle() * (float)M_PI / 180.0f;
        int ball_length = instrument->center_y - instrument->top - 1;
        int x = instrument->center_x - (int)((float)ball_length * sinf(angle)) - 1;
        int y = instrument->center_y - (int)((float)ball_length * cosf(angle));
        if (instrument->has_overlay) {
            this->drawImage(fb, instrument->XSHP.GetShape(0), x, y);
        }
        return;
    }
    float angle = 0.0f;
    if (this->needleAngle(instrument, angle)) {
        this->drawNeedle(fb, instrument->center_x, instrument->center_y, length_x, length_y, angle);
    }
    if (instrument->has_overlay) {
        this->drawImage(fb, instrument->XSHP.GetShape(0), instrument->center_x, instrument->center_y);
    }
}

// GUNF (Cockpit_DrawPanel_50034, 50092h) : image n° état, posée tant que le tableau de face est affiché ; un tir met l'état
// 0 à 2 (fonction 42FA0h), qui passe ensuite à 1, 3, puis 0
void WOGCockpit::drawGunFlame(FrameBuffer *fb) {
    if (this->wog_cockpit->GUNF.GetNumImages() == 0) {
        return;
    }
    if (this->is_shooting && this->gun_flame_state == 0) {
        this->gun_flame_state = 2;
    }
    uint8_t image = this->gun_flame_state;
    if (image == 2) {
        this->gun_flame_state = 1;
        image = 1;
    }
    this->drawImage(fb, this->wog_cockpit->GUNF.GetShape(image), 0, 0);
    if (image == 1) {
        this->gun_flame_state = 3;
    } else if (image == 3) {
        this->gun_flame_state = 0;
    }
}

void WOGCockpit::Render(CockpitFace face) {
    this->face = face;
    VGA.activate();
    VGA.setPalette(&this->palette);
    bool upscale = VGA.upscale;
    bool wide_screen = VGA.wide_screen;
    VGA.upscale = false;
    VGA.wide_screen = false;
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->clear();
    if (this->wog_cockpit != nullptr) {
        this->updateTachometer();
        size_t view = this->viewIndex(face);
        for (RLEShape *shape : this->viewShapes(view)) {
            this->drawImage(fb, shape, 0, 0);
        }
        auto sides = this->view_sides.find(view);
        if (sides != this->view_sides.end()) {
            VGA.setSideImages(sides->second.leftImage(), sides->second.rightImage());
        }
        if (view == 0) {
            this->drawGunFlame(fb);
            for (auto instrument : this->wog_cockpit->instruments) {
                this->drawInstrument(instrument, fb);
            }
        }
        if (this->show_comm) {
            this->RenderOrderMenu(fb, ORDER_MENU_X, ORDER_MENU_Y);
        }
        Point2D comm_position;
        comm_position.x = 0;
        comm_position.y = 200;
        this->RenderCommMessages(comm_position, fb);
    }
    if (this->mouse_control) {
        Mouse.draw();
    }
    VGA.vSync();
    VGA.setSideImages(nullptr, nullptr);
    VGA.upscale = upscale;
    VGA.wide_screen = wide_screen;
}

// méthode 24 : fond en (0, 0), aiguille depuis (cx - x1, cy - y1), image du dessus ; bille de BANK en (cx + lx sin, cy - ly cos)
void WOGCockpit::RenderInstrument3D(WOGCockpitInstrument *instrument, FrameBuffer *fb) {
    fb->fillWithColor(255);
    if (instrument->type == WOG_INST_TACH) {
        this->updateTachometer();
    }
    int center_x = instrument->center_x - instrument->left;
    int center_y = instrument->center_y - instrument->top;
    int length_x = instrument->center_x - instrument->left - 2;
    int length_y = instrument->center_y - instrument->top - 2;
    if (instrument->SHAP.GetNumImages() > 0) {
        size_t image = 0;
        if (instrument->type == WOG_INST_PROP) {
            image = (size_t)(rand() % 4);
        }
        this->drawImage(fb, instrument->SHAP.GetShape(image), 0, 0);
    }
    if (instrument->type == WOG_INST_PROP) {
        return;
    }
    if (instrument->type == WOG_INST_BANK) {
        float angle = this->bankAngle() * (float)M_PI / 180.0f;
        int ball_length = instrument->center_y - instrument->top - 1;
        int x = center_x + (int)((float)length_x * sinf(angle));
        int y = center_y - (int)((float)ball_length * cosf(angle));
        if (instrument->has_overlay) {
            this->drawImage(fb, instrument->XSHP.GetShape(0), x, y);
        }
        return;
    }
    float angle = 0.0f;
    if (this->needleAngle(instrument, angle)) {
        this->drawNeedle(fb, center_x, center_y, length_x, length_y, angle);
    }
    if (instrument->has_overlay) {
        this->drawImage(fb, instrument->XSHP.GetShape(0), center_x, center_y);
    }
}

// la police large du PLAQUES.IFF (FORM FONT / WIDE), sinon la première
RSFont *WOGCockpit::plaqueFont() {
    std::vector<PLaqueFont> &fonts = this->wog_cockpit->PLAQ.fonts;
    for (PLaqueFont &plaque : fonts) {
        if (plaque.size == wide) {
            return plaque.font;
        }
    }
    if (fonts.empty()) {
        return nullptr;
    }
    return fonts[0].font;
}

// texte coupé entre deux mots quand il dépasse la largeur ; la dernière ligne garde tout le reste
std::vector<std::string> WOGCockpit::messageLines(FrameBuffer *fb, RSFont *font, std::string text, int width) {
    std::vector<std::string> lines;
    while ((int)lines.size() < MESSAGE_MAX_LINES - 1 && fb->getJustifiedTextWidth(font, text, 1) > width) {
        size_t cut = text.rfind(' ');
        while (cut != std::string::npos && cut > 0 && fb->getJustifiedTextWidth(font, text.substr(0, cut), 1) > width) {
            cut = text.rfind(' ', cut - 1);
        }
        if (cut == std::string::npos || cut == 0) {
            break;
        }
        lines.push_back(text.substr(0, cut));
        text = text.substr(cut + 1);
    }
    lines.push_back(text);
    return lines;
}

// fond d'un message : bord gauche, milieu répété, bord droit ; extra_height lignes de plus au milieu
void WOGCockpit::drawMessageBar(FrameBuffer *fb, int x, int y, int width, int extra_height) {
    RSImageSet &shapes = this->wog_cockpit->PLAQ.shapes;
    RLEShape *left = shapes.GetShape(0);
    RLEShape *middle = shapes.GetShape(1);
    RLEShape *right = shapes.GetShape(2);
    int right_x = x + width - right->GetWidth();
    this->drawImage(fb, left, x, y);
    for (int middle_x = x + left->GetWidth(); middle_x < right_x; middle_x += middle->GetWidth()) {
        this->drawImage(fb, middle, middle_x, y);
    }
    this->drawImage(fb, right, right_x, y);
    int half = MESSAGE_BAR_HEIGHT / 2;
    for (int row = y + MESSAGE_BAR_HEIGHT + extra_height - 1; row >= y + half; row--) {
        int source = (std::max)(row - extra_height, y + half - 1);
        memcpy(fb->framebuffer + row * fb->width + x, fb->framebuffer + source * fb->width + x, width);
    }
}

// fenêtre des ordres aux ailiers : les deux demandes du profil du joueur (chunk ASKS)
void WOGCockpit::RenderOrderMenu(FrameBuffer *fb, int x, int y) {
    RSFont *font = this->plaqueFont();
    if (font == nullptr) {
        return;
    }
    std::unordered_map<std::string, std::string> &asks = this->current_mission->player->profile->radi.asks;
    std::vector<std::string> lines;
    lines.push_back(std::to_string((int)WING_ORDER_FORM) + ": " + asks["h"]);
    lines.push_back(std::to_string((int)WING_ORDER_ATTACK) + ": " + asks["g"]);
    this->drawMessageBar(fb, x, y, ORDER_MENU_WIDTH, MESSAGE_LINE_HEIGHT);
    Point2D position;
    position.y = y + MESSAGE_TEXT_TOP;
    for (std::string &line : lines) {
        std::transform(line.begin(), line.end(), line.begin(), ::toupper);
        position.x = x + this->wog_cockpit->PLAQ.shapes.GetShape(0)->GetWidth();
        fb->printText(font, &position, (char *)line.c_str(), 0, 0, (uint32_t)line.size(), 1, 2);
        position.y += MESSAGE_LINE_HEIGHT;
    }
}

// touche 1 à 8 avec la fenêtre ouverte : l'ordre part à tous les ailiers, sans choix du destinataire
void WOGCockpit::SetCommActorTarget(int target) {
    if (target != WING_ORDER_FORM && target != WING_ORDER_ATTACK) {
        return;
    }
    WOGMission *mission = dynamic_cast<WOGMission *>(this->current_mission);
    mission->orderWingmen((WOGWingOrder)target);
    this->show_comm = false;
}

bool WOGCockpit::RenderCommMessages(Point2D pmfd_text, FrameBuffer *fb) {
    if (this->wog_cockpit == nullptr || this->current_mission == nullptr || this->current_mission->radio_messages.empty()) {
        return false;
    }
    if (fb == nullptr) {
        fb = VGA.getFrameBuffer();
    }
    if (this->radio_mission_timer == 0.0f) {
        if (this->current_mission->radio_messages[0]->sound != nullptr) {
            Mixer.playSoundVoc(this->current_mission->radio_messages[0]->sound->data, this->current_mission->radio_messages[0]->sound->size);
        }
        this->radio_mission_timer = 400.0f * TUNED_FRAME_SECONDS;
    }
    if (fb == this->comm_framebuffer) {
        fb->fillWithColor(255);
    }
    RSFont *font = this->plaqueFont();
    if (font != nullptr) {
        RSImageSet &shapes = this->wog_cockpit->PLAQ.shapes;
        int text_x = pmfd_text.x + shapes.GetShape(0)->GetWidth();
        int text_width = (int)fb->width - shapes.GetShape(2)->GetWidth() - text_x;
        std::string radio_message = this->current_mission->radio_messages[0]->message;
        std::transform(radio_message.begin(), radio_message.end(), radio_message.begin(), ::toupper);
        std::vector<std::string> lines = this->messageLines(fb, font, radio_message, text_width);
        int extra_height = ((int)lines.size() - 1) * MESSAGE_LINE_HEIGHT;
        int bar_top = pmfd_text.y - MESSAGE_BAR_HEIGHT - extra_height;
        this->drawMessageBar(fb, pmfd_text.x, bar_top, (int)fb->width - pmfd_text.x, extra_height);
        Point2D radio_text;
        radio_text.y = bar_top + MESSAGE_TEXT_TOP;
        for (std::string &line : lines) {
            radio_text.x = text_x;
            fb->printText(font, &radio_text, (char *)line.c_str(), 0, 0, (uint32_t)line.size(), 1, 2);
            radio_text.y += MESSAGE_LINE_HEIGHT;
        }
    } else {
        printf("WOGCockpit: PLAQUES.IFF sans police, message \"%s\" non affiche\n", this->current_mission->radio_messages[0]->message.c_str());
    }
    if (this->radio_mission_timer > 0.0f) {
        this->radio_mission_timer -= GameTimer::getInstance().getDeltaTime();
    }
    if (this->radio_mission_timer <= 0.0f) {
        this->current_mission->radio_messages.erase(this->current_mission->radio_messages.begin());
        this->radio_mission_timer = 0.0f;
    }
    return true;
}
