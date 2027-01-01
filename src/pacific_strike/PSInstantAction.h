//
//  PSInstantAction.h
//  libRealSpace
//
//  Instant Action de Pacific Strike (strike_commander_re/analysis/pacific/PACIFIC_MENU.md § 7) :
//  - InstantAction_Setup_E10EB : trois panneaux Land Attack, Ship Attack et Gauntlet ;
//  - InstantAction_ChooseTargets_DFF70 : cibles japonaises ou américaines (Land Attack et Ship Attack) ;
//  - InstantAction_ChoosePlane_E079D : choix de l'avion (Gauntlet).
//  Land Attack et Ship Attack passent par l'éditeur de mission (PSMissionEditorShot) ; les avions choisis remplacent ceux
//  du fichier de mission au chargement (PSInstantPlan).
//

#pragma once
#include "../strike_commander/precomp.h"
#include "PSStringParser.h"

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
    Screen screen{ SCREEN_PANELS };
    int panel_choice{ PANEL_LAND_ATTACK };
    int plane{ 0 };
    std::vector<std::string> plane_names;
    PSStringParser strings;
    std::map<Screen, std::vector<SCButton *>> screen_buttons;
    std::map<Screen, std::map<SDL_Scancode, SCButton *>> screen_keys;
    SCButton *previous_plane{ nullptr };
    SCButton *next_plane{ nullptr };

    VGAPalette panels_palette;
    VGAPalette menu_palette;
    RLEShape panels;
    RLEShape targets_box;
    RLEShape menu_background;
    RLEShape menu_panel;
    RSFont *font{ nullptr };

    void loadPalette(VGAPalette &target, int entry);
    void loadPlaneNames(void);
    void showScreen(Screen next);
    SCButton *addButton(Screen owner, int x, int y, int width, int height, int value, SDL_Scancode key);
    void createButtons(void);
    void updateArrows(void);
    static bool keyPressed(SDL_Scancode key);
    void checkKeyboard(void);
    void onValue(int value);
    void onPanelValue(int value);
    void onTargetsValue(int value);
    void onPlaneValue(int value);
    void edit(const char *missionFile);
    void fly(const char *missionFile);
    void printText(int x, int y, const std::string &text);
    void drawPanels(FrameBuffer *frameBuffer);
    void drawTargets(FrameBuffer *frameBuffer);
    void drawPlane(FrameBuffer *frameBuffer);
};
