//
//  PSFlightOptions.h
//  libRealSpace
//
//  Panneau d'options du vol de Pacific Strike (Options_FlightOptionsScreen_9EADA de PACIFIC.EXE, touche ALT+O) : fond
//  FONTS\OPTIONS.SHP, police FONTS\FOPTIONS.SHP, une ligne de texte « libellé + valeur » par réglage, posée sur le bloc
//  d'options (PSState::flight_options) ; un clic fait tourner la valeur. L'écran de sortie (RESTART / ABORT / CONTINUE)
//  est celui de SCFlightOptions, avec FONTS\RESTART.SHP des données de Pacific Strike.
//  strike_commander_re/analysis/pacific/PACIFIC_OPTIONS.md.
//
#pragma once
#include "../strike_commander/precomp.h"

class PSFlightOptions : public SCFlightOptions {
public:
    PSFlightOptions();
    ~PSFlightOptions() override;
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
        ACTION_ACE,
        ACTION_VETERAN,
        ACTION_ROOKIE,
        ACTION_SAVE,
        ACTION_EXIT
    };
    // réglage : sub_A08AE (oui / non, octet) ou sub_A09BD (liste, mot)
    struct Setting {
        int x{ 0 };
        int y{ 0 };
        int width{ 0 };
        int height{ 0 };
        std::string label;
        int option{ 0 };
        bool list{ false };
        std::vector<std::string> values;
    };
    // bouton texte : sub_74A8C
    struct Button {
        int x{ 0 };
        int y{ 0 };
        int width{ 0 };
        int height{ 0 };
        std::string label;
        Action action{ ACTION_EXIT };
    };

    SCMouse &Mouse = SCMouse::getInstance();
    RSFontManager &FontManager = RSFontManager::getInstance();
    RSImageSet background;
    RSFont *font{ nullptr };
    std::vector<Setting> settings;
    std::vector<Button> buttons;
    Screen screen{ SCREEN_OPTIONS };
    bool close_requested{ false };

    void addSwitch(int x, int y, int width, const char *label, int option);
    void addList(int x, int y, int width, const char *label, int option, std::vector<std::string> values);
    void addButton(int x, int y, int width, const char *label, Action action);
    bool inside(int x, int y, int width, int height);
    int value(const Setting &setting);
    std::string text(const Setting &setting);
    void click(Setting &setting);
    void runAction(Action action);
    void applyPreset(int level);
    void eraseControlTitle(FrameBuffer *frameBuffer);
    void drawText(FrameBuffer *frameBuffer, int x, int y, const std::string &text);
};
