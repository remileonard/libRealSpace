//
//  WorldScene.cpp - see WorldScene.h.
//
#include "WorldScene.h"

#include "realspace/AssetManager.h"
#include "realspace/RSArea.h"
#include "realspace/RSEntity.h"
#include "realspace/RSMission.h"
#include "realspace/RSPalette.h"
#include "realspace/RSWorld.h"
#include "realspace/TreArchive.h"
#include "realspace/RSGameflow.h"

#include "../../pacific_strike/PSArea.h"
#include "../../pacific_strike/PSMissionParser.h"
#include "../../wings_of_glory/WOGArea.h"
#include "../../wings_of_glory/WOGMissionParser.h"

#include "../../r4bridge/R4World.h"
#include "../../strike_commander/SCenums.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4Screen.h"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <set>

namespace {

size_t trianglesOf(const r4::scene::Node &root) {
    size_t triangles = 0;
    std::vector<const r4::scene::Node *> stack{&root};
    while (!stack.empty()) {
        const r4::scene::Node *n = stack.back();
        stack.pop_back();
        if (n->type() == r4::scene::NodeType::GEODE) {
            for (const r4::scene::Drawable &d : static_cast<const r4::scene::Geode *>(n)->drawables()) {
                triangles += d.mesh ? d.mesh->indexCount / 3 : 0;
            }
        }
        for (const auto &c : n->children()) {
            stack.push_back(c.get());
        }
    }
    return triangles;
}

struct PartInvocation {
    int scene = -1;
    bool by_script = false;
};

void activatedBy(const MISN &data, int program, std::set<int> &programs, std::set<int> &objects) {
    if (program < 0 || program >= (int)data.prog.size() || !programs.insert(program).second) {
        return;
    }
    for (const PROG &instruction : *data.prog[program]) {
        if (instruction.opcode == OP_ACTIVATE_OBJ) {
            objects.insert(instruction.arg);
        } else if (instruction.opcode == OP_EXEC_SUB_PROG) {
            activatedBy(data, instruction.arg, programs, objects);
        }
    }
}

void invokeParts(const MISN &data, int scene_index, std::vector<PartInvocation> &invocations) {
    const MISN_SCEN &scene = *data.scenes[scene_index];
    std::set<int> programs;
    std::set<int> objects;
    activatedBy(data, scene.on_is_activated, programs, objects);
    activatedBy(data, scene.on_mission_update, programs, objects);
    activatedBy(data, scene.on_leaving, programs, objects);
    std::set<size_t> read;
    bool added = true;
    while (added) {
        added = false;
        for (size_t i = 0; i < data.parts.size(); i++) {
            const MISN_PART &part = *data.parts[i];
            PartInvocation &invocation = invocations[i];
            if (invocation.scene < 0 && objects.count(part.id) != 0) {
                invocation.scene = scene_index;
                invocation.by_script = true;
            }
            if (invocation.scene != scene_index || !read.insert(i).second) {
                continue;
            }
            added = true;
            for (uint8_t program : part.progs_id) {
                if (program != r4bridge::AREA_NONE) {
                    activatedBy(data, program, programs, objects);
                }
            }
        }
    }
}

std::vector<PartInvocation> invocationsOf(const MISN &data) {
    std::vector<PartInvocation> invocations(data.parts.size());
    for (size_t s = 0; s < data.scenes.size(); s++) {
        for (uint16_t cast : data.scenes[s]->cast) {
            if (cast < data.parts.size() && invocations[cast].scene < 0) {
                invocations[cast].scene = (int)s;
            }
        }
    }
    for (size_t s = 0; s < data.scenes.size(); s++) {
        if (data.scenes[s]->area_id >= 0) {
            invokeParts(data, (int)s, invocations);
        }
    }
    for (size_t s = 0; s < data.scenes.size(); s++) {
        if (data.scenes[s]->area_id < 0) {
            invokeParts(data, (int)s, invocations);
        }
    }
    return invocations;
}

Vector3D activationOrigin(const MISN &data, const MISN_PART &part, const AREA &area, bool uses_spots) {
    if (uses_spots) {
        for (const SPOT *spot : data.spots) {
            if (spot->area_id == part.area_id) {
                return area.position + spot->position;
            }
        }
    }
    return area.position;
}

WorldScene::AreaShape shapeOf(const AREA &area, const std::string &label, r4::Vec3 center) {
    const int circle_points = 48;
    WorldScene::AreaShape shape;
    shape.label = label;
    shape.center = center;
    shape.height = area.height;
    if (const WOGPolygonArea *polygon = dynamic_cast<const WOGPolygonArea *>(&area)) {
        for (const Vector3D &point : polygon->points) {
            shape.outline.push_back({point.x, -point.z, center.z});
        }
        return shape;
    }
    if (area.AreaType == 'B') {
        shape.outline.push_back({center.x - area.west, center.y - area.south, center.z});
        shape.outline.push_back({center.x + area.east, center.y - area.south, center.z});
        shape.outline.push_back({center.x + area.east, center.y + area.north, center.z});
        shape.outline.push_back({center.x - area.west, center.y + area.north, center.z});
        return shape;
    }
    if (area.AreaType == 'S') {
        shape.sphere_radius = area.radius;
        shape.height = 0;
    }
    for (int i = 0; i < circle_points; i++) {
        const float angle = 2.0f * 3.14159265f * (float)i / (float)circle_points;
        shape.outline.push_back({center.x + std::cos(angle) * area.radius, center.y + std::sin(angle) * area.radius, center.z});
    }
    return shape;
}

std::string upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::toupper);
    return s;
}

// the terrain file in the data folder, whatever the case of its name
// the terrain of the world: a file of the data folder, or of the image SC.DAT (AssetManager::GetFileData, as RSArea reads it)
std::string findTerrain(const std::string &dataDir, const std::string &tera) {
    for (const std::string &name : {upper(tera) + ".PAK", tera + ".PAK", tera + ".pak"}) {
        SDL_RWops *f = SDL_RWFromFile((dataDir + name).c_str(), "rb");
        if (f) {
            SDL_RWclose(f);
            return name;
        }
        if (AssetManager::getInstance().GetFileData(name) != nullptr) {
            return name;
        }
    }
    return "";
}

// the world of the missions folder: its terrain and its light
std::unique_ptr<RSWorld> loadWorld(AssetManager &assets, const std::string &world) {
    TreEntry *e = assets.GetEntryByName(upper(assets.mission_root_path + world + ".IFF"));
    if (!e) {
        return nullptr;
    }
    auto w = std::make_unique<RSWorld>();
    w->InitFromRAM(e->data, e->size);
    return w;
}

// the terrain of a world, as the game of the format reads it; empty when it is not in the data
std::string terrainOf(AssetManager &assets, const std::string &dataDir, WorldFormat format, const std::string &tera) {
    if (format == WorldFormat::PACIFIC_STRIKE) {
        std::string name = upper("..\\..\\DATA\\TERRAIN\\" + tera + ".ZIP");
        return assets.GetEntryByName(name) != nullptr ? name : "";
    }
    if (format == WorldFormat::WINGS_OF_GLORY) {
        std::string name = upper("..\\..\\DATA\\TERRAIN\\" + tera + ".PAK");
        return assets.GetEntryByName(name) != nullptr ? name : "";
    }
    return findTerrain(dataDir, tera);
}

// the name of the world of a mission, read by the parser of its game
std::string worldOfMission(WorldFormat format, uint8_t *data, size_t size) {
    if (format == WorldFormat::PACIFIC_STRIKE) {
        PSMissionParser mission;
        mission.InitFromRAM(data, size);
        return mission.mission_data.world_filename;
    }
    if (format == WorldFormat::WINGS_OF_GLORY) {
        WOGMissionParser mission;
        mission.InitFromRAM(data, size);
        return mission.mission_data.world_filename;
    }
    RSMission mission;
    mission.InitFromRAM(data, size);
    return mission.mission_data.world_filename;
}

bool byLabel(const WorldEntry &a, const WorldEntry &b) {
    return a.label < b.label;
}

} // namespace

std::vector<WorldEntry> listWorlds(AssetManager &assets, const std::string &dataDir, WorldFormat format, RSGameFlow &gameflow) {
    std::vector<WorldEntry> missions;
    std::vector<WorldEntry> worlds;
    std::map<std::string, bool> seen;
    if (gameflow.game.mlst != nullptr) {
        for (std::string *name : gameflow.game.mlst->data) {
            if (name == nullptr || name->empty() || seen[upper(*name)]) {
                continue;
            }
            seen[upper(*name)] = true;
            WorldEntry entry;
            entry.format = format;
            entry.mission = true;
            entry.label = upper(*name);
            entry.file = upper(assets.mission_root_path + *name + ".IFF");
            TreEntry *e = assets.GetEntryByName(entry.file);
            if (e == nullptr) {
                printf("WorldScene: mission %s of the game flow not in the data\n", entry.file.c_str());
                continue;
            }
            entry.world = worldOfMission(format, e->data, e->size);
            std::unique_ptr<RSWorld> world = loadWorld(assets, entry.world);
            if (!world || world->tera.empty()) {
                printf("WorldScene: mission %s, no world %s\n", entry.label.c_str(), entry.world.c_str());
                continue;
            }
            entry.terrain = terrainOf(assets, dataDir, format, world->tera);
            if (entry.terrain.empty()) {
                printf("WorldScene: mission %s, no terrain %s\n", entry.label.c_str(), world->tera.c_str());
                continue;
            }
            missions.push_back(entry);
        }
    }
    // the worlds without a mission: the files of the missions folder that are worlds (Strike Commander, Tactical Operations)
    if (format == WorldFormat::STRIKE_COMMANDER) {
        for (size_t t = 0; t < assets.tres.size(); t++) {
            for (TreEntry *e : assets.tres[t]->entries) {
                std::string file = e->name;
                std::string name = upper(file);
                size_t at = name.find("\\MISSIONS\\");
                if (at == std::string::npos || name.size() < 4 || name.compare(name.size() - 4, 4, ".IFF") != 0) {
                    continue;
                }
                std::string label = name.substr(at + 10, name.size() - at - 14);
                if (!worldOfMission(format, e->data, e->size).empty()) {
                    continue;
                }
                RSWorld world;
                world.InitFromRAM(e->data, e->size);
                if (world.tera.empty()) {
                    continue;
                }
                WorldEntry entry;
                entry.format = format;
                entry.file = file;
                entry.world = label;
                entry.label = label + " (world)";
                entry.terrain = terrainOf(assets, dataDir, format, world.tera);
                if (entry.terrain.empty()) {
                    continue;
                }
                worlds.push_back(entry);
            }
        }
    }
    std::sort(missions.begin(), missions.end(), byLabel);
    std::sort(worlds.begin(), worlds.end(), byLabel);
    missions.insert(missions.end(), worlds.begin(), worlds.end());
    printf("WorldScene: %zu missions of the game flow, %zu worlds\n", missions.size() - worlds.size(), worlds.size());
    return missions;
}

WorldScene::WorldScene(AssetManager &assets, RSPalette &palette, r4::render::Renderer &renderer) : assets_(assets), palette_(palette), renderer_(renderer) {
    root_ = r4::scene::make<r4::scene::Group>();
    root_->setName("world (libRealSpace axes)");
    root_->setMatrix(r4bridge::realSpaceToR4());
    terrain_ = r4::scene::make<r4::scene::Switch>();
    terrain_->setName("terrain");
    mapLayer_ = r4::scene::make<r4::scene::Switch>();
    mapLayer_->setName("objects of the map");
    partsLayer_ = r4::scene::make<r4::scene::Switch>();
    partsLayer_->setName("parts of the mission");
    overlays_ = r4::scene::make<r4::scene::Switch>();
    overlays_->setName("overlays (runways)");
    forests_ = r4::scene::make<r4::scene::Switch>();
    forests_->setName("forests");
    buildings_ = r4::scene::make<r4::scene::Switch>();
    buildings_->setName("buildings");
    root_->addChild(terrain_);
    root_->addChild(overlays_);
    root_->addChild(forests_);
    root_->addChild(buildings_);
    root_->addChild(mapLayer_);
    root_->addChild(partsLayer_);
}

WorldScene::~WorldScene() {
    clear();
    R4Renderer *renderer = R4Renderer::current();
    if (renderer != nullptr && renderer->mapDecor() == &decor_) {
        renderer->setMapDecor(nullptr);
    }
}

void WorldScene::clear() {
    releaseArea();
    mapLayer_->removeAllChildren();
    partsLayer_->removeAllChildren();
    areaNodes_.clear();
    sceneLayers_.clear();
    scenes_.clear();
    partsWithoutScene = 0;
    areas_.clear();
    areaShapes_.clear();
    objects_.clear();
    parts_.clear();
    mapObjects_.clear();
    placed_.clear();
    sc_mission_.reset();
    ps_mission_.reset();
    wog_mission_.reset();
    mission_ = nullptr;
    area_.reset();
    world_.reset();
    entities_.clear();
}

r4::scene::NodePtr WorldScene::object(const std::string &name, float *radius) {
    auto it = objects_.find(name);
    if (it == objects_.end()) {
        r4::scene::NodePtr node;
        TreEntry *e = assets_.GetEntryByName(upper(assets_.object_root_path + name + ".IFF"));
        if (e) {
            auto entity = std::make_unique<RSEntity>();
            entity->InitFromRAM(e->data, e->size, name);
            auto model = r4bridge::toModel(entity.get(), *palette_.GetColorPalette(), palette_.ranges, lighting, r4bridge::Axes::REAL_SPACE);
            if (model) {
                node = renderer_.upload(*model);
                node->setName(name);
            }
            entities_[name] = std::move(entity);
        }
        it = objects_.emplace(name, node).first;
    }
    if (radius) {
        *radius = it->second ? it->second->bounds().radius : 0;
    }
    return it->second;
}

bool WorldScene::load(const WorldEntry &entry, std::string &error) {
    Uint64 t0 = SDL_GetPerformanceCounter();
    clear();
    TreEntry *e = assets_.GetEntryByName(entry.file);
    if (!e) {
        error = "not in the TRE: " + entry.file;
        return false;
    }
    if (entry.mission) {
        if (entry.format == WorldFormat::PACIFIC_STRIKE) {
            ps_mission_ = std::make_unique<PSMissionParser>();
            mission_ = ps_mission_.get();
        } else if (entry.format == WorldFormat::WINGS_OF_GLORY) {
            wog_mission_ = std::make_unique<WOGMissionParser>();
            mission_ = wog_mission_.get();
        } else {
            sc_mission_ = std::make_unique<RSMission>();
            mission_ = sc_mission_.get();
        }
        mission_->InitFromRAM(e->data, e->size);
    }
    world_ = loadWorld(assets_, entry.world);
    if (!world_) {
        error = "no world " + entry.world;
        return false;
    }
    worldName = entry.world;
    terrainName = entry.terrain;
    hasLight = world_->has_light;
    lighting = {};
    if (hasLight) {
        float total = (float)(world_->light_ambient_weight + world_->light_weight);
        if (total > 0) {
            lighting.ambient = world_->light_ambient_weight / total;
            lighting.light = world_->light_weight / total;
        }
        r4::Vec3 d{(float)world_->light_direction[0], (float)world_->light_direction[1], (float)world_->light_direction[2]};
        if (r4::length(d) > 0) {
            lightTowards = r4::normalize(d);
        }
        SCRenderer::instance().setObjectLight(world_->light_ambient_weight, world_->light_weight, world_->light_direction[0], world_->light_direction[1], world_->light_direction[2]);
    }

    if (!assets_.GetEntryByName(assets_.txm_filename) || !assets_.GetEntryByName(assets_.acc_filename)) {
        error = "no " + assets_.txm_filename + " or " + assets_.acc_filename + " in the TRE (TEXTURES.TRE)";
        return false;
    }
    if (entry.format == WorldFormat::PACIFIC_STRIKE) {
        auto ps = std::make_unique<PSArea>();
        ps->InitFromZipFileName(entry.terrain);
        area_ = std::move(ps);
    } else if (entry.format == WorldFormat::WINGS_OF_GLORY) {
        auto wog = std::make_unique<WOGArea>();
        wog->InitFromWOGFileName(entry.terrain);
        area_ = std::move(wog);
    } else {
        area_ = std::make_unique<RSArea>();
        area_->InitFromPAKFileName(entry.terrain.c_str());
    }
    for (MapObject &o : area_->objects) {
        float radius = 0;
        std::string name(o.name, strnlen(o.name, sizeof o.name));
        r4::scene::NodePtr node = object(name, &radius);
        o.entity = entities_.count(name) ? entities_[name].get() : nullptr;
        Placed placed{nullptr, o.entity, r4bridge::mapObjectMatrix(o), false};
        r4::Mat4 m = placedMatrix(placed);
        if (node) {
            placed.node = r4::scene::make<r4::scene::Group>();
            placed.node->setName(name);
            placed.node->setMatrix(m);
            placed.node->addChild(node);
            mapLayer_->addChild(placed.node);
            placed_.push_back(placed);
        }
        mapObjects_.push_back({name, r4::transformPoint(r4bridge::realSpaceToR4(), r4::translationOf(m)), radius, node != nullptr});
    }

    start = {0, 0, 0};
    if (mission_) {
        placeParts();
    }
    renderer_.device().endHostInterop();
    useArea();
    renderer_.device().beginHostInterop();
    R4Screen::countInterop();
    loadMs = (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency();
    return true;
}

AREA *WorldScene::areaOf(int id) const {
    const std::vector<AREA *> &areas = mission_->mission_data.areas;
    return id >= 0 && id < (int)areas.size() ? areas[id] : nullptr;
}

bool WorldScene::isAircraft(const MISN_PART *part) const {
    auto it = entities_.find(part->member_name);
    return it != entities_.end() && it->second->entity_type == EntityType::jet;
}

void WorldScene::putOnGround(MISN_PART *part) {
    const float ground = area_->getY(part->position.x, part->position.z);
    const bool parked = isAircraft(part) && std::abs(ground - part->position.y) <= 10;
    if (parked || part->position.y < ground) {
        part->position.y = ground;
    }
}

std::shared_ptr<r4::scene::Group> WorldScene::areaNode(int id) {
    auto it = areaNodes_.find(id);
    if (it != areaNodes_.end()) {
        return it->second;
    }
    auto group = r4::scene::make<r4::scene::Group>();
    AREA *area = areaOf(id);
    group->setName(area ? "Area " + std::to_string(id) + ": " + area->AreaName : std::string("No area"));
    partsLayer_->addChild(group);
    areaNodes_[id] = group;
    return group;
}

void WorldScene::placeParts() {
    MISN &data = mission_->mission_data;
    MISN_PART *player = mission_->getPlayerCoord();
    const std::vector<PartInvocation> invocations = invocationsOf(data);

    for (size_t i = 0; i < data.parts.size(); i++) {
        MISN_PART *part = data.parts[i];
        object(part->member_name, nullptr);
        if (part == player) {
            if (AREA *a = areaOf(part->area_id); a && part->area_id != r4bridge::AREA_NONE && part->placement == r4bridge::PLACEMENT_IN_AREA) {
                part->position += a->position;
            }
            continue;
        }
        if (part->area_id == r4bridge::AREA_NONE && part->placement == r4bridge::PLACEMENT_IN_AREA) {
            continue;
        }
        if (part->placement != r4bridge::PLACEMENT_IN_AREA) {
            const int s = invocations[i].scene;
            AREA *a = s >= 0 ? areaOf(data.scenes[s]->area_id) : nullptr;
            if (a == nullptr) {
                a = areaOf(part->area_id);
            }
            if (a) {
                part->position = a->position + part->relative_position;
                part->azymuth = part->relative_azymuth % 360;
            }
        } else if (AREA *a = areaOf(part->area_id)) {
            if (invocations[i].by_script) {
                part->position += activationOrigin(data, *part, *a, ps_mission_ == nullptr);
            } else {
                part->position += a->position;
            }
        }
        putOnGround(part);
        if (invocations[i].by_script || part->placement != r4bridge::PLACEMENT_IN_AREA) {
            const int s = invocations[i].scene;
            printf("WorldScene: part %d %s, scene %d%s, %s, at (%.0f, %.0f, %.0f)\n", part->id, part->member_name.c_str(), s, invocations[i].by_script ? " by its scripts" : "", part->placement != r4bridge::PLACEMENT_IN_AREA ? "from the center of the area" : "in its area", part->position.x, part->position.y, part->position.z);
        }
    }

    for (size_t a = 0; a < data.areas.size(); a++) {
        AREA *ar = data.areas[a];
        r4::Vec3 at = r4::transformPoint(r4bridge::realSpaceToR4(), {ar->position.x, ar->position.y, ar->position.z});
        float radius = std::max(1000.0f, 0.5f * (float)std::max(ar->AreaWidth, ar->AreaHeight));
        areas_.push_back({"Area " + std::to_string(a) + ": " + ar->AreaName, at, radius, true});
        areaShapes_.push_back(shapeOf(*ar, areas_.back().name, at));
    }
    for (size_t s = 0; s < data.scenes.size(); s++) {
        int id = data.scenes[s]->area_id;
        AREA *a = areaOf(id);
        Scene sc;
        sc.label = (a ? std::string(a->AreaName) : std::string("No area")) + " / Scene " + std::to_string(s);
        sc.area = a ? id : -1;
        sc.enabled = data.scenes[s]->is_enabled != 0;
        scenes_.push_back(sc);
        auto layer = r4::scene::make<r4::scene::Switch>();
        layer->setName("Scene " + std::to_string(s));
        areaNode(a ? id : -1)->addChild(layer);
        sceneLayers_.push_back(layer);
    }
    {
        auto layer = r4::scene::make<r4::scene::Switch>();
        layer->setName("no scene");
        layer->setValue(r4::scene::Switch::kNone);
        partsLayer_->addChild(layer);
        sceneLayers_.push_back(layer);
    }
    for (size_t i = 0; i < data.parts.size(); i++) {
        MISN_PART *part = data.parts[i];
        float radius = 0;
        r4::scene::NodePtr node = object(part->member_name, &radius);
        part->entity = entities_.count(part->member_name) ? entities_[part->member_name].get() : nullptr;
        int s = invocations[i].scene;
        if (s < 0) {
            partsWithoutScene++;
        } else {
            scenes_[s].parts++;
        }
        const bool flies = isAircraft(part) && part->position.y > area_->getY(part->position.x, part->position.z) + 10;
        Placed placed{nullptr, part->entity, r4bridge::missionPartMatrix(*part), flies};
        r4::Mat4 m = placedMatrix(placed);
        if (node) {
            placed.node = r4::scene::make<r4::scene::Group>();
            placed.node->setName(part->member_name);
            placed.node->setMatrix(m);
            placed.node->addChild(node);
            sceneLayers_[s < 0 ? data.scenes.size() : (size_t)s]->addChild(placed.node);
            placed_.push_back(placed);
        }
        r4::Vec3 at = r4::transformPoint(r4bridge::realSpaceToR4(), r4::translationOf(m));
        std::string label = part->member_name + (part == player ? " (player)" : "");
        parts_.push_back({label, at, radius, node != nullptr, s});
        Item &item = parts_.back();
        item.id = part->id;
        item.team = part->team;
        item.area = part->area_id == r4bridge::AREA_NONE ? -1 : part->area_id;
        item.speed = part->speed;
        item.heading = (float)part->azymuth;
        item.player = part == player;
        item.friendly = player != nullptr && part->team == player->team;
        item.aircraft = isAircraft(part);
        item.from_player = part->placement != r4bridge::PLACEMENT_IN_AREA;
        item.by_script = invocations[i].by_script;
        if (part == player) {
            start = at;
        }
    }
}

r4::Mat4 WorldScene::placedMatrix(const Placed &p) const {
    return onGround_ ? r4bridge::onGround(area_.get(), p.entity, p.matrix, p.flies) : p.matrix;
}

void WorldScene::setOnGround(bool on) {
    onGround_ = on;
    for (const Placed &p : placed_) {
        p.node->setMatrix(placedMatrix(p));
    }
}

void WorldScene::showOverlays(bool on) {
    overlays_->setValue(on ? r4::scene::Switch::kAll : r4::scene::Switch::kNone);
}
void WorldScene::showScene(int scene, bool on) {
    size_t i = scene < 0 ? sceneLayers_.size() - 1 : (size_t)scene;
    if (i < sceneLayers_.size()) {
        sceneLayers_[i]->setValue(on ? r4::scene::Switch::kAll : r4::scene::Switch::kNone);
    }
}

void WorldScene::releaseArea() {
    terrain_->removeAllChildren();
    overlays_->removeAllChildren();
    forests_->removeAllChildren();
    buildings_->removeAllChildren();
    terrainLods_.clear();
    terrainQuads_.clear();
    forestTrees = 0;
    buildings = 0;
    overlayTriangles = 0;
    terrainTriangles = 0;
    terrainTextures = 0;
    terrainBlocks = 0;
    R4Renderer *renderer = R4Renderer::current();
    if (area_ && renderer != nullptr) {
        renderer->useArea(nullptr);
    }
}

void WorldScene::useArea() {
    R4Renderer *renderer = R4Renderer::current();
    if (renderer == nullptr || !renderer->active()) {
        printf("WorldScene: no R4Renderer, no map\n");
        return;
    }
    renderer->setMapDecor(area_->tileSet() == AreaTileSet::WINGS_OF_GLORY ? &decor_ : nullptr);
    std::vector<r4::Vec3> keepOut;
    for (const Item &part : parts_) {
        keepOut.push_back({part.position.x, -part.position.y, std::max(part.radius * 1.2f, 40.0f)});
    }
    renderer->useArea(area_.get(), &keepOut);
    areaVersion_ = renderer->areaVersion();
    terrain_->removeAllChildren();
    overlays_->removeAllChildren();
    forests_->removeAllChildren();
    buildings_->removeAllChildren();
    if (renderer->terrain()) {
        terrain_->addChild(renderer->terrain());
        readTerrain(*renderer->terrain());
    }
    if (renderer->overlay()) {
        overlays_->addChild(renderer->overlay());
        overlayTriangles = trianglesOf(*renderer->overlay());
    }
    if (renderer->forests()) {
        forests_->addChild(renderer->forests());
    }
    if (renderer->buildings()) {
        buildings_->addChild(renderer->buildings());
    }
    forestTrees = renderer->areaStats().trees;
    buildings = renderer->areaStats().buildings;
    const R4Settings &settings = renderer->settings();
    printf("WorldScene: map of the game, forests %s, density %.2f, buildings %s, %zu trees, %zu buildings\n", settings.forests ? "on" : "off", settings.forestDensity, settings.buildings ? "on" : "off", forestTrees, buildings);
}

bool WorldScene::refreshArea() {
    R4Renderer *renderer = R4Renderer::current();
    if (!area_ || renderer == nullptr || (!renderer->areaDirty() && renderer->areaVersion() == areaVersion_)) {
        return false;
    }
    useArea();
    return true;
}

void WorldScene::readTerrain(r4::scene::Node &terrain) {
    terrainLods_.clear();
    terrainQuads_.clear();
    terrainTriangles = 0;
    terrainTextures = r4bridge::terrainImages(area_.get()).size();
    std::vector<r4::scene::Node *> stack{&terrain};
    while (!stack.empty()) {
        r4::scene::Node *n = stack.back();
        stack.pop_back();
        if (n->name().compare(0, 4, "LVL0") == 0) {
            terrainTriangles += trianglesOf(*n);
        }
        if (n->type() == r4::scene::NodeType::LOD) {
            auto *lod = static_cast<r4::scene::LOD *>(n);
            if (lod->children().size() == 2) {
                terrainQuads_.push_back({lod, lod->ranges()});
            } else {
                terrainLods_.push_back({lod, lod->ranges()});
            }
        }
        for (const auto &c : n->children()) {
            stack.push_back(c.get());
        }
    }
    terrainBlocks = terrainLods_.size();
    setTerrainLod(terrainLod_);
}

void WorldScene::showBuildings(bool on) {
    buildings_->setValue(on ? r4::scene::Switch::kAll : r4::scene::Switch::kNone);
}

void WorldScene::showForests(bool on) {
    forests_->setValue(on ? r4::scene::Switch::kAll : r4::scene::Switch::kNone);
}

r4::Sphere WorldScene::mapBounds() const {
    return {{0, 0, 0}, BLOCK_WIDTH * BLOCK_PER_MAP_SIDE * 0.5f * std::sqrt(2.0f)};
}

bool WorldScene::groundHeight(r4::Vec3 p, float &height) const {
    if (!area_) {
        return false;
    }
    const float half = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2 - 1;
    if (std::abs(p.x) >= half || std::abs(p.y) >= half) {
        return false;
    }
    height = area_->getY(p.x, -p.y);
    return true;
}

void WorldScene::setTerrainLod(int mode) {
    terrainLod_ = mode;
    for (auto &[lod, byDistance] : terrainLods_) {
        std::vector<float> ranges = byDistance;
        for (size_t i = 0; mode > 0 && i < ranges.size(); i++) {
            ranges[i] = (int)i <= mode - 1 ? 0.0f : 1e30f;
        }
        lod->setRanges(ranges);
    }
    for (auto &[lod, byDistance] : terrainQuads_) {
        if (mode == 0) {
            lod->setRanges(byDistance);
        } else if (mode == NUM_LODS) {
            lod->setRanges({0, 0, 1e30f});
        } else {
            lod->setRanges({0, 1e30f, 1e30f});
        }
    }
}

void WorldScene::showTerrain(bool on) {
    terrain_->setValue(on ? r4::scene::Switch::kAll : r4::scene::Switch::kNone);
}
void WorldScene::showMapObjects(bool on) {
    mapLayer_->setValue(on ? r4::scene::Switch::kAll : r4::scene::Switch::kNone);
}
void WorldScene::showParts(bool on) {
    partsLayer_->setValue(on ? r4::scene::Switch::kAll : r4::scene::Switch::kNone);
}
