//
//  WOGInstantAction.h
//  libRealSpace
//
//  Create Mission de Wings of Glory (InstantAction du jeu) : type de mission, avion, ennemis, niveau, altitude et départ.
//

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGInstantPlan.h"
#include <functional>
#include <map>
#include <vector>

class WOGInstantAction : public IActivity, public Creatable<WOGInstantAction> {
public:
    WOGInstantAction();
    ~WOGInstantAction() override;
    void init(void) override;
    void runFrame(void) override;
    void focus(void) override;
    void unFocus(void) override;

private:
    enum Screen {
        SCREEN_TYPE = 0,
        SCREEN_PLANE = 1,
        SCREEN_ENEMIES = 2,
        SCREEN_MORE_ENEMIES = 3,
        SCREEN_SKILL = 4,
        SCREEN_ALTITUDE = 5,
        SCREEN_CONFIRM = 6
    };
    // Entrées de GAMEFLOW\MENUS.PAK
    enum MenuEntry {
        ENTRY_PALETTE = 6,
        ENTRY_ALTITUDE_BUTTONS = 15,
        ENTRY_DOGFIGHT = 23,
        ENTRY_GROUND_ATTACK = 24,
        ENTRY_CAMEL = 25,
        ENTRY_TYPE_PANEL = 26,
        ENTRY_PLANE_PANEL = 27,
        ENTRY_FOKKER_DR1 = 28,
        ENTRY_MORE_ENEMIES_PANEL = 29,
        ENTRY_MORE_ENEMIES_BUTTONS = 30,
        ENTRY_ENEMIES_PANEL = 31,
        ENTRY_GAUNTLET = 32,
        ENTRY_SKILL_PANEL = 33,
        ENTRY_SKILL_BUTTONS = 34,
        ENTRY_EXIT = 35,
        ENTRY_BACK = 36,
        ENTRY_QUIT = 37,
        ENTRY_ENEMIES_BUTTONS = 38,
        ENTRY_PUP = 39,
        ENTRY_RANDOM = 40,
        ENTRY_SE5A = 42,
        ENTRY_SPAD_XIII = 43,
        ENTRY_CONFIRM_PANEL = 45,
        ENTRY_ALTITUDE_PANEL = 46,
        ENTRY_BACKGROUND = 47,
        ENTRY_MENU_PALETTE = 48
    };
    enum Command {
        COMMAND_BACK = -1,
        COMMAND_DONE = -2,
        COMMAND_CLEAR = -3,
        COMMAND_QUIT = -4
    };
    static constexpr int PRESS_FRAMES = 7;
    static constexpr uint64_t PRESS_FRAME_TICKS = 3;

    Screen screen{ SCREEN_TYPE };
    WOGInstantPlan plan;
    WOGInstantAircraft pending_enemy{ INSTANT_NO_PLANE };
    size_t first_page_enemies{ 0 };
    Screen page_before_skill{ SCREEN_ENEMIES };
    Screen screen_before_altitude{ SCREEN_ENEMIES };

    PakArchive menus;
    RSFont font;
    RLEShape background;
    std::map<Screen, RLEShape> panels;
    std::map<Screen, std::vector<SCButton *>> screen_buttons;

    std::map<int, MenuEntry> type_entries;
    std::map<int, Point2D> type_positions;
    std::vector<RLEShape> press_images;
    int animated_type{ 0 };
    int press_frame{ 0 };
    uint64_t press_tick{ 0 };

    static uint64_t now(void);
    void loadImage(RLEShape &shape, MenuEntry entry, int image, int x, int y);
    void addPanel(Screen owner, MenuEntry entry, int x, int y);
    void addButton(Screen owner, MenuEntry entry, int up, int down, Point2D position, Point2D size, std::function<void()> action);
    void addTypeButton(MenuEntry entry, int y, int value);
    void addEnemyButton(Screen owner, MenuEntry entry, int up, int down, Point2D position, int width, WOGInstantAircraft aircraft);
    void addPageButtons(Screen owner, int x_back, int y, void (WOGInstantAction::*method)(int));
    void createButtons(void);
    void showScreen(Screen next);

    void onType(int value);
    void runType(int value);
    void onPlane(int value);
    void onEnemy(int value);
    void onEnemyPage(int value);
    void onSkill(int value);
    void onAltitude(int value);
    void onConfirm(int value);

    void addEnemy(WOGInstantSkill skill);
    void showAltitude(void);
    void choosePlane(WOGInstantAircraft aircraft);
    static void clearPlaneFlags(void);
    void fly(void);

    void drawBriefing(FrameBuffer *frameBuffer);
    void draw(void);
};
