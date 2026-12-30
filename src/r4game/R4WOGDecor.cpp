//
//  R4WOGDecor.cpp
//  libRealSpace
//
#include "R4WOGDecor.h"
#include "R4Renderer.h"
#include "R4Screen.h"

#include "R4WOGWorld.h"

#include "realspace/RSArea.h"
#include "realspace/RSEntity.h"
#include "realspace/RSImage.h"
#include "wings_of_glory/WOGTreeSet.h"
#include "wings_of_glory/WOGEntity.h"
#include "engine/Config.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

R4WOGDecor::R4WOGDecor() {
    this->readSettings();
}

R4WOGDecor::~R4WOGDecor() {
    this->release();
}

float R4WOGDecor::number(const char *key, float fallback) {
    std::string v = Config::getInstance().getString("WOGR4", key, "");
    return v.empty() ? fallback : (float)std::atof(v.c_str());
}

void R4WOGDecor::readSettings() {
    this->settings.treeScale = std::max(0.05f, number("tree_scale", this->settings.treeScale));
    this->settings.grovesPerKm2 = std::max(0.0f, number("groves_per_km2", this->settings.grovesPerKm2));
    this->settings.groveTreesMin = std::max(1.0f, number("grove_trees_min", this->settings.groveTreesMin));
    this->settings.groveTreesMax = std::max(this->settings.groveTreesMin, number("grove_trees_max", this->settings.groveTreesMax));
    this->settings.groveRadiusMin = std::max(1.0f, number("grove_radius_min", this->settings.groveRadiusMin));
    this->settings.groveRadiusMax = std::max(this->settings.groveRadiusMin, number("grove_radius_max", this->settings.groveRadiusMax));
    this->settings.firstTreeShare = std::clamp(number("first_tree_share", this->settings.firstTreeShare), 0.0f, 1.0f);
    this->settings.trunkHeight = std::clamp(number("trunk_height", this->settings.trunkHeight), 0.0f, 1.0f);
    this->settings.trunkWidth = std::clamp(number("trunk_width", this->settings.trunkWidth), 0.0f, 1.0f);
    this->settings.houseDensity = std::max(0.0f, number("house_density", this->settings.houseDensity));
    this->settings.trenchHeight = std::max(0.0f, number("trench_height", this->settings.trenchHeight));
    this->settings.trenchSlope = std::max(0.1f, number("trench_slope", this->settings.trenchSlope));
    std::printf("[R4WOGDecor] arbres x %.2f, %.1f bosquets par km2 de %.0f a %.0f arbres sur %.0f a %.0f m, %.0f %% verts, tronc %.2f x %.2f ; maisons x %.2f ; tranchees %.1f m, pente %.1f m\n", this->settings.treeScale, this->settings.grovesPerKm2, this->settings.groveTreesMin, this->settings.groveTreesMax, this->settings.groveRadiusMin, this->settings.groveRadiusMax, this->settings.firstTreeShare * 100.0f, this->settings.trunkHeight, this->settings.trunkWidth, this->settings.houseDensity, this->settings.trenchHeight, this->settings.trenchSlope);
}

void R4WOGDecor::release() {
    for (RSEntity *entity : this->houseEntities) {
        delete entity;
    }
    this->houseEntities.clear();
}

void R4WOGDecor::build(R4Renderer &renderer, RSArea *area, const std::vector<r4::Vec3> &keepOut, r4::scene::NodePtr &forests, size_t &trees, r4::scene::NodePtr &buildings, size_t &buildingCount) {
    if (area == nullptr || area->tileSet() != AreaTileSet::WINGS_OF_GLORY) {
        return;
    }
    if (renderer.settings().buildings) {
        R4Screen *screen = R4Screen::current();
        screen->device().beginHostInterop();
        R4Screen::countInterop();
        auto decor = r4::scene::make<r4::scene::Group>();
        decor->setName("wog decor");
        decor->setMask(R4Renderer::kBatchMask);
        r4::scene::NodePtr houses = this->makeHouses(renderer, area, keepOut, buildingCount);
        if (houses) {
            decor->addChild(houses);
        }
        size_t trenchCells = 0;
        r4::scene::NodePtr trenches = this->makeTrenches(renderer, area, trenchCells);
        if (trenches) {
            decor->addChild(trenches);
        }
        screen->device().endHostInterop();
        buildings = decor;
    }
    if (renderer.settings().forests) {
        forests = this->makeForests(renderer, area, keepOut, trees);
    }
}

// comme makeForests : des blocs d'arbres, chacun un LOD avec un instancier par type d'arbre de TREES.IFF
r4::scene::NodePtr R4WOGDecor::makeForests(R4Renderer &renderer, RSArea *area, const std::vector<r4::Vec3> &keepOut, size_t &trees) {
    TreEntry *entry = AssetManager::getInstance().GetEntryByName("..\\..\\DATA\\OBJECTS\\TREES.IFF");
    if (entry == nullptr) {
        std::printf("[R4WOGDecor] TREES.IFF absent, pas d'arbres\n");
        return nullptr;
    }
    WOGTreeSet treeSet;
    treeSet.InitFromRam(entry->data, entry->size);
    int typeCount = std::min((int)treeSet.types.size(), (int)r4bridge::TREE_SPECIES_COUNT);
    if (typeCount == 0) {
        return nullptr;
    }
    const float treeNear = renderer.settings().treeDetailKm * 1000.0f;
    const float treeFar = renderer.settings().treeKm * 1000.0f;
    r4bridge::WOGForestSettings fs;
    fs.density = renderer.settings().forestDensity;
    fs.typeCount = typeCount;
    fs.grovesPerKm2 = settings.grovesPerKm2;
    fs.groveTreesMin = (int)settings.groveTreesMin;
    fs.groveTreesMax = (int)settings.groveTreesMax;
    fs.groveRadiusMin = settings.groveRadiusMin;
    fs.groveRadiusMax = settings.groveRadiusMax;
    fs.firstTypeShare = settings.firstTreeShare;
    for (const r4::Vec3 &k : keepOut) {
        fs.keepOut.push_back(r4::Vec3(k.x, k.y, std::max(k.z * 2, 150.0f)));
    }
    for (const MapObject &object : area->objects) {
        fs.keepOut.push_back(r4::Vec3(object.position.x, object.position.z, 150.0f));
    }
    std::vector<r4bridge::ForestChunk> chunks = r4bridge::wogForestChunks(area, fs);
    if (chunks.empty() || fs.density <= 0) {
        return nullptr;
    }
    R4Screen *screen = R4Screen::current();
    std::vector<r4::scene::InstancePart> parts[r4bridge::TREE_SPECIES_COUNT];
    screen->device().beginHostInterop();
    R4Screen::countInterop();
    for (int type = 0; type < typeCount; type++) {
        WOGTreeSet::TreeType *treeType = treeSet.types[type];
        if (treeType->SHAP.GetNumImages() == 0) {
            continue;
        }
        // la valeur de INFO (20 et 17,5) prise comme hauteur, multipliée par tree_scale de [WOGR4]
        auto model = r4bridge::imageTreeModel(treeType->SHAP.GetShape(0), renderer.areaPalette(), treeType->height * settings.treeScale, settings.trunkHeight, settings.trunkWidth, "WOG tree " + std::to_string(type));
        parts[type] = r4::scene::collectParts(*renderer.uploadModel(*model));
        std::printf("[R4WOGDecor] arbre %d, %zu parties de modele\n", type, parts[type].size());
    }
    screen->device().endHostInterop();
    auto forests = r4::scene::make<r4::scene::Group>();
    forests->setName("forests");
    forests->setMask(R4Renderer::kBatchMask);
    std::map<std::pair<int, int>, std::shared_ptr<r4::scene::Group>> blocks;
    r4bridge::WOGForestStats stats;
    for (r4bridge::ForestChunk &chunk : chunks) {
        r4bridge::plantWOGForest(area, fs, chunk, stats);
        auto lod = r4::scene::make<r4::scene::LOD>();
        lod->setCenter(chunk.center);
        std::vector<float> ranges;
        ranges.push_back(0.0f);
        ranges.push_back(treeFar + chunk.radius);
        lod->setRanges(ranges);
        auto group = r4::scene::make<r4::scene::Group>();
        for (int type = 0; type < typeCount; type++) {
            if (parts[type].empty() || chunk.trees[type].empty()) {
                continue;
            }
            auto instancer = r4::scene::make<r4::scene::Instancer>();
            instancer->setUp(r4::Vec3(0.0f, 1.0f, 0.0f));
            instancer->addLevel(parts[type], treeFar);
            trees += chunk.trees[type].size();
            instancer->setPlacements(std::move(chunk.trees[type]));
            instancer->setStatic(treeNear);
            group->addChild(instancer);
        }
        lod->addChild(group);
        int bx = (int)(chunk.cx * fs.chunk / BLOCK_WIDTH);
        int bz = (int)(chunk.cz * fs.chunk / BLOCK_WIDTH);
        auto &block = blocks[std::make_pair(bx, bz)];
        if (!block) {
            block = r4::scene::make<r4::scene::Group>();
            forests->addChild(block);
        }
        block->addChild(lod);
    }
    std::printf("[R4WOGDecor] %zu bosquets, %zu arbres essayes, %zu hors des cases vertes, %zu par les exclusions (%zu exclusions, %zu pistes), %zu plantes\n", stats.groves, stats.tried, stats.offGreen, stats.keptOut, fs.keepOut.size(), area->objectOverlay.size(), stats.planted);
    std::printf("[R4WOGDecor] %zu arbres de TREES.IFF, %zu blocs\n", trees, chunks.size());
    return forests;
}

RSEntity *R4WOGDecor::loadObject(const std::string &name) {
    std::string path = "..\\..\\DATA\\OBJECTS\\" + name + ".IFF";
    TreEntry *entry = AssetManager::getInstance().GetEntryByName(path);
    if (entry == nullptr) {
        std::printf("[R4WOGDecor] %s absent\n", path.c_str());
        return nullptr;
    }
    RSEntity *entity = new WOGEntity();
    entity->InitFromRAM(entry->data, entry->size, path);
    if (entity->vertices.empty()) {
        std::printf("[R4WOGDecor] %s sans geometrie\n", path.c_str());
        delete entity;
        return nullptr;
    }
    houseEntities.push_back(entity);
    return entity;
}

// les maisons sur les textures de ville, un instancier par modèle ; loin des objets de la carte et de la mission
r4::scene::NodePtr R4WOGDecor::makeHouses(R4Renderer &renderer, RSArea *area, const std::vector<r4::Vec3> &keepOut, size_t &houses) {
    static const char *INTACT[8] = {
        "SMHOUS1",
        "SMHOUS2",
        "SMHOUS3",
        "SMHOUS4",
        "SMHOUS5",
        "HOUSE1",
        "HOUSE2",
        "HOUSE3"
    };
    static const char *RUINED[5] = {
        "SMHOUSD1",
        "SMHOUSD2",
        "DHOUSE1",
        "DHOUSE2",
        "DHOUSE3"
    };
    std::vector<RSEntity *> intact;
    std::vector<RSEntity *> ruined;
    r4bridge::WOGHouseSettings hs;
    hs.density = settings.houseDensity;
    for (const char *name : INTACT) {
        if (RSEntity *entity = loadObject(name)) {
            BoudingBox *box = entity->GetBoudingBpx();
            intact.push_back(entity);
            hs.intactRadius.push_back(std::max(std::max(std::fabs(box->min.x), std::fabs(box->max.x)), std::max(std::fabs(box->min.z), std::fabs(box->max.z))));
        }
    }
    for (const char *name : RUINED) {
        if (RSEntity *entity = loadObject(name)) {
            BoudingBox *box = entity->GetBoudingBpx();
            ruined.push_back(entity);
            hs.ruinedRadius.push_back(std::max(std::max(std::fabs(box->min.x), std::fabs(box->max.x)), std::max(std::fabs(box->min.z), std::fabs(box->max.z))));
        }
    }
    for (const r4::Vec3 &k : keepOut) {
        hs.keepOut.push_back(r4::Vec3(k.x, k.y, std::max(k.z * 2, 100.0f)));
    }
    for (const MapObject &object : area->objects) {
        hs.keepOut.push_back(r4::Vec3(object.position.x, object.position.z, 100.0f));
    }
    std::vector<r4bridge::WOGHouse> placed = r4bridge::wogHouses(area, hs);
    if (placed.empty()) {
        return nullptr;
    }
    std::vector<std::vector<r4::scene::Placement>> intactPlacements(intact.size());
    std::vector<std::vector<r4::scene::Placement>> ruinedPlacements(ruined.size());
    for (const r4bridge::WOGHouse &house : placed) {
        if (house.ruined) {
            ruinedPlacements[house.model].push_back(house.placement);
        } else {
            intactPlacements[house.model].push_back(house.placement);
        }
    }
    const float houseFar = 20000.0f;
    auto group = r4::scene::make<r4::scene::Group>();
    group->setName("wog houses");
    for (size_t k = 0; k < intact.size() + ruined.size(); k++) {
        bool isRuined = k >= intact.size();
        RSEntity *entity = isRuined ? ruined[k - intact.size()] : intact[k];
        std::vector<r4::scene::Placement> &placements = isRuined ? ruinedPlacements[k - intact.size()] : intactPlacements[k];
        if (placements.empty()) {
            continue;
        }
        r4::scene::NodePtr node = renderer.modelOf(entity);
        if (!node) {
            continue;
        }
        auto instancer = r4::scene::make<r4::scene::Instancer>();
        instancer->setUp(r4::Vec3(0.0f, 1.0f, 0.0f));
        instancer->addLevel(r4::scene::collectParts(*node), houseFar);
        houses += placements.size();
        std::printf("[R4WOGDecor] %zu maisons %s\n", placements.size(), entity->name.c_str());
        instancer->setPlacements(std::move(placements));
        instancer->setStatic(houseFar);
        group->addChild(instancer);
    }
    std::printf("[R4WOGDecor] %zu maisons sur les cases de ville\n", houses);
    return group;
}

// les parapets des tranchées, un modèle par texture de tranchée, posé sur chaque case qui l'emploie
r4::scene::NodePtr R4WOGDecor::makeTrenches(R4Renderer &renderer, RSArea *area, size_t &trenches) {
    const float trenchFar = 20000.0f;
    std::vector<r4bridge::WOGTrenchCell> cells = r4bridge::wogTrenchCells(area);
    if (cells.empty()) {
        return nullptr;
    }
    std::map<int, std::vector<r4::scene::Placement>> byImage;
    for (const r4bridge::WOGTrenchCell &cell : cells) {
        r4::scene::Placement placement;
        placement.position = cell.corner;
        byImage[cell.image].push_back(placement);
    }
    auto group = r4::scene::make<r4::scene::Group>();
    group->setName("wog trenches");
    for (auto &entry : byImage) {
        RSImage *image = area->GetImageByID((size_t)entry.first);
        if (image == nullptr || image->data == nullptr || image->width < 4 || image->height < 4) {
            continue;
        }
        auto model = r4bridge::trenchModel(image, renderer.areaPalette(), BLOCK_WIDTH / 20.0f, settings.trenchHeight, settings.trenchSlope, "WOG trench " + std::to_string(entry.first));
        if (model->meshes.empty() || model->meshes[0].vertices.empty()) {
            continue;
        }
        r4::scene::NodePtr node = renderer.uploadModel(*model);
        auto instancer = r4::scene::make<r4::scene::Instancer>();
        instancer->setUp(r4::Vec3(0.0f, 1.0f, 0.0f));
        instancer->addLevel(r4::scene::collectParts(*node), trenchFar);
        trenches += entry.second.size();
        std::printf("[R4WOGDecor] tranchee %d, %zu sommets, %zu cases\n", entry.first, model->meshes[0].vertices.size(), entry.second.size());
        instancer->setPlacements(std::move(entry.second));
        instancer->setStatic(trenchFar);
        group->addChild(instancer);
    }
    std::printf("[R4WOGDecor] %zu cases de tranchee\n", trenches);
    return group;
}

