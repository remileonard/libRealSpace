//
//  WOGMainMenu.h
//  libRealSpace


#pragma once
#include "../strike_commander/precomp.h"

class WOGMainMenu : public SCMainMenu {
public:
    enum Choice {
        CHOICE_NEW_GAME = 0,
        CHOICE_CONTINUE = 1,
        CHOICE_LOAD_GAME = 2,
        CHOICE_CREATE_MISSION = 3,
        CHOICE_FLIGHT_RECORDER = 4,
        CHOICE_VIEW_OBJECTS = 5,
        CHOICE_NONE = 6
    };

    WOGMainMenu();
    ~WOGMainMenu();
    void init(void) override;
    void runFrame(void) override;
    void focus(void) override;
    void unFocus(void) override;

protected:
    void OnStartNewGame() override;
    void OnContinue(void) override;
    void OnLoadGame() override;
    void OnViewObject() override;
    void OnCreateMission(void);
    void OnFlightRecorder(void);

private:
    struct MenuButton {
        RLEShape image;
        std::vector<RLEShape> pressed;
        Point2D position;
        Choice choice{ CHOICE_NONE };
        bool shown{ true };
    };

    RLEShape background;
    RLEShape panel;
    std::vector<MenuButton> menu_buttons;
    bool has_resume_file{ false };
    bool has_save_files{ false };
    bool start_gameflow{ false };
    uint64_t idle_start{ 0 };
    int animating{ -1 };
    int animation_frame{ 0 };
    uint64_t animation_tick{ 0 };

    uint64_t now(void) const;
    void checkSaveFiles(void);
    void loadImages(void);
    void addButton(PakArchive &menus, int entry, int y, Choice choice, bool shown);
    int buttonUnderMouse(void);
    void choose(Choice choice);
    void startGameFlow(void);
    void playIntro(void);
    void drawMenu(void);
};
