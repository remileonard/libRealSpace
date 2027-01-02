//
//  WOGFlightOptions.cpp
//  libRealSpace

#include "WOGFlightOptions.h"
#include "WOGState.h"

// drapeau du déroulement qui retire RESTART et affiche YOUR SCORE sur l'écran de sortie (sub_29BE0 avec 765)
static const uint16_t FLAG_SCORE_SCREEN = 765;
static const int SCORE_CENTER_X = 154;
static const int SCORE_Y = 104;

WOGFlightOptions::WOGFlightOptions() {
}

WOGFlightOptions::~WOGFlightOptions() {
}

// le jeu d'images s'arrête à la taille annoncée par son premier mot (plus courte que le fichier pour l'entrée 0 de
// OPTMENU.PAK et pour RESTART.SHP)
void WOGFlightOptions::loadImageSet(RSImageSet &set, const char *name, uint8_t *data, size_t size) {
    ByteStream header(data, size);
    size_t advertised = header.ReadUInt32LE();
    if (advertised > size) {
        advertised = size;
    }
    uint8_t *copy = (uint8_t *)malloc(advertised);
    memcpy(copy, data, advertised);
    PakArchive *pak = new PakArchive();
    pak->InitFromRAM(name, copy, advertised);
    set.InitFromSubPakEntry(pak);
    printf("WOGFlightOptions: %s, %d images\n", name, (int)set.GetNumImages());
}

void WOGFlightOptions::addGroup(int x, int y, int option) {
    Group group;
    group.x = x;
    group.y = y;
    group.option = option;
    this->groups.push_back(group);
}

void WOGFlightOptions::addChoice(int x, int y, int width, int height, int off, int on) {
    Choice choice;
    choice.x = x;
    choice.y = y;
    choice.width = width;
    choice.height = height;
    choice.off = off;
    choice.on = on;
    this->groups.back().choices.push_back(choice);
}

void WOGFlightOptions::addToggle(int x, int y, int width, int height, int option, int off, int on) {
    Toggle toggle;
    toggle.x = x;
    toggle.y = y;
    toggle.width = width;
    toggle.height = height;
    toggle.option = option;
    toggle.off = off;
    toggle.on = on;
    this->toggles.push_back(toggle);
}

void WOGFlightOptions::addButton(std::vector<Button> &list, int x, int y, int width, int height, int up, int down, Action action) {
    Button button;
    button.x = x;
    button.y = y;
    button.width = width;
    button.height = height;
    button.up = up;
    button.down = down;
    button.action = action;
    list.push_back(button);
}

// positions, octets et images de FlightOptions_Run_08740 (WOG_OPTIONS.md § 2 à 4)
void WOGFlightOptions::init() {
    AssetManager &assets = AssetManager::getInstance();
    TreEntry *menu = assets.GetEntryByName("..\\..\\DATA\\FONTS\\OPTMENU.PAK");
    if (menu != nullptr) {
        ByteStream header(menu->data, menu->size);
        size_t advertised = header.ReadUInt32LE();
        if (advertised > menu->size) {
            advertised = menu->size;
        }
        PakArchive pak;
        pak.InitFromRAM("OPTMENU.PAK", menu->data, advertised);
        if (pak.GetNumEntries() >= 2) {
            this->loadImageSet(this->background, "OPTMENU.PAK 0", pak.GetEntry(0)->data, pak.GetEntry(0)->size);
            this->loadImageSet(this->items, "OPTMENU.PAK 1", pak.GetEntry(1)->data, pak.GetEntry(1)->size);
        }
    } else {
        printf("WOGFlightOptions: OPTMENU.PAK absent\n");
    }
    TreEntry *restart = assets.GetEntryByName("..\\..\\DATA\\FONTS\\RESTART.SHP");
    if (restart != nullptr) {
        this->loadImageSet(this->exit_images, "RESTART.SHP", restart->data, restart->size);
    } else {
        printf("WOGFlightOptions: RESTART.SHP absent\n");
    }
    TreEntry *plaques_entry = assets.GetEntryByName("..\\..\\DATA\\COCKPITS\\PLAQUES.IFF");
    this->plaques.InitFromRAM(plaques_entry->data, plaques_entry->size);

    // TERRAIN DETAIL, NUMBER OF CLOUDS, NUMBER OF TREES : 0 %, 25 %, 50 %, 75 %, 100 %
    const int detailRows[3] = {
        13,
        21,
        29
    };
    const int detailOptions[3] = {
        16,
        22,
        20
    };
    for (int row = 0; row < 3; row++) {
        this->addGroup(104, detailRows[row], detailOptions[row]);
        this->addChoice(0, 0, 17, 4, 0, 45);
        this->addChoice(22, 0, 21, 4, 1, 46);
        this->addChoice(48, 0, 22, 4, 2, 47);
        this->addChoice(75, 0, 21, 4, 3, 48);
        this->addChoice(101, 0, 26, 4, 4, 49);
    }
    // HAZING : FAR, NEAR
    this->addGroup(251, 21, 18);
    this->addChoice(0, 0, 22, 4, 5, 50);
    this->addChoice(0, 8, 29, 4, 6, 51);
    // OBJECT DETAIL : HIGH, MEDIUM, LOW
    this->addGroup(76, 39, 14);
    this->addChoice(0, 0, 27, 4, 7, 52);
    this->addChoice(32, 0, 40, 4, 8, 53);
    this->addChoice(77, 0, 26, 4, 9, 54);
    // ENEMY SKILL LEVEL : choix 0 ACE, 1 VETERAN, 2 ROOKIE
    this->addGroup(99, 104, 44);
    this->addChoice(96, 0, 25, 4, 27, 72);
    this->addChoice(45, 0, 43, 4, 26, 71);
    this->addChoice(0, 0, 38, 4, 25, 70);
    // FLIGHT : KEYBOARD, MOUSE, JOYSTICK, FS PRO, THRUSTMASTER (la variante complète)
    this->addGroup(46, 144, 24);
    this->addChoice(0, 0, 49, 4, 34, 79);
    this->addChoice(55, 0, 35, 4, 35, 80);
    this->addChoice(96, 0, 48, 4, 36, 81);
    this->addChoice(150, 0, 35, 4, 37, 82);
    this->addChoice(191, 0, 71, 4, 38, 83);
    // PANNING : six choix, seul NONE a des images
    this->addGroup(7, 162, 30);
    this->addChoice(0, 0, 49, 4, 0, 0);
    this->addChoice(55, 0, 35, 4, 0, 0);
    this->addChoice(96, 0, 48, 4, 0, 0);
    this->addChoice(150, 0, 35, 4, 0, 0);
    this->addChoice(191, 0, 71, 4, 0, 0);
    this->addChoice(268, 0, 29, 4, 39, 84);
    // RUDDER : KEYBOARD, RUDDER PEDALS
    this->addGroup(57, 171, 26);
    this->addChoice(0, 0, 49, 4, 34, 79);
    this->addChoice(56, 0, 74, 4, 40, 85);
    // THROTTLE : KEYBOARD, FLIGHTSTICK
    this->addGroup(57, 180, 28);
    this->addChoice(0, 0, 49, 4, 34, 79);
    this->addChoice(56, 0, 64, 4, 41, 86);

    // interrupteurs : position, taille, octet, image OFF, image ON
    this->addToggle(76, 47, 70, 4, 12, 10, 55);
    this->addToggle(153, 47, 72, 4, 13, 11, 56);
    this->addToggle(119, 57, 98, 4, 32, 12, 57);
    this->addToggle(226, 57, 82, 4, 38, 13, 58);
    this->addToggle(7, 66, 103, 4, 36, 14, 59);
    this->addToggle(119, 66, 98, 4, 35, 15, 60);
    this->addToggle(226, 66, 82, 4, 33, 16, 61);
    this->addToggle(7, 75, 103, 4, 34, 17, 62);
    this->addToggle(119, 75, 98, 4, 37, 18, 63);
    this->addToggle(226, 75, 82, 4, 46, 19, 64);
    this->addToggle(7, 84, 103, 4, 39, 20, 65);
    this->addToggle(118, 84, 99, 4, 41, 21, 66);
    this->addToggle(226, 84, 82, 4, 40, 22, 67);
    this->addToggle(8, 93, 102, 4, 42, 23, 68);
    this->addToggle(119, 93, 189, 4, 43, 24, 69);
    this->addToggle(82, 115, 72, 4, 4, 28, 73);
    this->addToggle(163, 115, 69, 4, 3, 29, 74);
    this->addToggle(240, 115, 71, 4, 2, 30, 75);
    this->addToggle(40, 125, 44, 4, 5, 31, 76);
    this->addToggle(98, 125, 64, 4, 6, 32, 77);
    this->addToggle(176, 125, 74, 4, 7, 33, 78);

    // SAVE, RETURN TO MISSION, EXIT MISSION
    this->addButton(this->buttons, 14, 188, 46, 11, 42, 87, ACTION_SAVE);
    this->addButton(this->buttons, 71, 188, 131, 11, 43, 88, ACTION_RETURN);
    this->addButton(this->buttons, 213, 188, 91, 11, 44, 89, ACTION_EXIT_MISSION);
    printf("WOGFlightOptions: %zu groupes, %zu interrupteurs, %zu boutons\n", this->groups.size(), this->toggles.size(), this->buttons.size());
}

// écran de sortie (FlightExit_Run_0B098) : boutons de 80 x 12 à (36, y) du cadre posé en (78, 52) ; RESTART absent avec le
// drapeau 765 ; ABORT absent aussi dans Create Mission ; CANCEL quand la sortie est demandée en vol, VIEW TAPE et SAVE TAPE
// à la fin de la mission (Options::restartMenu)
void WOGFlightOptions::buildExitButtons() {
    this->exit_buttons.clear();
    if (WOGState::getInstance().getVariable(FLAG_SCORE_SCREEN) == 0) {
        this->addButton(this->exit_buttons, 114, 88, 80, 12, 5, 6, ACTION_RESTART);
        if (!WOGState::getInstance().instant_plan.has_value()) {
            this->addButton(this->exit_buttons, 114, 102, 80, 12, 7, 8, ACTION_ABORT);
        }
    }
    this->addButton(this->exit_buttons, 114, 116, 80, 12, 9, 10, ACTION_CONTINUE);
    if (this->exit_mode == EXIT_MODE_CONFIGURATION || this->exit_mode == EXIT_MODE_ESCAPE) {
        this->addButton(this->exit_buttons, 114, 144, 80, 12, 15, 16, ACTION_CANCEL);
        return;
    }
    this->addButton(this->exit_buttons, 114, 130, 80, 12, 11, 12, ACTION_VIEW_TAPE);
    this->addButton(this->exit_buttons, 114, 144, 80, 12, 13, 14, ACTION_SAVE_TAPE);
}

void WOGFlightOptions::open() {
    this->is_open = true;
    this->exit_choice = EXIT_CHOICE_NONE;
    this->exit_mode = EXIT_MODE_CONFIGURATION;
    this->screen = SCREEN_OPTIONS;
    this->exit_opened_directly = false;
    this->close_requested = false;
    this->pressed = -1;
    printf("WOGFlightOptions: panneau ouvert\n");
}

void WOGFlightOptions::openExitGame(ExitMode mode) {
    this->open();
    this->screen = SCREEN_EXIT;
    this->exit_opened_directly = true;
    this->exit_mode = mode;
    this->buildExitButtons();
    printf("WOGFlightOptions: ecran de sortie, mode %d\n", (int)mode);
}

uint8_t &WOGFlightOptions::option(int offset) {
    return WOGState::getInstance().flight_options[offset];
}

bool WOGFlightOptions::inside(int x, int y, int width, int height) {
    Point2D mouse = Mouse.getPosition();
    return mouse.x >= x && mouse.x < x + width && mouse.y >= y && mouse.y < y + height;
}

void WOGFlightOptions::runAction(Action action) {
    switch (action) {
    case ACTION_SAVE:
        printf("WOGFlightOptions: SAVE (OPTIONS.CFG non ecrit)\n");
        break;
    case ACTION_RETURN:
        printf("WOGFlightOptions: RETURN TO MISSION\n");
        this->close_requested = true;
        break;
    case ACTION_EXIT_MISSION:
        printf("WOGFlightOptions: EXIT MISSION\n");
        this->screen = SCREEN_EXIT;
        this->exit_mode = EXIT_MODE_CONFIGURATION;
        this->buildExitButtons();
        break;
    case ACTION_RESTART:
        printf("WOGFlightOptions: RESTART\n");
        this->exit_choice = EXIT_CHOICE_RESTART;
        this->close_requested = true;
        break;
    case ACTION_ABORT:
        printf("WOGFlightOptions: ABORT\n");
        this->exit_choice = EXIT_CHOICE_ABORT;
        this->close_requested = true;
        break;
    case ACTION_CONTINUE:
        printf("WOGFlightOptions: CONTINUE (mode %d)\n", (int)this->exit_mode);
        this->exit_choice = EXIT_CHOICE_CONTINUE;
        this->close_requested = true;
        break;
    case ACTION_CANCEL:
        printf("WOGFlightOptions: CANCEL\n");
        if (this->exit_opened_directly) {
            this->close_requested = true;
        } else {
            this->screen = SCREEN_OPTIONS;
        }
        break;
    case ACTION_VIEW_TAPE:
        printf("WOGFlightOptions: VIEW TAPE non implemente\n");
        break;
    case ACTION_SAVE_TAPE:
        printf("WOGFlightOptions: SAVE TAPE non implemente\n");
        break;
    }
}

void WOGFlightOptions::checkOptionsScreen() {
    bool hit = false;
    MouseButton::EventType event = Mouse.buttons[MouseButton::LEFT].event;
    for (Group &group : this->groups) {
        for (size_t k = 0; k < group.choices.size(); k++) {
            Choice &choice = group.choices[k];
            if (choice.off == 0 && choice.on == 0) {
                continue;
            }
            if (!this->inside(group.x + choice.x, group.y + choice.y - 1, choice.width, choice.height + 3)) {
                continue;
            }
            hit = true;
            if (event == MouseButton::RELEASED) {
                Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
                this->option(group.option) = (uint8_t)k;
                printf("WOGFlightOptions: octet %d = %zu\n", group.option, k);
            }
        }
    }
    for (Toggle &toggle : this->toggles) {
        if (!this->inside(toggle.x, toggle.y - 1, toggle.width, toggle.height + 3)) {
            continue;
        }
        hit = true;
        if (event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            uint8_t &value = this->option(toggle.option);
            value = value != 0 ? 0 : 1;
            printf("WOGFlightOptions: octet %d = %d\n", toggle.option, value);
            if (toggle.option == WOGState::OPTION_MUSIC) {
                RSMixer::getInstance().muteMusic(!WOGState::getInstance().isMusicOn());
            }
        }
    }
    this->pressed = -1;
    for (size_t i = 0; i < this->buttons.size(); i++) {
        Button &button = this->buttons[i];
        if (!this->inside(button.x, button.y, button.width, button.height)) {
            continue;
        }
        hit = true;
        if (event == MouseButton::PRESSED) {
            this->pressed = (int)i;
        }
        if (event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            this->runAction(button.action);
        }
    }
    Mouse.setMode(hit ? SCMouse::VISOR : SCMouse::CURSOR);
}

void WOGFlightOptions::checkExitScreen() {
    bool hit = false;
    MouseButton::EventType event = Mouse.buttons[MouseButton::LEFT].event;
    this->pressed = -1;
    for (size_t i = 0; i < this->exit_buttons.size(); i++) {
        Button &button = this->exit_buttons[i];
        if (!this->inside(button.x, button.y, button.width, button.height)) {
            continue;
        }
        hit = true;
        if (event == MouseButton::PRESSED) {
            this->pressed = (int)i;
        }
        if (event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            this->runAction(button.action);
        }
    }
    Mouse.setMode(hit ? SCMouse::VISOR : SCMouse::CURSOR);
}

void WOGFlightOptions::checkButtons() {
    if (this->screen == SCREEN_OPTIONS) {
        this->checkOptionsScreen();
    } else {
        this->checkExitScreen();
    }
}

void WOGFlightOptions::drawImage(FrameBuffer *frameBuffer, RSImageSet &set, int image, int x, int y) {
    if (image < 0 || (size_t)image >= set.GetNumImages()) {
        return;
    }
    RLEShape *shape = set.GetShape((size_t)image);
    Point2D position;
    position.x = x;
    position.y = y;
    shape->SetPosition(&position);
    frameBuffer->drawShape(shape);
}

void WOGFlightOptions::draw(FrameBuffer *frameBuffer) {
    if (this->screen == SCREEN_OPTIONS) {
        this->drawImage(frameBuffer, this->background, 0, 0, 0);
        for (Group &group : this->groups) {
            int value = this->option(group.option);
            for (size_t k = 0; k < group.choices.size(); k++) {
                Choice &choice = group.choices[k];
                if (choice.off == 0 && choice.on == 0) {
                    continue;
                }
                this->drawImage(frameBuffer, this->items, value == (int)k ? choice.on : choice.off, group.x + choice.x, group.y + choice.y);
            }
        }
        for (Toggle &toggle : this->toggles) {
            this->drawImage(frameBuffer, this->items, this->option(toggle.option) != 0 ? toggle.on : toggle.off, toggle.x, toggle.y);
        }
        for (size_t i = 0; i < this->buttons.size(); i++) {
            Button &button = this->buttons[i];
            this->drawImage(frameBuffer, this->items, (int)i == this->pressed ? button.down : button.up, button.x, button.y);
        }
        return;
    }
    // écran de sortie : cadre, titre selon le mode (1 mort, 2 posé, 3 capturé, 4 sortie demandée), boutons, YOUR SCORE
    this->drawImage(frameBuffer, this->exit_images, 0, 78, 52);
    int title = 4;
    if (this->exit_mode == EXIT_MODE_DIED) {
        title = 1;
    } else if (this->exit_mode == EXIT_MODE_LANDED) {
        title = 2;
    } else if (this->exit_mode == EXIT_MODE_CAPTURED) {
        title = 3;
    }
    this->drawImage(frameBuffer, this->exit_images, title, 99, 59);
    if (WOGState::getInstance().getVariable(FLAG_SCORE_SCREEN) != 0) {
        this->drawImage(frameBuffer, this->exit_images, 17, 114, 88);
        this->drawScore(frameBuffer);
    }
    for (size_t i = 0; i < this->exit_buttons.size(); i++) {
        Button &button = this->exit_buttons[i];
        this->drawImage(frameBuffer, this->exit_images, (int)i == this->pressed ? button.down : button.up, button.x, button.y);
    }
}

// points du Gauntlet, centrés sous YOUR SCORE dans la police large de PLAQUES.IFF
void WOGFlightOptions::drawScore(FrameBuffer *frameBuffer) {
    RSFont *font = this->plaques.fontOfSize(PlaqueFontSize::wide);
    std::string score = std::to_string((int)WOGState::getInstance().mission_score);
    Point2D position;
    position.x = SCORE_CENTER_X - frameBuffer->getJustifiedTextWidth(font, score, 1) / 2;
    position.y = SCORE_Y;
    frameBuffer->printText(font, &position, (char *)score.c_str(), 0, 0, (uint32_t)score.size(), 1, 0);
}

void WOGFlightOptions::applyPending() {
    if (this->close_requested) {
        this->close_requested = false;
        this->is_open = false;
        printf("WOGFlightOptions: panneau ferme\n");
    }
}
