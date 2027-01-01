#pragma once

#include "../../strike_commander/precomp.h"
#include "R4DebugGame.h"
#include "R4DebugView.h"

#include "r4/render/orbit.h"
#include "r4/render/renderer.h"
#include "r4/scene/node.h"

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

class R4DebugViewer : public IActivity, public R4DebugView {
public:
    R4DebugViewer();
    ~R4DebugViewer() override;
    void init(void) override;
    void runFrame(void) override;
    void debugMenus(r4::ui::Context &gui) override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

protected:
    struct GraphView {
        std::map<const r4::scene::Node *, bool> open;
        std::map<r4::scene::Node *, uint32_t> hiddenMasks;
        const r4::scene::Node *selected{ nullptr };
        r4::Mat4 selectedParent{ 1.0f };
    };

    virtual const char *title() const = 0;
    virtual R4DebugGame::Launch launch() const = 0;
    virtual void listContent(AssetManager &assets) = 0;
    virtual void openFirst() = 0;
    virtual r4::scene::NodePtr shownRoot() const = 0;
    virtual void reload() = 0;
    virtual void resetView() = 0;
    virtual void setupView(float aspect) = 0;
    virtual void listRows(r4::ui::Context &gui) = 0;
    virtual void lightControls(r4::ui::Context &gui) = 0;
    virtual void distanceSlider(r4::ui::Context &gui) = 0;
    virtual void sections(r4::ui::Context &gui) = 0;
    virtual r4::scene::NodePtr overlay() const;
    virtual void applyRequests();
    virtual void update(float seconds);
    virtual void updateScene();
    virtual void moveTarget(r4::Vec3 move);
    virtual void turnView(float dx, float dy);
    virtual void angleSliders(r4::ui::Context &gui);
    virtual void drawMarkers(r4::ui::Context &gui);
    virtual void viewClick(r4::ui::Context &gui, r4::ui::Rect area);
    virtual void panelContent(r4::ui::Context &gui);
    virtual void renderToggles(r4::ui::Context &gui);
    virtual void flatShadingChanged();
    virtual void sunControls(r4::ui::Context &gui);
    virtual void shadowControls(r4::ui::Context &gui);

    void resetGraph();
    void makeSelectionMarkers();
    r4::Vec3 sunTowards() const;
    void sunFrom(r4::Vec3 towards);
    void render();
    r4::scene::Node *graphRows(r4::ui::Context &gui, r4::scene::Node &n, const r4::Mat4 &parent, int depth, r4::Vec3 &center, float &radius);
    void listPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void viewPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void viewSections(r4::ui::Context &gui);
    void viewControls(r4::ui::Context &gui, r4::ui::Rect area);
    r4::Vec4 toClip(r4::Vec3 point) const;
    r4::Vec2 toWindow(r4::Vec4 clip) const;
    bool onScreen(r4::Vec3 point, r4::Vec2 &at) const;
    void worldLine(r4::ui::Context &gui, r4::Vec3 from, r4::Vec3 to, r4::ui::Color color, float width);
    bool markerLabel(r4::ui::Context &gui, r4::Vec2 at, const std::string &text, r4::ui::Color color);

    r4::gpu::Device *device_{ nullptr };
    std::unique_ptr<r4::render::Renderer> renderer_;
    RSPalette palette_;
    std::shared_ptr<r4::scene::Geode> selection_sphere_;
    std::shared_ptr<r4::scene::Geode> selection_box_;
    std::shared_ptr<r4::scene::Group> selection_;
    std::shared_ptr<r4::scene::Group> top_;
    float image_x_{ 0.0f };
    float image_width_{ 1.0f };
    float window_height_{ 1.0f };
    std::vector<r4::ui::Rect> marker_labels_;
    GraphView graph_;
    bool show_graph_{ false };
    float sun_heading_{ 0.0f };
    float sun_elevation_{ 0.0f };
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
    int shadow_range_{ 0 };
    bool open_render_{ false };
    bool open_perf_{ true };
    bool open_sun_{ false };
    std::deque<float> frame_ms_;
    std::deque<float> cull_ms_;
    std::deque<float> draw_ms_;
    Uint64 last_frame_{ 0 };
    bool request_reload_{ false };
};
