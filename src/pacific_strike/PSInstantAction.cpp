//
//  PSInstantAction.cpp
//  libRealSpace
//
//  Instant Action de Pacific Strike (strike_commander_re/analysis/pacific/PACIFIC_MENU.md § 7).
//

#include "PSInstantAction.h"
#include "PSMenuKeys.h"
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

// Noms des avions : chunks PLAN puis JPLN du FORM STRN de GAMEFLOW\STRING.IFF, 20 octets par nom, rangés l'un à la
// suite de l'autre (Strings_Get_CA536).
void PSInstantAction::loadPlaneNames(void) {
    this->plane_names.clear();
    TreEntry *stringsEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
    if (stringsEntry == nullptr || stringsEntry->size < 12) {
        return;
    }
    const char *chunks[2] = {
        "PLAN",
        "JPLN"
    };
    for (int c = 0; c < 2; c++) {
        size_t offset = 12;
        while (offset + 8 <= stringsEntry->size) {
            uint8_t *chunk = stringsEntry->data + offset;
            uint32_t size = ((uint32_t)chunk[4] << 24) | ((uint32_t)chunk[5] << 16) | ((uint32_t)chunk[6] << 8) |
                            (uint32_t)chunk[7];
            if (memcmp(chunk, chunks[c], 4) == 0) {
                for (uint32_t name = 0; name + 20 <= size; name += 20) {
                    char text[21];
                    memcpy(text, chunk + 8 + name, 20);
                    text[20] = '\0';
                    this->plane_names.push_back(std::string(text));
                }
                break;
            }
            offset += 8 + size + (size & 1);
        }
    }
}

void PSInstantAction::init(void) {
    TreEntry *shapesEntry = Assets.GetEntryByName(Assets.optshps_filename);
    PakArchive shapes;
    shapes.InitFromRAM("OPTSHPS.PAK", shapesEntry->data, shapesEntry->size);
    loadImage(this->panels, shapes, 137, 0, 0, 0);
    loadImage(this->targets_box, shapes, 139, 0, TARGETS_X, TARGETS_Y);
    loadImage(this->targets_usa, shapes, 139, 1, 163, 69);
    loadImage(this->targets_japan, shapes, 139, 2, 113, 69);
    loadImage(this->menu_background, shapes, 85, 0, 0, 0);
    loadImage(this->menu_panel, shapes, 86, 0, PLANE_X, PLANE_Y);

    TreEntry *saveLoadEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "SAVELOAD.PAK");
    if (saveLoadEntry != nullptr) {
        PakArchive saveLoad;
        saveLoad.InitFromRAM("SAVELOAD.PAK", saveLoadEntry->data, saveLoadEntry->size);
        loadImage(this->arrow_up, saveLoad, 1, 0, PLANE_X + 90, PLANE_Y + 42);
        loadImage(this->arrow_down, saveLoad, 0, 0, PLANE_X + 90, PLANE_Y + 88);
    }

    this->loadPalette(this->panels_palette, 19);
    this->loadPalette(this->menu_palette, 17);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\MMSML.SHP");
    this->loadPlaneNames();
    this->showScreen(SCREEN_PANELS);
}

void PSInstantAction::addButton(int x, int y, int width, int height, int value, SDL_Scancode key,
                                RLEShape *pressed) {
    MenuButton button;
    button.position = {
        x,
        y
    };
    button.dimension = {
        width,
        height
    };
    button.value = value;
    button.key = key;
    button.pressed = pressed;
    this->screen_buttons.push_back(button);
    if (key != SDL_SCANCODE_UNKNOWN && key != SDL_SCANCODE_ESCAPE && key != SDL_SCANCODE_RETURN) {
        psMenuKeyAction(key);
    }
}

// Boutons de chaque écran : position, taille, valeur et touche lues dans InstantAction_Setup_E10EB,
// InstantAction_ChooseTargets_DFF70 et InstantAction_ChoosePlane_E079D.
void PSInstantAction::showScreen(Screen next) {
    this->screen = next;
    this->screen_buttons.clear();
    this->pressed_button = -1;
    if (next == SCREEN_PANELS) {
        this->addButton(10, 7, 93, 181, PANEL_LAND_ATTACK, SDL_SCANCODE_L, nullptr);
        this->addButton(114, 7, 90, 181, PANEL_SHIP_ATTACK, SDL_SCANCODE_S, nullptr);
        this->addButton(215, 7, 92, 181, PANEL_GAUNTLET, SDL_SCANCODE_G, nullptr);
        this->addButton(0, 195, 319, 199, PANEL_EXIT, SDL_SCANCODE_ESCAPE, nullptr);
    } else if (next == SCREEN_TARGETS) {
        this->addButton(TARGETS_X + 71, TARGETS_Y + 34, 50, 25, TARGETS_USA, SDL_SCANCODE_U, &this->targets_usa);
        this->addButton(TARGETS_X + 32, TARGETS_Y + 34, 50, 25, TARGETS_JAPAN, SDL_SCANCODE_J, &this->targets_japan);
        this->addButton(TARGETS_X + 42, TARGETS_Y + 76, 100, 20, TARGETS_EXIT, SDL_SCANCODE_ESCAPE, nullptr);
    } else {
        this->plane = 0;
        this->addButton(PLANE_X + 90, PLANE_Y + 42, 15, 10, PLANE_PREVIOUS, SDL_SCANCODE_UNKNOWN, nullptr);
        this->addButton(PLANE_X + 90, PLANE_Y + 88, 15, 10, PLANE_NEXT, SDL_SCANCODE_UNKNOWN, nullptr);
        this->addButton(PLANE_X + 46, PLANE_Y + 59, 10, 10, PLANE_PLAY, SDL_SCANCODE_RETURN, nullptr);
        this->addButton(PLANE_X + 150, PLANE_Y + 113, 100, 20, PLANE_EXIT, SDL_SCANCODE_ESCAPE, nullptr);
        this->addButton(PLANE_X + 16, PLANE_Y + 118, 80, 20, PLANE_PLAY, SDL_SCANCODE_P, nullptr);
    }
}

// Clic (au relâchement du bouton de la souris) ou touche : valeur du bouton, -1 sinon. Les flèches du choix de
// l'avion sont désactivées au premier et au dernier avion.
int PSInstantAction::checkScreenButtons(void) {
    Keyboard *keyboard = Game->getKeyboard();
    for (size_t i = 0; i < this->screen_buttons.size(); i++) {
        MenuButton &button = this->screen_buttons[i];
        if (this->screen == SCREEN_PLANE) {
            if (button.value == PLANE_PREVIOUS && this->plane == 0) {
                continue;
            }
            if (button.value == PLANE_NEXT && this->plane == PLANE_LAST) {
                continue;
            }
        }
        if (button.key == SDL_SCANCODE_ESCAPE) {
            if (keyboard != nullptr && keyboard->isActionJustPressed(InputAction::KEY_ESCAPE)) {
                return button.value;
            }
        } else if (button.key == SDL_SCANCODE_RETURN) {
            if (keyboard != nullptr && keyboard->isActionJustPressed(InputAction::KEY_RETURN)) {
                return button.value;
            }
        } else if (button.key != SDL_SCANCODE_UNKNOWN && psMenuKeyPressed(button.key)) {
            return button.value;
        }
    }
    this->pressed_button = -1;
    for (size_t i = 0; i < this->screen_buttons.size(); i++) {
        MenuButton &button = this->screen_buttons[i];
        if (this->screen == SCREEN_PLANE) {
            if (button.value == PLANE_PREVIOUS && this->plane == 0) {
                continue;
            }
            if (button.value == PLANE_NEXT && this->plane == PLANE_LAST) {
                continue;
            }
        }
        Point2D mouse = Mouse.getPosition();
        if (mouse.x < button.position.x || mouse.x > button.position.x + button.dimension.x ||
            mouse.y < button.position.y || mouse.y > button.position.y + button.dimension.y) {
            continue;
        }
        Mouse.setMode(SCMouse::VISOR);
        if (Mouse.buttons[MouseButton::LEFT].event == MouseButton::PRESSED) {
            this->pressed_button = (int)i;
        }
        if (Mouse.buttons[MouseButton::LEFT].event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            return button.value;
        }
        return -1;
    }
    Mouse.setMode(SCMouse::CURSOR);
    return -1;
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
// INST-M2 ou INST-M1. Dans le jeu, la mission passe ensuite par l'écran de préparation MEDIT (sub_DB462), pas encore
// porté. Échap ferme l'écran d'Instant Action.
void PSInstantAction::onTargetsValue(int value) {
    if (value == TARGETS_EXIT) {
        this->stop();
        return;
    }
    bool landAttack = (this->panel_choice == PANEL_LAND_ATTACK);
    if (value == TARGETS_USA) {
        this->fly(landAttack ? "INST-M2J.IFF" : "INST-M1J.IFF");
    } else if (value == TARGETS_JAPAN) {
        this->fly(landAttack ? "INST-M2.IFF" : "INST-M1.IFF");
    }
}

// Flèches : avion précédent ou suivant, de 0 à 23. Play : avion américain (rangs 0 à 9) dans INST-MG, japonais dans
// INST-MGJ (InstantAction_LaunchGauntlet_DFE10). Dans le jeu, la mission est réécrite avec l'avion choisi ; cette
// réécriture n'est pas encore portée.
void PSInstantAction::onPlaneValue(int value) {
    if (value == PLANE_PREVIOUS) {
        this->plane--;
        if (this->plane < 0) {
            this->plane = 0;
        }
    } else if (value == PLANE_NEXT) {
        this->plane++;
        if (this->plane > PLANE_LAST) {
            this->plane = PLANE_LAST;
        }
    } else if (value == PLANE_EXIT) {
        this->stop();
    } else if (value == PLANE_PLAY) {
        printf("PS INSTANT ACTION: avion %d (%s), pas encore applique a la mission\n", this->plane,
               this->plane < (int)this->plane_names.size() ? this->plane_names[this->plane].c_str() : "?");
        this->fly(this->plane < PLANE_FIRST_JAPANESE ? "INST-MG.IFF" : "INST-MGJ.IFF");
    }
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
    if (this->pressed_button >= 0 && this->pressed_button < (int)this->screen_buttons.size()) {
        RLEShape *pressed = this->screen_buttons[this->pressed_button].pressed;
        if (pressed != nullptr) {
            frameBuffer->drawShape(pressed);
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
    if (this->plane > 0) {
        frameBuffer->drawShape(&this->arrow_up);
    }
    if (this->plane < PLANE_LAST) {
        frameBuffer->drawShape(&this->arrow_down);
    }
}

void PSInstantAction::runFrame(void) {
    int value = this->checkScreenButtons();
    if (value >= 0) {
        this->onValue(value);
        if (!this->isRunning()) {
            return;
        }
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
