//
//  PSInstantAction.h
//  libRealSpace
//
//  Instant Action de Pacific Strike (strike_commander_re/analysis/pacific/PACIFIC_MENU.md § 7) :
//  - InstantAction_Setup_E10EB : trois panneaux Land Attack, Ship Attack et Gauntlet ;
//  - InstantAction_ChooseTargets_DFF70 : cibles japonaises ou américaines (Land Attack et Ship Attack) ;
//  - InstantAction_ChoosePlane_E079D : choix de l'avion (Gauntlet).
//  La mission choisie est volée telle qu'elle est dans MISSIONS\ : l'écran de préparation de mission (MEDIT) et la
//  réécriture de la mission avec l'avion choisi ne sont pas encore portés.
//

#pragma once
#include "../strike_commander/precomp.h"

class PSInstantAction : public IActivity, public Creatable<PSInstantAction> {
public:
    PSInstantAction();
    ~PSInstantAction();
    void init(void) override;
    void runFrame(void) override;

private:
    enum Screen {
        SCREEN_PANELS = 0,
        SCREEN_TARGETS = 1,
        SCREEN_PLANE = 2
    };
    // Valeurs rendues par les boutons, celles du jeu.
    enum Value {
        PANEL_GAUNTLET = 0,
        PANEL_EXIT = 3,
        PANEL_LAND_ATTACK = 4,
        PANEL_SHIP_ATTACK = 5,
        TARGETS_USA = 1,
        TARGETS_JAPAN = 2,
        TARGETS_EXIT = 3,
        PLANE_EXIT = 8,
        PLANE_NEXT = 9,
        PLANE_PREVIOUS = 10,
        PLANE_PLAY = 99
    };
    // Bouton : zone, valeur, touche et, pour les cibles, image montrée pendant l'appui.
    struct MenuButton {
        Point2D position;
        Point2D dimension;
        int value{ 0 };
        SDL_Scancode key{ SDL_SCANCODE_UNKNOWN };
        RLEShape *pressed{ nullptr };
    };

    Screen screen{ SCREEN_PANELS };
    int panel_choice{ PANEL_LAND_ATTACK };
    int plane{ 0 };
    std::vector<std::string> plane_names;
    std::vector<MenuButton> screen_buttons;
    int pressed_button{ -1 };

    VGAPalette panels_palette;
    VGAPalette menu_palette;
    RLEShape panels;
    RLEShape targets_box;
    RLEShape targets_usa;
    RLEShape targets_japan;
    RLEShape menu_background;
    RLEShape menu_panel;
    RLEShape arrow_up;
    RLEShape arrow_down;
    RSFont *font{ nullptr };

    void loadPalette(VGAPalette &target, int entry);
    void loadPlaneNames(void);
    void showScreen(Screen next);
    void addButton(int x, int y, int width, int height, int value, SDL_Scancode key, RLEShape *pressed);
    int checkScreenButtons(void);
    void onValue(int value);
    void onPanelValue(int value);
    void onTargetsValue(int value);
    void onPlaneValue(int value);
    void fly(const char *missionFile);
    void printText(int x, int y, const std::string &text);
    void drawPanels(FrameBuffer *frameBuffer);
    void drawTargets(FrameBuffer *frameBuffer);
    void drawPlane(FrameBuffer *frameBuffer);
};
