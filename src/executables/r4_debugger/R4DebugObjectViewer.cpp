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
#include "../../pacific_strike/PSGameFlowParser.h"
#include "../../wings_of_glory/WOGGameFlowParser.h"
#include "R4DebugGame.h"
#include "TerrainDiag.h"

#include "r4/axes.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace {

const float kForestDensity[] = {
    0.0f,
    0.4f,
    1.0f,
    2.5f,
};
const float kShadowRanges[] = {
    0.0f,
    500.0f,
    2000.0f,
    10000.0f,
    50000.0f,
};
const float kAniso[] = {
    1.0f,
    2.0f,
    4.0f,
    8.0f,
    16.0f,
};
constexpr size_t kHistory = 240;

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

template <typename... Names>
std::vector<std::string> names(Names... values) {
    std::vector<std::string> out;
    const char *list[] = { values... };
    for (const char *name : list) {
        out.push_back(name);
    }
    return out;
}

std::pair<std::string, std::string> row(const std::string &name, const std::string &value) {
    return std::make_pair(name, value);
}

void push(std::deque<float> &values, double v) {
    values.push_back((float)v);
    while (values.size() > kHistory) {
        values.pop_front();
    }
}

// the last frames, at the scale of their peak
void plot(r4::ui::Context &gui, const std::deque<float> &values, float minScale, r4::ui::Color color, const char *name) {
    float buf[kHistory] = {};
    const size_t n = values.size();
    float sum = 0;
    float peak = 0;
    for (size_t i = 0; i < n; i++) {
        buf[kHistory - n + i] = values[i];
        sum += values[i];
        peak = std::max(peak, values[i]);
    }
    float scale = minScale;
    while (scale < peak * 1.1f) {
        scale *= 2;
    }
    gui.plot(buf, (int)kHistory, scale, color, fmt("%s %.2f ms", name, n ? sum / n : 0.0f).c_str());
}

bool byLabel(const std::pair<std::string, TreEntry *> &a, const std::pair<std::string, TreEntry *> &b) {
    return a.first < b.first;
}

// the box of a node in the space of its parent: the boxes of its meshes, the spheres of its instancers
r4::Box boxOf(r4::scene::Node &n) {
    r4::Box box;
    if (n.type() == r4::scene::NodeType::INSTANCER) {
        const r4::Sphere &s = n.bounds();
        if (!s.empty()) {
            box.extend(s.center - r4::Vec3(s.radius));
            box.extend(s.center + r4::Vec3(s.radius));
        }
        return box;
    }
    r4::Box local;
    if (n.type() == r4::scene::NodeType::GEODE || n.type() == r4::scene::NodeType::BILLBOARD) {
        for (const r4::scene::Drawable &d : static_cast<r4::scene::Geode &>(n).drawables()) {
            if (d.mesh && !d.mesh->box.empty()) {
                local.extend(d.mesh->box);
            }
        }
    }
    for (const r4::scene::NodePtr &c : n.children()) {
        r4::Box child = boxOf(*c);
        if (!child.empty()) {
            local.extend(child);
        }
    }
    if (local.empty()) {
        return box;
    }
    for (int k = 0; k < 8; k++) {
        r4::Vec3 corner(k & 1 ? local.max.x : local.min.x, k & 2 ? local.max.y : local.min.y, k & 4 ? local.max.z : local.min.z);
        box.extend(r4::transformPoint(n.matrix(), corner));
    }
    return box;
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

// a point of a circle of radius 1 about an axis
r4::Vec3 circlePoint(int axis, int k, int n) {
    const float turn = 2 * std::acos(-1.0f);
    const float c = std::cos(turn * k / n);
    const float s = std::sin(turn * k / n);
    if (axis == 0) {
        return r4::Vec3(0, c, s);
    }
    if (axis == 1) {
        return r4::Vec3(c, 0, s);
    }
    return r4::Vec3(c, s, 0);
}

const char *typeTag(r4::scene::NodeType t) {
    switch (t) {
    case r4::scene::NodeType::GROUP:
        return "GRP";
    case r4::scene::NodeType::GEODE:
        return "GEO";
    case r4::scene::NodeType::SWITCH:
        return "SW";
    case r4::scene::NodeType::LOD:
        return "LOD";
    case r4::scene::NodeType::BILLBOARD:
        return "BB";
    case r4::scene::NodeType::INSTANCER:
        return "INST";
    case r4::scene::NodeType::TRIGGER:
        return "TRIG";
    }
    return "?";
}

r4::ui::Color typeColor(r4::scene::NodeType t) {
    switch (t) {
    case r4::scene::NodeType::GEODE:
        return r4::ui::Color::rgb(0.55f, 0.85f, 0.55f);
    case r4::scene::NodeType::SWITCH:
        return r4::ui::Color::rgb(0.95f, 0.75f, 0.4f);
    case r4::scene::NodeType::LOD:
        return r4::ui::Color::rgb(0.6f, 0.75f, 1.0f);
    default:
        return r4::ui::Color::rgb(0.85f, 0.85f, 0.85f);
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
    this->world_.reset();
    this->top_.reset();
    this->root_.reset();
    this->selection_.reset();
    this->selection_sphere_.reset();
    this->selection_box_.reset();
    this->renderer_.reset();
    this->device_->endHostInterop();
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

void R4DebugObjectViewer::init(void) {
    R4Screen *screen = R4Screen::current();
    if (screen == nullptr || !screen->hasDevice()) {
        printf("R4DebugObjectViewer: no device of R4nkine\n");
        return;
    }
    this->device_ = &screen->device();
    AssetManager &assets = AssetManager::getInstance();
    Config &config = Config::getInstance();
    TreEntry *paletteEntry = assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (paletteEntry == nullptr) {
        printf("R4DebugObjectViewer: no PALETTE.IFF in the TRE files\n");
        this->device_ = nullptr;
        return;
    }
    this->palette_.initFromFileRam(paletteEntry->data, paletteEntry->size);
    this->game_tres_ = assets.tres.size();
    this->listObjects();
    // the missions of the game flow of the game loaded, read by the parsers of the game (game flow, missions, terrains)
    R4DebugGame *engine = R4DebugGame::current();
    const R4DebugGame::Game game = engine != nullptr ? engine->game() : R4DebugGame::Game::STRIKE_COMMANDER;
    TreEntry *gameflow_entry = assets.GetEntryByName(assets.gameflow_filename);
    if (gameflow_entry == nullptr) {
        printf("R4DebugObjectViewer: no game flow %s, no mission\n", assets.gameflow_filename.c_str());
    } else if (game == R4DebugGame::Game::PACIFIC_STRIKE) {
        PSGameFlowParser gameflow;
        gameflow.InitFromRam(gameflow_entry->data, gameflow_entry->size);
        this->worlds_ = listWorlds(assets, "./", WorldFormat::PACIFIC_STRIKE, gameflow);
    } else if (game == R4DebugGame::Game::WINGS_OF_GLORY) {
        WOGGameFlowParser gameflow;
        gameflow.InitFromRam(gameflow_entry->data, gameflow_entry->size);
        this->worlds_ = listWorlds(assets, "./", WorldFormat::WINGS_OF_GLORY, gameflow);
    } else {
        RSGameFlow gameflow;
        gameflow.InitFromRam(gameflow_entry->data, gameflow_entry->size);
        this->worlds_ = listWorlds(assets, "./", WorldFormat::STRIKE_COMMANDER, gameflow);
    }
    printf("R4DebugObjectViewer: %zu objects, %zu missions or worlds with their terrain\n", this->objects_.size(), this->worlds_.size());
    this->device_->beginHostInterop();
    R4Screen::countInterop();
    this->renderer_ = std::make_unique<r4::render::Renderer>(*this->device_);
    r4::render::Environment &env = this->renderer_->environment();
    env.clearColor = r4::Vec4(this->sky_, 1.0f);
    env.lightDirection = r4::normalize(r4::Vec3(0.3f, 0.5f, -0.8f));
    this->sun_heading_ = r4::axes::headingOf(-env.lightDirection);
    this->sun_elevation_ = r4::axes::pitchOf(-env.lightDirection);
    this->flat_ = !config.getBool("Game", "object_gouraud", true) || config.getBool("Game", "terrain_flat", false);
    this->renderer_->options().rampGouraud = this->gouraud_by_vertex_;
    this->renderer_->options().flatShading = this->flat_;
    this->makeSelectionMarkers();
    this->top_ = r4::scene::make<r4::scene::Group>();
    this->top_->setName("view");
    this->world_ = std::make_unique<WorldScene>(assets, this->palette_, *this->renderer_);
    this->world_->setForestDensity(kForestDensity[this->forests_]);
    this->world_->setForestMode((r4bridge::ForestMode)this->woods_);
    int start = 0;
    for (size_t i = 0; i < this->objects_.size(); i++) {
        if (this->objects_[i].label == "F-16DES") {
            start = (int)i;
        }
    }
    if (!this->objects_.empty()) {
        this->selectObject(start);
    }
    this->device_->endHostInterop();
    this->orbit_.setAngles(-140, 20, 0);
    this->last_frame_ = SDL_GetPerformanceCounter();
}

// the culling sphere (a circle about each axis, of radius 1) and the bounding box (the unit cube) of the selected node
void R4DebugObjectViewer::makeSelectionMarkers() {
    r4::assets::Material material;
    material.name = "selection";
    material.shading = r4::assets::Shading::UNLIT;
    material.vertexColors = true;
    material.castShadows = false;
    r4::assets::Mesh circles;
    circles.name = "culling sphere";
    circles.primitive = r4::assets::Primitive::LINES;
    const int n = 64;
    for (int axis = 0; axis < 3; axis++) {
        for (int i = 0; i < n; i++) {
            addLine(circles, circlePoint(axis, i, n), circlePoint(axis, i + 1, n), 0xff20e0ffu);
        }
    }
    circles.computeBounds();
    r4::assets::Mesh cube;
    cube.name = "bounding box";
    cube.primitive = r4::assets::Primitive::LINES;
    for (int k = 0; k < 8; k++) {
        for (int axis = 0; axis < 3; axis++) {
            int other = k | 1 << axis;
            if (other != k) {
                r4::Vec3 a((float)(k & 1), (float)(k >> 1 & 1), (float)(k >> 2 & 1));
                r4::Vec3 b((float)(other & 1), (float)(other >> 1 & 1), (float)(other >> 2 & 1));
                addLine(cube, a, b, 0xffff40ffu);
            }
        }
    }
    cube.computeBounds();
    this->selection_sphere_ = r4::scene::make<r4::scene::Geode>();
    this->selection_sphere_->setName("culling sphere");
    this->selection_sphere_->addDrawable({ this->renderer_->uploadMesh(circles),
                                           this->renderer_->createMaterial(material) });
    this->selection_box_ = r4::scene::make<r4::scene::Geode>();
    this->selection_box_->setName("bounding box");
    this->selection_box_->addDrawable({ this->renderer_->uploadMesh(cube),
                                        this->renderer_->createMaterial(material) });
    this->selection_ = r4::scene::make<r4::scene::Group>();
    this->selection_->setName("selection");
    this->selection_->addChild(this->selection_sphere_);
    this->selection_->addChild(this->selection_box_);
    this->selection_->setMask(0);
}

void R4DebugObjectViewer::resetGraph() {
    this->graph_.open.clear();
    this->graph_.hiddenMasks.clear();
    this->graph_.selected = nullptr;
    this->graph_.selectedParent = r4::Mat4(1.0f);
}

void R4DebugObjectViewer::loadObject(int index) {
    const ObjectEntry &o = this->objects_[index];
    Uint64 t0 = SDL_GetPerformanceCounter();
    this->entity_ = std::make_unique<RSEntity>();
    this->entity_->InitFromRAM(o.entry->data, o.entry->size, o.label);
    this->model_ = r4bridge::toModel(this->entity_.get(), *this->palette_.GetColorPalette(), this->palette_.ranges, this->lighting_);
    auto group = r4::scene::make<r4::scene::Group>();
    if (this->model_) {
        group->addChild(this->renderer_->upload(*this->model_));
    }
    this->root_ = group;
    this->load_ms_ = (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency();
    this->bounds_ = this->root_->bounds();
    if (this->bounds_.radius <= 0) {
        this->bounds_.radius = 1;
    }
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

void R4DebugObjectViewer::selectObject(int index) {
    this->resetGraph();
    this->current_ = index;
    this->loadObject(index);
    this->target_ = this->bounds_.center;
    this->distance_ = this->bounds_.radius * 3;
}

r4::Vec3 R4DebugObjectViewer::sunTowards() const {
    const float h = r4::radians(this->sun_heading_);
    const float el = r4::radians(this->sun_elevation_);
    return r4::axes::kRight * (-std::sin(h) * std::cos(el)) + r4::axes::kForward * (std::cos(h) * std::cos(el)) + r4::axes::kUp * std::sin(el);
}

void R4DebugObjectViewer::sunFrom(r4::Vec3 towards) {
    this->sun_heading_ = r4::axes::headingOf(towards);
    this->sun_elevation_ = r4::axes::pitchOf(towards);
}

float R4DebugObjectViewer::relief() const {
    return (float)(1 << this->relief_choice_);
}

void R4DebugObjectViewer::loadWorld(int index) {
    this->current_world_ = index;
    this->world_error_.clear();
    if (!this->world_->load(this->worlds_[index], this->world_error_)) {
        printf("R4DebugObjectViewer: %s\n", this->world_error_.c_str());
    }
    this->world_->showTerrain(this->show_terrain_);
    this->world_->showMapObjects(this->show_map_objects_);
    this->world_->showParts(this->show_parts_);
    this->world_->showOverlays(this->show_overlays_);
    this->world_->setOnGround(this->on_ground_);
    this->world_->showForests(this->show_forests_);
    this->world_->showBuildings(this->show_buildings_);
    if (this->world_->hasLight) {
        this->sunFrom(this->world_->lightTowards);
    }
    if (this->world_->terrainLightDynamic() != this->dynamic_terrain_light_ || this->world_->terrainRelief() != this->relief()) {
        this->world_->setTerrainLight(this->dynamic_terrain_light_, this->relief());
    }
    this->show_scenes_.assign(this->world_->scenes().size() + 1, true);
    this->show_scenes_.back() = false;
    this->resetGraph();
    printf("R4DebugObjectViewer: %s: %zu terrain triangles, %zu map objects, %zu parts, %zu buildings, %zu trees, %.0f ms\n", this->worlds_[index].label.c_str(), this->world_->terrainTriangles, this->world_->mapObjects().size(), this->world_->parts().size(), this->world_->buildings, this->world_->forestTrees, this->world_->loadMs);
}

void R4DebugObjectViewer::selectWorld(int index) {
    this->loadWorld(index);
    if (this->world_->parts().empty()) {
        r4::Sphere b = this->world_->mapBounds();
        this->target_ = b.center;
        this->distance_ = b.radius * 1.6f;
    } else {
        this->target_ = this->world_->start;
        this->distance_ = 3000;
    }
    this->orbit_.setAngles(-140, 25, 0);
}

// in the frame, in the GL state of R4nkine: the GPU objects are made and destroyed here
void R4DebugObjectViewer::applyRequests() {
    if (this->request_object_ >= 0) {
        this->selectObject(this->request_object_);
        this->request_object_ = -1;
    }
    if (this->request_world_ >= 0) {
        this->selectWorld(this->request_world_);
        this->request_world_ = -1;
    }
    if (this->request_reload_) {
        this->request_reload_ = false;
        if (this->mode_ == 1 && this->current_world_ >= 0) {
            this->loadWorld(this->current_world_);
        } else if (this->current_ >= 0) {
            this->loadObject(this->current_);
        }
    }
    if (this->request_diag_) {
        this->request_diag_ = false;
        std::string error;
        if (terrainDiagnostic(this->world_->area(), *this->palette_.GetColorPalette(), this->palette_.ranges, "terrain_diag", error)) {
            this->diag_status_ = "terrain diagnostic written in terrain_diag";
        } else {
            this->diag_status_ = "diagnostic: " + error;
        }
        printf("R4DebugObjectViewer: %s\n", this->diag_status_.c_str());
    }
}

// the keys of the view: the objects with the arrows, the moves in a mission
void R4DebugObjectViewer::navigate(float seconds) {
    const Uint8 *keys = SDL_GetKeyboardState(nullptr);
    if (this->mode_ == 0 && !this->objects_.empty()) {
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
        return;
    }
    if (this->mode_ != 1 || this->current_world_ < 0) {
        return;
    }
    float fwd = (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN] ? 1.0f : 0.0f);
    float side = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT] ? 1.0f : 0.0f);
    float turn = (keys[SDL_SCANCODE_Q] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_E] ? 1.0f : 0.0f);
    float zoom = (keys[SDL_SCANCODE_F] ? 1.0f : 0.0f) - (keys[SDL_SCANCODE_R] ? 1.0f : 0.0f);
    bool fast = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
    if (fwd != 0 || side != 0) {
        r4::Vec3 f = this->orbit_.forward();
        r4::Vec3 r = this->orbit_.right();
        f -= r4::axes::kUp * r4::axes::heightOf(f);
        r -= r4::axes::kUp * r4::axes::heightOf(r);
        if (r4::length(f) > 1e-4f) {
            f = r4::normalize(f);
        }
        if (r4::length(r) > 1e-4f) {
            r = r4::normalize(r);
        }
        float speed = std::max(50.0f, this->distance_) * (fast ? 3.0f : 0.8f);
        this->target_ += (f * fwd + r * side) * (speed * seconds);
    }
    if (turn != 0) {
        float h;
        float p;
        float rl;
        this->orbit_.angles(h, p, rl);
        this->orbit_.setAngles(h + turn * 60 * seconds, p, rl);
    }
    if (zoom != 0) {
        this->distance_ *= std::exp(zoom * seconds * (fast ? 2.5f : 1.2f));
    }
    float ground = 0;
    if (this->follow_ground_ && this->world_->groundHeight(this->target_, ground)) {
        this->target_ = this->target_ - r4::axes::kUp * r4::axes::heightOf(this->target_) + r4::axes::kUp * ground;
    }
}

void R4DebugObjectViewer::runFrame(void) {
    if (this->device_ == nullptr) {
        VGA.activate();
        VGA.getFrameBuffer()->fillWithColor(0);
        VGA.vSync();
        return;
    }
    const Uint64 now = SDL_GetPerformanceCounter();
    push(this->frame_ms_, (now - this->last_frame_) * 1000.0 / SDL_GetPerformanceFrequency());
    this->last_frame_ = now;
    const float seconds = std::min(0.1f, this->frame_ms_.back() / 1000.0f);
    this->navigate(seconds);
    this->device_->beginHostInterop();
    R4Screen::countInterop();
    this->applyRequests();
    this->render();
    this->device_->endHostInterop();
}

void R4DebugObjectViewer::render() {
    R4Screen *screen = R4Screen::current();
    int width = 0;
    int height = 0;
    screen->sceneSize(width, height);
    r4::render::Environment &env = this->renderer_->environment();
    env.clearColor = r4::Vec4(this->sky_, 1.0f);
    this->orbit_.target = this->target_;
    this->orbit_.distance = this->distance_;
    const bool show_world = this->mode_ == 1 && this->current_world_ >= 0;
    const float aspect = height > 0 ? (float)width / height : 1;
    if (show_world) {
        float fog_end = std::max(this->fog_end_km_, this->fog_start_km_ + 1) * 1000.0f;
        env.fog = this->fog_;
        env.fogColor = r4::Vec3(env.clearColor.x, env.clearColor.y, env.clearColor.z);
        env.fogStart = this->distance_ + this->fog_start_km_ * 1000.0f;
        env.fogEnd = this->distance_ + fog_end;
        float far_plane = this->fog_ ? env.fogEnd * 1.05f : this->distance_ + 1500000.0f;
        this->orbit_.apply(this->camera_, 45, aspect, std::max(1.0f, this->distance_ * 0.01f), far_plane);
    } else {
        env.fog = false;
        this->orbit_.apply(this->camera_, 45, aspect, this->distance_ * 0.01f, this->distance_ + this->bounds_.radius * 400);
    }
    env.lightDirection = -this->sunTowards();
    r4::render::RenderOptions &options = this->renderer_->options();
    options.clear = true;
    options.shadows = this->shadows_;
    options.shadowMask = this->tree_shadows_ ? 0xffffffffu : ~WorldScene::kForestMask;
    options.shadowDistance = this->shadow_range_ > 0 ? kShadowRanges[this->shadow_range_] : std::max(this->distance_ * 3, 100.0f);
    options.shadowCasterReach = show_world ? 8000.0f : std::max(this->distance_ * 2, this->bounds_.radius * 4);
    this->renderer_->setWireframe(this->wireframe_);
    env.time = SDL_GetTicks() / 1000.0f;
    r4::scene::NodePtr shown = show_world ? this->world_->root() : this->root_;
    if (!shown) {
        return;
    }
    if (this->top_->children().size() != 2 || this->top_->children()[0] != shown) {
        this->top_->removeAllChildren();
        this->top_->addChild(shown);
        this->top_->addChild(this->selection_);
    }
    if (this->graph_.selected && this->show_graph_) {
        auto *selected = const_cast<r4::scene::Node *>(this->graph_.selected);
        const r4::Sphere s = selected->bounds();
        this->selection_sphere_->setMatrix(this->graph_.selectedParent * r4::translate(s.center) * r4::scale(r4::Vec3(std::max(s.radius, 1e-3f))));
        r4::Box b = boxOf(*selected);
        if (b.empty()) {
            b.extend(s.center);
        }
        this->selection_box_->setMatrix(this->graph_.selectedParent * r4::translate(b.min) * r4::scale(r4::max(b.max - b.min, r4::Vec3(1e-3f))));
        this->selection_->setMask(~0u);
    } else {
        this->selection_->setMask(0);
    }
    this->renderer_->setTarget(screen->sceneTarget());
    this->renderer_->render(*this->top_, this->camera_, 0, 0, width, height);
    this->renderer_->setTarget({});
    const r4::render::RenderStats &st = this->renderer_->stats();
    push(this->cull_ms_, st.cullMs);
    push(this->draw_ms_, st.drawMs);
}

void R4DebugObjectViewer::debugMenus(r4::ui::Context &gui) {
}

std::string R4DebugObjectViewer::debugStatus() {
    if (this->mode_ == 1 && this->current_world_ >= 0) {
        return "Object Viewer: " + this->worlds_[this->current_world_].label;
    }
    if (this->current_ >= 0) {
        return "Object Viewer: " + this->objects_[this->current_].label;
    }
    return "Object Viewer";
}

void R4DebugObjectViewer::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    if (this->device_ == nullptr) {
        gui.beginPanel("objects", rect(windows.x, windows.y, 300, 80), "Object Viewer");
        gui.message("No device of R4nkine or no PALETTE.IFF.");
        gui.endPanel();
        return;
    }
    const float list_width = 230;
    this->listPanel(gui, rect(windows.x, windows.y, list_width, windows.h));
    this->viewControls(gui, rect(windows.x + list_width, windows.y, windows.w - list_width, windows.h));
    this->viewPanel(gui, side);
}

// the mouse on the view, between the panels: the left button turns, Shift + the left button moves, the wheel zooms
void R4DebugObjectViewer::viewControls(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginCanvas("view3d", area);
    float dx = 0;
    float dy = 0;
    if (gui.drag(this, area, dx, dy)) {
        const bool pan = (SDL_GetModState() & KMOD_SHIFT) != 0;
        if (pan) {
            float k = this->distance_ * 0.0015f;
            this->target_ += this->orbit_.right() * (-dx * k) + this->orbit_.up() * (dy * k);
        } else {
            this->orbit_.turn(dx * 0.4f, dy * 0.4f);
        }
    }
    const float notches = gui.wheel(area);
    if (notches != 0) {
        this->distance_ *= std::exp(-notches * 0.12f);
    }
    gui.endCanvas();
}

void R4DebugObjectViewer::listPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginPanel("objects", area, "Object Viewer");
    R4DebugGame *engine = R4DebugGame::current();
    if (engine != nullptr) {
        std::vector<std::string> games;
        for (int g = 0; g < R4DebugGame::GAME_COUNT; g++) {
            games.push_back(R4DebugGame::gameName(R4DebugGame::gameAt(g)));
        }
        int chosen = R4DebugGame::gameIndex(engine->game());
        if (gui.select("Game", chosen, games) && chosen >= 0) {
            engine->request(R4DebugGame::Launch::OBJECT_VIEWER, R4DebugGame::gameAt(chosen));
        }
    }
    if (gui.radio("Mode", this->mode_, names("Objects", "Missions")) && this->mode_ == 1 && this->current_world_ < 0 && !this->worlds_.empty()) {
        this->request_world_ = 0;
    }
    if (this->mode_ == 1) {
        if (this->worlds_.empty()) {
            gui.message("No mission of the game flow with its terrain.");
        } else {
            gui.message(fmt("%d / %d   %s", this->current_world_ + 1, (int)this->worlds_.size(), this->current_world_ >= 0 ? this->worlds_[this->current_world_].label.c_str() : "-").c_str());
            gui.beginBox("worlds");
            for (size_t i = 0; i < this->worlds_.size(); i++) {
                r4::ui::Context::TreeRow r;
                r.id = &this->worlds_[i];
                r.label = this->worlds_[i].label.c_str();
                r.selected = (int)i == this->current_world_;
                bool open = false;
                bool visible = true;
                if (gui.treeRow(r, open, visible) && (int)i != this->current_world_) {
                    this->request_world_ = (int)i;
                }
            }
            gui.endBox();
        }
        gui.endPanel();
        return;
    }
    if (this->objects_.empty()) {
        gui.message("No object (OBJECTS\\*.IFF) in the TRE files.");
        gui.endPanel();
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
    gui.endPanel();
}

// the lamp shows or hides the node, a click on its name chooses it; gives the node clicked
r4::scene::Node *R4DebugObjectViewer::graphRows(r4::ui::Context &gui, r4::scene::Node &n, const r4::Mat4 &parent, int depth, r4::Vec3 &center, float &radius) {
    r4::scene::Node *clicked = nullptr;
    auto it = this->graph_.open.find(&n);
    if (it == this->graph_.open.end()) {
        it = this->graph_.open.emplace(&n, depth < 2).first;
    }
    bool open = it->second;
    bool visible = this->graph_.hiddenMasks.count(&n) == 0;
    std::string label = n.name().empty() ? std::string("(") + typeTag(n.type()) + ")" : n.name();
    if (!n.children().empty()) {
        label += fmt("  [%zu]", n.children().size());
    }
    r4::ui::Context::TreeRow r;
    r.id = &n;
    r.depth = depth;
    r.label = label.c_str();
    r.tag = typeColor(n.type());
    r.tagText = typeTag(n.type());
    r.hasChildren = !n.children().empty();
    r.selected = this->graph_.selected == &n;
    bool was_visible = visible;
    if (gui.treeRow(r, open, visible)) {
        this->graph_.selected = &n;
        this->graph_.selectedParent = parent;
        clicked = &n;
        center = r4::transformPoint(parent, n.bounds().center);
        radius = n.bounds().radius;
    }
    it->second = open;
    if (visible != was_visible) {
        if (!visible) {
            this->graph_.hiddenMasks[&n] = n.mask();
            n.setMask(0);
        } else {
            n.setMask(this->graph_.hiddenMasks[&n]);
            this->graph_.hiddenMasks.erase(&n);
        }
    }
    if (open) {
        r4::Mat4 world = parent * n.matrix();
        for (const auto &c : n.children()) {
            if (r4::scene::Node *k = this->graphRows(gui, *c, world, depth + 1, center, radius)) {
                clicked = k;
            }
        }
    }
    return clicked;
}

void R4DebugObjectViewer::itemList(r4::ui::Context &gui, const std::vector<WorldScene::Item> &items) {
    for (const WorldScene::Item &it : items) {
        r4::ui::Context::TreeRow r;
        r.id = &it;
        std::string label = it.scene >= 0 ? fmt("%s  (scene %d)", it.name.c_str(), it.scene) : it.scene == -1 ? it.name + "  (no scene)"
                                                                                                              : it.name;
        r.label = label.c_str();
        r.tagText = it.found ? "" : "?";
        bool open = false;
        bool visible = true;
        if (gui.treeRow(r, open, visible)) {
            this->target_ = it.position;
            this->distance_ = std::max(it.radius * 4, 60.0f);
        }
    }
}

void R4DebugObjectViewer::viewPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    r4::render::Renderer &renderer = *this->renderer_;
    const bool in_world = this->mode_ == 1 && this->current_world_ >= 0;
    gui.beginPanel("view", area, "Object Viewer");
    if (gui.section("Scene Graph", this->show_graph_)) {
        r4::scene::NodePtr shown = in_world ? this->world_->root() : this->root_;
        if (shown) {
            r4::Vec3 center;
            float radius = 0;
            if (this->graphRows(gui, *shown, r4::Mat4(1.0f), 0, center, radius)) {
                this->target_ = center;
                this->distance_ = std::max(radius * 3, 60.0f);
            }
        }
    }
    if (gui.section("Render", this->open_render_)) {
        gui.columns(2);
        gui.toggle("Wireframe", this->wireframe_);
        gui.toggle("Textures", renderer.options().textures);
        gui.columns(1);
        if (gui.toggle("Flat Shading", this->flat_)) {
            renderer.options().flatShading = this->flat_;
            Config::getInstance().setBool("Game", "terrain_flat", this->flat_);
            if (in_world) {
                this->request_reload_ = true;
            }
        }
        if (gui.toggle("Gouraud by Vertex (as the game)", this->gouraud_by_vertex_)) {
            renderer.options().rampGouraud = this->gouraud_by_vertex_;
        }
        r4bridge::TextureQuality &tq = r4bridge::textureQuality();
        int up = (int)tq.upscale;
        bool remake = gui.menu("Texture Upscale", up, names("None (as the game)", "2xSaI", "xBR 2x", "xBR 4x"));
        tq.upscale = (r4::assets::Upscale)up;
        remake |= gui.toggle("Mipmaps", tq.mipmaps);
        int an = 0;
        while (an < 4 && kAniso[an] < renderer.options().anisotropy) {
            an++;
        }
        bool aniso_ok = this->device_->limits().maxAnisotropy > 1;
        if (gui.menu("Anisotropic Filter", an, names("Off", "2x", "4x", "8x", "16x"), aniso_ok)) {
            renderer.options().anisotropy = kAniso[an];
            remake = true;
        }
        if (remake) {
            this->request_reload_ = true;
        }
        gui.slider("LOD Scale", renderer.options().lodScale, 0.05f, 4, "%.2f", true);
        bool relit = gui.slider("Ambient", this->lighting_.ambient, 0, 1);
        relit |= gui.slider("Light", this->lighting_.light, 0, 1);
        if (relit && !in_world) {
            this->request_reload_ = true;
        }
        gui.color("Sky", this->sky_);
        gui.toggle("Fog", this->fog_);
        gui.slider("Fog Start (km)", this->fog_start_km_, 10, 600, "%.0f");
        gui.slider("Fog End (km)", this->fog_end_km_, 20, 1200, "%.0f");
        float heading;
        float pitch;
        float roll;
        this->orbit_.angles(heading, pitch, roll);
        bool turned = gui.slider("Yaw (Heading)", heading, -180, 180, "%.0f");
        turned |= gui.slider("Pitch", pitch, -89, 89, "%.0f");
        turned |= gui.slider("Roll", roll, -180, 180, "%.0f");
        if (turned) {
            this->orbit_.setAngles(heading, pitch, roll);
        }
        gui.slider("Distance", this->distance_, this->bounds_.radius * 0.2f, this->bounds_.radius * 400, "%.0f", true);
        if (gui.button("Reset View")) {
            this->orbit_.setAngles(-140, 20, 0);
            this->target_ = this->bounds_.center;
            this->distance_ = this->bounds_.radius * 3;
        }
    }
    if (gui.section("Performance", this->open_perf_)) {
        float avg = 0;
        for (float v : this->frame_ms_) {
            avg += v;
        }
        avg = this->frame_ms_.empty() ? 0 : avg / this->frame_ms_.size();
        gui.message(fmt("%.1f fps   %.2f ms per frame", avg > 0 ? 1000 / avg : 0, avg).c_str());
        plot(gui, this->frame_ms_, 16.667f, r4::ui::Color::rgb(0.4f, 1, 0.4f), "frame");
        plot(gui, this->cull_ms_, 0.25f, r4::ui::Color::rgb(0.4f, 0.8f, 1), "cull");
        plot(gui, this->draw_ms_, 0.5f, r4::ui::Color::rgb(1, 0.6f, 0.3f), "draw");
        const r4::render::RenderStats &st = renderer.stats();
        std::vector<std::pair<std::string, std::string>> rows;
        rows.push_back(row("Draw calls", fmt("%u", st.gpu.drawCalls)));
        rows.push_back(row("Triangles drawn", fmt("%u", st.gpu.triangles)));
        rows.push_back(row("Pipeline / texture changes", fmt("%u / %u", st.gpu.pipelineChanges, st.gpu.textureChanges)));
        rows.push_back(row("Items opaque / transparent", fmt("%u / %u", st.opaqueItems, st.transparentItems)));
        rows.push_back(row("Shadow casters / CPU", fmt("%u / %.2f ms", st.shadowCasters, st.shadowMs)));
        rows.push_back(row("Nodes visited / culled", fmt("%u / %u", st.nodesVisited, st.nodesCulled)));
        gui.table(rows);
    }
    if (gui.section("Sun", this->open_sun_)) {
        gui.slider("Sun Heading", this->sun_heading_, -180, 180, "%.0f");
        gui.slider("Sun Elevation", this->sun_elevation_, -10, 90, "%.0f");
        if (in_world) {
            gui.columns(2);
            if (gui.button("World's Light", this->world_->hasLight)) {
                this->sunFrom(this->world_->lightTowards);
            }
            if (gui.toggle("Lit Terrain", this->dynamic_terrain_light_)) {
                this->world_->setTerrainLight(this->dynamic_terrain_light_, this->relief());
            }
            gui.columns(1);
            if (this->dynamic_terrain_light_ && gui.menu("Relief of the Light", this->relief_choice_, names("x1 (as it is)", "x2", "x4", "x8", "x16"))) {
                this->world_->setTerrainLight(true, this->relief());
            }
            gui.label(this->dynamic_terrain_light_ ? "terrain: its ramps lit by the sun" : "terrain: the light of the data (RSArea)", r4::ui::Font::SMALL);
        }
        gui.toggle("Cast Shadows", this->shadows_);
        if (this->shadows_) {
            gui.menu("Shadow Distance", this->shadow_range_, names("Auto (the view)", "500", "2 000", "10 000", "50 000"));
            gui.toggle("Tree Shadows", this->tree_shadows_);
            gui.slider("Shadow on Unlit", renderer.options().shadowStrength, 0, 1, "%.2f");
        }
    }
    if (in_world && gui.section("Navigation", this->open_nav_)) {
        gui.message("W A S D, arrows: move\nQ E: turn   R F: in, out\nShift: faster\nview: left button turns, Shift moves");
        gui.toggle("Follow the Ground", this->follow_ground_);
        gui.columns(2);
        if (gui.button("Whole Map")) {
            r4::Sphere b = this->world_->mapBounds();
            this->target_ = b.center;
            this->distance_ = b.radius * 1.6f;
        }
        if (gui.button("Top View")) {
            float h;
            float p;
            float rl;
            this->orbit_.angles(h, p, rl);
            this->orbit_.setAngles(h, 89, 0);
        }
        gui.columns(1);
        for (const WorldScene::Item &a : this->world_->areas()) {
            if (gui.button(a.name.c_str())) {
                this->target_ = a.position;
                this->distance_ = std::max(a.radius * 2.5f, 1500.0f);
            }
        }
    }
    if (in_world) {
        WorldScene &world = *this->world_;
        if (gui.section("World", this->open_world_)) {
            gui.columns(2);
            if (gui.toggle("Terrain", this->show_terrain_)) {
                world.showTerrain(this->show_terrain_);
            }
            if (gui.toggle("Runways", this->show_overlays_)) {
                world.showOverlays(this->show_overlays_);
            }
            if (gui.toggle("Map Objects", this->show_map_objects_)) {
                world.showMapObjects(this->show_map_objects_);
            }
            if (gui.toggle("Mission Parts", this->show_parts_)) {
                world.showParts(this->show_parts_);
            }
            if (gui.toggle("Forests", this->show_forests_)) {
                world.showForests(this->show_forests_);
            }
            if (gui.toggle("Buildings", this->show_buildings_)) {
                world.showBuildings(this->show_buildings_);
            }
            if (gui.toggle("On Ground", this->on_ground_)) {
                world.setOnGround(this->on_ground_);
            }
            gui.columns(1);
            if (gui.menu("Forest Source", this->woods_, names("Green Terrain + Noise", "Woods of the Textures"))) {
                world.setForestMode((r4bridge::ForestMode)this->woods_);
            }
            if (gui.menu("Forest Density", this->forests_, names("None", "Sparse", "Normal", "Dense"))) {
                world.setForestDensity(kForestDensity[this->forests_]);
            }
            if (gui.menu("Terrain Detail", this->terrain_lod_, names("By Distance (LOD)", "Fine (400 per block)", "Medium (100)", "Coarse (25)"))) {
                world.setTerrainLod(this->terrain_lod_);
            }
            size_t missing = 0;
            for (const WorldScene::Item &it : world.parts()) {
                missing += it.found ? 0 : 1;
            }
            for (const WorldScene::Item &it : world.mapObjects()) {
                missing += it.found ? 0 : 1;
            }
            std::vector<std::pair<std::string, std::string>> rows;
            rows.push_back(row("World", world.worldName));
            rows.push_back(row("Terrain", world.terrainName));
            rows.push_back(row("Terrain blocks", fmt("%zu (a LOD each)", world.terrainBlocks)));
            rows.push_back(row("Terrain triangles (fine + skirts)", fmt("%zu", world.terrainTriangles)));
            rows.push_back(row("Terrain textures", fmt("%zu", world.terrainTextures)));
            rows.push_back(row("Runway triangles", fmt("%zu", world.overlayTriangles)));
            rows.push_back(row("Buildings", fmt("%zu", world.buildings)));
            rows.push_back(row("Trees (chunks of 2 km)", fmt("%zu (%zu)", world.forestTrees, world.forestChunks)));
            rows.push_back(row("Map objects", fmt("%zu", world.mapObjects().size())));
            rows.push_back(row("Mission parts", fmt("%zu", world.parts().size())));
            rows.push_back(row("Objects not in the TRE", fmt("%zu", missing)));
            rows.push_back(row("Light ambient / direct", fmt("%.2f / %.2f", world.lighting.ambient, world.lighting.light)));
            rows.push_back(row("Load + convert", fmt("%.0f ms", world.loadMs)));
            gui.table(rows);
            if (!this->world_error_.empty()) {
                gui.message(this->world_error_.c_str());
            }
            if (gui.button("Terrain Diagnostic (folder terrain_diag)")) {
                this->request_diag_ = true;
            }
            if (!this->diag_status_.empty()) {
                gui.message(this->diag_status_.c_str());
            }
        }
        if (!world.scenes().empty() && gui.section(fmt("Scenes (%zu)", world.scenes().size()).c_str(), this->open_scenes_)) {
            for (size_t sc = 0; sc <= world.scenes().size(); sc++) {
                bool last = sc == world.scenes().size();
                std::string label = last ? fmt("No scene (%zu)", world.partsWithoutScene) : fmt("%s (%zu)", world.scenes()[sc].label.c_str(), world.scenes()[sc].parts);
                bool on = this->show_scenes_[sc];
                if (gui.toggle(label.c_str(), on)) {
                    this->show_scenes_[sc] = on;
                    world.showScene(last ? -1 : (int)sc, on);
                }
            }
        }
        if (!world.parts().empty() && gui.section(fmt("Parts (%zu)", world.parts().size()).c_str(), this->open_parts_)) {
            this->itemList(gui, world.parts());
        }
        if (gui.section(fmt("Map Objects (%zu)", world.mapObjects().size()).c_str(), this->open_map_objects_)) {
            this->itemList(gui, world.mapObjects());
        }
    }
    if (this->mode_ == 0 && this->entity_ && gui.section("Object", this->open_object_)) {
        const ObjectEntry &o = this->objects_[this->current_];
        const float eye_distance = r4::length(this->orbit_.eye() - this->bounds_.center);
        int shown_lod = 0;
        if (this->model_ && this->model_->nodes.size() > 1 && this->model_->nodes[1].kind == r4::assets::NodeKind::LOD) {
            const std::vector<float> &ranges = this->model_->nodes[1].lodRanges;
            float d = eye_distance * renderer.options().lodScale;
            for (size_t i = 0; i + 1 < ranges.size(); i++) {
                if (d >= ranges[i] && d < ranges[i + 1]) {
                    shown_lod = (int)i;
                }
            }
        }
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
        rows.push_back(row("Eye distance x scale", fmt("%.0f", eye_distance * renderer.options().lodScale)));
        if (this->model_) {
            rows.push_back(row("R4nkine meshes", fmt("%zu (%zu materials)", this->model_->meshes.size(), this->model_->materials.size())));
            rows.push_back(row("R4nkine vertices", fmt("%zu (%zu triangles)", this->model_vertices_, this->model_triangles_)));
        }
        gui.table(rows);
    }
    if (this->mode_ == 0 && gui.section(fmt("Textures (%zu)", this->thumbs_.size()).c_str(), this->open_textures_)) {
        for (const Thumb &t : this->thumbs_) {
            std::string frames = t.frames > 1 ? fmt(", %d frames", t.frames) : "";
            gui.label(fmt("%s  %dx%d%s", t.name.c_str(), t.width, t.height, frames.c_str()).c_str(), r4::ui::Font::SMALL);
            gui.image(t.texture, (float)t.width / t.height, 80);
        }
    }
    gui.endPanel();
}
