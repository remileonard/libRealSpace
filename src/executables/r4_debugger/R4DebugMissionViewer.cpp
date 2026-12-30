#include "R4DebugMissionViewer.h"
#include "../../pacific_strike/PSGameFlowParser.h"
#include "../../pacific_strike/PSProg.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4Screen.h"
#include "../../wings_of_glory/WOGGameFlowParser.h"
#include "../../wings_of_glory/WOGProg.h"
#include "TerrainDiag.h"

#include "r4/axes.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <map>

namespace {

const char *const kActorPrograms[] = {
    "On Activated",
    "On Update",
    "On Destroyed",
    "On Mission Start",
};
const char *const kSceneActivated = "On Activated";
const char *const kSceneUpdate = "On Update";
const char *const kSceneLeaving = "On Leaving";
constexpr Uint32 kDoubleClickMs = 400;
constexpr float kLowestPitch = 1.0f;
constexpr float kHighestPitch = 89.0f;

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

R4DebugMissionViewer::R4DebugMissionViewer() {
}

R4DebugMissionViewer::~R4DebugMissionViewer() {
    if (this->device_ == nullptr) {
        return;
    }
    this->device_->beginHostInterop();
    R4Screen::countInterop();
    this->world_.reset();
    this->device_->endHostInterop();
}

const char *R4DebugMissionViewer::title() const {
    return "Mission Viewer";
}

R4DebugGame::Launch R4DebugMissionViewer::launch() const {
    return R4DebugGame::Launch::MISSION_VIEWER;
}

void R4DebugMissionViewer::listContent(AssetManager &assets) {
    // the missions of the game flow of the game loaded, read by the parsers of the game (game flow, missions, terrains)
    R4DebugGame *engine = R4DebugGame::current();
    const R4DebugGame::Game game = engine != nullptr ? engine->game() : R4DebugGame::Game::STRIKE_COMMANDER;
    TreEntry *gameflow_entry = assets.GetEntryByName(assets.gameflow_filename);
    if (gameflow_entry == nullptr) {
        printf("R4DebugMissionViewer: no game flow %s, no mission\n", assets.gameflow_filename.c_str());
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
    printf("R4DebugMissionViewer: %zu missions or worlds with their terrain\n", this->worlds_.size());
}

void R4DebugMissionViewer::openFirst() {
    this->world_ = std::make_unique<WorldScene>(AssetManager::getInstance(), this->palette_, *this->renderer_);
    if (R4Renderer *game_renderer = R4Renderer::current()) {
        this->batch_shadows_ = game_renderer->settings().batchShadows;
    }
    if (!this->worlds_.empty()) {
        this->selectWorld(0);
    }
}

void R4DebugMissionViewer::loadWorld(int index) {
    this->current_world_ = index;
    this->world_error_.clear();
    if (!this->world_->load(this->worlds_[index], this->world_error_)) {
        printf("R4DebugMissionViewer: %s\n", this->world_error_.c_str());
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
    printf("R4DebugMissionViewer: %s: %zu terrain triangles, %zu map objects, %zu parts, %zu buildings, %zu trees, %.0f ms\n", this->worlds_[index].label.c_str(), this->world_->terrainTriangles, this->world_->mapObjects().size(), this->world_->parts().size(), this->world_->buildings, this->world_->forestTrees, this->world_->loadMs);
}

void R4DebugMissionViewer::selectWorld(int index) {
    this->selection_kind_ = Selection::NONE;
    this->click_pending_ = false;
    this->loadWorld(index);
    this->resetView();
}

void R4DebugMissionViewer::resetView() {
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

r4::scene::NodePtr R4DebugMissionViewer::shownRoot() const {
    if (this->current_world_ < 0) {
        return nullptr;
    }
    return this->world_->root();
}

void R4DebugMissionViewer::reload() {
    if (this->current_world_ >= 0) {
        this->loadWorld(this->current_world_);
    }
}

void R4DebugMissionViewer::applyRequests() {
    if (this->request_world_ >= 0) {
        this->selectWorld(this->request_world_);
        this->request_world_ = -1;
    }
    R4DebugViewer::applyRequests();
    if (this->request_diag_) {
        this->request_diag_ = false;
        std::string error;
        if (terrainDiagnostic(this->world_->area(), *this->palette_.GetColorPalette(), this->palette_.ranges, "terrain_diag", error)) {
            this->diag_status_ = "terrain diagnostic written in terrain_diag";
        } else {
            this->diag_status_ = "diagnostic: " + error;
        }
        printf("R4DebugMissionViewer: %s\n", this->diag_status_.c_str());
    }
}

void R4DebugMissionViewer::update(float seconds) {
    this->navigate(seconds);
    if (this->world_->refreshArea()) {
        this->resetGraph();
    }
}

void R4DebugMissionViewer::navigate(float seconds) {
    const Uint8 *keys = SDL_GetKeyboardState(nullptr);
    if (this->current_world_ < 0) {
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
        this->orbit_.setAngles(h + turn * 60 * seconds, p, 0);
    }
    if (zoom != 0) {
        this->distance_ *= std::exp(zoom * seconds * (fast ? 2.5f : 1.2f));
    }
    float ground = 0;
    if (this->follow_ground_ && this->world_->groundHeight(this->target_, ground) && r4::axes::heightOf(this->target_) < ground) {
        this->target_ += r4::axes::kUp * (ground - r4::axes::heightOf(this->target_));
    }
}

void R4DebugMissionViewer::moveTarget(r4::Vec3 move) {
    float before = 0.0f;
    float after = 0.0f;
    if (this->current_world_ < 0 || !this->follow_ground_ || !this->world_->groundHeight(this->target_, before)) {
        this->target_ += move;
        return;
    }
    move -= r4::axes::kUp * r4::axes::heightOf(move);
    if (this->world_->groundHeight(this->target_ + move, after)) {
        move += r4::axes::kUp * (after - before);
    }
    this->target_ += move;
}

void R4DebugMissionViewer::turnView(float dx, float dy) {
    float heading;
    float pitch;
    float roll;
    this->orbit_.angles(heading, pitch, roll);
    this->orbit_.setAngles(heading - dx, std::clamp(pitch + dy, kLowestPitch, kHighestPitch), 0);
}

void R4DebugMissionViewer::angleSliders(r4::ui::Context &gui) {
    float heading;
    float pitch;
    float roll;
    this->orbit_.angles(heading, pitch, roll);
    bool turned = gui.slider("Yaw (Heading)", heading, -180, 180, "%.0f");
    turned |= gui.slider("Pitch", pitch, kLowestPitch, kHighestPitch, "%.0f");
    if (turned) {
        this->orbit_.setAngles(heading, pitch, 0);
    }
}

void R4DebugMissionViewer::setupView(float aspect) {
    r4::render::Environment &env = this->renderer_->environment();
    float fog_end = std::max(this->fog_end_km_, this->fog_start_km_ + 1) * 1000.0f;
    env.fog = this->fog_;
    env.fogColor = r4::Vec3(env.clearColor.x, env.clearColor.y, env.clearColor.z);
    env.fogStart = this->distance_ + this->fog_start_km_ * 1000.0f;
    env.fogEnd = this->distance_ + fog_end;
    float far_plane = this->fog_ ? env.fogEnd * 1.05f : this->distance_ + 1500000.0f;
    this->orbit_.apply(this->camera_, 45, aspect, std::max(1.0f, this->distance_ * 0.01f), far_plane);
    r4::render::RenderOptions &options = this->renderer_->options();
    options.shadowMask = this->batch_shadows_ ? 0xffffffffu : ~R4Renderer::kBatchMask;
    options.shadowCasterReach = 8000.0f;
}

std::string R4DebugMissionViewer::debugStatus() {
    if (this->current_world_ >= 0) {
        return "Mission Viewer: " + this->worlds_[this->current_world_].label;
    }
    return "Mission Viewer";
}

bool R4DebugMissionViewer::partShown(const WorldScene::Item &part) const {
    if (!this->show_parts_) {
        return false;
    }
    if (part.player) {
        return true;
    }
    const size_t layer = part.scene >= 0 ? (size_t)part.scene : this->show_scenes_.size() - 1;
    return this->show_scenes_[layer];
}

void R4DebugMissionViewer::drawMarkers(r4::ui::Context &gui) {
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

void R4DebugMissionViewer::drawAreas(r4::ui::Context &gui) {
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

r4::Vec3 R4DebugMissionViewer::sceneCenter(int scene) const {
    const WorldScene::Scene &shown = this->world_->scenes()[(size_t)scene];
    if (shown.area >= 0) {
        return this->world_->areaShapes()[(size_t)shown.area].center;
    }
    r4::Vec3 center(0.0f, 0.0f, 0.0f);
    for (const WorldScene::Item &part : this->world_->parts()) {
        if (part.scene == scene) {
            center += part.position / (float)shown.parts;
        }
    }
    return center;
}

bool R4DebugMissionViewer::select(Selection kind, size_t index) {
    const Uint32 now = SDL_GetTicks();
    const bool same = this->selection_kind_ == kind && this->selected_index_ == index;
    const bool double_click = same && this->click_pending_ && now - this->last_click_ms_ <= kDoubleClickMs;
    this->selection_kind_ = kind;
    this->selected_index_ = index;
    this->click_pending_ = !double_click;
    this->last_click_ms_ = now;
    return double_click;
}

void R4DebugMissionViewer::clickActor(const WorldScene::Item &part) {
    const size_t index = (size_t)(&part - this->world_->parts().data());
    const bool double_click = this->select(Selection::ACTOR, index);
    printf("R4DebugMissionViewer: selection %s%s\n", this->actorLabel(index).c_str(), double_click ? ", double click" : "");
    if (double_click) {
        this->goToItem(part);
    }
}

void R4DebugMissionViewer::clickMapObject(const WorldScene::Item &object) {
    const size_t index = (size_t)(&object - this->world_->mapObjects().data());
    const bool double_click = this->select(Selection::MAP_OBJECT, index);
    printf("R4DebugMissionViewer: selection map object %zu %s%s\n", index, object.name.c_str(), double_click ? ", double click" : "");
    if (double_click) {
        this->goToItem(object);
    }
}

void R4DebugMissionViewer::clickScene(int scene) {
    const bool double_click = this->select(Selection::SCENE, (size_t)scene);
    printf("R4DebugMissionViewer: selection scene %d%s\n", scene, double_click ? ", double click" : "");
    if (double_click) {
        this->goToScene(scene);
    }
}

void R4DebugMissionViewer::goToItem(const WorldScene::Item &item) {
    this->target_ = item.position;
    this->distance_ = std::max(item.radius * 4.0f, 60.0f);
}

void R4DebugMissionViewer::goToScene(int scene) {
    const WorldScene::Scene &shown = this->world_->scenes()[(size_t)scene];
    if (shown.area < 0 && shown.parts == 0) {
        printf("R4DebugMissionViewer: scene %d, no area and no actor, no place to go to\n", scene);
        return;
    }
    const r4::Vec3 center = this->sceneCenter(scene);
    float radius = 0.0f;
    if (shown.area >= 0) {
        radius = this->world_->areas()[(size_t)shown.area].radius;
    } else {
        for (const WorldScene::Item &part : this->world_->parts()) {
            if (part.scene == scene) {
                radius = std::max(radius, r4::length(part.position - center));
            }
        }
    }
    this->target_ = center;
    this->distance_ = std::max(radius * 2.5f, 1500.0f);
}

std::string R4DebugMissionViewer::actorLabel(size_t index) const {
    const WorldScene::Item &part = this->world_->parts()[index];
    return fmt("%d %s", part.id, part.name.c_str());
}

std::string R4DebugMissionViewer::objectLabel(uint16_t id) const {
    const std::vector<WorldScene::Item> &parts = this->world_->parts();
    for (size_t i = 0; i < parts.size(); i++) {
        if (parts[i].id == (int)id) {
            return parts[i].name;
        }
    }
    return "no such object";
}

std::string R4DebugMissionViewer::areaLabel(uint16_t area) const {
    const std::vector<WorldScene::Item> &areas = this->world_->areas();
    if (area >= areas.size()) {
        return "no area";
    }
    return areas[area].name;
}

std::string R4DebugMissionViewer::instructionName(uint8_t opcode) const {
    const WorldFormat format = this->worlds_[(size_t)this->current_world_].format;
    if (format == WorldFormat::PACIFIC_STRIKE) {
        return PSProg::instructionName(opcode);
    }
    if (format == WorldFormat::WINGS_OF_GLORY) {
        return WOGProg::instructionName(opcode);
    }
    auto name = prog_op_names.find((prog_op)opcode);
    if (name != prog_op_names.end()) {
        return name->second;
    }
    return opcode == OP_NOOP ? "OP_NOOP" : fmt("opcode %d", opcode);
}

bool R4DebugMissionViewer::namesObject(uint8_t opcode) const {
    switch (opcode) {
    case OP_ACTIVATE_OBJ:
    case OP_DEACTIVATE_OBJ:
    case OP_IF_TARGET_IN_AREA:
    case OP_IS_TARGET_ALIVE:
    case OP_INSTANT_DESTROY_TARGET:
    case OP_DIST_TO_TARGET:
    case OP_IS_TARGET_ACTIVE:
    case OP_SET_OBJ_DESTROY_TARGET:
    case OP_SET_OBJ_DEFEND_TARGET:
    case OP_SET_OBJ_FOLLOW_ALLY:
    case OP_SET_OBJ_LEADER:
    case OP_SET_OBJ_WING_LEAD:
    case OP_SHOW_ON_NAV_MAP:
    case OP_HIDE_FROM_NAV_MAP:
    case OP_JOIN_PLAYER_TEAM:
    case OP_LEAVE_PLAYER_TEAM:
    case OP_PACIFY_TARGET:
        return true;
    default:
        break;
    }
    const WorldFormat format = this->worlds_[(size_t)this->current_world_].format;
    if (format == WorldFormat::PACIFIC_STRIKE) {
        return PSProg::namesObject(opcode);
    }
    if (format == WorldFormat::WINGS_OF_GLORY) {
        return WOGProg::namesObject(opcode);
    }
    return false;
}

std::string R4DebugMissionViewer::argumentMeaning(const PROG &instruction) const {
    const MISN &data = this->world_->mission()->mission_data;
    if (this->namesObject(instruction.opcode)) {
        if (instruction.arg == 255 || instruction.arg == 65535) {
            return instruction.opcode == OP_SET_OBJ_FOLLOW_ALLY ? "default ally" : "itself";
        }
        return this->objectLabel(instruction.arg);
    }
    switch (instruction.opcode) {
    case OP_EXEC_SUB_PROG:
        return fmt("program %d", instruction.arg);
    case OP_ENABLE_SCENE:
    case OP_DISABLE_SCENE:
    case OP_IS_SCENE_ENABLED:
    case OP_SET_OBJ_FLY_TO_AREA_CENTER:
    case OP_SET_OBJ_DEFEND_AREA:
    case OP_SET_OBJ_HUNT_AREA:
        return this->areaLabel(instruction.arg);
    case OP_SET_OBJ_TAKE_OFF:
    case OP_SET_OBJ_LAND:
    case OP_SET_OBJ_FLY_TO_WP:
    case OP_SET_OBJ_FLY_TO_WP_ALT:
    case OP_SET_OBJ_FLY_TO_AREA:
    case OP_DIST_TO_SPOT:
        return fmt("spot %d", instruction.arg);
    case OP_SET_MESSAGE:
        if (instruction.arg < data.messages.size()) {
            return *data.messages[instruction.arg];
        }
        return "no such message";
    default:
        return "";
    }
}

std::vector<std::string> R4DebugMissionViewer::programOwners(int program) const {
    const MISN &data = this->world_->mission()->mission_data;
    std::vector<std::string> owners;
    for (size_t i = 0; i < data.parts.size(); i++) {
        for (size_t k = 0; k < data.parts[i]->progs_id.size(); k++) {
            if (data.parts[i]->progs_id[k] == program) {
                owners.push_back(this->actorLabel(i) + ", " + kActorPrograms[k]);
            }
        }
    }
    for (size_t s = 0; s < data.scenes.size(); s++) {
        const MISN_SCEN &scene = *data.scenes[s];
        if (scene.on_is_activated == program) {
            owners.push_back(fmt("Scene %zu, %s", s, kSceneActivated));
        }
        if (scene.on_mission_update == program) {
            owners.push_back(fmt("Scene %zu, %s", s, kSceneUpdate));
        }
        if (scene.on_leaving == program) {
            owners.push_back(fmt("Scene %zu, %s", s, kSceneLeaving));
        }
    }
    for (size_t p = 0; p < data.prog.size(); p++) {
        for (const PROG &instruction : *data.prog[p]) {
            if (instruction.opcode == OP_EXEC_SUB_PROG && instruction.arg == program) {
                owners.push_back(fmt("Program %zu, OP_EXEC_SUB_PROG", p));
                break;
            }
        }
    }
    return owners;
}

void R4DebugMissionViewer::programTable(r4::ui::Context &gui, const std::string &path, int program) {
    const MISN &data = this->world_->mission()->mission_data;
    const bool signed_arguments = this->worlds_[(size_t)this->current_world_].format == WorldFormat::WINGS_OF_GLORY;
    const std::string id = path + "/" + std::to_string(program);
    std::vector<int> called;
    std::vector<float> weights;
    weights.push_back(0.52f);
    weights.push_back(0.12f);
    weights.push_back(0.36f);
    gui.beginTable(id.c_str(), names("Instruction", "Value", "Meaning"), weights);
    for (const PROG &instruction : *data.prog[(size_t)program]) {
        std::vector<std::string> cells;
        cells.push_back(this->instructionName(instruction.opcode));
        cells.push_back(std::to_string(signed_arguments ? (int)(int16_t)instruction.arg : (int)instruction.arg));
        cells.push_back(this->argumentMeaning(instruction));
        gui.tableRow(cells);
        if (instruction.opcode == OP_EXEC_SUB_PROG && instruction.arg < data.prog.size() && std::find(called.begin(), called.end(), (int)instruction.arg) == called.end()) {
            called.push_back((int)instruction.arg);
        }
    }
    gui.endTable();
    for (int other : called) {
        if (gui.treeNode(fmt("Sub-program %d", other).c_str())) {
            this->programTable(gui, id, other);
            gui.treePop();
        }
    }
}

void R4DebugMissionViewer::programNode(r4::ui::Context &gui, const char *when, int program) {
    const MISN &data = this->world_->mission()->mission_data;
    if (program < 0 || program == 255) {
        gui.label(fmt("%s: none", when).c_str(), r4::ui::Font::SMALL);
        return;
    }
    if (program >= (int)data.prog.size()) {
        gui.label(fmt("%s: program %d, not in the mission", when, program).c_str(), r4::ui::Font::SMALL);
        return;
    }
    if (gui.treeNode(fmt("%s: program %d (%zu instructions)", when, program, data.prog[(size_t)program]->size()).c_str(), true)) {
        this->programTable(gui, when, program);
        gui.treePop();
    }
}

void R4DebugMissionViewer::programsNaming(r4::ui::Context &gui, uint16_t id) {
    const MISN &data = this->world_->mission()->mission_data;
    gui.label("Programs that name this object", r4::ui::Font::BOLD);
    bool found = false;
    for (size_t p = 0; p < data.prog.size(); p++) {
        std::vector<std::string> uses;
        for (const PROG &instruction : *data.prog[p]) {
            if (instruction.arg == id && this->namesObject(instruction.opcode)) {
                const std::string name = this->instructionName(instruction.opcode);
                if (std::find(uses.begin(), uses.end(), name) == uses.end()) {
                    uses.push_back(name);
                }
            }
        }
        if (uses.empty()) {
            continue;
        }
        found = true;
        std::string label = fmt("Program %zu: ", p);
        for (size_t k = 0; k < uses.size(); k++) {
            label += (k > 0 ? ", " : "") + uses[k];
        }
        if (gui.treeNode(label.c_str())) {
            for (const std::string &owner : this->programOwners((int)p)) {
                gui.label(("run by " + owner).c_str(), r4::ui::Font::SMALL);
            }
            this->programTable(gui, "naming", (int)p);
            gui.treePop();
        }
    }
    if (!found) {
        gui.label("none", r4::ui::Font::SMALL);
    }
}

void R4DebugMissionViewer::actorProperties(r4::ui::Context &gui) {
    const MISN &data = this->world_->mission()->mission_data;
    const WorldScene::Item &item = this->world_->parts()[this->selected_index_];
    const MISN_PART &part = *data.parts[this->selected_index_];
    gui.label(item.name.c_str(), r4::ui::Font::BOLD);
    std::vector<std::pair<std::string, std::string>> rows;
    rows.push_back(row("Object id", fmt("%d", item.id)));
    rows.push_back(row("Rank in the file", fmt("%zu", this->selected_index_)));
    rows.push_back(row("Actor (CAST)", part.id < data.casting.size() ? data.casting[part.id]->actor : "-"));
    rows.push_back(row("Destroyed object", part.member_name_destroyed.empty() ? "-" : part.member_name_destroyed));
    rows.push_back(row("Weapon load", part.weapon_load.empty() ? "-" : part.weapon_load));
    rows.push_back(row("Health", part.entity != nullptr ? fmt("%d", (int)part.entity->health) : "no model in the TRE"));
    rows.push_back(row("Team", fmt("%d%s", item.team, item.player ? " (player)" : item.friendly ? " (side of the player)" : " (other side)")));
    rows.push_back(row("Scene", item.scene < 0 ? "none" : fmt("%d%s", item.scene, item.by_script ? ", by its scripts" : "")));
    rows.push_back(row("Area", item.area < 0 ? "none" : this->areaLabel((uint16_t)item.area)));
    rows.push_back(row("Placement", item.from_player ? "from the player" : "in its area"));
    rows.push_back(row("Position X", fmt("%.0f m", item.position.x)));
    rows.push_back(row("Altitude Y", fmt("%.0f m", item.position.z)));
    rows.push_back(row("Position Z", fmt("%.0f m", -item.position.y)));
    rows.push_back(row("Position in the file", fmt("%.0f, %.0f, %.0f", part.relative_position.x, part.relative_position.y, part.relative_position.z)));
    rows.push_back(row("Heading", fmt("%.0f", item.heading)));
    rows.push_back(row("Speed", fmt("%d m/s", item.speed)));
    rows.push_back(row("Default ally", part.follow_ally == 255 ? "none" : fmt("%d %s", part.follow_ally, this->objectLabel(part.follow_ally).c_str())));
    rows.push_back(row("Formation side", fmt("%d", part.formation_side)));
    rows.push_back(row("Formation ahead", fmt("%d", part.formation_ahead)));
    rows.push_back(row("Formation up", fmt("%d", part.formation_up)));
    gui.table(rows);
    if (gui.button("Go to the Object")) {
        this->goToItem(item);
    }
    gui.label("Scripts", r4::ui::Font::BOLD);
    for (size_t k = 0; k < part.progs_id.size(); k++) {
        this->programNode(gui, kActorPrograms[k], part.progs_id[k]);
    }
    this->programsNaming(gui, part.id);
}

void R4DebugMissionViewer::mapObjectProperties(r4::ui::Context &gui) {
    const WorldScene::Item &item = this->world_->mapObjects()[this->selected_index_];
    gui.label(item.name.c_str(), r4::ui::Font::BOLD);
    std::vector<std::pair<std::string, std::string>> rows;
    rows.push_back(row("Map object", fmt("%zu", this->selected_index_)));
    rows.push_back(row("Position X", fmt("%.0f m", item.position.x)));
    rows.push_back(row("Altitude Y", fmt("%.0f m", item.position.z)));
    rows.push_back(row("Position Z", fmt("%.0f m", -item.position.y)));
    rows.push_back(row("Radius", fmt("%.1f m", item.radius)));
    gui.table(rows);
    if (gui.button("Go to the Object")) {
        this->goToItem(item);
    }
}

void R4DebugMissionViewer::sceneProperties(r4::ui::Context &gui) {
    const MISN &data = this->world_->mission()->mission_data;
    const int index = (int)this->selected_index_;
    const WorldScene::Scene &shown = this->world_->scenes()[this->selected_index_];
    const MISN_SCEN &scene = *data.scenes[this->selected_index_];
    gui.label(fmt("Scene %d", index).c_str(), r4::ui::Font::BOLD);
    std::vector<std::pair<std::string, std::string>> rows;
    rows.push_back(row("Area", shown.area < 0 ? "none" : this->areaLabel((uint16_t)shown.area)));
    rows.push_back(row("Enabled at the start", scene.is_enabled != 0 ? "yes" : "no"));
    rows.push_back(row("Actors", fmt("%zu", shown.parts)));
    gui.table(rows);
    if (gui.button("Go to the Scene")) {
        this->goToScene(index);
    }
    gui.label("Scripts", r4::ui::Font::BOLD);
    this->programNode(gui, kSceneActivated, scene.on_is_activated);
    this->programNode(gui, kSceneUpdate, scene.on_mission_update);
    this->programNode(gui, kSceneLeaving, scene.on_leaving);
    gui.label("Actors of the scene", r4::ui::Font::BOLD);
    for (size_t i = 0; i < this->world_->parts().size(); i++) {
        const WorldScene::Item &part = this->world_->parts()[i];
        if (part.scene != index) {
            continue;
        }
        const std::string label = this->actorLabel(i) + (part.by_script ? "  (by its scripts)" : "");
        r4::ui::Context::TreeRow r;
        r.id = &part.scene;
        r.label = label.c_str();
        bool open = false;
        bool visible = true;
        if (gui.treeRow(r, open, visible)) {
            this->clickActor(part);
            return;
        }
    }
}

void R4DebugMissionViewer::panelContent(r4::ui::Context &gui) {
    gui.tabs("mission_tabs", this->panel_tab_, names("View", "Entity Properties"));
    if (this->panel_tab_ == TAB_SELECTION) {
        gui.beginBox("mission_selection_tab");
        this->selectionContent(gui);
        gui.endBox();
        return;
    }
    gui.beginBox("mission_view_tab");
    this->viewSections(gui);
    gui.endBox();
}

void R4DebugMissionViewer::selectionContent(r4::ui::Context &gui) {
    if (this->selection_kind_ == Selection::ACTOR && this->selected_index_ < this->world_->parts().size()) {
        this->actorProperties(gui);
    } else if (this->selection_kind_ == Selection::SCENE && this->selected_index_ < this->world_->scenes().size()) {
        this->sceneProperties(gui);
    } else if (this->selection_kind_ == Selection::MAP_OBJECT && this->selected_index_ < this->world_->mapObjects().size()) {
        this->mapObjectProperties(gui);
    } else {
        gui.message("Click on an object or on a scene.\nDouble click to go to it.");
    }
}

void R4DebugMissionViewer::drawScenes(r4::ui::Context &gui) {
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
        const r4::Vec3 center = this->sceneCenter((int)s);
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
        const bool selected = this->selection_kind_ == Selection::SCENE && this->selected_index_ == s;
        if (selected) {
            gui.circle(at.x, at.y, 12.0f, r4::ui::Color::rgb(1.0f, 1.0f, 1.0f), 2.0f);
        }
        bool clicked = false;
        if (this->markerLabel(gui, r4::Vec2(at.x + 10.0f, at.y + line_height * (float)row), label, color)) {
            clicked = gui.clickable(&scene.label, rect(at.x + 10.0f, at.y + line_height * (float)row, gui.textWidth(label.c_str(), r4::ui::Font::SMALL) + 6.0f, 15.0f));
        }
        if (row == 0 && gui.clickable(&scene.area, rect(at.x - 8.0f, at.y - 8.0f, 16.0f, 16.0f))) {
            clicked = true;
        }
        if (clicked) {
            this->clickScene((int)s);
            this->panel_tab_ = TAB_SELECTION;
        }
    }
}

void R4DebugMissionViewer::drawActors(r4::ui::Context &gui) {
    const float reach = 9.0f;
    const WorldScene::Item *pointed = nullptr;
    for (const WorldScene::Item &part : this->world_->parts()) {
        r4::Vec2 at;
        if (!this->partShown(part) || !this->onScreen(part.position, at)) {
            continue;
        }
        this->drawActor(gui, part);
        const r4::ui::Rect box = rect(at.x - reach, at.y - reach, reach * 2.0f, reach * 2.0f);
        if (this->selection_kind_ == Selection::ACTOR && &part == &this->world_->parts()[this->selected_index_]) {
            gui.circle(at.x, at.y, 16.0f, r4::ui::Color::rgb(1.0f, 1.0f, 1.0f), 2.0f);
        }
        if (gui.clickable(&part, box)) {
            this->clickActor(part);
            this->panel_tab_ = TAB_SELECTION;
        }
        if (gui.hovered(box)) {
            pointed = &part;
        }
    }
    if (pointed != nullptr) {
        this->drawActorDetails(gui, *pointed);
    }
}

void R4DebugMissionViewer::drawActor(r4::ui::Context &gui, const WorldScene::Item &part) {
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

void R4DebugMissionViewer::drawActorDetails(r4::ui::Context &gui, const WorldScene::Item &part) {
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

void R4DebugMissionViewer::listRows(r4::ui::Context &gui) {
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
}

void R4DebugMissionViewer::itemList(r4::ui::Context &gui, const std::vector<WorldScene::Item> &items) {
    const bool actors = &items == &this->world_->parts();
    for (const WorldScene::Item &it : items) {
        r4::ui::Context::TreeRow r;
        r.id = &it;
        std::string label = it.scene >= 0 ? fmt("%s  (scene %d)", it.name.c_str(), it.scene) : it.scene == -1 ? it.name + "  (no scene)"
                                                                                                              : it.name;
        r.label = label.c_str();
        r.tagText = it.found ? "" : "?";
        r.selected = this->selection_kind_ == (actors ? Selection::ACTOR : Selection::MAP_OBJECT) && this->selected_index_ == (size_t)(&it - items.data());
        bool open = false;
        bool visible = true;
        if (!gui.treeRow(r, open, visible)) {
            continue;
        }
        if (actors) {
            this->clickActor(it);
        } else {
            this->clickMapObject(it);
        }
    }
}

void R4DebugMissionViewer::flatShadingChanged() {
    this->request_reload_ = true;
}

void R4DebugMissionViewer::lightControls(r4::ui::Context &gui) {
    gui.toggle("Fog", this->fog_);
    gui.slider("Fog Start (km)", this->fog_start_km_, 10, 600, "%.0f");
    gui.slider("Fog End (km)", this->fog_end_km_, 20, 1200, "%.0f");
}

void R4DebugMissionViewer::distanceSlider(r4::ui::Context &gui) {
    gui.slider("Distance", this->distance_, 10, this->world_->mapBounds().radius * 4, "%.0f", true);
}

void R4DebugMissionViewer::sunControls(r4::ui::Context &gui) {
    if (gui.button("World's Light", this->world_->hasLight)) {
        this->sunFrom(this->world_->lightTowards);
    }
}

void R4DebugMissionViewer::shadowControls(r4::ui::Context &gui) {
    gui.toggle("Batch Shadows", this->batch_shadows_);
}

void R4DebugMissionViewer::sections(r4::ui::Context &gui) {
    if (this->current_world_ < 0) {
        return;
    }
    if (gui.section("Navigation", this->open_nav_)) {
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
            this->orbit_.setAngles(h, kHighestPitch, 0);
        }
        gui.columns(1);
        for (const WorldScene::Item &a : this->world_->areas()) {
            if (gui.button(a.name.c_str())) {
                this->target_ = a.position;
                this->distance_ = std::max(a.radius * 2.5f, 1500.0f);
            }
        }
    }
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
            const bool was_shown = this->show_scenes_[sc];
            bool shown = was_shown;
            bool open = false;
            r4::ui::Context::TreeRow r;
            r.id = last ? (const void *)&world.partsWithoutScene : (const void *)&world.scenes()[sc];
            r.label = label.c_str();
            r.tag = last ? r4::ui::Color::rgb(0.85f, 0.85f, 0.85f) : sceneColor(sc, 1.0f);
            r.tagText = "SCN";
            r.selected = !last && this->selection_kind_ == Selection::SCENE && this->selected_index_ == sc;
            if (gui.treeRow(r, open, shown) && !last) {
                this->clickScene((int)sc);
            }
            if (shown != was_shown) {
                this->show_scenes_[sc] = shown;
                world.showScene(last ? -1 : (int)sc, shown);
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
