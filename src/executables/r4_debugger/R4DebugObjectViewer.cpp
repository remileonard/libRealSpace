//
//  R4DebugObjectViewer.cpp
//  libRealSpace
//
//  The content of r4objviewer (executables/r4objviewer/main.cpp), as an activity of r4_debugger.
//
#include "R4DebugObjectViewer.h"
#include "../../r4bridge/R4Bridge.h"
#include "../../r4bridge/R4Data.h"
#include "../../r4game/R4Screen.h"
#include "../../pacific_strike/PSEntity.h"
#include "r4/scene/isect.h"

#include "r4/axes.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <cstdarg>
#include <set>
#include <cstdio>
namespace {

constexpr float kAnimationFrameSeconds = 7.0f * TUNED_FRAME_SECONDS;

std::string fmt(const char *f, ...) {
    char buf[256];
    va_list args;
    va_start(args, f);
    std::vsnprintf(buf, sizeof buf, f, args);
    va_end(args);
    return buf;
}

std::string upperOf(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::toupper);
    return s;
}

r4::ui::Rect rect(float x, float y, float w, float h) {
    r4::ui::Rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

std::pair<std::string, std::string> row(const std::string &name, const std::string &value) {
    return std::make_pair(name, value);
}

bool byLabel(const std::pair<std::string, TreEntry *> &a, const std::pair<std::string, TreEntry *> &b) {
    return a.first < b.first;
}

void addLine(r4::assets::Mesh &m, r4::Vec3 a, r4::Vec3 b, uint32_t color) {
    r4::assets::Vertex va;
    va.position = a;
    va.color = color;
    m.vertices.push_back(va);
    m.indices.push_back((uint32_t)m.vertices.size() - 1);
    r4::assets::Vertex vb;
    vb.position = b;
    vb.color = color;
    m.vertices.push_back(vb);
    m.indices.push_back((uint32_t)m.vertices.size() - 1);
}

enum FaceType {
    FACE_EDGES = 0,
    FACE_PLAIN = 1,
    FACE_TRANSLUCENT = 2,
    FACE_GOURAUD = 3,
    FACE_FLAT_LIT = 4,
    FACE_PLAIN_ALT = 5,
    FACE_TEXTURE_ONLY = 6,
    FACE_TEXTURE_FLAT = 7,
    FACE_TEXTURE_GOURAUD = 8,
    FACE_LIT_UNREAD = 9
};

const char *faceTypeName(int type) {
    switch (type) {
    case FACE_EDGES:
        return "its edges only, not lit";
    case FACE_TRANSLUCENT:
        return "translucent";
    case FACE_GOURAUD:
        return "Gouraud, lit by vertex";
    case FACE_FLAT_LIT:
        return "flat, lit by face";
    case FACE_TEXTURE_ONLY:
        return "texture alone, not lit";
    case FACE_TEXTURE_FLAT:
        return "texture on a flat color, lit by face";
    case FACE_TEXTURE_GOURAUD:
        return "texture on Gouraud, lit by vertex";
    case FACE_LIT_UNREAD:
        return "lit by face, drawing not read";
    case FACE_PLAIN:
    case FACE_PLAIN_ALT:
    default:
        return "plain color, not lit";
    }
}

} // namespace

R4DebugObjectViewer::R4DebugObjectViewer() {
}

R4DebugObjectViewer::~R4DebugObjectViewer() {
    if (this->device_ == nullptr) {
        return;
    }
    this->device_->beginHostInterop();
    R4Screen::countInterop();
    for (Thumb &t : this->thumbs_) {
        this->device_->destroyTexture(t.texture);
    }
    this->thumbs_.clear();
    for (Thumb &t : this->animation_frames_) {
        this->device_->destroyTexture(t.texture);
    }
    this->animation_frames_.clear();
    this->root_.reset();
    this->inspection_.reset();
    this->edges_.reset();
    this->face_normals_.reset();
    this->vertex_normals_.reset();
    this->model_nodes_.clear();
    this->device_->endHostInterop();
}

const char *R4DebugObjectViewer::title() const {
    return "Object Viewer";
}

R4DebugGame::Launch R4DebugObjectViewer::launch() const {
    return R4DebugGame::Launch::OBJECT_VIEWER;
}

void R4DebugObjectViewer::listContent(AssetManager &assets) {
    this->game_tres_ = assets.tres.size();
    this->listObjects();
    printf("R4DebugObjectViewer: %zu objects\n", this->objects_.size());
}

void R4DebugObjectViewer::openFirst() {
    int start = 0;
    for (size_t i = 0; i < this->objects_.size(); i++) {
        if (this->objects_[i].label == "F-16DES") {
            start = (int)i;
        }
    }
    if (!this->objects_.empty()) {
        this->selectObject(start);
    }
    this->orbit_.setAngles(-140, 20, 0);
}

// the entries ...\OBJECTS\*.IFF of the TRE files of the game, the first one of each name
void R4DebugObjectViewer::listObjects() {
    AssetManager &assets = AssetManager::getInstance();
    std::vector<std::pair<std::string, TreEntry *>> list;
    std::map<std::string, bool> seen;
    for (size_t t = 0; t < assets.tres.size(); t++) {
        if (t >= this->game_tres_) {
            continue;
        }
        for (TreEntry *e : assets.tres[t]->entries) {
            std::string name = e->name;
            std::string upper = upperOf(name);
            size_t slash = upper.rfind('\\');
            if (upper.find("\\OBJECTS\\") == std::string::npos || upper.size() < 4 || upper.compare(upper.size() - 4, 4, ".IFF") != 0) {
                continue;
            }
            std::string label = name.substr(slash + 1, name.size() - slash - 5);
            if (seen[label]) {
                continue;
            }
            seen[label] = true;
            list.push_back(std::make_pair(label, e));
        }
    }
    std::sort(list.begin(), list.end(), byLabel);
    this->objects_.clear();
    for (auto &item : list) {
        ObjectEntry o;
        o.label = item.first;
        o.entry = item.second;
        this->objects_.push_back(o);
    }
}

void R4DebugObjectViewer::loadObject(int index) {
    const ObjectEntry &o = this->objects_[index];
    Uint64 t0 = SDL_GetPerformanceCounter();
    const R4DebugGame *engine = R4DebugGame::current();
    this->turrets_.clear();
    if (engine != nullptr && engine->game() == R4DebugGame::Game::PACIFIC_STRIKE) {
        this->entity_ = std::make_unique<PSEntity>();
    } else {
        this->entity_ = std::make_unique<RSEntity>();
    }
    this->entity_->InitFromRAM(o.entry->data, o.entry->size, o.label);
    this->model_ = r4bridge::toModel(this->entity_.get(), *this->palette_.GetColorPalette(), this->palette_.ranges, this->lighting_, r4bridge::Axes::R4, &this->face_sources_);
    this->model_nodes_.clear();
    auto group = r4::scene::make<r4::scene::Group>();
    if (this->model_) {
        group->addChild(this->renderer_->upload(*this->model_, &this->model_nodes_));
    }
    this->makeTurrets(*group);
    this->makeAnimationFrames(*group);
    this->root_ = group;
    this->load_ms_ = (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency();
    this->bounds_ = this->root_->bounds();
    if (this->bounds_.radius <= 0) {
        this->bounds_.radius = 1;
    }
    this->makeInspection();
    this->model_vertices_ = 0;
    this->model_triangles_ = 0;
    if (this->model_) {
        for (const r4::assets::Mesh &m : this->model_->meshes) {
            this->model_vertices_ += m.vertices.size();
            this->model_triangles_ += m.indices.size() / 3;
        }
    }
    for (Thumb &t : this->thumbs_) {
        this->device_->destroyTexture(t.texture);
    }
    this->thumbs_.clear();
    const VGAPalette &pal = *this->palette_.GetColorPalette();
    for (RSImage *img : this->entity_->images) {
        if (!img || !img->data || !img->width || !img->height) {
            continue;
        }
        r4::assets::Image im;
        im.width = (int)img->width;
        im.height = (int)img->height;
        im.channels = 4;
        im.clampS = true;
        im.clampT = true;
        im.pixels.resize((size_t)im.width * im.height * 4);
        for (size_t p = 0; p < (size_t)im.width * im.height; p++) {
            const Texel &c = pal.colors[img->data[p]];
            uint8_t *d = &im.pixels[p * 4];
            d[0] = c.r;
            d[1] = c.g;
            d[2] = c.b;
            d[3] = img->data[p] == r4bridge::PALETTE_CLEAR ? 0 : 255;
        }
        Thumb thumb;
        thumb.name = img->name;
        thumb.width = im.width;
        thumb.height = im.height;
        thumb.frames = img->nbframes;
        thumb.texture = this->renderer_->uploadImage(im, false);
        this->thumbs_.push_back(thumb);
    }
    printf("R4DebugObjectViewer: %s, %zu vertices, %zu triangles, %.1f ms\n", o.label.c_str(), this->model_vertices_, this->model_triangles_, this->load_ms_);
}

void R4DebugObjectViewer::makeAnimationFrames(r4::scene::Group &parent) {
    for (Thumb &t : this->animation_frames_) {
        this->device_->destroyTexture(t.texture);
    }
    this->animation_frames_.clear();
    for (size_t k = 0; k < this->entity_->animations.size(); k++) {
        Texture *tex = this->entity_->animations[k];
        if (tex == nullptr || tex->data == nullptr || tex->width == 0 || tex->height == 0) {
            continue;
        }
        r4::assets::Image im;
        im.width = (int)tex->width;
        im.height = (int)tex->height;
        im.channels = 4;
        im.clampS = true;
        im.clampT = true;
        im.pixels.assign(tex->data, tex->data + (size_t)im.width * im.height * 4);
        Thumb frame;
        frame.name = fmt("frame %zu", k + 1);
        frame.width = im.width;
        frame.height = im.height;
        frame.frames = 1;
        frame.texture = this->renderer_->uploadImage(im, false);
        this->animation_frames_.push_back(frame);
    }
    this->animation_size_ = this->entity_->entity_type == EntityType::debris && this->entity_->anim_size > 0.0f ? this->entity_->anim_size : 50.0f;
    printf("R4DebugObjectViewer: %s, animation de %zu images (%zu dans l'objet), panneau de %.0f m, %.3f s par image\n", this->entity_->name.c_str(), this->animation_frames_.size(), this->entity_->animations.size(), this->animation_size_, kAnimationFrameSeconds);
    if (this->animation_frames_.empty()) {
        return;
    }
    const float h = this->animation_size_ * 0.5f;
    r4::assets::Mesh quad;
    quad.name = "animation";
    r4::assets::Vertex corner;
    corner.normal = -r4::axes::kForward;
    corner.position = r4::Vec3(-h, 0.0f, -h);
    corner.uv = r4::Vec2(0.0f, 1.0f);
    quad.vertices.push_back(corner);
    corner.position = r4::Vec3(h, 0.0f, -h);
    corner.uv = r4::Vec2(1.0f, 1.0f);
    quad.vertices.push_back(corner);
    corner.position = r4::Vec3(h, 0.0f, h);
    corner.uv = r4::Vec2(1.0f, 0.0f);
    quad.vertices.push_back(corner);
    corner.position = r4::Vec3(-h, 0.0f, h);
    corner.uv = r4::Vec2(0.0f, 0.0f);
    quad.vertices.push_back(corner);
    quad.indices = {
        0,
        1,
        2,
        0,
        2,
        3
    };
    quad.computeBounds();
    std::shared_ptr<r4::render::GpuMesh> mesh = this->renderer_->uploadMesh(quad);
    r4::assets::Material material;
    material.name = "animation";
    material.shading = r4::assets::Shading::UNLIT;
    material.diffuse = {
        1,
        1,
        1,
        1
    };
    material.alpha = r4::assets::AlphaMode::MASK;
    material.doubleSided = true;
    material.castShadows = false;
    material.receiveShadows = false;
    auto frames = r4::scene::make<r4::scene::Switch>();
    frames->setName("animation frames");
    std::vector<float> times;
    for (const Thumb &frame : this->animation_frames_) {
        auto geode = r4::scene::make<r4::scene::Geode>();
        geode->setName(frame.name);
        geode->addDrawable({ mesh, this->renderer_->createMaterial(material, frame.texture) });
        frames->addChild(geode);
        times.push_back(kAnimationFrameSeconds);
    }
    frames->setSequence(times, false, 0);
    auto billboard = r4::scene::make<r4::scene::Billboard>();
    billboard->setName("animation");
    billboard->setMode(r4::scene::Billboard::Mode::Point);
    billboard->addChild(frames);
    parent.addChild(billboard);
}

size_t R4DebugObjectViewer::animationFrame() const {
    if (this->animation_frames_.empty()) {
        return 0;
    }
    return (size_t)(SDL_GetTicks() / 1000.0f / kAnimationFrameSeconds) % this->animation_frames_.size();
}

void R4DebugObjectViewer::animationPanel(r4::ui::Context &gui) {
    if (this->animation_frames_.empty()) {
        return;
    }
    if (!gui.section(fmt("Animation (%zu frames)", this->animation_frames_.size()).c_str(), this->open_animation_)) {
        return;
    }
    size_t shown = this->animationFrame();
    const Thumb &current = this->animation_frames_[shown];
    gui.label(fmt("%s / %zu  %dx%d", current.name.c_str(), this->animation_frames_.size(), current.width, current.height).c_str(), r4::ui::Font::SMALL);
    gui.image(current.texture, (float)current.width / current.height, 160);
    for (const Thumb &frame : this->animation_frames_) {
        gui.label(fmt("%s  %dx%d", frame.name.c_str(), frame.width, frame.height).c_str(), r4::ui::Font::SMALL);
        gui.image(frame.texture, (float)frame.width / frame.height, 80);
    }
}

void R4DebugObjectViewer::selectObject(int index) {
    this->resetGraph();
    this->face_selected_ = false;
    this->faces_under_click_.clear();
    this->current_ = index;
    this->loadObject(index);
    this->target_ = this->bounds_.center;
    this->distance_ = this->bounds_.radius * 3;
}

void R4DebugObjectViewer::resetView() {
    this->orbit_.setAngles(-140, 20, 0);
    this->target_ = this->bounds_.center;
    this->distance_ = this->bounds_.radius * 3;
}

r4::scene::NodePtr R4DebugObjectViewer::shownRoot() const {
    return this->root_;
}

r4::scene::NodePtr R4DebugObjectViewer::overlay() const {
    return this->inspection_;
}

void R4DebugObjectViewer::reload() {
    if (this->current_ >= 0) {
        this->resetGraph();
        this->loadObject(this->current_);
    }
}

void R4DebugObjectViewer::applyRequests() {
    if (this->request_object_ >= 0) {
        this->selectObject(this->request_object_);
        this->request_object_ = -1;
    }
    R4DebugViewer::applyRequests();
}

void R4DebugObjectViewer::update(float seconds) {
    const Uint8 *keys = SDL_GetKeyboardState(nullptr);
    if (this->objects_.empty()) {
        return;
    }
    const int n = (int)this->objects_.size();
    const bool down = keys[SDL_SCANCODE_DOWN] != 0;
    const bool up = keys[SDL_SCANCODE_UP] != 0;
    if (down && !this->down_down_) {
        this->request_object_ = (this->current_ + 1) % n;
    }
    if (up && !this->up_down_) {
        this->request_object_ = (this->current_ + n - 1) % n;
    }
    this->down_down_ = down;
    this->up_down_ = up;
}

void R4DebugObjectViewer::setupView(float aspect) {
    this->renderer_->environment().fog = false;
    this->orbit_.apply(this->camera_, 45, aspect, this->distance_ * 0.01f, this->distance_ + this->bounds_.radius * 400);
    this->renderer_->options().shadowCasterReach = std::max(this->distance_ * 2, this->bounds_.radius * 4);
}

std::string R4DebugObjectViewer::debugStatus() {
    if (this->current_ >= 0) {
        return "Object Viewer: " + this->objects_[this->current_].label;
    }
    return "Object Viewer";
}

void R4DebugObjectViewer::makeTurrets(r4::scene::Group &parent) {
    const r4::Vec3 right(0.0f, -1.0f, 0.0f);
    const r4::Vec3 forward(1.0f, 0.0f, 0.0f);
    const r4::Vec3 up(0.0f, 0.0f, 1.0f);
    const PSEntity *carrier = dynamic_cast<const PSEntity *>(this->entity_.get());
    if (carrier == nullptr) {
        return;
    }
    for (const RSEntity::CHLD *child : carrier->turret_mounts) {
        Turret turret;
        turret.mount = child;
        turret.rest = r4::translate(r4::axes::fromYUp({ child->z, child->y, child->x }));
        turret.rest = turret.rest * r4::rotate(r4::radians(child->pitch), right);
        turret.rest = turret.rest * r4::rotate(r4::radians(child->roll), forward);
        turret.rest = turret.rest * r4::rotate(r4::radians(child->yaw), up);
        if (const PSEntity *gun = dynamic_cast<const PSEntity *>(child->objct)) {
            turret.has_arc = gun->has_gun_arc;
            turret.azimuth_min = gun->arc_azimuth_min;
            turret.azimuth_max = gun->arc_azimuth_max;
            turret.elevation_min = gun->arc_elevation_min;
            turret.elevation_max = gun->arc_elevation_max;
        }
        turret.node = r4::scene::make<r4::scene::Group>();
        turret.node->setName("turret " + std::to_string(this->turrets_.size() + 1));
        const auto model = r4bridge::toModel(child->objct, *this->palette_.GetColorPalette(), this->palette_.ranges, this->lighting_);
        if (model) {
            turret.node->addChild(this->renderer_->upload(*model));
        }
        turret.node->setMask(this->show_turrets_ ? ~0u : 0u);
        parent.addChild(turret.node);
        this->turrets_.push_back(turret);
        this->aimTurret(this->turrets_.back());
        const r4::Vec3 aim = this->turretDirection(turret, 0.0f, 0.0f);
        printf("R4DebugObjectViewer: turret %zu %s, forward %.2f up %.2f right %.2f m, pitch %.1f roll %.1f yaw %.1f, aims forward %.2f up %.2f right %.2f\n", this->turrets_.size(), child->name.c_str(), child->z, child->y, child->x, child->pitch, child->roll, child->yaw, aim.x, aim.z, -aim.y);
    }
}

void R4DebugObjectViewer::aimTurret(Turret &turret) {
    const r4::Vec3 right(0.0f, -1.0f, 0.0f);
    const r4::Vec3 up(0.0f, 0.0f, 1.0f);
    turret.node->setMatrix(turret.rest * r4::rotate(r4::radians(turret.azimuth), up) * r4::rotate(r4::radians(turret.elevation), right));
}

r4::Vec3 R4DebugObjectViewer::turretDirection(const Turret &turret, float azimuth, float elevation) const {
    const float a = r4::radians(azimuth);
    const float e = r4::radians(elevation);
    const r4::Vec4 direction = turret.rest * r4::Vec4(std::cos(a) * std::cos(e), std::sin(a) * std::cos(e), std::sin(e), 0.0f);
    return r4::Vec3(direction.x, direction.y, direction.z);
}

void R4DebugObjectViewer::drawTurretArcs(r4::ui::Context &gui) {
    if (!this->show_turrets_ || !this->show_turret_arcs_) {
        return;
    }
    const int steps = 24;
    const float reach = std::max(4.0f, this->bounds_.radius * 0.5f);
    const r4::ui::Color edge = r4::ui::Color::rgb(0.4f, 1.0f, 0.5f);
    const r4::ui::Color faint = r4::ui::Color::rgb(0.4f, 1.0f, 0.5f, 0.45f);
    const r4::ui::Color rest = r4::ui::Color::rgb(1.0f, 1.0f, 1.0f);
    const r4::ui::Color aim = r4::ui::Color::rgb(1.0f, 0.4f, 0.3f);
    for (size_t i = 0; i < this->turrets_.size(); i++) {
        const Turret &turret = this->turrets_[i];
        const r4::Vec3 at(turret.rest[3][0], turret.rest[3][1], turret.rest[3][2]);
        for (int k = 0; k < steps && turret.has_arc; k++) {
            const float from = (float)k / (float)steps;
            const float to = (float)(k + 1) / (float)steps;
            const float azimuth_from = turret.azimuth_min + (turret.azimuth_max - turret.azimuth_min) * from;
            const float azimuth_to = turret.azimuth_min + (turret.azimuth_max - turret.azimuth_min) * to;
            const float elevation_from = turret.elevation_min + (turret.elevation_max - turret.elevation_min) * from;
            const float elevation_to = turret.elevation_min + (turret.elevation_max - turret.elevation_min) * to;
            for (float elevation : { turret.elevation_min, turret.elevation_max }) {
                this->worldLine(gui, at + this->turretDirection(turret, azimuth_from, elevation) * reach, at + this->turretDirection(turret, azimuth_to, elevation) * reach, edge, 1.5f);
            }
            for (float azimuth : { turret.azimuth_min, turret.azimuth_max }) {
                this->worldLine(gui, at + this->turretDirection(turret, azimuth, elevation_from) * reach, at + this->turretDirection(turret, azimuth, elevation_to) * reach, edge, 1.5f);
            }
        }
        for (float azimuth : { turret.azimuth_min, turret.azimuth_max }) {
            for (float elevation : { turret.elevation_min, turret.elevation_max }) {
                if (turret.has_arc) {
                    this->worldLine(gui, at, at + this->turretDirection(turret, azimuth, elevation) * reach, faint, 1.0f);
                }
            }
        }
        this->worldLine(gui, at, at + this->turretDirection(turret, 0.0f, 0.0f) * reach, rest, 1.0f);
        this->worldLine(gui, at, at + this->turretDirection(turret, turret.azimuth, turret.elevation) * reach, aim, 2.0f);
        r4::Vec2 label;
        if (this->onScreen(at, label)) {
            this->markerLabel(gui, r4::Vec2(label.x + 8.0f, label.y - 18.0f), fmt("turret %zu", i + 1), edge);
        }
    }
}

void R4DebugObjectViewer::turretPanel(r4::ui::Context &gui) {
    const float degrees_per_step = 10.0f;
    gui.columns(2);
    if (gui.toggle("Show the Turrets", this->show_turrets_)) {
        for (Turret &turret : this->turrets_) {
            turret.node->setMask(this->show_turrets_ ? ~0u : 0u);
        }
    }
    gui.toggle("Firing Arcs", this->show_turret_arcs_);
    gui.columns(1);
    gui.message("white: at rest   red: the barrel   green: the firing arc");
    for (size_t i = 0; i < this->turrets_.size(); i++) {
        Turret &turret = this->turrets_[i];
        const RSEntity::CHLD &mount = *turret.mount;
        const size_t slash = mount.name.rfind('\\');
        const std::string name = slash == std::string::npos ? mount.name : mount.name.substr(slash + 1);
        gui.label(fmt("%zu: %s", i + 1, name.c_str()).c_str(), r4::ui::Font::BOLD);
        bool moved = gui.slider(fmt("%zu: azimuth (left +)", i + 1).c_str(), turret.azimuth, turret.azimuth_min, turret.azimuth_max, "%.0f");
        moved |= gui.slider(fmt("%zu: elevation (up +)", i + 1).c_str(), turret.elevation, turret.elevation_min, turret.elevation_max, "%.0f");
        if (moved) {
            this->aimTurret(turret);
        }
        if (gui.button(fmt("%zu: at rest", i + 1).c_str())) {
            turret.azimuth = 0.0f;
            turret.elevation = 0.0f;
            this->aimTurret(turret);
        }
        std::vector<std::pair<std::string, std::string>> rows;
        rows.push_back(row("Place (m)", fmt("forward %.2f  up %.2f  right %.2f", mount.z, mount.y, mount.x)));
        rows.push_back(row("Mount (degrees)", fmt("pitch %.1f  roll %.1f  yaw %.1f", mount.pitch, mount.roll, mount.yaw)));
        rows.push_back(row("Arc", turret.has_arc ? fmt("azimuth %.0f to %.0f, elevation %.0f to %.0f", turret.azimuth_min, turret.azimuth_max, turret.elevation_min, turret.elevation_max) : std::string("no GARC")));
        if (mount.objct->swpn_data != nullptr) {
            rows.push_back(row("Turn rate", fmt("%.0f degrees/s", (float)mount.objct->swpn_data->dispersion * degrees_per_step)));
            rows.push_back(row("Ammunition / range", fmt("%d / %d m", (int)mount.objct->swpn_data->weapons_round, (int)mount.objct->swpn_data->effective_range)));
        }
        gui.table(rows);
    }
}

int R4DebugObjectViewer::shownLod() const {
    if (!this->model_ || this->model_->nodes.size() < 2 || this->model_->nodes[1].kind != r4::assets::NodeKind::LOD) {
        return 0;
    }
    const std::vector<float> &ranges = this->model_->nodes[1].lodRanges;
    const float distance = r4::length(this->orbit_.eye() - this->bounds_.center) * this->renderer_->options().lodScale;
    int shown = 0;
    for (size_t i = 0; i + 1 < ranges.size(); i++) {
        if (distance >= ranges[i] && distance < ranges[i + 1]) {
            shown = (int)i;
        }
    }
    return shown;
}

size_t R4DebugObjectViewer::shownNode() const {
    if (this->model_->nodes.size() < 2 || this->model_->nodes[1].kind != r4::assets::NodeKind::LOD) {
        return 0;
    }
    return (size_t)this->model_->nodes[1].children[(size_t)this->shownLod()];
}

std::vector<r4bridge::FaceSource> R4DebugObjectViewer::facesOfLod(size_t lod) const {
    const RSEntity &entity = *this->entity_;
    std::vector<uint16_t> keys;
    if (lod < entity.lods.size()) {
        keys.assign(entity.lods[lod].triangleIDs, entity.lods[lod].triangleIDs + entity.lods[lod].numTriangles);
    } else {
        for (size_t i = 0; i < entity.triangles.size(); i++) {
            keys.push_back((uint16_t)i);
        }
    }
    std::vector<r4bridge::FaceSource> faces;
    for (uint16_t key : keys) {
        r4bridge::FaceSource face;
        face.face = key;
        if (entity.attrs.empty()) {
            if (key < entity.triangles.size()) {
                faces.push_back(face);
            }
            face.quad = true;
            if (key < entity.quads.size()) {
                faces.push_back(face);
            }
            continue;
        }
        auto found = entity.attrs.find(key);
        if (found == entity.attrs.end() || found->second == nullptr || (found->second->type != 'T' && found->second->type != 'Q')) {
            continue;
        }
        face.quad = found->second->type == 'Q';
        face.face = found->second->id;
        faces.push_back(face);
    }
    return faces;
}

bool R4DebugObjectViewer::faceVertices(const r4bridge::FaceSource &face, std::vector<uint16_t> &ids) const {
    const RSEntity &entity = *this->entity_;
    ids.clear();
    if (face.quad) {
        if (face.face >= entity.quads.size()) {
            return false;
        }
        ids.assign(entity.quads[face.face]->ids, entity.quads[face.face]->ids + 4);
    } else {
        if (face.face >= entity.triangles.size()) {
            return false;
        }
        ids.assign(entity.triangles[face.face].ids, entity.triangles[face.face].ids + 3);
    }
    for (uint16_t id : ids) {
        if (id >= entity.vertices.size()) {
            return false;
        }
    }
    return true;
}

r4::Vec3 R4DebugObjectViewer::vertexPosition(uint16_t vertex) const {
    const Point3D &v = this->entity_->vertices[vertex];
    return r4::axes::fromYUp({ v.x, v.y, v.z });
}

r4::Vec3 R4DebugObjectViewer::faceNormal(const std::vector<uint16_t> &ids, size_t first, size_t second) const {
    const r4::Vec3 a = this->vertexPosition(ids[0]);
    const r4::Vec3 b = this->vertexPosition(ids[first]);
    const r4::Vec3 c = this->vertexPosition(ids[second]);
    const r4::Vec3 normal = r4::cross(a - b, c - b);
    const float length = r4::length(normal);
    return length > 0.0f ? normal / length : normal;
}

void R4DebugObjectViewer::addInspection(r4::scene::Switch &layer, const r4::assets::Mesh &lines) {
    r4::assets::Material material;
    material.name = "inspection";
    material.shading = r4::assets::Shading::UNLIT;
    material.vertexColors = true;
    material.castShadows = false;
    auto geode = r4::scene::make<r4::scene::Geode>();
    if (!lines.indices.empty()) {
        geode->addDrawable({ this->renderer_->uploadMesh(lines), this->renderer_->createMaterial(material) });
    }
    layer.addChild(geode);
}

void R4DebugObjectViewer::makeInspection() {
    const uint32_t edge_color = this->light_edges_ ? 0xffffffffu : 0xff000000u;
    const uint32_t face_normal_color = 0xffffff40u;
    const uint32_t vertex_normal_color = 0xff40ffffu;
    const float normal_length = this->bounds_.radius * 0.05f;
    this->inspection_ = r4::scene::make<r4::scene::Group>();
    this->inspection_->setName("inspection");
    this->edges_ = r4::scene::make<r4::scene::Switch>();
    this->face_normals_ = r4::scene::make<r4::scene::Switch>();
    this->vertex_normals_ = r4::scene::make<r4::scene::Switch>();
    this->inspection_->addChild(this->edges_);
    this->inspection_->addChild(this->face_normals_);
    this->inspection_->addChild(this->vertex_normals_);
    if (!this->model_) {
        return;
    }
    std::vector<uint16_t> ids;
    const size_t levels = std::max<size_t>(1, this->entity_->lods.size());
    for (size_t level = 0; level < levels; level++) {
        r4::assets::Mesh edges;
        r4::assets::Mesh face_normals;
        r4::assets::Mesh normals_of_vertices;
        edges.primitive = r4::assets::Primitive::LINES;
        face_normals.primitive = r4::assets::Primitive::LINES;
        normals_of_vertices.primitive = r4::assets::Primitive::LINES;
        std::set<std::pair<uint16_t, uint16_t>> drawn_edges;
        for (const r4bridge::FaceSource &face : this->facesOfLod(level)) {
            if (!this->faceVertices(face, ids)) {
                continue;
            }
            r4::Vec3 center(0.0f, 0.0f, 0.0f);
            for (size_t k = 0; k < ids.size(); k++) {
                const uint16_t from = ids[k];
                const uint16_t to = ids[(k + 1) % ids.size()];
                center += this->vertexPosition(from) / (float)ids.size();
                if (drawn_edges.insert(std::minmax(from, to)).second) {
                    addLine(edges, this->vertexPosition(from), this->vertexPosition(to), edge_color);
                }
            }
            addLine(face_normals, center, center + this->faceNormal(ids, 1, 2) * normal_length, face_normal_color);
        }
        const bool has_lods = this->model_->nodes.size() > 1 && this->model_->nodes[1].kind == r4::assets::NodeKind::LOD;
        const size_t node = has_lods ? (size_t)this->model_->nodes[1].children[level] : 0;
        std::set<std::array<float, 6>> drawn_normals;
        for (int mesh : this->model_->nodes[node].meshes) {
            for (const r4::assets::Vertex &v : this->model_->meshes[(size_t)mesh].vertices) {
                const std::array<float, 6> key = {
                    v.position.x,
                    v.position.y,
                    v.position.z,
                    v.normal.x,
                    v.normal.y,
                    v.normal.z
                };
                if (drawn_normals.insert(key).second) {
                    addLine(normals_of_vertices, v.position, v.position + v.normal * normal_length, vertex_normal_color);
                }
            }
        }
        edges.computeBounds();
        face_normals.computeBounds();
        normals_of_vertices.computeBounds();
        this->addInspection(*this->edges_, edges);
        this->addInspection(*this->face_normals_, face_normals);
        this->addInspection(*this->vertex_normals_, normals_of_vertices);
    }
}

void R4DebugObjectViewer::updateScene() {
    const float nearer = 0.999f;
    const bool shown = this->model_ != nullptr;
    const int none = r4::scene::Switch::kNone;
    const int lod = shown ? this->shownLod() : 0;
    this->edges_->setValue(shown && this->show_edges_ ? lod : none);
    this->face_normals_->setValue(shown && this->show_face_normals_ ? lod : none);
    this->vertex_normals_->setValue(shown && this->show_vertex_normals_ ? lod : none);
    this->inspection_->setMatrix(r4::translate(this->camera_.position) * r4::scale(r4::Vec3(nearer)) * r4::translate(-this->camera_.position));
}

void R4DebugObjectViewer::viewClick(r4::ui::Context &gui, r4::ui::Rect area) {
    const float still = 3.0f;
    const bool down = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;
    if (down && !this->mouse_down_) {
        this->press_in_view_ = gui.hovered(area);
        this->press_x_ = gui.mouseX();
        this->press_y_ = gui.mouseY();
    }
    const bool released = !down && this->mouse_down_ && this->press_in_view_;
    this->mouse_down_ = down;
    if (!released) {
        return;
    }
    if (std::abs(gui.mouseX() - this->press_x_) < still && std::abs(gui.mouseY() - this->press_y_) < still) {
        this->pickFace(gui.mouseX(), gui.mouseY());
    }
}

void R4DebugObjectViewer::pickFace(float x, float y) {
    this->faces_under_click_.clear();
    this->face_selected_ = false;
    if (!this->model_) {
        return;
    }
    const r4::Vec4 far_point = glm::inverse(this->camera_.projection * this->camera_.view) * r4::Vec4((x - this->image_x_) / this->image_width_ * 2.0f - 1.0f, 1.0f - y / this->window_height_ * 2.0f, 1.0f, 1.0f);
    const r4::Vec3 through(far_point.x / far_point.w, far_point.y / far_point.w, far_point.z / far_point.w);
    const float reach = r4::length(this->camera_.position - this->bounds_.center) + this->bounds_.radius * 2.0f;
    const r4::scene::Segment segment = r4::scene::ray(this->camera_.position, through - this->camera_.position, reach);
    const size_t node = this->shownNode();
    for (const r4::scene::Hit &hit : r4::scene::intersectAll(*this->model_nodes_[node], segment, 0xffffffffu, r4::scene::Faces::SHOWN)) {
        const int mesh = this->model_->nodes[node].meshes[(size_t)hit.drawable];
        const r4bridge::FaceSource face = this->face_sources_[(size_t)mesh][hit.triangle];
        if (std::find(this->faces_under_click_.begin(), this->faces_under_click_.end(), face) == this->faces_under_click_.end()) {
            this->faces_under_click_.push_back(face);
        }
    }
    if (!this->faces_under_click_.empty()) {
        this->selectFace(this->faces_under_click_.front());
    }
}

void R4DebugObjectViewer::selectFace(const r4bridge::FaceSource &face) {
    this->selected_face_ = face;
    this->face_selected_ = true;
    this->open_face_ = true;
    printf("R4DebugObjectViewer: polygon of %s\n", this->objects_[(size_t)this->current_].label.c_str());
    for (const auto &line : this->faceRows()) {
        printf("  %s: %s\n", line.first.c_str(), line.second.c_str());
    }
}

void R4DebugObjectViewer::drawSelectedFace(r4::ui::Context &gui) {
    std::vector<uint16_t> ids;
    if (!this->face_selected_ || !this->entity_ || !this->faceVertices(this->selected_face_, ids)) {
        return;
    }
    const r4::ui::Color color = r4::ui::Color::rgb(1.0f, 0.9f, 0.2f);
    const r4::ui::Color fill = r4::ui::Color::rgb(1.0f, 0.9f, 0.2f, 0.25f);
    const r4::ui::Color normal_color = r4::ui::Color::rgb(0.3f, 1.0f, 1.0f);
    std::vector<r4::Vec2> points;
    r4::Vec3 center(0.0f, 0.0f, 0.0f);
    for (size_t k = 0; k < ids.size(); k++) {
        const r4::Vec3 from = this->vertexPosition(ids[k]);
        center += from / (float)ids.size();
        this->worldLine(gui, from, this->vertexPosition(ids[(k + 1) % ids.size()]), color, 2.5f);
        r4::Vec2 at;
        if (this->onScreen(from, at)) {
            points.push_back(at);
            gui.fillCircle(at.x, at.y, 3.5f, color);
        }
    }
    if (points.size() == ids.size()) {
        for (size_t k = 1; k + 1 < points.size(); k++) {
            gui.triangle(points[0].x, points[0].y, points[k].x, points[k].y, points[k + 1].x, points[k + 1].y, fill);
        }
        for (size_t k = 0; k < points.size(); k++) {
            this->markerLabel(gui, r4::Vec2(points[k].x + 6.0f, points[k].y - 16.0f), fmt("%zu: vertex %u", k, (unsigned)ids[k]), color);
        }
    }
    this->worldLine(gui, center, center + this->faceNormal(ids, 1, 2) * (this->bounds_.radius * 0.1f), normal_color, 2.0f);
}

std::vector<std::pair<std::string, std::string>> R4DebugObjectViewer::faceRows() const {
    std::vector<std::pair<std::string, std::string>> rows;
    std::vector<uint16_t> ids;
    if (!this->face_selected_ || !this->faceVertices(this->selected_face_, ids)) {
        return rows;
    }
    const RSEntity &entity = *this->entity_;
    const r4bridge::FaceSource &face = this->selected_face_;
    const uint8_t property = face.quad ? entity.quads[face.face]->property : entity.triangles[face.face].property;
    const uint8_t color = face.quad ? entity.quads[face.face]->color : entity.triangles[face.face].color;
    const uint8_t *flags = face.quad ? entity.quads[face.face]->flags : entity.triangles[face.face].flags;
    const uint8_t drawn = (uint8_t)(face.quad || property == RSEntity::SC_TRANSPARENT ? color - 1 : color);
    const Texel &rgb = this->paletteColor(drawn);
    rows.push_back(row("Polygon", fmt("%s %u", face.quad ? "quad" : "triangle", (unsigned)face.face)));
    rows.push_back(row("Type (property)", fmt("%d: %s", property, faceTypeName(property))));
    rows.push_back(row("Color", fmt("%d, drawn %d (R %d G %d B %d)", color, drawn, rgb.r, rgb.g, rgb.b)));
    rows.push_back(row("Flags", fmt("%d, %d, %d", flags[0], flags[1], flags[2])));
    for (const auto &attribute : entity.attrs) {
        const Attr *a = attribute.second;
        if (a != nullptr && a->id == face.face && a->type == (face.quad ? 'Q' : 'T')) {
            rows.push_back(row("ATTR", fmt("line %u, type %c, values %d and %d", (unsigned)attribute.first, a->type, a->props1, a->props2)));
        }
    }
    std::string levels;
    for (size_t level = 0; level < std::max<size_t>(1, entity.lods.size()); level++) {
        const std::vector<r4bridge::FaceSource> faces = this->facesOfLod(level);
        if (std::find(faces.begin(), faces.end(), face) != faces.end()) {
            levels += (levels.empty() ? "" : ", ") + std::to_string(level);
        }
    }
    rows.push_back(row("In the LODs", fmt("%s (shown: %d)", levels.empty() ? "none" : levels.c_str(), this->shownLod())));
    for (size_t k = 0; k < ids.size(); k++) {
        const Point3D &v = entity.vertices[ids[k]];
        rows.push_back(row(fmt("%zu: vertex %u", k, (unsigned)ids[k]), fmt("X %.3f  Y %.3f  Z %.3f", v.x, v.y, v.z)));
    }
    const r4::Vec3 normal = this->faceNormal(ids, 1, 2);
    rows.push_back(row("Normal", fmt("X %.3f  Y %.3f  Z %.3f", normal.x, normal.z, -normal.y)));
    float surface = 0.0f;
    for (size_t k = 1; k + 1 < ids.size(); k++) {
        const r4::Vec3 origin = this->vertexPosition(ids[0]);
        surface += r4::length(r4::cross(this->vertexPosition(ids[k]) - origin, this->vertexPosition(ids[k + 1]) - origin)) * 0.5f;
    }
    rows.push_back(row("Surface", fmt("%.3f m2", surface)));
    if (face.quad) {
        const float cosine = std::clamp(r4::dot(normal, this->faceNormal(ids, 2, 3)), -1.0f, 1.0f);
        rows.push_back(row("Fold of the quad", fmt("%.1f degrees", std::acos(cosine) * 180.0f / 3.14159265f)));
    }
    if (!face.quad) {
        for (const uvxyEntry &uv : entity.uvs) {
            if (uv.triangleID == face.face) {
                rows.push_back(row("Texture", this->textureText(uv.textureID, uv.uvs, 3)));
            }
        }
    } else {
        for (const qmapuvxyEntry *uv : entity.qmapuvs) {
            if (uv != nullptr && uv->triangleID == face.face) {
                rows.push_back(row("Texture", this->textureText(uv->textureID, uv->uvs, 4)));
            }
        }
    }
    const size_t node = this->shownNode();
    for (int mesh : this->model_->nodes[node].meshes) {
        const std::vector<r4bridge::FaceSource> &sources = this->face_sources_[(size_t)mesh];
        if (std::find(sources.begin(), sources.end(), face) != sources.end()) {
            rows.push_back(row("Drawn by", this->model_->meshes[(size_t)mesh].name));
        }
    }
    return rows;
}

std::string R4DebugObjectViewer::textureText(uint16_t texture, const UV *uvs, int count) const {
    std::string text;
    if (texture < this->entity_->images.size() && this->entity_->images[texture] != nullptr) {
        const RSImage *image = this->entity_->images[texture];
        text = fmt("%u %s %dx%d, uv", (unsigned)texture, image->name, (int)image->width, (int)image->height);
    } else {
        text = fmt("%u (no image), uv", (unsigned)texture);
    }
    for (int k = 0; k < count; k++) {
        text += fmt(" (%d, %d)", uvs[k].u, uvs[k].v);
    }
    return text;
}

const Texel &R4DebugObjectViewer::paletteColor(uint8_t index) const {
    return const_cast<RSPalette &>(this->palette_).GetColorPalette()->colors[index];
}

void R4DebugObjectViewer::facePanel(r4::ui::Context &gui) {
    const std::vector<std::pair<std::string, std::string>> rows = this->faceRows();
    if (rows.empty()) {
        gui.message("Click on the object to select a polygon.");
        return;
    }
    const float swatch_height = 18.0f;
    const bool quad = this->selected_face_.quad;
    const uint16_t face = this->selected_face_.face;
    const uint8_t property = quad ? this->entity_->quads[face]->property : this->entity_->triangles[face].property;
    const uint8_t color = quad ? this->entity_->quads[face]->color : this->entity_->triangles[face].color;
    const Texel &rgb = this->paletteColor((uint8_t)(quad || property == RSEntity::SC_TRANSPARENT ? color - 1 : color));
    gui.fill(gui.next(swatch_height), r4::ui::Color{ rgb.r, rgb.g, rgb.b, 255 });
    gui.table(rows);
    if (gui.button("Copy the Information")) {
        std::string text = "Object " + this->objects_[(size_t)this->current_].label + "\n";
        for (const auto &line : rows) {
            text += line.first + ": " + line.second + "\n";
        }
        SDL_SetClipboardText(text.c_str());
    }
    for (const uvxyEntry &uv : this->entity_->uvs) {
        if (!quad && uv.triangleID == face) {
            this->faceTexture(gui, uv.textureID);
        }
    }
    for (const qmapuvxyEntry *uv : this->entity_->qmapuvs) {
        if (quad && uv != nullptr && uv->triangleID == face) {
            this->faceTexture(gui, uv->textureID);
        }
    }
    if (this->faces_under_click_.size() > 1) {
        gui.label("Polygons under the click, from the nearest", r4::ui::Font::SMALL);
        const std::vector<r4bridge::FaceSource> faces = this->faces_under_click_;
        for (const r4bridge::FaceSource &other : faces) {
            if (gui.selectable(fmt("%s %u", other.quad ? "quad" : "triangle", (unsigned)other.face).c_str(), other == this->selected_face_)) {
                this->selectFace(other);
            }
        }
    }
}

void R4DebugObjectViewer::faceTexture(r4::ui::Context &gui, uint16_t texture) {
    if (texture >= this->entity_->images.size() || this->entity_->images[texture] == nullptr) {
        return;
    }
    const std::string name = this->entity_->images[texture]->name;
    for (const Thumb &thumb : this->thumbs_) {
        if (thumb.name == name) {
            gui.image(thumb.texture, (float)thumb.width / (float)thumb.height, 120.0f);
            return;
        }
    }
}

void R4DebugObjectViewer::drawMarkers(r4::ui::Context &gui) {
    this->drawTurretArcs(gui);
    this->drawSelectedFace(gui);
}

void R4DebugObjectViewer::listRows(r4::ui::Context &gui) {
    if (this->objects_.empty()) {
        gui.message("No object (OBJECTS\\*.IFF) in the TRE files.");
        return;
    }
    gui.message(fmt("%d / %d   %s", this->current_ + 1, (int)this->objects_.size(), this->objects_[this->current_].label.c_str()).c_str());
    gui.columns(2);
    const int n = (int)this->objects_.size();
    if (gui.button("< Previous")) {
        this->request_object_ = (this->current_ + n - 1) % n;
    }
    if (gui.button("Next >")) {
        this->request_object_ = (this->current_ + 1) % n;
    }
    gui.columns(1);
    gui.beginBox("object_list");
    for (int i = 0; i < n; i++) {
        r4::ui::Context::TreeRow r;
        r.id = &this->objects_[i];
        r.label = this->objects_[i].label.c_str();
        r.selected = i == this->current_;
        bool open = false;
        bool visible = true;
        if (gui.treeRow(r, open, visible) && i != this->current_) {
            this->request_object_ = i;
        }
    }
    gui.endBox();
}

void R4DebugObjectViewer::renderToggles(r4::ui::Context &gui) {
    gui.toggle("Polygon Edges", this->show_edges_);
    if (gui.toggle("Light Edges", this->light_edges_)) {
        this->request_reload_ = true;
    }
    gui.toggle("Face Normals", this->show_face_normals_);
    gui.toggle("Vertex Normals", this->show_vertex_normals_);
}

void R4DebugObjectViewer::lightControls(r4::ui::Context &gui) {
    bool relit = gui.slider("Ambient", this->lighting_.ambient, 0, 1);
    relit |= gui.slider("Light", this->lighting_.light, 0, 1);
    if (relit) {
        this->request_reload_ = true;
    }
}

void R4DebugObjectViewer::distanceSlider(r4::ui::Context &gui) {
    gui.slider("Distance", this->distance_, this->bounds_.radius * 0.2f, this->bounds_.radius * 400, "%.0f", true);
}

void R4DebugObjectViewer::sections(r4::ui::Context &gui) {
    if (!this->turrets_.empty() && gui.section(fmt("Turrets (%zu)", this->turrets_.size()).c_str(), this->open_turrets_)) {
        this->turretPanel(gui);
    }
    if (this->entity_ && gui.section("Polygon", this->open_face_)) {
        this->facePanel(gui);
    }
    if (this->entity_ && gui.section("Object", this->open_object_)) {
        const ObjectEntry &o = this->objects_[this->current_];
        const float eye_distance = r4::length(this->orbit_.eye() - this->bounds_.center);
        const int shown_lod = this->shownLod();
        std::vector<std::pair<std::string, std::string>> rows;
        rows.push_back(row("File", fmt("%s, %u bytes", o.label.c_str(), (unsigned)o.entry->size)));
        rows.push_back(row("Vertices", fmt("%zu", this->entity_->vertices.size())));
        rows.push_back(row("Triangles / quads", fmt("%zu / %zu", this->entity_->triangles.size(), this->entity_->quads.size())));
        rows.push_back(row("Textured tris / quads", fmt("%zu / %zu", this->entity_->uvs.size(), this->entity_->qmapuvs.size())));
        rows.push_back(row("Textures", fmt("%zu", this->entity_->images.size())));
        rows.push_back(row("Radius", fmt("%.1f", this->bounds_.radius)));
        rows.push_back(row("Load + convert", fmt("%.2f ms", this->load_ms_)));
        for (size_t i = 0; i < this->entity_->lods.size(); i++) {
            rows.push_back(row(fmt("LOD %zu%s", i, (int)i == shown_lod ? " (shown)" : ""), fmt("from %d, %d faces", (int)this->entity_->lods[i].dist, this->entity_->lods[i].numTriangles)));
        }
        rows.push_back(row("Eye distance x scale", fmt("%.0f", eye_distance * this->renderer_->options().lodScale)));
        if (this->model_) {
            rows.push_back(row("R4nkine meshes", fmt("%zu (%zu materials)", this->model_->meshes.size(), this->model_->materials.size())));
            rows.push_back(row("R4nkine vertices", fmt("%zu (%zu triangles)", this->model_vertices_, this->model_triangles_)));
        }
        gui.table(rows);
    }
    if (gui.section(fmt("Textures (%zu)", this->thumbs_.size()).c_str(), this->open_textures_)) {
        for (const Thumb &t : this->thumbs_) {
            std::string frames = t.frames > 1 ? fmt(", %d frames", t.frames) : "";
            gui.label(fmt("%s  %dx%d%s", t.name.c_str(), t.width, t.height, frames.c_str()).c_str(), r4::ui::Font::SMALL);
            gui.image(t.texture, (float)t.width / t.height, 80);
        }
    }
    this->animationPanel(gui);
}
