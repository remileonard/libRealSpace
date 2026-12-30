//
//  R4DebugObjectViewer.h
//  libRealSpace
//
//  The object viewer of r4_debugger (the former executable r4objviewer): the objects of the game, read by libRealSpace and drawn by R4nkine with its own renderer, in the frame of R4Screen.
//  Mouse on the view: left button turns, Shift + left button moves, wheel zooms. Keyboard: up and down arrows, previous or
//  next object.
//
#pragma once

#include "R4DebugViewer.h"
#include "../../r4bridge/R4Bridge.h"

class R4DebugObjectViewer : public R4DebugViewer {
public:
    R4DebugObjectViewer();
    ~R4DebugObjectViewer() override;
    std::string debugStatus() override;

protected:
    const char *title() const override;
    R4DebugGame::Launch launch() const override;
    void listContent(AssetManager &assets) override;
    void openFirst() override;
    r4::scene::NodePtr shownRoot() const override;
    void reload() override;
    void resetView() override;
    void setupView(float aspect) override;
    void listRows(r4::ui::Context &gui) override;
    void lightControls(r4::ui::Context &gui) override;
    void distanceSlider(r4::ui::Context &gui) override;
    void sections(r4::ui::Context &gui) override;
    r4::scene::NodePtr overlay() const override;
    void applyRequests() override;
    void update(float seconds) override;
    void updateScene() override;
    void drawMarkers(r4::ui::Context &gui) override;
    void viewClick(r4::ui::Context &gui, r4::ui::Rect area) override;
    void renderToggles(r4::ui::Context &gui) override;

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
    int shownLod() const;
    size_t shownNode() const;
    std::vector<r4bridge::FaceSource> facesOfLod(size_t lod) const;
    bool faceVertices(const r4bridge::FaceSource &face, std::vector<uint16_t> &ids) const;
    r4::Vec3 vertexPosition(uint16_t vertex) const;
    r4::Vec3 faceNormal(const std::vector<uint16_t> &ids, size_t first, size_t second) const;
    void makeInspection();
    void addInspection(r4::scene::Switch &layer, const r4::assets::Mesh &lines);
    void pickFace(float x, float y);
    void selectFace(const r4bridge::FaceSource &face);
    void drawSelectedFace(r4::ui::Context &gui);
    std::vector<std::pair<std::string, std::string>> faceRows() const;
    void facePanel(r4::ui::Context &gui);
    void faceTexture(r4::ui::Context &gui, uint16_t texture);
    std::string textureText(uint16_t texture, const UV *uvs, int count) const;
    const Texel &paletteColor(uint8_t index) const;

    std::vector<ObjectEntry> objects_;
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
    r4::Sphere bounds_;
    r4bridge::Lighting lighting_;
    std::vector<Thumb> thumbs_;
    std::vector<Thumb> animation_frames_;
    float animation_size_{ 0.0f };
    size_t model_vertices_{ 0 };
    size_t model_triangles_{ 0 };
    double load_ms_{ 0.0 };
    int current_{ -1 };
    bool open_object_{ true };
    bool open_textures_{ false };
    bool open_animation_{ true };
    bool up_down_{ false };
    bool down_down_{ false };
    int request_object_{ -1 };
};
