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
#include "../../pacific_strike/PSEntity.h"
#include "r4/scene/isect.h"
#include "../../r4game/R4Renderer.h"

#include "r4/axes.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <cstdarg>
#include <set>
#include <cstdio>

namespace {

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

r4::ui::Color actorColor(const WorldScene::Item &part) {
    if (part.player) {
        return r4::ui::Color::rgb(1.0f, 1.0f, 0.3f);
    }
    if (part.friendly) {
        return r4::ui::Color::rgb(0.35f, 0.75f, 1.0f);
    }
    return r4::ui::Color::rgb(1.0f, 0.35f, 0.3f);
}

r4::ui::Color sceneColor(size_t scene, float alpha) {
    static const float colors[][3] = {
        {
            0.4f,
            1.0f,
            0.5f
        },
        {
            1.0f,
            0.55f,
            0.95f
        },
        {
            0.4f,
            0.95f,
            0.95f
        },
        {
            1.0f,
            0.65f,
            0.3f
        },
        {
            0.75f,
            0.65f,
            1.0f
        },
        {
            0.8f,
            1.0f,
            0.3f
        }
    };
    const float *color = colors[scene % (sizeof(colors) / sizeof(colors[0]))];
    return r4::ui::Color::rgb(color[0], color[1], color[2], alpha);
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
    this->world_.reset();
    this->top_.reset();
    this->root_.reset();
    this->selection_.reset();
    this->selection_sphere_.reset();
    this->selection_box_.reset();
    this->inspection_.reset();
    this->edges_.reset();
    this->face_normals_.reset();
    this->vertex_normals_.reset();
    this->model_nodes_.clear();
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
    if (R4Renderer *game_renderer = R4Renderer::current()) {
        const R4Settings &settings = game_renderer->settings();
        this->renderer_->options().lodScale = settings.lodScale;
        this->renderer_->options().anisotropy = settings.anisotropy;
        this->renderer_->options().shadowStrength = settings.shadowStrength;
        this->shadows_ = settings.shadows;
        this->tree_shadows_ = settings.treeShadows;
    }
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
    if (this->mode_ != 0 || this->animation_frames_.empty()) {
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

r4::Vec3 R4DebugObjectViewer::sunTowards() const {
    const float h = r4::radians(this->sun_heading_);
    const float el = r4::radians(this->sun_elevation_);
    return r4::axes::kRight * (-std::sin(h) * std::cos(el)) + r4::axes::kForward * (std::cos(h) * std::cos(el)) + r4::axes::kUp * std::sin(el);
}

void R4DebugObjectViewer::sunFrom(r4::Vec3 towards) {
    this->sun_heading_ = r4::axes::headingOf(towards);
    this->sun_elevation_ = r4::axes::pitchOf(towards);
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
        this->moveTarget((f * fwd + r * side) * (speed * seconds));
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
    if (this->follow_ground_ && this->world_->groundHeight(this->target_, ground) && r4::axes::heightOf(this->target_) < ground) {
        this->target_ += r4::axes::kUp * (ground - r4::axes::heightOf(this->target_));
    }
}

void R4DebugObjectViewer::moveTarget(r4::Vec3 move) {
    float before = 0.0f;
    float after = 0.0f;
    if (this->mode_ != 1 || !this->follow_ground_ || !this->world_->groundHeight(this->target_, before)) {
        this->target_ += move;
        return;
    }
    move -= r4::axes::kUp * r4::axes::heightOf(move);
    if (this->world_->groundHeight(this->target_ + move, after)) {
        move += r4::axes::kUp * (after - before);
    }
    this->target_ += move;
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
    if (this->world_->refreshArea()) {
        this->resetGraph();
    }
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
    this->updateInspection();
    if (this->top_->children().size() != 3 || this->top_->children()[0] != shown || this->top_->children()[2] != this->inspection_) {
        this->top_->removeAllChildren();
        this->top_->addChild(shown);
        this->top_->addChild(this->selection_);
        this->top_->addChild(this->inspection_);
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
    this->window_width_ = side.x + side.w;
    this->window_height_ = side.y + side.h;
    this->listPanel(gui, rect(windows.x, windows.y, list_width, windows.h));
    this->viewControls(gui, rect(windows.x + list_width, windows.y, windows.w - list_width, windows.h));
    this->viewPanel(gui, side);
}

// the mouse on the view, between the panels: the left button turns, Shift + the left button moves, the wheel zooms
bool R4DebugObjectViewer::partShown(const WorldScene::Item &part) const {
    if (!this->show_parts_) {
        return false;
    }
    if (part.player) {
        return true;
    }
    const size_t layer = part.scene >= 0 ? (size_t)part.scene : this->show_scenes_.size() - 1;
    return this->show_scenes_[layer];
}

r4::Vec4 R4DebugObjectViewer::toClip(r4::Vec3 point) const {
    return this->camera_.projection * this->camera_.view * r4::Vec4(point, 1.0f);
}

r4::Vec2 R4DebugObjectViewer::toWindow(r4::Vec4 clip) const {
    return r4::Vec2((clip.x / clip.w * 0.5f + 0.5f) * this->window_width_, (0.5f - clip.y / clip.w * 0.5f) * this->window_height_);
}

bool R4DebugObjectViewer::onScreen(r4::Vec3 point, r4::Vec2 &at) const {
    const r4::Vec4 clip = this->toClip(point);
    if (clip.w < this->camera_.znear) {
        return false;
    }
    at = this->toWindow(clip);
    return at.x > -100.0f && at.y > -100.0f && at.x < this->window_width_ + 100.0f && at.y < this->window_height_ + 100.0f;
}

void R4DebugObjectViewer::worldLine(r4::ui::Context &gui, r4::Vec3 from, r4::Vec3 to, r4::ui::Color color, float width) {
    const float nearest = this->camera_.znear;
    r4::Vec4 a = this->toClip(from);
    r4::Vec4 b = this->toClip(to);
    if (a.w < nearest && b.w < nearest) {
        return;
    }
    if (a.w < nearest) {
        a = a + (b - a) * ((nearest - a.w) / (b.w - a.w));
    } else if (b.w < nearest) {
        b = b + (a - b) * ((nearest - b.w) / (a.w - b.w));
    }
    const r4::Vec2 start = this->toWindow(a);
    const r4::Vec2 end = this->toWindow(b);
    gui.line(start.x, start.y, end.x, end.y, color, width);
}

void R4DebugObjectViewer::markerLabel(r4::ui::Context &gui, r4::Vec2 at, const std::string &text, r4::ui::Color color) {
    const r4::ui::Color shade = r4::ui::Color::rgb(0.0f, 0.0f, 0.0f, 0.65f);
    const r4::ui::Rect box = rect(at.x, at.y, gui.textWidth(text.c_str(), r4::ui::Font::SMALL) + 6.0f, 15.0f);
    for (const r4::ui::Rect &other : this->marker_labels_) {
        if (box.x < other.x + other.w && other.x < box.x + box.w && box.y < other.y + other.h && other.y < box.y + box.h) {
            return;
        }
    }
    this->marker_labels_.push_back(box);
    gui.fill(box, shade);
    gui.text(box.x + 3.0f, box.y + 1.0f, text.c_str(), color, r4::ui::Font::SMALL);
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

void R4DebugObjectViewer::updateInspection() {
    const float nearer = 0.999f;
    const bool shown = this->mode_ == 0 && this->model_;
    const int none = r4::scene::Switch::kNone;
    const int lod = shown ? this->shownLod() : 0;
    this->edges_->setValue(shown && this->show_edges_ ? lod : none);
    this->face_normals_->setValue(shown && this->show_face_normals_ ? lod : none);
    this->vertex_normals_->setValue(shown && this->show_vertex_normals_ ? lod : none);
    this->inspection_->setMatrix(r4::translate(this->camera_.position) * r4::scale(r4::Vec3(nearer)) * r4::translate(-this->camera_.position));
}

void R4DebugObjectViewer::watchClick(r4::ui::Context &gui, r4::ui::Rect area) {
    const float still = 3.0f;
    const bool down = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;
    if (down && !this->mouse_down_) {
        this->press_in_view_ = gui.hovered(area);
        this->press_x_ = gui.mouseX();
        this->press_y_ = gui.mouseY();
    }
    const bool released = !down && this->mouse_down_ && this->press_in_view_;
    this->mouse_down_ = down;
    if (this->mode_ != 0 || !released) {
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
    const r4::Vec4 far_point = glm::inverse(this->camera_.projection * this->camera_.view) * r4::Vec4(x / this->window_width_ * 2.0f - 1.0f, 1.0f - y / this->window_height_ * 2.0f, 1.0f, 1.0f);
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
    this->marker_labels_.clear();
    if (this->mode_ == 0) {
        this->drawTurretArcs(gui);
        this->drawSelectedFace(gui);
        return;
    }
    if (this->current_world_ < 0) {
        return;
    }
    if (this->show_area_markers_) {
        this->drawAreas(gui);
    }
    if (this->show_scene_markers_) {
        this->drawScenes(gui);
    }
    if (this->show_actor_markers_) {
        this->drawActors(gui);
    }
}

void R4DebugObjectViewer::drawAreas(r4::ui::Context &gui) {
    const int meridian_points = 48;
    const r4::ui::Color color = r4::ui::Color::rgb(1.0f, 0.85f, 0.2f);
    const r4::ui::Color faint = r4::ui::Color::rgb(1.0f, 0.85f, 0.2f, 0.4f);
    for (const WorldScene::AreaShape &shape : this->world_->areaShapes()) {
        const r4::Vec3 up = r4::axes::kUp * shape.height;
        const size_t count = shape.outline.size();
        const size_t posts = std::max<size_t>(1, count / 8);
        for (size_t i = 0; i < count; i++) {
            const r4::Vec3 from = shape.outline[i];
            const r4::Vec3 to = shape.outline[(i + 1) % count];
            this->worldLine(gui, from, to, color, 2.0f);
            if (shape.height > 0.0f) {
                this->worldLine(gui, from + up, to + up, faint, 1.0f);
                if (i % posts == 0) {
                    this->worldLine(gui, from, from + up, faint, 1.0f);
                }
            }
        }
        for (int i = 0; i < meridian_points && shape.sphere_radius > 0.0f; i++) {
            const float a = 2.0f * 3.14159265f * (float)i / (float)meridian_points;
            const float b = 2.0f * 3.14159265f * (float)(i + 1) / (float)meridian_points;
            const r4::Vec3 from = r4::axes::kUp * std::sin(a);
            const r4::Vec3 to = r4::axes::kUp * std::sin(b);
            this->worldLine(gui, shape.center + (r4::axes::kRight * std::cos(a) + from) * shape.sphere_radius, shape.center + (r4::axes::kRight * std::cos(b) + to) * shape.sphere_radius, faint, 1.0f);
            this->worldLine(gui, shape.center + (r4::axes::kForward * std::cos(a) + from) * shape.sphere_radius, shape.center + (r4::axes::kForward * std::cos(b) + to) * shape.sphere_radius, faint, 1.0f);
        }
        r4::Vec2 at;
        if (this->onScreen(shape.center, at)) {
            gui.line(at.x - 8.0f, at.y, at.x + 8.0f, at.y, color, 2.0f);
            gui.line(at.x, at.y - 8.0f, at.x, at.y + 8.0f, color, 2.0f);
            this->markerLabel(gui, r4::Vec2(at.x + 10.0f, at.y - 18.0f), shape.label, color);
        }
    }
}

void R4DebugObjectViewer::drawScenes(r4::ui::Context &gui) {
    const float line_height = 16.0f;
    const std::vector<WorldScene::Scene> &scenes = this->world_->scenes();
    std::map<int, int> rows;
    for (size_t s = 0; s < scenes.size(); s++) {
        if (!this->show_scenes_[s]) {
            continue;
        }
        const WorldScene::Scene &scene = scenes[s];
        const r4::ui::Color color = sceneColor(s, 1.0f);
        const r4::ui::Color link = sceneColor(s, 0.45f);
        r4::Vec3 center(0.0f, 0.0f, 0.0f);
        if (scene.area >= 0) {
            center = this->world_->areaShapes()[(size_t)scene.area].center;
        } else {
            for (const WorldScene::Item &part : this->world_->parts()) {
                if (part.scene == (int)s) {
                    center += part.position / (float)scene.parts;
                }
            }
        }
        for (const WorldScene::Item &part : this->world_->parts()) {
            if (part.scene == (int)s && this->partShown(part)) {
                this->worldLine(gui, center, part.position, link, 1.0f);
            }
        }
        r4::Vec2 at;
        if (!this->onScreen(center, at)) {
            continue;
        }
        const int row = rows[scene.area]++;
        const std::string label = fmt("Scene %zu: %zu actors%s%s", s, scene.parts, scene.area < 0 ? ", no area" : "", scene.enabled ? "" : ", disabled");
        gui.fillCircle(at.x, at.y, 4.0f, color);
        this->markerLabel(gui, r4::Vec2(at.x + 10.0f, at.y + line_height * (float)row), label, color);
    }
}

void R4DebugObjectViewer::drawActors(r4::ui::Context &gui) {
    const float reach = 9.0f;
    const WorldScene::Item *pointed = nullptr;
    for (const WorldScene::Item &part : this->world_->parts()) {
        r4::Vec2 at;
        if (!this->partShown(part) || !this->onScreen(part.position, at)) {
            continue;
        }
        this->drawActor(gui, part);
        const r4::ui::Rect box = rect(at.x - reach, at.y - reach, reach * 2.0f, reach * 2.0f);
        if (gui.clickable(&part, box)) {
            this->target_ = part.position;
            this->distance_ = std::max(part.radius * 4.0f, 60.0f);
        }
        if (gui.hovered(box)) {
            pointed = &part;
        }
    }
    if (pointed != nullptr) {
        this->drawActorDetails(gui, *pointed);
    }
}

void R4DebugObjectViewer::drawActor(r4::ui::Context &gui, const WorldScene::Item &part) {
    const r4::ui::Color black = r4::ui::Color::rgb(0.0f, 0.0f, 0.0f);
    const r4::ui::Color color = actorColor(part);
    r4::Vec2 at;
    this->onScreen(part.position, at);
    float ground = 0.0f;
    if (part.aircraft && this->world_->groundHeight(part.position, ground)) {
        const r4::Vec3 foot = part.position + r4::axes::kUp * (ground - r4::axes::heightOf(part.position));
        this->worldLine(gui, part.position, foot, color, 1.0f);
    }
    if (part.aircraft) {
        const float heading = r4::radians(part.heading);
        const r4::Vec3 nose = r4::axes::kRight * std::sin(heading) + r4::axes::kForward * std::cos(heading);
        const r4::Vec4 ahead = this->toClip(part.position + nose * std::max(1.0f, this->distance_ * 0.01f));
        r4::Vec2 direction(0.0f, -1.0f);
        if (ahead.w >= this->camera_.znear) {
            const r4::Vec2 moved = this->toWindow(ahead) - at;
            const float length = std::sqrt(moved.x * moved.x + moved.y * moved.y);
            if (length > 0.01f) {
                direction = moved / length;
            }
        }
        const r4::Vec2 across(-direction.y, direction.x);
        for (int pass = 0; pass < 2; pass++) {
            const float size = pass == 0 ? 10.0f : 7.5f;
            const r4::Vec2 tip = at + direction * (size * 1.2f);
            const r4::Vec2 left = at - direction * size * 0.8f + across * size * 0.8f;
            const r4::Vec2 right = at - direction * size * 0.8f - across * size * 0.8f;
            gui.triangle(tip.x, tip.y, left.x, left.y, right.x, right.y, pass == 0 ? black : color);
        }
    } else {
        gui.fill(rect(at.x - 6.0f, at.y - 6.0f, 12.0f, 12.0f), black);
        gui.fill(rect(at.x - 4.5f, at.y - 4.5f, 9.0f, 9.0f), color);
    }
    if (this->show_actor_names_) {
        this->markerLabel(gui, r4::Vec2(at.x + 10.0f, at.y - 7.0f), part.name, color);
    }
}

void R4DebugObjectViewer::drawActorDetails(r4::ui::Context &gui, const WorldScene::Item &part) {
    const float line_height = 16.0f;
    const r4::ui::Color shade = r4::ui::Color::rgb(0.05f, 0.05f, 0.08f, 0.92f);
    const r4::ui::Color text = r4::ui::Color::rgb(0.95f, 0.95f, 0.95f);
    std::vector<std::string> lines;
    lines.push_back(fmt("%s, part %d", part.name.c_str(), part.id));
    lines.push_back(fmt("team %d%s", part.team, part.player ? "" : part.friendly ? ", side of the player" : ", other side"));
    lines.push_back(part.scene >= 0 ? fmt("scene %d%s", part.scene, part.by_script ? ", by its scripts" : "") : std::string("no scene"));
    lines.push_back(part.area >= 0 ? fmt("area %d%s", part.area, part.from_player ? ", placed from the player" : "") : std::string(part.from_player ? "no area, placed from the player" : "no area"));
    lines.push_back(fmt("X %.0f  Y %.0f  Z %.0f m", part.position.x, part.position.z, -part.position.y));
    lines.push_back(fmt("heading %.0f, speed %d m/s", part.heading, part.speed));
    if (!part.found) {
        lines.push_back("no model in the TRE");
    }
    float width = 0.0f;
    for (const std::string &line : lines) {
        width = std::max(width, gui.textWidth(line.c_str()));
    }
    const r4::ui::Rect box = rect(gui.mouseX() + 16.0f, gui.mouseY() + 12.0f, width + 12.0f, line_height * (float)lines.size() + 8.0f);
    gui.fill(box, shade);
    gui.rect(box, actorColor(part));
    for (size_t i = 0; i < lines.size(); i++) {
        gui.text(box.x + 6.0f, box.y + 4.0f + line_height * (float)i, lines[i].c_str(), text);
    }
}

void R4DebugObjectViewer::viewControls(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginCanvas("view3d", area);
    this->drawMarkers(gui);
    float dx = 0;
    float dy = 0;
    if (gui.drag(this, area, dx, dy)) {
        const bool pan = (SDL_GetModState() & KMOD_SHIFT) != 0;
        if (pan) {
            float k = this->distance_ * 0.0015f;
            this->moveTarget(this->orbit_.right() * (-dx * k) + this->orbit_.up() * (dy * k));
        } else {
            this->orbit_.turn(dx * 0.4f, dy * 0.4f);
        }
    }
    this->watchClick(gui, area);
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
        if (this->mode_ == 0) {
            gui.toggle("Polygon Edges", this->show_edges_);
            if (gui.toggle("Light Edges", this->light_edges_)) {
                this->request_reload_ = true;
            }
            gui.toggle("Face Normals", this->show_face_normals_);
            gui.toggle("Vertex Normals", this->show_vertex_normals_);
        }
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
            if (gui.button("World's Light", this->world_->hasLight)) {
                this->sunFrom(this->world_->lightTowards);
            }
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
            gui.label("Markers (always the same size on the screen)", r4::ui::Font::SMALL);
            gui.columns(2);
            gui.toggle("Actor Markers", this->show_actor_markers_);
            gui.toggle("Actor Names", this->show_actor_names_);
            gui.toggle("Area Markers", this->show_area_markers_);
            gui.toggle("Scene Markers", this->show_scene_markers_);
            gui.columns(1);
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
            rows.push_back(row("Trees (config.ini)", fmt("%zu", world.forestTrees)));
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
    if (this->mode_ == 0 && !this->turrets_.empty() && gui.section(fmt("Turrets (%zu)", this->turrets_.size()).c_str(), this->open_turrets_)) {
        this->turretPanel(gui);
    }
    if (this->mode_ == 0 && this->entity_ && gui.section("Polygon", this->open_face_)) {
        this->facePanel(gui);
    }
    if (this->mode_ == 0 && this->entity_ && gui.section("Object", this->open_object_)) {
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
    this->animationPanel(gui);
    gui.endPanel();
}
