//
//  R4DebugObjectViewer.h
//  libRealSpace
//
//  The object viewer of r4_debugger (the former executable r4objviewer): the objects, the missions and the worlds of Strike
//  Commander and Tactical Operations, read by libRealSpace and drawn by R4nkine with its own renderer, in the frame of R4Screen.
//  Mouse on the view: left button turns, Shift + left button moves, wheel zooms. Keyboard: up and down arrows, previous or
//  next object; in a mission, W A S D and the arrows move, Q E turn, R F zoom, Shift faster.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "R4DebugView.h"
#include "WorldScene.h"

#include "r4/render/orbit.h"
#include "r4/render/renderer.h"
#include "r4/scene/node.h"

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

class R4DebugObjectViewer : public IActivity, public R4DebugView {
public:
    R4DebugObjectViewer();
    ~R4DebugObjectViewer() override;
    void init(void) override;
    void runFrame(void) override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    struct ObjectEntry {
        std::string label;
        TreEntry *entry{ nullptr };
    };
    struct Thumb {
        std::string name;
        int width{ 0 };
        int height{ 0 };
        int frames{ 0 };
        r4::gpu::TextureHandle texture;
    };
    // the scene graph shown: the open nodes, the hidden nodes and their old mask, the selection
    struct GraphView {
        std::map<const r4::scene::Node *, bool> open;
        std::map<r4::scene::Node *, uint32_t> hiddenMasks;
        const r4::scene::Node *selected{ nullptr };
        r4::Mat4 selectedParent{ 1.0f };
    };

    void listObjects();
    void loadObject(int index);
    void selectObject(int index);
    void loadWorld(int index);
    void selectWorld(int index);
    void resetGraph();
    void makeSelectionMarkers();
    r4::Vec3 sunTowards() const;
    void sunFrom(r4::Vec3 towards);
    float relief() const;
    // the requests of the interface, done at the start of the next frame
    void applyRequests();
    void navigate(float seconds);
    void render();
    r4::scene::Node *graphRows(r4::ui::Context &gui, r4::scene::Node &n, const r4::Mat4 &parent, int depth, r4::Vec3 &center, float &radius);
    void itemList(r4::ui::Context &gui, const std::vector<WorldScene::Item> &items);
    void listPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void viewPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void viewControls(r4::ui::Context &gui, r4::ui::Rect area);

    r4::gpu::Device *device_{ nullptr };
    std::unique_ptr<r4::render::Renderer> renderer_;
    std::unique_ptr<WorldScene> world_;
    RSPalette palette_;
    std::vector<ObjectEntry> objects_;
    std::vector<WorldEntry> worlds_;
    // the TRE files of the game, before PACIFIC.DAT
    size_t game_tres_{ 0 };
    std::unique_ptr<RSEntity> entity_;
    std::shared_ptr<r4::assets::Model> model_;
    r4::scene::NodePtr root_;
    std::shared_ptr<r4::scene::Geode> selection_sphere_;
    std::shared_ptr<r4::scene::Geode> selection_box_;
    std::shared_ptr<r4::scene::Group> selection_;
    std::shared_ptr<r4::scene::Group> top_;
    r4::Sphere bounds_;
    r4bridge::Lighting lighting_;
    std::vector<Thumb> thumbs_;
    size_t model_vertices_{ 0 };
    size_t model_triangles_{ 0 };
    double load_ms_{ 0.0 };
    int current_{ -1 };
    int mode_{ 0 };
    int current_world_{ -1 };
    int terrain_lod_{ 0 };
    bool show_terrain_{ true };
    bool show_map_objects_{ true };
    bool show_parts_{ true };
    bool show_overlays_{ true };
    bool on_ground_{ true };
    bool show_forests_{ true };
    bool show_buildings_{ true };
    int forests_{ 2 };
    int woods_{ 0 };
    std::vector<bool> show_scenes_;
    GraphView graph_;
    bool show_graph_{ false };
    std::string world_error_;
    float sun_heading_{ 0.0f };
    float sun_elevation_{ 0.0f };
    bool dynamic_terrain_light_{ false };
    int relief_choice_{ 2 };
    bool follow_ground_{ true };
    r4::render::Orbit orbit_;
    r4::Vec3 target_{
        0.0f,
        0.0f,
        0.0f
    };
    float distance_{ 10.0f };
    r4::render::Camera camera_;
    r4::Vec3 sky_{
        0.30f,
        0.42f,
        0.60f
    };
    bool wireframe_{ false };
    bool flat_{ false };
    bool gouraud_by_vertex_{ false };
    bool shadows_{ false };
    bool tree_shadows_{ false };
    bool fog_{ true };
    float fog_start_km_{ 120.0f };
    float fog_end_km_{ 450.0f };
    int shadow_range_{ 0 };
    bool open_render_{ false };
    bool open_perf_{ true };
    bool open_object_{ true };
    bool open_textures_{ false };
    bool open_world_{ true };
    bool open_parts_{ false };
    bool open_map_objects_{ false };
    bool open_scenes_{ true };
    bool open_sun_{ false };
    bool open_nav_{ true };
    std::deque<float> frame_ms_;
    std::deque<float> cull_ms_;
    std::deque<float> draw_ms_;
    Uint64 last_frame_{ 0 };
    bool up_down_{ false };
    bool down_down_{ false };
    std::string diag_status_;
    // the requests of the interface
    int request_object_{ -1 };
    int request_world_{ -1 };
    bool request_reload_{ false };
    bool request_diag_{ false };
};
