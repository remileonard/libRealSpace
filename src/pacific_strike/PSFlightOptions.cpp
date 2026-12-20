//
//  PSFlightOptions.cpp
//  libRealSpace

#include "PSFlightOptions.h"
#include "PSState.h"

static const int SETTING_HEIGHT = 10;

PSFlightOptions::PSFlightOptions() {
}

PSFlightOptions::~PSFlightOptions() {
}

void PSFlightOptions::addSwitch(int x, int y, int width, const char *label, int option) {
    Setting setting;
    setting.x = x;
    setting.y = y;
    setting.width = width;
    setting.height = SETTING_HEIGHT;
    setting.label = label;
    setting.option = option;
    setting.list = false;
    setting.values.push_back(" On");
    setting.values.push_back(" Off");
    this->settings.push_back(setting);
}

void PSFlightOptions::addList(int x, int y, int width, const char *label, int option, std::vector<std::string> values) {
    Setting setting;
    setting.x = x;
    setting.y = y;
    setting.width = width;
    setting.height = SETTING_HEIGHT;
    setting.label = label;
    setting.option = option;
    setting.list = true;
    setting.values = values;
    this->settings.push_back(setting);
}

void PSFlightOptions::addButton(int x, int y, int width, const char *label, Action action) {
    Button button;
    button.x = x;
    button.y = y;
    button.width = width;
    button.height = SETTING_HEIGHT;
    button.label = label;
    button.action = action;
    this->buttons.push_back(button);
}

// positions, libellés et décalages du bloc d'Options_FlightOptionsScreen_9EADA (PACIFIC_OPTIONS.md § 2 et § 3)
void PSFlightOptions::init() {
    // écran de sortie RESTART.SHP de SCFlightOptions ; les écrans de Strike Commander absents des données sont ignorés
    SCFlightOptions::init();
    AssetManager &assets = AssetManager::getInstance();
    TreEntry *entry = assets.GetEntryByName("..\\..\\DATA\\FONTS\\OPTIONS.SHP");
    if (entry != nullptr) {
        uint8_t *copy = (uint8_t *)malloc(entry->size);
        memcpy(copy, entry->data, entry->size);
        PakArchive *pak = new PakArchive();
        pak->InitFromRAM("OPTIONS.SHP", copy, entry->size);
        this->background.InitFromSubPakEntry(pak);
        printf("PSFlightOptions: OPTIONS.SHP, %d images\n", (int)this->background.GetNumImages());
    } else {
        printf("PSFlightOptions: OPTIONS.SHP absent\n");
    }
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\FOPTIONS.SHP");
    if (this->font == nullptr) {
        printf("PSFlightOptions: FOPTIONS.SHP absent\n");
    }

    std::vector<std::string> skill;
    skill.push_back(" Ace");
    skill.push_back(" Veteran");
    skill.push_back(" Rookie");
    std::vector<std::string> flight;
    flight.push_back(" Keyboard");
    flight.push_back(" Mouse");
    flight.push_back(" Joystick");
    flight.push_back(" FS Pro");
    flight.push_back(" TM FCS");
    std::vector<std::string> panning = flight;
    panning.push_back(" Fixed");
    std::vector<std::string> detail;
    detail.push_back(" Hi");
    detail.push_back(" Medium");
    detail.push_back(" Low");
    std::vector<std::string> distance;
    distance.push_back(" Far");
    distance.push_back(" Med");
    distance.push_back(" Near");

    // GAMEPLAY OPTIONS
    this->addSwitch(50, 42, 110, "Unlimited Ammo", PSState::OPTION_UNLIMITED_AMMO);
    this->addList(50, 52, 110, "Enemy AI:", PSState::OPTION_ENEMY_AI, skill);
    this->addSwitch(50, 62, 110, "Easy Gun Hits", PSState::OPTION_EASY_GUN_HITS);
    this->addSwitch(50, 72, 110, "Palette Effects", PSState::OPTION_PALETTE_EFFECTS);
    this->addSwitch(50, 82, 110, "Midair Collisions", PSState::OPTION_MIDAIR_COLLISIONS);
    this->addSwitch(50, 92, 110, "Easy Landings", PSState::OPTION_EASY_LANDINGS);
    this->addList(50, 102, 110, "Flight Model:", PSState::OPTION_FLIGHT_MODEL, skill);
    this->addSwitch(50, 112, 113, "Auto Camera Switch:", PSState::OPTION_AUTO_CAMERA_SWITCH);
    // CONTROL OPTIONS
    this->addList(50, 137, 110, "Flight Ctrl:", PSState::OPTION_FLIGHT_CONTROL, flight);
    this->addList(50, 147, 110, "Panning Ctrl:", PSState::OPTION_PANNING_CONTROL, panning);
    this->addSwitch(50, 157, 110, "Rudder Pedals", PSState::OPTION_RUDDER_PEDALS);
    // GRAPHICS OPTIONS
    this->addSwitch(172, 42, 110, "Object Textures", PSState::OPTION_OBJECT_TEXTURES);
    this->addSwitch(172, 52, 110, "Object Shading", PSState::OPTION_OBJECT_SHADING);
    this->addList(172, 62, 110, "Object Detail ", PSState::OPTION_OBJECT_DETAIL, detail);
    this->addSwitch(172, 72, 110, "Show Weapon", PSState::OPTION_SHOW_WEAPON);
    this->addSwitch(172, 82, 110, "Sky Texture", PSState::OPTION_SKY_TEXTURE);
    this->addSwitch(172, 92, 110, "Water Texture", PSState::OPTION_WATER_TEXTURE);
    this->addList(172, 102, 110, "Terrain Distance:", PSState::OPTION_TERRAIN_DISTANCE, distance);
    // AUDIO OPTIONS
    this->addSwitch(172, 137, 110, "Music", PSState::OPTION_MUSIC);
    this->addSwitch(172, 147, 110, "Sound Effects", PSState::OPTION_SOUND_EFFECTS);
    this->addSwitch(172, 157, 110, "Speech", PSState::OPTION_SPEECH);
    this->addSwitch(172, 167, 110, "Engine Sound", PSState::OPTION_ENGINE_SOUND);

    // GAMEPLAY : réglages d'un coup
    this->addButton(110, 180, 50, " Ace", ACTION_ACE);
    this->addButton(160, 180, 50, " Veteran", ACTION_VETERAN);
    this->addButton(210, 180, 50, " Rookie", ACTION_ROOKIE);
    this->addButton(50, 190, 70, "Save Options", ACTION_SAVE);
    this->addButton(200, 190, 70, "Exit Options", ACTION_EXIT);
    printf("PSFlightOptions: %zu reglages, %zu boutons\n", this->settings.size(), this->buttons.size());
}

void PSFlightOptions::open() {
    SCFlightOptions::open();
    this->screen = SCREEN_OPTIONS;
    this->close_requested = false;
    printf("PSFlightOptions: panneau ouvert\n");
}

// SCFlightOptions::openExitGame rappelle open() : l'écran de sortie est choisi après
void PSFlightOptions::openExitGame(ExitMode mode) {
    SCFlightOptions::openExitGame(mode);
    this->screen = SCREEN_EXIT;
    printf("PSFlightOptions: ecran de sortie RESTART.SHP, mode %d\n", (int)mode);
}

bool PSFlightOptions::inside(int x, int y, int width, int height) {
    Point2D mouse = Mouse.getPosition();
    return mouse.x >= x && mouse.x < x + width && mouse.y >= y && mouse.y < y + height;
}

// oui / non : octet non nul = « On » (sub_9E999) ; liste : mot, une valeur hors de la liste revient à 0 (sub_9E789)
int PSFlightOptions::value(const Setting &setting) {
    PSState &state = PSState::getInstance();
    if (!setting.list) {
        return state.flightOption(setting.option, false) != 0 ? 0 : 1;
    }
    int current = state.flightOption(setting.option, true);
    if (std::abs(current) >= (int)setting.values.size()) {
        state.setFlightOption(setting.option, true, 0);
        return 0;
    }
    return current;
}

std::string PSFlightOptions::text(const Setting &setting) {
    return setting.label + setting.values[this->value(setting)];
}

// clic : oui / non inversé (sub_9EAAF), liste à la valeur suivante (sub_9E846)
void PSFlightOptions::click(Setting &setting) {
    PSState &state = PSState::getInstance();
    if (!setting.list) {
        int current = state.flightOption(setting.option, false);
        state.setFlightOption(setting.option, false, current != 0 ? 0 : 1);
    } else {
        state.setFlightOption(setting.option, true, this->value(setting) + 1);
        this->value(setting);
    }
    printf("PSFlightOptions: %s (decalage %d)\n", this->text(setting).c_str(), setting.option);
}

// Ace (sub_A0806), Veteran (sub_A083E), Rookie (sub_A0876)
void PSFlightOptions::applyPreset(int level) {
    PSState &state = PSState::getInstance();
    bool ace = level == 0;
    bool rookie = level == 2;
    state.setFlightOption(PSState::OPTION_EASY_LANDINGS, false, ace ? 0 : 1);
    state.setFlightOption(PSState::OPTION_MIDAIR_COLLISIONS, false, rookie ? 0 : 1);
    state.setFlightOption(PSState::OPTION_UNLIMITED_AMMO, false, rookie ? 1 : 0);
    state.setFlightOption(PSState::OPTION_EASY_GUN_HITS, false, ace ? 0 : 1);
    state.setFlightOption(PSState::OPTION_UNNAMED_43, false, ace ? 0 : 1);
    state.setFlightOption(PSState::OPTION_UNNAMED_44, false, ace ? 0 : 1);
    state.setFlightOption(PSState::OPTION_ENEMY_AI, true, level);
    state.setFlightOption(PSState::OPTION_UNNAMED_47, false, ace ? 0 : 1);
    state.setFlightOption(PSState::OPTION_PALETTE_EFFECTS, false, rookie ? 0 : 1);
    state.setFlightOption(PSState::OPTION_UNNAMED_49, false, rookie ? 0 : 1);
    state.setFlightOption(PSState::OPTION_FLIGHT_MODEL, true, level);
    printf("PSFlightOptions: reglages du niveau %d\n", level);
}

void PSFlightOptions::runAction(Action action) {
    switch (action) {
    case ACTION_ACE:
        this->applyPreset(0);
        break;
    case ACTION_VETERAN:
        this->applyPreset(1);
        break;
    case ACTION_ROOKIE:
        this->applyPreset(2);
        break;
    case ACTION_SAVE:
        PSState::getInstance().saveFlightOptions();
        break;
    case ACTION_EXIT:
        printf("PSFlightOptions: Exit Options\n");
        this->close_requested = true;
        break;
    }
}

void PSFlightOptions::checkButtons() {
    if (this->screen == SCREEN_EXIT) {
        SCFlightOptions::checkButtons();
        return;
    }
    bool hit = false;
    MouseButton::EventType event = Mouse.buttons[MouseButton::LEFT].event;
    for (Setting &setting : this->settings) {
        if (!this->inside(setting.x, setting.y, setting.width, setting.height)) {
            continue;
        }
        hit = true;
        if (event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            this->click(setting);
        }
    }
    for (Button &button : this->buttons) {
        if (!this->inside(button.x, button.y, button.width, button.height)) {
            continue;
        }
        hit = true;
        if (event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            this->runAction(button.action);
        }
    }
    Mouse.setMode(hit ? SCMouse::VISOR : SCMouse::CURSOR);
}

void PSFlightOptions::drawText(FrameBuffer *frameBuffer, int x, int y, const std::string &text) {
    if (this->font == nullptr) {
        return;
    }
    Point2D position;
    position.x = x;
    position.y = y;
    frameBuffer->printText(this->font, &position, (char *)text.c_str(), 0, 0, (uint32_t)text.size(), 1, 0);
}

void PSFlightOptions::draw(FrameBuffer *frameBuffer) {
    if (this->screen == SCREEN_EXIT) {
        SCFlightOptions::draw(frameBuffer);
        return;
    }
    if (this->background.GetNumImages() > 0) {
        RLEShape *shape = this->background.GetShape(0);
        Point2D position;
        position.x = 0;
        position.y = 0;
        shape->SetPosition(&position);
        frameBuffer->drawShape(shape);
    }
    for (Setting &setting : this->settings) {
        this->drawText(frameBuffer, setting.x, setting.y, this->text(setting));
    }
    for (Button &button : this->buttons) {
        this->drawText(frameBuffer, button.x, button.y, button.label);
    }
}

void PSFlightOptions::applyPending() {
    if (this->screen == SCREEN_EXIT) {
        SCFlightOptions::applyPending();
        return;
    }
    if (this->close_requested) {
        this->close_requested = false;
        this->is_open = false;
        printf("PSFlightOptions: panneau ferme\n");
    }
}
