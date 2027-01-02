//
//  WOGFlightOptions.h
//  libRealSpace
//
//  Panneau d'options du vol de Wings of Glory (FlightOptions_Run_08740 d'EGLORY.EXE) : un seul écran, fond et images de
//  FONTS\OPTMENU.PAK, groupes de choix et interrupteurs posés sur les octets des options (WOGState::flight_options) ; et
//  l'écran de sortie (FlightExit_Run_0B098, FONTS\RESTART.SHP). strike_commander_re/analysis/wings/WOG_OPTIONS.md.
//
#pragma once
#include "../strike_commander/precomp.h"
#include "../realspace/RSPlaque.h"

class WOGFlightOptions : public SCFlightOptions {
public:
    WOGFlightOptions();
    ~WOGFlightOptions() override;
    void init() override;
    void open() override;
    void openExitGame(ExitMode mode) override;
    void checkButtons() override;
    void draw(FrameBuffer *frameBuffer) override;
    void applyPending() override;

protected:
    enum Screen {
        SCREEN_OPTIONS,
        SCREEN_EXIT
    };
    enum Action {
        ACTION_SAVE,
        ACTION_RETURN,
        ACTION_EXIT_MISSION,
        ACTION_RESTART,
        ACTION_ABORT,
        ACTION_CONTINUE,
        ACTION_CANCEL,
        ACTION_VIEW_TAPE,
        ACTION_SAVE_TAPE
    };
    struct Choice {
        int x{ 0 };
        int y{ 0 };
        int width{ 0 };
        int height{ 0 };
        int off{ 0 };
        int on{ 0 };
    };
    struct Group {
        int x{ 0 };
        int y{ 0 };
        int option{ 0 };
        std::vector<Choice> choices;
    };
    struct Toggle {
        int x{ 0 };
        int y{ 0 };
        int width{ 0 };
        int height{ 0 };
        int option{ 0 };
        int off{ 0 };
        int on{ 0 };
    };
    struct Button {
        int x{ 0 };
        int y{ 0 };
        int width{ 0 };
        int height{ 0 };
        int up{ 0 };
        int down{ 0 };
        Action action{ ACTION_RETURN };
    };

    SCMouse &Mouse = SCMouse::getInstance();
    RSImageSet background;
    RSImageSet items;
    RSImageSet exit_images;
    RSPlaque plaques;
    std::vector<Group> groups;
    std::vector<Toggle> toggles;
    std::vector<Button> buttons;
    std::vector<Button> exit_buttons;
    Screen screen{ SCREEN_OPTIONS };
    bool exit_opened_directly{ false };
    bool close_requested{ false };
    int pressed{ -1 };

    void loadImageSet(RSImageSet &set, const char *name, uint8_t *data, size_t size);
    void addGroup(int x, int y, int option);
    void addChoice(int x, int y, int width, int height, int off, int on);
    void addToggle(int x, int y, int width, int height, int option, int off, int on);
    void addButton(std::vector<Button> &list, int x, int y, int width, int height, int up, int down, Action action);
    void buildExitButtons();
    bool inside(int x, int y, int width, int height);
    void drawImage(FrameBuffer *frameBuffer, RSImageSet &set, int image, int x, int y);
    void runAction(Action action);
    void checkOptionsScreen();
    void checkExitScreen();
    uint8_t &option(int offset);
    void drawScore(FrameBuffer *frameBuffer);
};
