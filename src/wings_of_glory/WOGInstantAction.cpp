//
//  WOGInstantAction.cpp
//  libRealSpace
//

#include "WOGInstantAction.h"
#include "WOGState.h"

static const int IMAGE_OFFSET = 1;
static const int TYPE_X = 102;
static const int ENEMIES_Y = 83;
static const int SKILL_X = 12;
static const int SKILL_Y = 180;
static const int ALTITUDE_Y = 100;
static const int CONFIRM_Y = 180;
static const int ENEMY_BUTTON_HEIGHT = 12;
static const int ENEMY_PRESSED_IMAGE = 16;
static const int MORE_ENEMY_PRESSED_IMAGE = 8;
static const int TEXT_X = 5;
static const int TEXT_BASELINE = 6;
static const int TEXT_INDENT = 10;
static const int TEXT_LINE_HEIGHT = 12;
static const size_t ENEMY_LIST_LINE = 3;
static const int ALTITUDE_STEP_FEET = 2500;
static const uint8_t MUSIC_BANK = 0;
static const uint32_t TUNE_CREATE_MISSION = 0;
static const uint16_t FIRST_PLANE_FLAG = 760;
static const uint16_t LAST_PLANE_FLAG = 764;

WOGInstantAction::WOGInstantAction() {
    this->music_playing = false;
    this->focused = false;
}

WOGInstantAction::~WOGInstantAction() {
    for (auto &owner : this->screen_buttons) {
        for (SCButton *button : owner.second) {
            delete button;
        }
    }
    this->menus.release();
}

uint64_t WOGInstantAction::now(void) {
    return (uint64_t)SDL_GetTicks() * 60 / 1000;
}

void WOGInstantAction::loadImage(RLEShape &shape, MenuEntry entry, int image, int x, int y) {
    RSImageSet images;
    images.InitFromPakEntry(this->menus.GetEntry(entry));
    shape = *images.GetShape(image + IMAGE_OFFSET);
    images.releaseShapes();
    Point2D position = {
        x,
        y
    };
    shape.SetPosition(&position);
}

void WOGInstantAction::addPanel(Screen owner, MenuEntry entry, int x, int y) {
    this->loadImage(this->panels[owner], entry, 0, x, y);
}

void WOGInstantAction::addButton(Screen owner, MenuEntry entry, int up, int down, Point2D position, Point2D size, std::function<void()> action) {
    SCButton *button = new SCButton();
    button->initBehavior(action, position, size);
    this->loadImage(button->appearance[SCButton::APR_UP], entry, up, position.x, position.y);
    this->loadImage(button->appearance[SCButton::APR_DOWN], entry, down, position.x, position.y);
    this->screen_buttons[owner].push_back(button);
}

void WOGInstantAction::addTypeButton(MenuEntry entry, int y, int value) {
    Point2D position = {
        TYPE_X,
        y
    };
    Point2D size = {
        117,
        14
    };
    this->type_entries[value] = entry;
    this->type_positions[value] = position;
    this->addButton(SCREEN_TYPE, entry, 0, 0, position, size, std::bind(&WOGInstantAction::onType, this, value));
}

void WOGInstantAction::addEnemyButton(Screen owner, MenuEntry entry, int up, int down, Point2D position, int width, WOGInstantAircraft aircraft) {
    Point2D screen_position = {
        position.x,
        position.y + ENEMIES_Y
    };
    Point2D size = {
        width,
        ENEMY_BUTTON_HEIGHT
    };
    this->addButton(owner, entry, up, down, screen_position, size, std::bind(&WOGInstantAction::onEnemy, this, (int)aircraft));
}

// Done, Back et Clear (Default sur l'écran de l'altitude).
void WOGInstantAction::addPageButtons(Screen owner, int x_back, int y, void (WOGInstantAction::*method)(int)) {
    this->addButton(owner, ENTRY_ENEMIES_BUTTONS, 13, 29, { 18, y }, { 75, 13 }, std::bind(method, this, (int)COMMAND_DONE));
    this->addButton(owner, ENTRY_ENEMIES_BUTTONS, 14, 30, { x_back, y }, { 75, 13 }, std::bind(method, this, (int)COMMAND_BACK));
    this->addButton(owner, ENTRY_ENEMIES_BUTTONS, 15, 31, { 228, y }, { 72, 13 }, std::bind(method, this, (int)COMMAND_CLEAR));
}

void WOGInstantAction::createButtons(void) {
    this->addTypeButton(ENTRY_DOGFIGHT, 60, INSTANT_MODE_DOGFIGHT);
    this->addTypeButton(ENTRY_GROUND_ATTACK, 79, INSTANT_MODE_GROUND_ATTACK);
    this->addTypeButton(ENTRY_RANDOM, 97, INSTANT_MODE_RANDOM);
    this->addTypeButton(ENTRY_GAUNTLET, 116, INSTANT_MODE_GAUNTLET);
    this->addTypeButton(ENTRY_EXIT, 134, COMMAND_QUIT);

    this->addButton(SCREEN_PLANE, ENTRY_PUP, 0, 1, { 23, 16 }, { 125, 56 }, std::bind(&WOGInstantAction::onPlane, this, (int)INSTANT_PUP));
    this->addButton(SCREEN_PLANE, ENTRY_CAMEL, 0, 1, { 23, 78 }, { 125, 56 }, std::bind(&WOGInstantAction::onPlane, this, (int)INSTANT_CAMEL));
    this->addButton(SCREEN_PLANE, ENTRY_SE5A, 0, 1, { 23, 140 }, { 125, 56 }, std::bind(&WOGInstantAction::onPlane, this, (int)INSTANT_SE5A));
    this->addButton(SCREEN_PLANE, ENTRY_SPAD_XIII, 0, 1, { 168, 16 }, { 125, 56 }, std::bind(&WOGInstantAction::onPlane, this, (int)INSTANT_SPAD_XIII));
    this->addButton(SCREEN_PLANE, ENTRY_FOKKER_DR1, 0, 1, { 168, 78 }, { 125, 56 }, std::bind(&WOGInstantAction::onPlane, this, (int)INSTANT_FOKKER_DR1));
    this->addButton(SCREEN_PLANE, ENTRY_BACK, 0, 1, { 181, 155 }, { 98, 11 }, std::bind(&WOGInstantAction::onPlane, this, (int)COMMAND_BACK));
    this->addButton(SCREEN_PLANE, ENTRY_QUIT, 0, 1, { 181, 175 }, { 98, 11 }, std::bind(&WOGInstantAction::onPlane, this, (int)COMMAND_QUIT));

    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 0, ENEMY_PRESSED_IMAGE, { 20, 23 }, 92, INSTANT_ALBATROS_D3);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 1, ENEMY_PRESSED_IMAGE + 1, { 116, 23 }, 87, INSTANT_ALBATROS_D5);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 2, ENEMY_PRESSED_IMAGE + 2, { 207, 23 }, 92, INSTANT_ALBATROS_C3);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 3, ENEMY_PRESSED_IMAGE + 3, { 30, 42 }, 83, INSTANT_FOKKER_D7);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 4, ENEMY_PRESSED_IMAGE + 4, { 117, 42 }, 88, INSTANT_FOKKER_D8);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 5, ENEMY_PRESSED_IMAGE + 5, { 209, 42 }, 80, INSTANT_FOKKER_DR1);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 6, ENEMY_PRESSED_IMAGE + 6, { 3, 61 }, 69, INSTANT_PFALZ_D3);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 7, ENEMY_PRESSED_IMAGE + 7, { 75, 61 }, 75, INSTANT_JUNKERS_D1);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 8, ENEMY_PRESSED_IMAGE + 8, { 153, 61 }, 88, INSTANT_HALBERSTADT);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 9, ENEMY_PRESSED_IMAGE + 9, { 244, 61 }, 72, INSTANT_GOTHA);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 10, ENEMY_PRESSED_IMAGE + 10, { 25, 80 }, 83, INSTANT_STAAKEN);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 11, ENEMY_PRESSED_IMAGE + 11, { 112, 80 }, 82, INSTANT_ZEPPELIN);
    this->addEnemyButton(SCREEN_ENEMIES, ENTRY_ENEMIES_BUTTONS, 12, ENEMY_PRESSED_IMAGE + 12, { 198, 80 }, 94, INSTANT_GERMAN_BALLOON);
    this->addPageButtons(SCREEN_ENEMIES, 123, ENEMIES_Y + 100, &WOGInstantAction::onEnemyPage);

    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 0, MORE_ENEMY_PRESSED_IMAGE, { 45, 23 }, 86, INSTANT_PUP);
    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 1, MORE_ENEMY_PRESSED_IMAGE + 1, { 135, 23 }, 101, INSTANT_CAMEL);
    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 2, MORE_ENEMY_PRESSED_IMAGE + 2, { 240, 23 }, 37, INSTANT_SE5A);
    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 3, MORE_ENEMY_PRESSED_IMAGE + 3, { 34, 42 }, 61, INSTANT_SPAD_XIII);
    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 4, MORE_ENEMY_PRESSED_IMAGE + 4, { 99, 42 }, 83, INSTANT_BRISTOL_F2B);
    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 5, MORE_ENEMY_PRESSED_IMAGE + 5, { 186, 42 }, 102, INSTANT_DEHAVILLAND_DH4);
    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 6, MORE_ENEMY_PRESSED_IMAGE + 6, { 44, 61 }, 133, INSTANT_HANDLEY_PAGE);
    this->addEnemyButton(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_BUTTONS, 7, MORE_ENEMY_PRESSED_IMAGE + 7, { 181, 61 }, 94, INSTANT_ALLIED_BALLOON);
    this->addPageButtons(SCREEN_MORE_ENEMIES, 123, ENEMIES_Y + 100, &WOGInstantAction::onEnemyPage);

    this->addButton(SCREEN_SKILL, ENTRY_SKILL_BUTTONS, 0, 3, { SKILL_X + 148, SKILL_Y + 4 }, { 47, 11 }, std::bind(&WOGInstantAction::onSkill, this, (int)INSTANT_SKILL_ROOKIE));
    this->addButton(SCREEN_SKILL, ENTRY_SKILL_BUTTONS, 1, 4, { SKILL_X + 199, SKILL_Y + 4 }, { 60, 11 }, std::bind(&WOGInstantAction::onSkill, this, (int)INSTANT_SKILL_VETERAN));
    this->addButton(SCREEN_SKILL, ENTRY_SKILL_BUTTONS, 2, 5, { SKILL_X + 263, SKILL_Y + 4 }, { 28, 11 }, std::bind(&WOGInstantAction::onSkill, this, (int)INSTANT_SKILL_ACE));

    this->addButton(SCREEN_ALTITUDE, ENTRY_ALTITUDE_BUTTONS, 0, 8, { 117, ALTITUDE_Y + 25 }, { 99, 13 }, std::bind(&WOGInstantAction::onAltitude, this, 0));
    this->addButton(SCREEN_ALTITUDE, ENTRY_ALTITUDE_BUTTONS, 1, 9, { 56, ALTITUDE_Y + 41 }, { 99, 13 }, std::bind(&WOGInstantAction::onAltitude, this, ALTITUDE_STEP_FEET));
    this->addButton(SCREEN_ALTITUDE, ENTRY_ALTITUDE_BUTTONS, 3, 11, { 176, ALTITUDE_Y + 41 }, { 99, 13 }, std::bind(&WOGInstantAction::onAltitude, this, 2 * ALTITUDE_STEP_FEET));
    this->addButton(SCREEN_ALTITUDE, ENTRY_ALTITUDE_BUTTONS, 2, 10, { 56, ALTITUDE_Y + 58 }, { 99, 13 }, std::bind(&WOGInstantAction::onAltitude, this, 3 * ALTITUDE_STEP_FEET));
    this->addButton(SCREEN_ALTITUDE, ENTRY_ALTITUDE_BUTTONS, 4, 12, { 176, ALTITUDE_Y + 58 }, { 99, 13 }, std::bind(&WOGInstantAction::onAltitude, this, 4 * ALTITUDE_STEP_FEET));
    this->addPageButtons(SCREEN_ALTITUDE, 122, ALTITUDE_Y + 83, &WOGInstantAction::onAltitude);

    this->addButton(SCREEN_CONFIRM, ENTRY_ALTITUDE_BUTTONS, 5, 13, { 18, CONFIRM_Y + 3 }, { 73, 13 }, std::bind(&WOGInstantAction::onConfirm, this, (int)COMMAND_DONE));
    this->addButton(SCREEN_CONFIRM, ENTRY_ALTITUDE_BUTTONS, 6, 14, { 123, CONFIRM_Y + 3 }, { 81, 13 }, std::bind(&WOGInstantAction::onConfirm, this, (int)COMMAND_BACK));
    this->addButton(SCREEN_CONFIRM, ENTRY_ALTITUDE_BUTTONS, 7, 15, { 229, CONFIRM_Y + 3 }, { 81, 13 }, std::bind(&WOGInstantAction::onConfirm, this, (int)COMMAND_QUIT));
}

void WOGInstantAction::init(void) {
    TreEntry *menus_entry = Assets.GetEntryByName(Assets.gameflow_root_path + "MENUS.PAK");
    this->menus.InitFromRAM("MENUS.PAK", menus_entry->data, menus_entry->size);

    TreEntry *font_entry = Assets.GetEntryByName(Assets.gameflow_root_path + "BWFONT.SHP");
    PakArchive letters;
    letters.InitFromRAM("BWFONT.SHP", font_entry->data, font_entry->size);
    this->font.InitFromPAK(&letters);

    this->palette = *VGA.getPalette();
    static const std::vector<MenuEntry> palettes = {
        ENTRY_MENU_PALETTE,
        ENTRY_PALETTE
    };
    for (MenuEntry entry : palettes) {
        ByteStream palette_reader(this->menus.GetEntry(entry)->data, this->menus.GetEntry(entry)->size);
        this->palette.ReadPatch(&palette_reader);
    }

    this->loadImage(this->background, ENTRY_BACKGROUND, 0, 0, 0);
    this->addPanel(SCREEN_TYPE, ENTRY_TYPE_PANEL, 0, 0);
    this->addPanel(SCREEN_PLANE, ENTRY_PLANE_PANEL, 0, 0);
    this->addPanel(SCREEN_ENEMIES, ENTRY_ENEMIES_PANEL, 0, ENEMIES_Y);
    this->addPanel(SCREEN_MORE_ENEMIES, ENTRY_MORE_ENEMIES_PANEL, 0, ENEMIES_Y);
    this->addPanel(SCREEN_SKILL, ENTRY_SKILL_PANEL, SKILL_X, SKILL_Y);
    this->addPanel(SCREEN_ALTITUDE, ENTRY_ALTITUDE_PANEL, 0, ALTITUDE_Y);
    this->addPanel(SCREEN_CONFIRM, ENTRY_CONFIRM_PANEL, 0, CONFIRM_Y);
    this->createButtons();
    this->showScreen(SCREEN_TYPE);
}

void WOGInstantAction::focus(void) {
    this->focused = true;
    if (!this->music_playing) {
        Mixer.switchBank(MUSIC_BANK);
        Mixer.playMusic(TUNE_CREATE_MISSION);
        this->music_playing = true;
    }
}

void WOGInstantAction::unFocus(void) {
    this->focused = false;
    if (this->music_playing) {
        Mixer.stopMusic();
        this->music_playing = false;
    }
}

void WOGInstantAction::showScreen(Screen next) {
    this->screen = next;
    this->buttons = this->screen_buttons[next];
    if (next == SCREEN_TYPE) {
        this->plan.altitude_feet = 0;
        WOGState::getInstance().setVariable(WOGState::FLAG_GAUNTLET, 0);
    } else if (next == SCREEN_PLANE) {
        clearPlaneFlags();
    }
}

void WOGInstantAction::onType(int value) {
    this->animated_type = value;
    this->press_frame = 0;
    this->press_tick = now();
    this->press_images.clear();
    this->press_images.resize(PRESS_FRAMES);
    Point2D position = this->type_positions[value];
    for (int frame = 0; frame < PRESS_FRAMES; frame++) {
        this->loadImage(this->press_images[frame], this->type_entries[value], frame, position.x, position.y);
    }
}

void WOGInstantAction::runType(int value) {
    if (value == COMMAND_QUIT) {
        this->stop();
        return;
    }
    this->plan.mode = (WOGInstantMode)value;
    if (this->plan.mode == INSTANT_MODE_GAUNTLET) {
        WOGState::getInstance().setVariable(WOGState::FLAG_GAUNTLET, 1);
    }
    this->showScreen(SCREEN_PLANE);
}

void WOGInstantAction::clearPlaneFlags(void) {
    for (uint16_t flag = FIRST_PLANE_FLAG; flag <= LAST_PLANE_FLAG; flag++) {
        WOGState::getInstance().setVariable(flag, 0);
    }
}

// Drapeau de l'avion du joueur, lu par WOGMission::playerPlaneName.
void WOGInstantAction::choosePlane(WOGInstantAircraft aircraft) {
    static const std::map<int, uint16_t> flags = {
        {INSTANT_PUP, 760},
        {INSTANT_CAMEL, 761},
        {INSTANT_SPAD_XIII, 762},
        {INSTANT_SE5A, 763},
        {INSTANT_FOKKER_DR1, 764}
    };
    this->plan.plane = aircraft;
    WOGState::getInstance().setVariable(flags.at(aircraft), 1);
}

void WOGInstantAction::onPlane(int value) {
    if (value == COMMAND_BACK) {
        this->showScreen(SCREEN_TYPE);
        return;
    }
    if (value == COMMAND_QUIT) {
        this->stop();
        return;
    }
    this->choosePlane((WOGInstantAircraft)value);
    switch (this->plan.mode) {
    case INSTANT_MODE_DOGFIGHT:
        this->showScreen(SCREEN_ENEMIES);
        break;
    case INSTANT_MODE_GROUND_ATTACK:
        this->showAltitude();
        break;
    case INSTANT_MODE_RANDOM:
        this->plan.drawRandomEnemies();
        this->fly();
        break;
    case INSTANT_MODE_GAUNTLET:
        this->fly();
        break;
    }
}

void WOGInstantAction::onEnemy(int value) {
    if (this->plan.enemies.size() >= WOGInstantPlan::MAX_ENEMIES) {
        this->showAltitude();
        return;
    }
    this->pending_enemy = (WOGInstantAircraft)value;
    this->page_before_skill = this->screen;
    if (WOGInstantPlan::hasSkill(this->pending_enemy)) {
        this->showScreen(SCREEN_SKILL);
        return;
    }
    this->addEnemy(INSTANT_SKILL_ROOKIE);
}

void WOGInstantAction::onSkill(int value) {
    this->showScreen(this->page_before_skill);
    this->addEnemy((WOGInstantSkill)value);
}

// Le quatrième ennemi mène directement à l'altitude.
void WOGInstantAction::addEnemy(WOGInstantSkill skill) {
    WOGInstantEnemy enemy;
    enemy.aircraft = this->pending_enemy;
    enemy.skill = skill;
    this->plan.enemies.push_back(enemy);
    if (this->plan.enemies.size() == WOGInstantPlan::MAX_ENEMIES) {
        this->showAltitude();
    }
}

// Clear retire tous les ennemis sur la première page, ceux de la deuxième page seulement sur la deuxième.
void WOGInstantAction::onEnemyPage(int value) {
    bool first_page = this->screen == SCREEN_ENEMIES;
    if (value == COMMAND_CLEAR) {
        this->plan.enemies.resize(first_page ? 0 : this->first_page_enemies);
    } else if (value == COMMAND_BACK) {
        this->showScreen(first_page ? SCREEN_PLANE : SCREEN_ENEMIES);
    } else if (first_page && this->plan.enemies.size() < WOGInstantPlan::MAX_ENEMIES) {
        this->first_page_enemies = this->plan.enemies.size();
        this->showScreen(SCREEN_MORE_ENEMIES);
    } else {
        this->showAltitude();
    }
}

void WOGInstantAction::showAltitude(void) {
    this->screen_before_altitude = this->screen;
    this->showScreen(SCREEN_ALTITUDE);
}

// Default revient à l'aérodrome sans passer à la confirmation.
void WOGInstantAction::onAltitude(int value) {
    if (value == COMMAND_BACK) {
        this->showScreen(this->screen_before_altitude);
    } else if (value == COMMAND_CLEAR) {
        this->plan.altitude_feet = 0;
    } else {
        if (value != COMMAND_DONE) {
            this->plan.altitude_feet = value;
        }
        this->showScreen(SCREEN_CONFIRM);
    }
}

void WOGInstantAction::onConfirm(int value) {
    if (value == COMMAND_BACK) {
        this->showScreen(SCREEN_ALTITUDE);
    } else if (value == COMMAND_QUIT) {
        this->stop();
    } else {
        this->fly();
    }
}

// Vol de la mission ; au retour, le menu principal reprend la main.
void WOGInstantAction::fly(void) {
    WOGState &state = WOGState::getInstance();
    state.flight_from_gameflow = true;
    state.instant_plan = this->plan;
    std::string mission = this->plan.missionFile();
    printf("WOG CREATE MISSION: %s, %zu ennemis, altitude %d pieds\n", mission.c_str(), this->plan.enemies.size(), this->plan.altitude_feet);
    SCStrike *strike = SCStrike::create();
    strike->init();
    strike->setMission(mission.c_str());
    this->stop();
    Game->addActivity(strike);
}

void WOGInstantAction::drawBriefing(FrameBuffer *frameBuffer) {
    std::vector<std::string> lines = this->plan.briefing();
    size_t list_end = lines.size();
    if (this->screen == SCREEN_ALTITUDE || this->screen == SCREEN_CONFIRM) {
        lines.push_back(this->plan.startText());
    }
    for (size_t i = 0; i < lines.size(); i++) {
        bool in_list = this->plan.mode == INSTANT_MODE_DOGFIGHT && i >= ENEMY_LIST_LINE && i < list_end;
        Point2D position = {
            in_list ? TEXT_X + TEXT_INDENT : TEXT_X,
            TEXT_BASELINE + (int)i * TEXT_LINE_HEIGHT
        };
        frameBuffer->printText(&this->font, &position, (char *)lines[i].c_str(), 0, 0, (uint32_t)lines[i].size(), 1, 3);
    }
}

void WOGInstantAction::draw(void) {
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    VGA.setPalette(&this->palette);
    frameBuffer->drawShape(&this->background);
    if (this->screen != SCREEN_TYPE && this->screen != SCREEN_PLANE) {
        this->drawBriefing(frameBuffer);
    }
    if (this->screen == SCREEN_SKILL) {
        frameBuffer->drawShape(&this->panels[this->page_before_skill]);
        for (SCButton *button : this->screen_buttons[this->page_before_skill]) {
            frameBuffer->drawShape(&button->appearance[SCButton::APR_UP]);
        }
    }
    frameBuffer->drawShape(&this->panels[this->screen]);
    this->drawButtons();
    if (!this->press_images.empty()) {
        frameBuffer->drawShape(&this->press_images[this->press_frame]);
    }
    Mouse.draw();
    VGA.vSync();
}

void WOGInstantAction::runFrame(void) {
    if (!this->press_images.empty()) {
        if (now() - this->press_tick >= PRESS_FRAME_TICKS) {
            this->press_tick = now();
            this->press_frame++;
            if (this->press_frame >= PRESS_FRAMES) {
                this->press_images.clear();
                this->runType(this->animated_type);
            }
        }
    } else {
        this->checkButtons();
        if (this->isRunning()) {
            this->checkKeyboard();
        }
    }
    if (this->isRunning()) {
        this->draw();
    }
}
