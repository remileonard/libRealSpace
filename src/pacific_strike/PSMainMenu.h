//
//  PSMainMenu.h
//  libRealSpace
//
//  Menu principal de Pacific Strike : MainMenu_Run_C9750 (dessin, boutons, délai) et MainMenu_DispatchChoice_6140D
//  (suite donnée au choix) de PACIFIC.EXE, strike_commander_re/analysis/pacific/PACIFIC_MENU.md.
//

#pragma once
#include "../strike_commander/precomp.h"
#include <queue>

class PSMainMenu : public SCMainMenu {
public:
    // Valeur rendue par chaque bouton ([bouton+34] dans MainMenu_Run_C9750) ; 6 = aucun choix.
    enum Choice {
        CHOICE_START_NEW_GAME = 0,
        CHOICE_CONTINUE = 1,
        CHOICE_LOAD_GAME = 2,
        CHOICE_INSTANT_ACTION = 3,
        CHOICE_VIEW_OBJECTS = 4,
        CHOICE_CREDITS = 5,
        CHOICE_NONE = 6
    };

    PSMainMenu();
    ~PSMainMenu();
    void init(void) override;
    void runFrame(void) override;
    void focus(void) override;
    void unFocus(void) override;
    void playIntro(void);

protected:
    void OnStartNewGame() override;
    void OnContinue(void) override;
    void OnLoadGame() override;
    void OnViewObject() override;
    void OnInstantAction(void);
    void OnCredits(void);

private:
    // Une ligne du menu : texte, bouton et touche.
    struct MenuEntry {
        std::string label;
        Point2D text;
        int button_y{ 0 };
        Choice choice{ CHOICE_NONE };
        SDL_Scancode key{ SDL_SCANCODE_UNKNOWN };
        bool shown{ true };
    };

    RLEShape background;
    RLEShape panel;
    RSFont *font{ nullptr };
    std::vector<MenuEntry> entries;
    std::queue<IActivity *> pending_activities;
    // byte_7D13E et byte_7A178 du jeu : l'introduction passe avant le menu quand les deux valent faux.
    bool skip_intro{ false };
    bool intro_played{ false };
    bool has_resume_file{ false };
    bool has_save_files{ false };
    uint64_t idle_start{ 0 };

    uint64_t now(void) const;
    void loadImages(void);
    void checkSaveFiles(void);
    void buildEntries(void);
    void addButton(MenuEntry &entry);
    void choose(Choice choice);
    void checkHotkeys(void);
    void openSavedGame(std::string filename);
    void drawPanel(void);
    void drawMenu(void);
};
