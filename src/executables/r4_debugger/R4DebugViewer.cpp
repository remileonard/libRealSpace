#include "R4DebugViewer.h"
#include "../../r4bridge/R4Bridge.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4Screen.h"

#include "r4/axes.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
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

std::string fmt(const char *f, ...) {
    char buf[256];
    va_list args;
    va_start(args, f);
    std::vsnprintf(buf, sizeof buf, f, args);
    va_end(args);
    return buf;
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

R4DebugViewer::R4DebugViewer() {
}

R4DebugViewer::~R4DebugViewer() {
    if (this->device_ == nullptr) {
        return;
    }
    this->device_->beginHostInterop();
    R4Screen::countInterop();
    this->top_.reset();
    this->selection_.reset();
    this->selection_sphere_.reset();
    this->selection_box_.reset();
    this->renderer_.reset();
    this->device_->endHostInterop();
}

void R4DebugViewer::init(void) {
    R4Screen *screen = R4Screen::current();
    if (screen == nullptr || !screen->hasDevice()) {
        printf("%s: no device of R4nkine\n", this->title());
        return;
    }
    this->device_ = &screen->device();
    AssetManager &assets = AssetManager::getInstance();
    Config &config = Config::getInstance();
    TreEntry *paletteEntry = assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (paletteEntry == nullptr) {
        printf("%s: no PALETTE.IFF in the TRE files\n", this->title());
        this->device_ = nullptr;
        return;
    }
    this->palette_.initFromFileRam(paletteEntry->data, paletteEntry->size);
    this->listContent(assets);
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
    if (R4Renderer *game_renderer = R4Renderer::current()) {
        const R4Settings &settings = game_renderer->settings();
        this->renderer_->options().lodScale = settings.lodScale;
        this->renderer_->options().anisotropy = settings.anisotropy;
        this->renderer_->options().shadowStrength = settings.shadowStrength;
        this->shadows_ = settings.shadows;
    }
    this->openFirst();
    this->device_->endHostInterop();
    this->last_frame_ = SDL_GetPerformanceCounter();
}

// the culling sphere (a circle about each axis, of radius 1) and the bounding box (the unit cube) of the selected node
void R4DebugViewer::makeSelectionMarkers() {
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

void R4DebugViewer::resetGraph() {
    this->graph_.open.clear();
    this->graph_.hiddenMasks.clear();
    this->graph_.selected = nullptr;
    this->graph_.selectedParent = r4::Mat4(1.0f);
}

r4::Vec3 R4DebugViewer::sunTowards() const {
    const float h = r4::radians(this->sun_heading_);
    const float el = r4::radians(this->sun_elevation_);
    return r4::axes::kRight * (-std::sin(h) * std::cos(el)) + r4::axes::kForward * (std::cos(h) * std::cos(el)) + r4::axes::kUp * std::sin(el);
}

void R4DebugViewer::sunFrom(r4::Vec3 towards) {
    this->sun_heading_ = r4::axes::headingOf(towards);
    this->sun_elevation_ = r4::axes::pitchOf(towards);
}

void R4DebugViewer::applyRequests() {
    if (this->request_reload_) {
        this->request_reload_ = false;
        this->reload();
    }
}

void R4DebugViewer::moveTarget(r4::Vec3 move) {
    this->target_ += move;
}

void R4DebugViewer::turnView(float dx, float dy) {
    this->orbit_.turn(dx, dy);
}

void R4DebugViewer::angleSliders(r4::ui::Context &gui) {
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
}

void R4DebugViewer::runFrame(void) {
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
    this->update(seconds);
    this->device_->beginHostInterop();
    R4Screen::countInterop();
    this->applyRequests();
    this->render();
    this->device_->endHostInterop();
}

void R4DebugViewer::render() {
    R4Screen *screen = R4Screen::current();
    int width = 0;
    int height = 0;
    screen->sceneSize(width, height);
    r4::render::Environment &env = this->renderer_->environment();
    env.clearColor = r4::Vec4(this->sky_, 1.0f);
    this->orbit_.target = this->target_;
    this->orbit_.distance = this->distance_;
    const float aspect = height > 0 ? (float)width / height : 1;
    env.lightDirection = -this->sunTowards();
    r4::render::RenderOptions &options = this->renderer_->options();
    options.clear = true;
    options.shadows = this->shadows_;
    options.shadowDistance = this->shadow_range_ > 0 ? kShadowRanges[this->shadow_range_] : std::max(this->distance_ * 3, 100.0f);
    this->setupView(aspect);
    this->renderer_->setWireframe(this->wireframe_);
    env.time = SDL_GetTicks() / 1000.0f;
    this->updateScene();
    std::vector<r4::scene::NodePtr> shown;
    if (this->shownRoot()) {
        shown.push_back(this->shownRoot());
    }
    shown.push_back(this->selection_);
    if (this->overlay()) {
        shown.push_back(this->overlay());
    }
    if (this->top_->children() != shown) {
        this->top_->removeAllChildren();
        for (const r4::scene::NodePtr &node : shown) {
            this->top_->addChild(node);
        }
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

void R4DebugViewer::debugMenus(r4::ui::Context &gui) {
}

void R4DebugViewer::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    if (this->device_ == nullptr) {
        gui.beginPanel("list", rect(windows.x, windows.y, 300, 80), this->title());
        gui.message("No device of R4nkine or no PALETTE.IFF.");
        gui.endPanel();
        return;
    }
    const float list_width = 230;
    const R4Screen *screen = R4Screen::current();
    const float point = (side.x + side.w) / (float)screen->windowWidth();
    this->image_x_ = (float)screen->gameX() * point;
    this->image_width_ = (float)screen->width * point;
    this->window_height_ = side.y + side.h;
    this->listPanel(gui, rect(windows.x, windows.y, list_width, windows.h));
    this->viewControls(gui, rect(windows.x + list_width, windows.y, windows.w - list_width, windows.h));
    this->viewPanel(gui, side);
}

r4::Vec4 R4DebugViewer::toClip(r4::Vec3 point) const {
    return this->camera_.projection * this->camera_.view * r4::Vec4(point, 1.0f);
}

r4::Vec2 R4DebugViewer::toWindow(r4::Vec4 clip) const {
    return r4::Vec2(this->image_x_ + (clip.x / clip.w * 0.5f + 0.5f) * this->image_width_, (0.5f - clip.y / clip.w * 0.5f) * this->window_height_);
}

bool R4DebugViewer::onScreen(r4::Vec3 point, r4::Vec2 &at) const {
    const r4::Vec4 clip = this->toClip(point);
    if (clip.w < this->camera_.znear) {
        return false;
    }
    at = this->toWindow(clip);
    return at.x > this->image_x_ - 100.0f && at.y > -100.0f && at.x < this->image_x_ + this->image_width_ + 100.0f && at.y < this->window_height_ + 100.0f;
}

void R4DebugViewer::worldLine(r4::ui::Context &gui, r4::Vec3 from, r4::Vec3 to, r4::ui::Color color, float width) {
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

bool R4DebugViewer::markerLabel(r4::ui::Context &gui, r4::Vec2 at, const std::string &text, r4::ui::Color color) {
    const r4::ui::Color shade = r4::ui::Color::rgb(0.0f, 0.0f, 0.0f, 0.65f);
    const r4::ui::Rect box = rect(at.x, at.y, gui.textWidth(text.c_str(), r4::ui::Font::SMALL) + 6.0f, 15.0f);
    for (const r4::ui::Rect &other : this->marker_labels_) {
        if (box.x < other.x + other.w && other.x < box.x + box.w && box.y < other.y + other.h && other.y < box.y + box.h) {
            return false;
        }
    }
    this->marker_labels_.push_back(box);
    gui.fill(box, shade);
    gui.text(box.x + 3.0f, box.y + 1.0f, text.c_str(), color, r4::ui::Font::SMALL);
    return true;
}

void R4DebugViewer::viewControls(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginCanvas("view3d", area);
    this->marker_labels_.clear();
    this->drawMarkers(gui);
    float dx = 0;
    float dy = 0;
    if (gui.drag(this, area, dx, dy)) {
        const bool pan = (SDL_GetModState() & KMOD_SHIFT) != 0;
        if (pan) {
            float k = this->distance_ * 0.0015f;
            this->moveTarget(this->orbit_.right() * (-dx * k) + this->orbit_.up() * (dy * k));
        } else {
            this->turnView(dx * 0.4f, dy * 0.4f);
        }
    }
    this->viewClick(gui, area);
    const float notches = gui.wheel(area);
    if (notches != 0) {
        this->distance_ *= std::exp(-notches * 0.12f);
    }
    gui.endCanvas();
}

void R4DebugViewer::listPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginPanel("list", area, this->title());
    R4DebugGame *engine = R4DebugGame::current();
    if (engine != nullptr) {
        std::vector<std::string> games;
        for (int g = 0; g < R4DebugGame::GAME_COUNT; g++) {
            games.push_back(R4DebugGame::gameName(R4DebugGame::gameAt(g)));
        }
        int chosen = R4DebugGame::gameIndex(engine->game());
        if (gui.select("Game", chosen, games) && chosen >= 0) {
            engine->request(this->launch(), R4DebugGame::gameAt(chosen));
        }
    }
    this->listRows(gui);
    gui.endPanel();
}

// the lamp shows or hides the node, a click on its name chooses it; gives the node clicked
r4::scene::Node *R4DebugViewer::graphRows(r4::ui::Context &gui, r4::scene::Node &n, const r4::Mat4 &parent, int depth, r4::Vec3 &center, float &radius) {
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

void R4DebugViewer::viewPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginPanel("view", area, this->title());
    this->panelContent(gui);
    gui.endPanel();
}

void R4DebugViewer::viewSections(r4::ui::Context &gui) {
    r4::render::Renderer &renderer = *this->renderer_;
    if (gui.section("Scene Graph", this->show_graph_)) {
        r4::scene::NodePtr shown = this->shownRoot();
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
        this->renderToggles(gui);
        gui.columns(1);
        if (gui.toggle("Flat Shading", this->flat_)) {
            renderer.options().flatShading = this->flat_;
            Config::getInstance().setBool("Game", "terrain_flat", this->flat_);
            this->flatShadingChanged();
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
        gui.color("Sky", this->sky_);
        this->lightControls(gui);
        this->angleSliders(gui);
        this->distanceSlider(gui);
        if (gui.button("Reset View")) {
            this->resetView();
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
        this->sunControls(gui);
        gui.toggle("Cast Shadows", this->shadows_);
        if (this->shadows_) {
            gui.menu("Shadow Distance", this->shadow_range_, names("Auto (the view)", "500", "2 000", "10 000", "50 000"));
            this->shadowControls(gui);
            gui.slider("Shadow on Unlit", renderer.options().shadowStrength, 0, 1, "%.2f");
        }
    }
    this->sections(gui);
}

void R4DebugViewer::update(float seconds) {
}

void R4DebugViewer::updateScene() {
}

void R4DebugViewer::drawMarkers(r4::ui::Context &gui) {
}

void R4DebugViewer::viewClick(r4::ui::Context &gui, r4::ui::Rect area) {
}

void R4DebugViewer::panelContent(r4::ui::Context &gui) {
    this->viewSections(gui);
}

void R4DebugViewer::renderToggles(r4::ui::Context &gui) {
}

void R4DebugViewer::flatShadingChanged() {
}

void R4DebugViewer::sunControls(r4::ui::Context &gui) {
}

void R4DebugViewer::shadowControls(r4::ui::Context &gui) {
}

r4::scene::NodePtr R4DebugViewer::overlay() const {
    return nullptr;
}
