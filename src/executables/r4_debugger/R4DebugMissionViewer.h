#pragma once

#include "R4DebugViewer.h"
#include "WorldScene.h"

class R4DebugMissionViewer : public R4DebugViewer {
public:
    R4DebugMissionViewer();
    ~R4DebugMissionViewer() override;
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
    void applyRequests() override;
    void update(float seconds) override;
    void moveTarget(r4::Vec3 move) override;
    void turnView(float dx, float dy) override;
    void angleSliders(r4::ui::Context &gui) override;
    void drawMarkers(r4::ui::Context &gui) override;
    void panelContent(r4::ui::Context &gui) override;
    void flatShadingChanged() override;
    void sunControls(r4::ui::Context &gui) override;
    void shadowControls(r4::ui::Context &gui) override;

private:
    enum PanelTab {
        TAB_VIEW,
        TAB_SELECTION
    };
    enum class Selection {
        NONE,
        ACTOR,
        SCENE,
        MAP_OBJECT
    };

    void loadWorld(int index);
    void selectWorld(int index);
    void navigate(float seconds);
    void itemList(r4::ui::Context &gui, const std::vector<WorldScene::Item> &items);
    bool partShown(const WorldScene::Item &part) const;
    void drawAreas(r4::ui::Context &gui);
    void drawScenes(r4::ui::Context &gui);
    void drawActors(r4::ui::Context &gui);
    void drawActor(r4::ui::Context &gui, const WorldScene::Item &part);
    bool select(Selection kind, size_t index);
    void clickActor(const WorldScene::Item &part);
    void clickMapObject(const WorldScene::Item &object);
    void goToItem(const WorldScene::Item &item);
    void clickScene(int scene);
    void goToScene(int scene);
    r4::Vec3 sceneCenter(int scene) const;
    std::string actorLabel(size_t index) const;
    std::string objectLabel(uint16_t id) const;
    std::string areaLabel(uint16_t area) const;
    std::string instructionName(uint8_t opcode) const;
    bool namesObject(uint8_t opcode) const;
    std::string argumentMeaning(const PROG &instruction) const;
    std::vector<std::string> programOwners(int program) const;
    void programNode(r4::ui::Context &gui, const char *when, int program);
    void programTable(r4::ui::Context &gui, const std::string &path, int program);
    void selectionContent(r4::ui::Context &gui);
    void actorProperties(r4::ui::Context &gui);
    void mapObjectProperties(r4::ui::Context &gui);
    void sceneProperties(r4::ui::Context &gui);
    void programsNaming(r4::ui::Context &gui, uint16_t id);
    void drawActorDetails(r4::ui::Context &gui, const WorldScene::Item &part);

    std::unique_ptr<WorldScene> world_;
    std::vector<WorldEntry> worlds_;
    int current_world_{ -1 };
    int terrain_lod_{ 0 };
    bool show_terrain_{ true };
    bool show_map_objects_{ true };
    bool show_parts_{ true };
    bool show_actor_markers_{ true };
    bool show_actor_names_{ true };
    bool show_area_markers_{ true };
    bool show_scene_markers_{ true };
    bool show_overlays_{ true };
    bool on_ground_{ true };
    bool show_forests_{ true };
    bool show_buildings_{ true };
    std::vector<bool> show_scenes_;
    std::string world_error_;
    Selection selection_kind_{ Selection::NONE };
    size_t selected_index_{ 0 };
    bool click_pending_{ false };
    Uint32 last_click_ms_{ 0 };
    int panel_tab_{ TAB_VIEW };
    bool follow_ground_{ true };
    bool batch_shadows_{ false };
    bool fog_{ true };
    float fog_start_km_{ 120.0f };
    float fog_end_km_{ 450.0f };
    bool open_world_{ true };
    bool open_parts_{ false };
    bool open_map_objects_{ false };
    bool open_scenes_{ true };
    bool open_nav_{ true };
    std::string diag_status_;
    int request_world_{ -1 };
    bool request_diag_{ false };
};
