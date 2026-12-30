//
//  R4DebugFlight.h
//  libRealSpace
//
//  The debug windows of a flight, the same for every game: what the flight of any game (SCStrike and its subclasses) shows of
//  its mission, its actors, its scenes, its areas, its scripts, its simulation and its AI, and the tools of test of the AI (the AI
//  on the plane of the player, the orders of test, the bench of maneuvers, the trace of the decisions). The debug flight of each
//  game (R4DebugStrike, R4DebugPSStrike, R4DebugWOGStrike) has one and calls it around its mission and its frames.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "r4/ui/ui.h"

#include <string>
#include <tuple>
#include <vector>

class R4DebugFlight {
public:
    explicit R4DebugFlight(SCStrike *strike, bool countermeasures = false);
    ~R4DebugFlight();
    // before SCStrike::setMission: the state of the windows and of the AI of test cleaned when a mission was loaded, and the map
    // of the renderer reset; true when a mission was loaded
    bool prepareMission(const char *missionName);
    // after SCStrike::setMission: the music of the new mission
    void missionStarted(bool reload);
    void ensureCountermeasures(SCPlane *plane);
    // before the frame of the flight: the AI on the plane of the player
    void beforeFrame();
    // after the frame of the flight: the trace of the decisions
    void afterFrame();
    void debugMenus(r4::ui::Context &gui);
    std::string debugStatus();
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side);

private:
    SCStrike *strike_{ nullptr };
    bool countermeasures_{ false };
    static const int DEBUG_COUNTERMEASURES = 60;

    enum class DebugEntityMode {
        None,
        Actor,
        Scene,
        Area,
        Spot,
        Entity
    };

    // the AI on the plane of the player and its orders of test
    void enablePlayerAI(RSProf *profile);
    void disablePlayerAI();
    void restoreDebugOrder();
    void giveDebugOrder(prog_op command, uint8_t arg, uint8_t arg2);
    // AI_ManeuverTournament: the score of each candidate, with the state of maneuver and the context of combat kept
    void evaluateTournament();
    SCMissionActors *testManeuverTarget();
    void maneuverTestTick();
    // the bench of maneuvers: the tick of the maneuver alone, without score, tournament, reflexes or GOAL
    void benchStart();
    void benchSituation();
    void benchApply();
    void benchTick();
    void benchRecord(const char *label);
    // the trace of the decisions of an actor
    void decisionSelect(int actor_id);
    SCMissionActors *decisionActor();
    void decisionTracePoll();
    static std::string decisionKey(const std::string &path);

    // the windows opened by the menus, placed in columns in the area of the windows
    bool beginWindow(r4::ui::Context &gui, const char *id, const char *title, bool &open, float width, float height);
    void sidePanel(r4::ui::Context &gui, r4::ui::Rect side);

    void uiRadar(r4::ui::Context &gui, float height);
    void uiTargetSummary(r4::ui::Context &gui);
    void uiEntityDetails(r4::ui::Context &gui);
    void uiSimInfo(r4::ui::Context &gui);
    void uiSimConfig(r4::ui::Context &gui);
    void uiLoadPlane(r4::ui::Context &gui);
    void listGamePlanes();
    void onPlaneReal(uint8_t *data, size_t size);
    void onPlaneObjt(uint8_t *data, size_t size);
    void onPlaneJetp(uint8_t *data, size_t size);
    void uiMissionScripts(r4::ui::Context &gui);
    void uiWorkingRegisters(r4::ui::Context &gui);
    void uiProgTable(r4::ui::Context &gui, const char *id, std::vector<PROG> &prog, SCMissionActors *actor, int prog_id);
    void uiAreaShape(r4::ui::Context &gui, AREA *area);
    void uiActorDetails(r4::ui::Context &gui, SCMissionActors *actor);
    void uiProfile(r4::ui::Context &gui, RSProf *profile, bool with_score, SCMissionActors *actor);
    void uiVisualConfig(r4::ui::Context &gui);
    void uiTextures(r4::ui::Context &gui);
    void uiPlayerAI(r4::ui::Context &gui);
    void uiPlayerAIOrders(r4::ui::Context &gui);
    void uiPlayerAIControls(r4::ui::Context &gui);
    void uiTargetGeometry(r4::ui::Context &gui);
    void uiBenchConfig(r4::ui::Context &gui);
    void uiManeuverTestConfig(r4::ui::Context &gui);
    void uiBrainState(r4::ui::Context &gui, SCMissionActors *actor);
    void uiAIOverview(r4::ui::Context &gui);
    void uiDecisionTrace(r4::ui::Context &gui);
    void uiMusic(r4::ui::Context &gui);
    void uiCamera(r4::ui::Context &gui);
    void uiGunsight(r4::ui::Context &gui);
    void uiCockpit(r4::ui::Context &gui);
    void uiMissionLoading(r4::ui::Context &gui);
    void readGameMissions();
    void uiMissionPartsAndAreas(r4::ui::Context &gui);
    bool uiSpotCombo(r4::ui::Context &gui, const char *label, uint8_t &spot, bool allow_none);
    bool uiActorCombo(r4::ui::Context &gui, const char *label, uint8_t &actor_id);
    void copyLines(const std::vector<std::string> &lines);
    // the autopilot of the window Simulation Config flies at each frame while its button is on
    void simConfigTick();

    // what the windows show: an actor, a scene, an area or a point chosen on the map
    DebugEntityMode debug_entity_mode{ DebugEntityMode::Actor };
    MISN_SCEN *debug_scene{ nullptr };
    AREA *debug_area{ nullptr };
    SPOT *debug_spot{ nullptr };
    // the AI on the plane of the player: what it replaced, its clock, the order of test and the order of the mission kept
    RSProf *player_profile_saved{ nullptr };
    float player_ai_accumulator{ 0.0f };
    prog_op debug_order_command{ prog_op::OP_NOOP };
    uint8_t debug_order_arg{ 0 };
    uint8_t debug_order_arg2{ 0xFF };
    bool debug_order_executed{ false };
    SCMissionActors *debug_order_target{ nullptr };
    prog_op saved_command{ prog_op::OP_NOOP };
    uint8_t saved_command_arg{ 0 };
    uint8_t saved_command_arg2{ 0xFF };
    bool saved_command_executed{ false };
    SCMissionActors *saved_target{ nullptr };
    // the tournament, the mode of test and the bench of maneuvers
    std::vector<std::tuple<int, int, int>> tournament_scores;
    int test_maneuver_index{ 6 };
    uint8_t test_maneuver_target{ 0xFF };
    bool maneuver_test{ false };
    int maneuver_test_policy{ 0 };
    bool maneuver_test_reflexes{ true };
    int maneuver_test_runs{ 0 };
    bool bench_active{ false };
    bool bench_use_score{ false };
    bool bench_repeat{ false };
    int bench_runs{ 0 };
    float bench_run_start{ 0.0f };
    int bench_last_bits{ -1 };
    float bench_next_sample{ 0.0f };
    int bench_start_phase{ 0 };
    int bench_situation{ 0 };
    float bench_time{ 0.0f };
    int bench_last_phase{ -1 };
    std::vector<std::string> bench_trace;
    // the trace of the decisions
    bool decision_trace_active{ false };
    int decision_actor_id{ -1 };
    float decision_time{ 0.0f };
    std::string decision_last;
    std::vector<std::string> decision_lines;
    // the windows of the menus SCStrike and Debug
    bool show_mission_{ false };
    bool show_mission_parts_and_areas_{ false };
    bool show_music_player_{ false };
    bool show_simulation_{ false };
    bool show_simulation_config_{ false };
    bool show_camera_{ false };
    bool show_gunsight_hud_offset_{ false };
    bool show_cockpit_{ false };
    bool show_ai_{ false };
    bool show_player_ai_{ false };
    bool show_decision_trace_{ false };
    bool show_load_plane_{ false };
    bool show_radar_{ false };
    bool show_textures_{ false };
    bool show_visual_config_{ false };
    // the place of the next window
    r4::ui::Rect window_area_;
    float window_x_{ 0.0f };
    float window_y_{ 0.0f };
    float window_column_{ 0.0f };
    // the panel at the right
    int side_tab_{ 0 };
    // the radar
    float radar_zoom_{ 1.0f };
    float radar_pan_x_{ 0.0f };
    float radar_pan_y_{ 0.0f };
    // the orders of test of the AI of the player
    int order_index_{ 3 };
    uint8_t order_spot_a_{ 0 };
    uint8_t order_spot_b_{ 0xFF };
    uint8_t order_actor_{ 0 };
    RSProf *selected_profile_{ nullptr };
    // the overview of the brains
    int overview_selected_id_{ -1 };
    bool overview_active_only_{ true };
    // Simulation Config
    int config_altitude_{ 0 };
    int config_azimuth_{ 0 };
    int config_throttle_{ 0 };
    int config_speed_{ 0 };
    bool config_go_to_nav_{ false };
    bool config_go_autopilot_{ false };
    // Load plane
    std::string plane_name_;
    std::vector<std::string> game_planes_;
    bool game_planes_listed_{false};
    bool plane_has_jetp_{false};
    int sim_type_{ 0 };
    float plane_envergure_{ 0.0f };
    float plane_thrust_{ 0.0f };
    float plane_weight_{ 0.0f };
    float plane_fuel_{ 0.0f };
    float plane_wing_aspect_ratio_{ 0.0f };
    float plane_roll_rate_max_{ 0.0f };
    float plane_pitch_rate_max_{ 0.0f };
    // the music player, the missions, the programs
    int music_id_{ 0 };
    int sc_mission_index_{ 0 };
    int to_mission_index_{ 0 };
    // Pacific Strike and Wings of Glory: the missions of the list MLST of GAMEFLOW.IFF, read once
    std::vector<std::string> game_missions_;
    bool game_missions_read_{ false };
    int game_mission_index_{ 0 };
    int selected_prog_index_{ 0 };
};
