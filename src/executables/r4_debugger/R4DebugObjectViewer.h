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

    struct Turret {
        const RSEntity::CHLD *mount{ nullptr };
        std::shared_ptr<r4::scene::Group> node;
        r4::Mat4 rest{ 1.0f };
        bool has_arc{ false };
        float azimuth_min{ -180.0f };
        float azimuth_max{ 180.0f };
        float elevation_min{ -180.0f };
        float elevation_max{ 180.0f };
        float azimuth{ 0.0f };
        float elevation{ 0.0f };
    };

    void makeTurrets(r4::scene::Group &parent);
    r4::Vec3 turretDirection(const Turret &turret, float azimuth, float elevation) const;
    void aimTurret(Turret &turret);
    void turretPanel(r4::ui::Context &gui);
    void drawTurretArcs(r4::ui::Context &gui);
    void listObjects();
    void makeAnimationFrames(r4::scene::Group &parent);
    size_t animationFrame() const;
    void animationPanel(r4::ui::Context &gui);
    void loadObject(int index);
    void selectObject(int index);
    void loadWorld(int index);
    void selectWorld(int index);
    void resetGraph();
    void makeSelectionMarkers();
    r4::Vec3 sunTowards() const;
    void sunFrom(r4::Vec3 towards);
    // the requests of the interface, done at the start of the next frame
    void applyRequests();
    void navigate(float seconds);
    void moveTarget(r4::Vec3 move);
    void render();
    r4::scene::Node *graphRows(r4::ui::Context &gui, r4::scene::Node &n, const r4::Mat4 &parent, int depth, r4::Vec3 &center, float &radius);
    void itemList(r4::ui::Context &gui, const std::vector<WorldScene::Item> &items);
    void listPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void viewPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void viewControls(r4::ui::Context &gui, r4::ui::Rect area);
    bool partShown(const WorldScene::Item &part) const;
    r4::Vec4 toClip(r4::Vec3 point) const;
    r4::Vec2 toWindow(r4::Vec4 clip) const;
    bool onScreen(r4::Vec3 point, r4::Vec2 &at) const;
    void worldLine(r4::ui::Context &gui, r4::Vec3 from, r4::Vec3 to, r4::ui::Color color, float width);
    void markerLabel(r4::ui::Context &gui, r4::Vec2 at, const std::string &text, r4::ui::Color color);
    void drawMarkers(r4::ui::Context &gui);
    int shownLod() const;
    size_t shownNode() const;
    std::vector<r4bridge::FaceSource> facesOfLod(size_t lod) const;
    bool faceVertices(const r4bridge::FaceSource &face, std::vector<uint16_t> &ids) const;
    r4::Vec3 vertexPosition(uint16_t vertex) const;
    r4::Vec3 faceNormal(const std::vector<uint16_t> &ids, size_t first, size_t second) const;
    void makeInspection();
    void addInspection(r4::scene::Switch &layer, const r4::assets::Mesh &lines);
    void updateInspection();
    void watchClick(r4::ui::Context &gui, r4::ui::Rect area);
    void pickFace(float x, float y);
    void selectFace(const r4bridge::FaceSource &face);
    void drawSelectedFace(r4::ui::Context &gui);
    std::vector<std::pair<std::string, std::string>> faceRows() const;
    void facePanel(r4::ui::Context &gui);
    void faceTexture(r4::ui::Context &gui, uint16_t texture);
    std::string textureText(uint16_t texture, const UV *uvs, int count) const;
    const Texel &paletteColor(uint8_t index) const;
    void drawAreas(r4::ui::Context &gui);
    void drawScenes(r4::ui::Context &gui);
    void drawActors(r4::ui::Context &gui);
    void drawActor(r4::ui::Context &gui, const WorldScene::Item &part);
    void drawActorDetails(r4::ui::Context &gui, const WorldScene::Item &part);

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
    std::vector<r4::scene::NodePtr> model_nodes_;
    std::vector<std::vector<r4bridge::FaceSource>> face_sources_;
    std::vector<r4bridge::FaceSource> faces_under_click_;
    r4bridge::FaceSource selected_face_;
    bool face_selected_{ false };
    bool show_edges_{ false };
    std::vector<Turret> turrets_;
    bool show_turrets_{ true };
    bool show_turret_arcs_{ true };
    bool open_turrets_{ true };
    bool light_edges_{ false };
    bool show_face_normals_{ false };
    bool show_vertex_normals_{ false };
    bool open_face_{ true };
    bool mouse_down_{ false };
    bool press_in_view_{ false };
    float press_x_{ 0.0f };
    float press_y_{ 0.0f };
    std::shared_ptr<r4::scene::Group> inspection_;
    std::shared_ptr<r4::scene::Switch> edges_;
    std::shared_ptr<r4::scene::Switch> face_normals_;
    std::shared_ptr<r4::scene::Switch> vertex_normals_;
    r4::scene::NodePtr root_;
    std::shared_ptr<r4::scene::Geode> selection_sphere_;
    std::shared_ptr<r4::scene::Geode> selection_box_;
    std::shared_ptr<r4::scene::Group> selection_;
    std::shared_ptr<r4::scene::Group> top_;
    r4::Sphere bounds_;
    r4bridge::Lighting lighting_;
    std::vector<Thumb> thumbs_;
    std::vector<Thumb> animation_frames_;
    float animation_size_{ 0.0f };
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
    bool show_actor_markers_{ true };
    bool show_actor_names_{ true };
    bool show_area_markers_{ true };
    bool show_scene_markers_{ true };
    float window_width_{ 1.0f };
    float window_height_{ 1.0f };
    std::vector<r4::ui::Rect> marker_labels_;
    bool show_overlays_{ true };
    bool on_ground_{ true };
    bool show_forests_{ true };
    bool show_buildings_{ true };
    std::vector<bool> show_scenes_;
    GraphView graph_;
    bool show_graph_{ false };
    std::string world_error_;
    float sun_heading_{ 0.0f };
    float sun_elevation_{ 0.0f };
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
    bool open_animation_{ true };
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
