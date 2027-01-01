//
//  WorldScene.h - a mission, or a world alone, loaded by libRealSpace and drawn by R4nkine.
//
#pragma once

#include "../../r4bridge/R4Bridge.h"
#include "../../r4bridge/R4World.h"
#include "../../r4game/R4WOGDecor.h"

#include "r4/render/renderer.h"
#include "r4/scene/node.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

class AssetManager;
class RSArea;
class RSEntity;
class RSMission;
class RSPalette;
class RSWorld;
class RSGameFlow;
class PSMissionParser;
class WOGMissionParser;
struct AREA;
struct MISN_PART;

// the format of the missions and of the terrains of a game, read as the game reads them
enum class WorldFormat {
    // RSMission, RSArea::InitFromPAKFileName (Strike Commander, Tactical Operations)
    STRIKE_COMMANDER,
    // PSMissionParser, PSArea::InitFromZipFileName (..\..\DATA\TERRAIN\<tera>.ZIP)
    PACIFIC_STRIKE,
    // WOGMissionParser, WOGArea::InitFromWOGFileName (..\..\DATA\TERRAIN\<tera>.PAK)
    WINGS_OF_GLORY
};

// an entry of the list: a mission, or a world without a mission
struct WorldEntry {
    std::string label;   // MISN-A1, or TURKEY (world)
    std::string file;    // ..\..\DATA\MISSIONS\MISN-A1.IFF
    std::string world;   // SYRIA22
    std::string terrain; // SYRIA.PAK
    bool mission = false;
    WorldFormat format = WorldFormat::STRIKE_COMMANDER;
};

// the missions of the list of the game flow (chunk MLST of AssetManager::gameflow_filename, read by gameflow), with their terrain;
// for the format of Strike Commander, also the worlds without a mission of the TRE files
std::vector<WorldEntry> listWorlds(AssetManager &assets, const std::string &dataDir, WorldFormat format, RSGameFlow &gameflow);

class WorldScene {
public:
    WorldScene(AssetManager &assets, RSPalette &palette, r4::render::Renderer &renderer);
    ~WorldScene();

    bool load(const WorldEntry &entry, std::string &error);
    // 0 by distance (the LOD nodes), 1..3 a fixed level everywhere (the world_detail of the game)
    void setTerrainLod(int mode);
    bool refreshArea();
    // R4nkine's axes; false out of the map
    bool groundHeight(r4::Vec3 p, float &height) const;
    // the map, without the skirts that run to the edge of the world
    r4::Sphere mapBounds() const;

    r4::scene::NodePtr root() const {
        return root_;
    }
    RSMission *mission() const {
        return mission_;
    }
    RSArea *area() const {
        return area_.get();
    }
    void showTerrain(bool on);
    void showMapObjects(bool on);
    void showParts(bool on);
    void showOverlays(bool on);
    // the map objects and mission parts set on the terrain, the flying aircraft only raised over it (r4bridge::onGround)
    void setOnGround(bool on);
    bool onGround() const {
        return onGround_;
    }
    void showForests(bool on);
    void showBuildings(bool on);
    size_t buildings = 0; // in the cities
    size_t forestTrees = 0;
    // scene -1: the parts of no scene
    void showScene(int scene, bool on);

    struct Item {
        std::string name;
        r4::Vec3 position; // R4nkine's axes
        float radius;
        bool found;     // its object is in the TRE
        int scene = -2; // the scene that makes it appear; -1: none, -2: not a part
        int id = -1;
        int team = -1;
        int area = -1;
        int speed = 0;
        float heading = 0;
        bool player = false;
        bool friendly = false;
        bool aircraft = false;
        bool from_player = false;
        bool by_script = false;
    };
    struct AreaShape {
        std::string label;
        r4::Vec3 center{0, 0, 0};
        std::vector<r4::Vec3> outline;
        float height = 0;
        float sphere_radius = 0;
    };
    const std::vector<AreaShape> &areaShapes() const {
        return areaShapes_;
    }
    struct Scene {
        std::string label;
        size_t parts = 0;
        int area = -1;
        bool enabled = false;
    };
    const std::vector<Scene> &scenes() const {
        return scenes_;
    }
    size_t partsWithoutScene = 0;
    const std::vector<Item> &parts() const {
        return parts_;
    }
    const std::vector<Item> &mapObjects() const {
        return mapObjects_;
    }
    // entering one starts its scenes
    const std::vector<Item> &areas() const {
        return areas_;
    }
    std::string worldName;
    std::string terrainName;
    size_t terrainTriangles = 0;
    size_t terrainTextures = 0;
    size_t overlayTriangles = 0;
    size_t terrainBlocks = 0;
    double loadMs = 0;
    bool hasLight = false;
    r4::Vec3 lightTowards{0, 0, 1}; // R4nkine's axes, towards the light
    r4bridge::Lighting lighting;
    r4::Vec3 start{0, 0, 0}; // where to look first: the player, or the middle

private:
    // loaded once and shared; null when it is not in the TRE
    r4::scene::NodePtr object(const std::string &name, float *radius);
    void clear();
    // as the game makes them appear
    void placeParts();
    // the area of the mission, null without one
    AREA *areaOf(int id) const;
    bool isAircraft(const MISN_PART *part) const;
    // raised to the ground when under it; an aircraft less than 10 m from it is set on it
    void putOnGround(MISN_PART *part);
    // the node of an area under the layer of the parts, made the first time
    std::shared_ptr<r4::scene::Group> areaNode(int id);
    void useArea();
    void releaseArea();
    void readTerrain(r4::scene::Node &terrain);

    AssetManager &assets_;
    RSPalette &palette_;
    r4::render::Renderer &renderer_;
    // the mission read by the parser of its game; mission_ is the one of the three that is read
    std::unique_ptr<RSMission> sc_mission_;
    std::unique_ptr<PSMissionParser> ps_mission_;
    std::unique_ptr<WOGMissionParser> wog_mission_;
    RSMission *mission_ = nullptr;
    std::unique_ptr<RSWorld> world_;
    std::unique_ptr<RSArea> area_;
    struct Placed {
        std::shared_ptr<r4::scene::Group> node;
        const RSEntity *entity;
        r4::Mat4 matrix;
        bool flies;
    };
    std::vector<Placed> placed_;
    bool onGround_ = true;
    r4::Mat4 placedMatrix(const Placed &p) const;
    std::map<std::string, std::unique_ptr<RSEntity>> entities_;
    std::map<std::string, r4::scene::NodePtr> objects_;
    std::shared_ptr<r4::scene::Group> root_;
    std::shared_ptr<r4::scene::Switch> terrain_;
    std::shared_ptr<r4::scene::Switch> overlays_;
    std::shared_ptr<r4::scene::Switch> mapLayer_;
    std::shared_ptr<r4::scene::Switch> partsLayer_;
    std::shared_ptr<r4::scene::Switch> forests_;
    std::shared_ptr<r4::scene::Switch> buildings_;
    std::map<int, std::shared_ptr<r4::scene::Group>> areaNodes_;
    std::vector<std::shared_ptr<r4::scene::Switch>> sceneLayers_; // the scenes, then "no scene"
    std::vector<Scene> scenes_;
    std::vector<Item> parts_;
    std::vector<Item> mapObjects_;
    std::vector<Item> areas_;
    std::vector<AreaShape> areaShapes_;
    int terrainLod_ = 0;
    std::vector<std::pair<r4::scene::LOD *, std::vector<float>>> terrainLods_;
    std::vector<std::pair<r4::scene::LOD *, std::vector<float>>> terrainQuads_;
    uint64_t areaVersion_ = 0;
    R4WOGDecor decor_;
};
