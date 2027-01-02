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
    // démarrage du jeu : les deux images du logo Origin, puis l'introduction
    void playStartup(void);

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
    enum class Message {
        NONE,
        NOTICE,
        PAUSE,
        EXIT_QUESTION
    };
    static constexpr uint64_t NOTICE_TICKS = 45;
    // fondu de la musique : 1 s ; sans sortie audio le fondu n'avance pas, d'où une limite
    static constexpr uint64_t FADE_LIMIT_TICKS = 90;
    static constexpr int MENU_TUNE = 17;

    bool start_gameflow{ false };
    bool fading{ false };
    uint64_t fade_start{ 0 };
    Choice fading_choice{ CHOICE_NONE };
    std::string chosen_file;
    Message message{ Message::NONE };
    std::string message_text;
    uint64_t message_start{ 0 };
    bool file_window_open{ false };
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
    void playLogo(size_t image, std::function<void()> next);
    void playSecondLogo(void);
    void startMenuMusic(void);
    void beginFade(Choice choice);
    void updateFade(void);
    bool isIdle(void);
    static bool letterPressed(SDL_Keycode letter);
    static bool anyKeyPressed(void);
    void checkShortcuts(void);
    void toggleMusic(void);
    void toggleSpeech(void);
    void toggleText(void);
    void showMessage(Message kind, const std::string &text);
    void updateMessage(void);
    void drawMessage(void);
    void onFileChosen(std::string filename);
    void drawMenu(void);
    void openSavedGame(std::string filename);
};
