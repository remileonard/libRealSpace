//
//  PSInstantAction.cpp
//  libRealSpace
//
//  Instant Action de Pacific Strike (strike_commander_re/analysis/pacific/PACIFIC_MENU.md § 7).
//

#include "PSInstantAction.h"
#include "PSMenuKeys.h"
#include "PSMissionEditorShot.h"
#include "PSState.h"
#include "PSStrike.h"

// Fenêtre du choix des cibles (88, 35) et du choix de l'avion (60, 30) : boutons et textes placés par rapport à son
// coin.
static const int TARGETS_X = 88;
static const int TARGETS_Y = 35;
static const int PLANE_X = 60;
static const int PLANE_Y = 30;
// Rang le plus haut du choix de l'avion : 10 avions américains (chunk PLAN de STRING.IFF) puis 14 japonais (JPLN, sans
// le dernier, A6M-5 Kamikaze).
static const int PLANE_LAST = 23;
static const int PLANE_FIRST_JAPANESE = 10;

// Image k d'une entrée de PAK qui est une forme à plusieurs images.
static void loadImage(RLEShape &shape, PakArchive &pak, int entry, int image, int x, int y) {
    PakEntry *pakEntry = pak.GetEntry(entry);
    PakArchive images;
    images.InitFromRAM("images", pakEntry->data, pakEntry->size);
    shape.init(images.GetEntry(image)->data, images.GetEntry(image)->size);
    Point2D position = {
        x,
        y
    };
    shape.SetPosition(&position);
}

PSInstantAction::PSInstantAction() {
}

PSInstantAction::~PSInstantAction() {
    this->buttons.clear();
    for (auto &group : this->screen_buttons) {
        for (SCButton *button : group.second) {
            delete button;
        }
    }
}

void PSInstantAction::loadPalette(VGAPalette &target, int entry) {
    target = *VGA.getPalette();
    TreEntry *palettesEntry = Assets.GetEntryByName(Assets.optpals_filename);
    PakArchive palettes;
    palettes.InitFromRAM("OPTPALS.PAK", palettesEntry->data, palettesEntry->size);
    ByteStream paletteReader;
    paletteReader.Set(palettes.GetEntry(entry)->data, palettes.GetEntry(entry)->size);
    target.ReadPatch(&paletteReader);
}

void PSInstantAction::loadPlaneNames(void) {
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
    this->strings.InitFromRam(entry->data, entry->size);
    this->plane_names = this->strings.aircraft_names;
    this->plane_names.insert(this->plane_names.end(), this->strings.japanese_names.begin(), this->strings.japanese_names.end());
}

void PSInstantAction::init(void) {
    TreEntry *shapesEntry = Assets.GetEntryByName(Assets.optshps_filename);
    PakArchive shapes;
    shapes.InitFromRAM("OPTSHPS.PAK", shapesEntry->data, shapesEntry->size);
    loadImage(this->panels, shapes, 137, 0, 0, 0);
    loadImage(this->targets_box, shapes, 139, 0, TARGETS_X, TARGETS_Y);
    loadImage(this->menu_background, shapes, 85, 0, 0, 0);
    loadImage(this->menu_panel, shapes, 86, 0, PLANE_X, PLANE_Y);
    this->createButtons();
    std::vector<SCButton *> &targets = this->screen_buttons[SCREEN_TARGETS];
    loadImage(targets[0]->appearance[SCButton::APR_DOWN], shapes, 139, 1, 163, 69);
    loadImage(targets[1]->appearance[SCButton::APR_DOWN], shapes, 139, 2, 113, 69);

    TreEntry *saveLoadEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "SAVELOAD.PAK");
    if (saveLoadEntry != nullptr) {
        PakArchive saveLoad;
        saveLoad.InitFromRAM("SAVELOAD.PAK", saveLoadEntry->data, saveLoadEntry->size);
        loadImage(this->previous_plane->appearance[SCButton::APR_UP], saveLoad, 1, 0, PLANE_X + 90, PLANE_Y + 42);
        loadImage(this->next_plane->appearance[SCButton::APR_UP], saveLoad, 0, 0, PLANE_X + 90, PLANE_Y + 88);
    }

    this->loadPalette(this->panels_palette, 19);
    this->loadPalette(this->menu_palette, 17);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\MMSML.SHP");
    this->loadPlaneNames();
    this->showScreen(SCREEN_PANELS);
}

SCButton *PSInstantAction::addButton(Screen owner, int x, int y, int width, int height, int value, SDL_Scancode key) {
    Point2D position = {
        x,
        y
    };
    Point2D dimension = {
        width,
        height
    };
    SCButton *button = new SCButton();
    button->initBehavior(std::bind(&PSInstantAction::onValue, this, value), position, dimension);
    this->screen_buttons[owner].push_back(button);
    if (key != SDL_SCANCODE_UNKNOWN) {
        this->screen_keys[owner][key] = button;
    }
    if (key != SDL_SCANCODE_UNKNOWN && key != SDL_SCANCODE_ESCAPE && key != SDL_SCANCODE_RETURN) {
        psMenuKeyAction(key);
    }
    return button;
}

// Boutons de chaque écran : position, taille, valeur et touche lues dans InstantAction_Setup_E10EB,
// InstantAction_ChooseTargets_DFF70 et InstantAction_ChoosePlane_E079D.
void PSInstantAction::createButtons(void) {
    this->addButton(SCREEN_PANELS, 10, 7, 93, 181, PANEL_LAND_ATTACK, SDL_SCANCODE_L);
    this->addButton(SCREEN_PANELS, 114, 7, 90, 181, PANEL_SHIP_ATTACK, SDL_SCANCODE_S);
    this->addButton(SCREEN_PANELS, 215, 7, 92, 181, PANEL_GAUNTLET, SDL_SCANCODE_G);
    this->addButton(SCREEN_PANELS, 0, 195, 319, 199, PANEL_EXIT, SDL_SCANCODE_ESCAPE);
    this->addButton(SCREEN_TARGETS, TARGETS_X + 71, TARGETS_Y + 34, 50, 25, TARGETS_USA, SDL_SCANCODE_U);
    this->addButton(SCREEN_TARGETS, TARGETS_X + 32, TARGETS_Y + 34, 50, 25, TARGETS_JAPAN, SDL_SCANCODE_J);
    this->addButton(SCREEN_TARGETS, TARGETS_X + 42, TARGETS_Y + 76, 100, 20, TARGETS_EXIT, SDL_SCANCODE_ESCAPE);
    this->previous_plane = this->addButton(SCREEN_PLANE, PLANE_X + 90, PLANE_Y + 42, 15, 10, PLANE_PREVIOUS, SDL_SCANCODE_UNKNOWN);
    this->next_plane = this->addButton(SCREEN_PLANE, PLANE_X + 90, PLANE_Y + 88, 15, 10, PLANE_NEXT, SDL_SCANCODE_UNKNOWN);
    this->addButton(SCREEN_PLANE, PLANE_X + 46, PLANE_Y + 59, 10, 10, PLANE_PLAY, SDL_SCANCODE_RETURN);
    this->addButton(SCREEN_PLANE, PLANE_X + 150, PLANE_Y + 113, 100, 20, PLANE_EXIT, SDL_SCANCODE_ESCAPE);
    this->addButton(SCREEN_PLANE, PLANE_X + 16, PLANE_Y + 118, 80, 20, PLANE_PLAY, SDL_SCANCODE_P);
}

void PSInstantAction::showScreen(Screen next) {
    this->screen = next;
    this->buttons = this->screen_buttons[next];
    if (next == SCREEN_PLANE) {
        this->plane = 0;
        this->updateArrows();
    }
}

// Les flèches du choix de l'avion sont désactivées au premier et au dernier avion.
void PSInstantAction::updateArrows(void) {
    this->previous_plane->setEnable(this->plane > 0);
    this->next_plane->setEnable(this->plane < PLANE_LAST);
}

bool PSInstantAction::keyPressed(SDL_Scancode key) {
    Keyboard *keyboard = GameEngine::instance().getKeyboard();
    if (key == SDL_SCANCODE_ESCAPE) {
        return keyboard->isActionJustPressed(InputAction::KEY_ESCAPE);
    }
    if (key == SDL_SCANCODE_RETURN) {
        return keyboard->isActionJustPressed(InputAction::KEY_RETURN);
    }
    return psMenuKeyPressed(key);
}

void PSInstantAction::checkKeyboard(void) {
    for (auto &entry : this->screen_keys[this->screen]) {
        if (PSInstantAction::keyPressed(entry.first)) {
            entry.second->onAction();
            return;
        }
    }
}

void PSInstantAction::onValue(int value) {
    if (this->screen == SCREEN_PANELS) {
        this->onPanelValue(value);
    } else if (this->screen == SCREEN_TARGETS) {
        this->onTargetsValue(value);
    } else {
        this->onPlaneValue(value);
    }
}

// InstantAction_Setup_E10EB : Gauntlet ouvre le choix de l'avion, Land Attack et Ship Attack le choix des cibles,
// Échap rend faux au menu.
void PSInstantAction::onPanelValue(int value) {
    if (value == PANEL_GAUNTLET) {
        this->showScreen(SCREEN_PLANE);
    } else if (value == PANEL_LAND_ATTACK || value == PANEL_SHIP_ATTACK) {
        this->panel_choice = value;
        this->showScreen(SCREEN_TARGETS);
    } else if (value == PANEL_EXIT) {
        this->stop();
    }
}

// Cibles américaines : mission « j » (INST-M2J pour Land Attack, INST-M1J pour Ship Attack) ; cibles japonaises :
// INST-M2 ou INST-M1. La mission passe ensuite par l'éditeur (sub_DB462, PSMissionEditorShot). Échap ferme l'écran
// d'Instant Action.
void PSInstantAction::onTargetsValue(int value) {
    if (value == TARGETS_EXIT) {
        this->stop();
        return;
    }
    bool landAttack = (this->panel_choice == PANEL_LAND_ATTACK);
    if (value == TARGETS_USA) {
        this->edit(landAttack ? "INST-M2J.IFF" : "INST-M1J.IFF");
    } else if (value == TARGETS_JAPAN) {
        this->edit(landAttack ? "INST-M2.IFF" : "INST-M1.IFF");
    }
}

// Flèches : avion précédent ou suivant, de 0 à 23. Play : avion américain (rangs 0 à 9) dans INST-MG, japonais dans
// INST-MGJ (InstantAction_LaunchGauntlet_DFE10) ; l'avion choisi remplace celui du joueur (PSInstantPlan).
void PSInstantAction::onPlaneValue(int value) {
    if (value == PLANE_PREVIOUS) {
        this->plane--;
        this->updateArrows();
    } else if (value == PLANE_NEXT) {
        this->plane++;
        this->updateArrows();
    } else if (value == PLANE_EXIT) {
        this->stop();
    } else if (value == PLANE_PLAY) {
        const char *mission = this->plane < PLANE_FIRST_JAPANESE ? "INST-MG.IFF" : "INST-MGJ.IFF";
        PSInstantPlan instant_plan(this->strings, mission, INSTANT_GAUNTLET);
        instant_plan.friends.setSinglePlane(this->plane);
        PSState::getInstance().instant_plan = instant_plan;
        printf("PS INSTANT ACTION: avion %d (%s)\n", this->plane, this->plane_names[this->plane].c_str());
        this->fly(mission);
    }
}

// Éditeur de la mission ; il lance le vol, ou rend la main au menu principal.
void PSInstantAction::edit(const char *missionFile) {
    printf("PS INSTANT ACTION: editeur de la mission %s\n", missionFile);
    PSMissionEditorShot *editor = PSMissionEditorShot::create();
    editor->init();
    editor->setInstantMission(missionFile, this->panel_choice == PANEL_LAND_ATTACK ? INSTANT_LAND_ATTACK : INSTANT_SHIP_ATTACK);
    this->stop();
    Game->addActivity(editor);
}

// Vol de la mission ; au retour, le menu principal reprend la main.
void PSInstantAction::fly(const char *missionFile) {
    printf("PS INSTANT ACTION: mission %s\n", missionFile);
    SCStrike *strike = SCStrike::create();
    strike->init();
    strike->setMission(missionFile);
    this->stop();
    Game->addActivity(strike);
}

void PSInstantAction::printText(int x, int y, const std::string &text) {
    if (this->font == nullptr || text.empty()) {
        return;
    }
    Point2D position = {
        x,
        y
    };
    VGA.getFrameBuffer()->printText(this->font, &position, (char *)text.c_str(), 0, 0, (uint32_t)text.size(), 1, 0);
}

void PSInstantAction::drawPanels(FrameBuffer *frameBuffer) {
    VGA.setPalette(&this->panels_palette);
    frameBuffer->drawShape(&this->panels);
}

// Fenêtre OPTSHPS.PAK entrée 139, image 0, en (88, 35) ; images 1 et 2 montrées pendant l'appui sur un bouton.
void PSInstantAction::drawTargets(FrameBuffer *frameBuffer) {
    this->drawPanels(frameBuffer);
    frameBuffer->drawShape(&this->targets_box);
    for (SCButton *button : this->buttons) {
        if (button->getAppearance() == SCButton::APR_DOWN) {
            frameBuffer->drawShape(&button->appearance[SCButton::APR_DOWN]);
        }
    }
}

// Panneau du menu principal (OPTSHPS.PAK 86, palette 17) : « Choose Plane », ligne, nom de l'avion, flèches de
// SAVELOAD.PAK, « Play » et « Exit ».
void PSInstantAction::drawPlane(FrameBuffer *frameBuffer) {
    VGA.setPalette(&this->menu_palette);
    frameBuffer->drawShape(&this->menu_background);
    frameBuffer->drawShape(&this->menu_panel);
    frameBuffer->line(PLANE_X + 10, PLANE_Y + 20, PLANE_X + 189, PLANE_Y + 20, 15);
    this->printText(PLANE_X + 55, PLANE_Y + 10, "Choose Plane");
    if (this->plane < (int)this->plane_names.size()) {
        this->printText(PLANE_X + 51, PLANE_Y + 64, this->plane_names[this->plane]);
    }
    this->printText(PLANE_X + 16, PLANE_Y + 118, "Play");
    this->printText(PLANE_X + 155, PLANE_Y + 118, "Exit");
    if (this->previous_plane->isEnabled()) {
        frameBuffer->drawShape(&this->previous_plane->appearance[SCButton::APR_UP]);
    }
    if (this->next_plane->isEnabled()) {
        frameBuffer->drawShape(&this->next_plane->appearance[SCButton::APR_UP]);
    }
}

void PSInstantAction::runFrame(void) {
    this->checkButtons();
    if (this->isRunning()) {
        this->checkKeyboard();
    }
    if (!this->isRunning()) {
        return;
    }
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    if (this->screen == SCREEN_PANELS) {
        this->drawPanels(frameBuffer);
    } else if (this->screen == SCREEN_TARGETS) {
        this->drawTargets(frameBuffer);
    } else {
        this->drawPlane(frameBuffer);
    }
    Mouse.draw();
    VGA.vSync();
}
