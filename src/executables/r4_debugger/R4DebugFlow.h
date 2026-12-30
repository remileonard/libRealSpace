//
//  R4DebugFlow.h
//  libRealSpace
//
//  The debug windows of a game flow, the same for every game (the windows of DebugGameFlow of the legacy debugger): the mission
//  and the scene of the game flow, their effects, their zones and the flags that they require, the images of the scene, the
//  state of the game, the missions of the game flow, and the tools (load a mission, play a shot or a conversation, show a
//  sprite, the music, the credits). The debug game flow of each game (R4DebugGameFlow, R4DebugTOGameFlow, R4DebugPSGameFlow,
//  R4DebugWOGGameFlow) has one.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "r4/gpu/device.h"
#include "r4/ui/ui.h"

#include <map>
#include <string>

class R4DebugFlow {
public:
    explicit R4DebugFlow(SCGameFlow *flow);
    ~R4DebugFlow();
    void debugMenus(r4::ui::Context &gui);
    std::string debugStatus();
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side);

private:
    struct Image {
        r4::gpu::TextureHandle texture;
    };

    bool beginWindow(r4::ui::Context &gui, const char *id, const char *title, bool &open, float width, float height);
    void sidePanel(r4::ui::Context &gui, r4::ui::Rect side);
    void uiMissionInfos(r4::ui::Context &gui);
    void uiEffects(r4::ui::Context &gui, std::vector<EFCT *> *effects);
    void uiRequiredFlags(r4::ui::Context &gui, std::vector<REQU *> *requ);
    void uiSceneImages(r4::ui::Context &gui);
    void uiGameState(r4::ui::Context &gui);
    void uiPacificState(r4::ui::Context &gui);
    void uiGameVariables(r4::ui::Context &gui);
    void uiContent(r4::ui::Context &gui);
    void uiLoadMiss(r4::ui::Context &gui);
    void uiShots(r4::ui::Context &gui);
    void uiConversations(r4::ui::Context &gui);
    void uiSprites(r4::ui::Context &gui);
    void uiMusic(r4::ui::Context &gui);
    // a picture of 320 x 200 of the shapes, in the palette of the VGA, kept until the scene changes
    void shapeImage(r4::ui::Context &gui, const std::string &key, RSImageSet *set, bool all_images);
    void releaseImages();

    SCGameFlow *flow_{ nullptr };
    r4::gpu::Device *device_{ nullptr };
    std::map<std::string, Image> images_;
    int images_scene_{ -1 };
    bool show_load_miss_{ false };
    bool show_shots_{ false };
    bool show_conversations_{ false };
    bool show_sprites_{ false };
    bool show_infos_{ false };
    bool show_gamestate_{ false };
    bool show_music_{ false };
    r4::ui::Rect window_area_;
    float window_x_{ 0.0f };
    float window_y_{ 0.0f };
    float window_column_{ 0.0f };
    int side_tab_{ 0 };
    int miss_selected_{ 0 };
    int shot_selected_{ 0 };
    int conversation_id_{ 0 };
    int extra_selected_{ 0 };
    int sprite_selected_{ 0 };
    int music_bank_0_{ 0 };
    int music_bank_1_{ 0 };
};
