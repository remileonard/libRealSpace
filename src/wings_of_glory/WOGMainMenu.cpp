//
//  WOGMainMenu.cpp
//  libRealSpace


#include "WOGMainMenu.h"
#include "WOGAnimationPlayer.h"
#include "WOGFileRequester.h"
#include "WOGGameFlow.h"
#include "WOGInstantAction.h"
#include "WOGObjectViewer.h"
#include "WOGShot.h"
#include "WOGState.h"
#include "../engine/EventManager.h"

static const int MENU_X = 66;
static const int MENU_Y = 35;
static const int BUTTON_X = 37;
static const int BUTTON_WIDTH = 115;
static const int BUTTON_HEIGHT = 13;
static const uint64_t MENU_IDLE_TICKS = 30 * 60;
static const int PRESS_FRAMES = 7;
static const uint64_t PRESS_FRAME_TICKS = 3;

WOGMainMenu::WOGMainMenu() {
}

WOGMainMenu::~WOGMainMenu() {
}

uint64_t WOGMainMenu::now(void) const {
    return (uint64_t)SDL_GetTicks() * 60 / 1000;
}

void WOGMainMenu::checkSaveFiles(void) {
    this->has_resume_file = WOGState::checkVersion(WOGState::RESUME_FILE);
    this->has_save_files = !WOGState::listSaves().empty();
}

static void loadMenuImage(RLEShape &shape, PakArchive &menus, int entry, int image, int x, int y) {
    PakEntry *pakEntry = menus.GetEntry(entry);
    PakArchive images;
    images.InitFromRAM("images", pakEntry->data, pakEntry->size);
    shape.init(images.GetEntry(image)->data, images.GetEntry(image)->size);
    Point2D position = {
        x,
        y
    };
    shape.SetPosition(&position);
}

void WOGMainMenu::addButton(PakArchive &menus, int entry, int y, Choice choice, bool shown) {
    MenuButton button;
    button.position = {
        MENU_X + BUTTON_X,
        MENU_Y + y
    };
    button.choice = choice;
    button.shown = shown;
    loadMenuImage(button.image, menus, entry, 0, button.position.x, button.position.y);
    button.pressed.resize(PRESS_FRAMES);
    for (int frame = 0; frame < PRESS_FRAMES; frame++) {
        loadMenuImage(button.pressed[frame], menus, entry + 8, frame, button.position.x, button.position.y);
    }
    this->menu_buttons.push_back(button);
}

void WOGMainMenu::loadImages(void) {
    TreEntry *menusEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "MENUS.PAK");
    if (menusEntry == nullptr) {
        printf("WOG MENU: MENUS.PAK absent\n");
        return;
    }
    PakArchive menus;
    menus.InitFromRAM("MENUS.PAK", menusEntry->data, menusEntry->size);
    loadMenuImage(this->background, menus, 47, 0, 0, 0);
    loadMenuImage(this->panel, menus, 7, 0, MENU_X, MENU_Y);
    this->menu_buttons.clear();
    this->addButton(menus, 0, 26, CHOICE_CONTINUE, this->has_resume_file);
    this->addButton(menus, 1, 45, CHOICE_LOAD_GAME, this->has_save_files);
    this->addButton(menus, 2, 63, CHOICE_NEW_GAME, true);
    this->addButton(menus, 3, 82, CHOICE_CREATE_MISSION, true);
    this->addButton(menus, 4, 100, CHOICE_FLIGHT_RECORDER, true);
    this->addButton(menus, 5, 117, CHOICE_VIEW_OBJECTS, true);

    this->palette = *VGA.getPalette();
    const int paletteEntries[2] = {
        48,
        6
    };
    for (int i = 0; i < 2; i++) {
        ByteStream paletteReader;
        paletteReader.Set(menus.GetEntry(paletteEntries[i])->data, menus.GetEntry(paletteEntries[i])->size);
        this->palette.ReadPatch(&paletteReader);
    }
}

void WOGMainMenu::init(void) {
    this->checkSaveFiles();
    this->loadImages();
    this->idle_start = this->now();
}

void WOGMainMenu::focus(void) {
    if (this->focused) {
        return;
    }
    this->focused = true;
    bool after_file_window = this->file_window_open;
    this->file_window_open = false;
    if (this->start_gameflow) {
        this->startGameFlow();
        return;
    }
    bool resume = this->has_resume_file;
    bool saves = this->has_save_files;
    this->checkSaveFiles();
    if (resume != this->has_resume_file || saves != this->has_save_files) {
        this->loadImages();
    }
    this->animating = -1;
    if (after_file_window) {
        this->beginFade(this->chosen_file.empty() ? CHOICE_NONE : CHOICE_LOAD_GAME);
        return;
    }
    this->startMenuMusic();
}

void WOGMainMenu::unFocus(void) {
    this->focused = false;
    if (this->music_playing && !this->file_window_open) {
        Mixer.stopMusic();
        this->music_playing = false;
    }
}

int WOGMainMenu::buttonUnderMouse(void) {
    Point2D mouse = Mouse.getPosition();
    for (size_t i = 0; i < this->menu_buttons.size(); i++) {
        MenuButton &button = this->menu_buttons[i];
        if (!button.shown) {
            continue;
        }
        if (mouse.x >= button.position.x && mouse.x < button.position.x + BUTTON_WIDTH &&
            mouse.y >= button.position.y && mouse.y < button.position.y + BUTTON_HEIGHT) {
            return (int)i;
        }
    }
    return -1;
}

void WOGMainMenu::choose(Choice choice) {
    switch (choice) {
    case CHOICE_NEW_GAME:
        this->OnStartNewGame();
        break;
    case CHOICE_CONTINUE:
        this->OnContinue();
        break;
    case CHOICE_LOAD_GAME:
        this->OnLoadGame();
        break;
    case CHOICE_CREATE_MISSION:
        this->OnCreateMission();
        break;
    case CHOICE_FLIGHT_RECORDER:
        this->OnFlightRecorder();
        break;
    case CHOICE_VIEW_OBJECTS:
        this->OnViewObject();
        break;
    default:
        break;
    }
}

void WOGMainMenu::OnStartNewGame() {
    Mixer.stopMusic();
    this->music_playing = false;
    GameState.Reset();
    WOGState::getInstance().Reset();
    SCRegister *enlistment = SCRegister::create();
    enlistment->init();
    this->start_gameflow = true;
    Game->addActivity(enlistment);
}

void WOGMainMenu::startGameFlow(void) {
    this->start_gameflow = false;
    SCGameFlow *gameflow = SCGameFlow::create();
    gameflow->init();
    Game->addActivity(gameflow);
}

void WOGMainMenu::OnContinue(void) {
    this->openSavedGame(WOGState::RESUME_FILE);
}

void WOGMainMenu::OnLoadGame() {
    VGA.setPalette(&this->palette);
    VGA.getFrameBuffer()->clear();
    VGA.getFrameBuffer()->drawShape(&this->background);
    WOGFileRequester *requester = WOGFileRequester::create();
    requester->init();
    requester->open(WOGFileRequester::Mode::LOAD_FROM_MENU, std::bind(&WOGMainMenu::onFileChosen, this, std::placeholders::_1));
    this->file_window_open = true;
    this->chosen_file.clear();
    Game->addActivity(requester);
}

void WOGMainMenu::onFileChosen(std::string filename) {
    this->chosen_file = filename;
}

void WOGMainMenu::openSavedGame(std::string filename) {
    printf("WOG MENU: chargement de %s\n", filename.c_str());
    if (!WOGState::getInstance().load(filename)) {
        return;
    }
    Mixer.stopMusic();
    this->music_playing = false;
    WOGGameFlow *gameflow = dynamic_cast<WOGGameFlow *>(SCGameFlow::create());
    gameflow->openSavedGame();
    Game->addActivity(gameflow);
}

void WOGMainMenu::OnCreateMission(void) {
    WOGInstantAction *instant = WOGInstantAction::create();
    instant->init();
    Game->addActivity(instant);
}


void WOGMainMenu::OnFlightRecorder(void) {
    printf("WOG MENU: Flight Recorder, pas encore porte\n");
}


void WOGMainMenu::OnViewObject() {
    WOGObjectViewer *viewer = WOGObjectViewer::create();
    viewer->init();
    Game->addActivity(viewer);
}

void WOGMainMenu::playIntro(void) {
    WOGAnimationPlayer *intro = WOGAnimationPlayer::create();
    intro->init();
    if (!intro->loadFile("./assets/WOG_MID_01.IFF")) {
        delete intro;
        return;
    }
    WOGState &state = WOGState::getInstance();
    intro->setNarration(state.isSpeechOn(), state.isTextOn());
    Game->addActivity(intro);
}

void WOGMainMenu::playLogo(size_t image, std::function<void()> next) {
    WOGShot *logo = WOGShot::create();
    logo->init();
    logo->loadArchive("ORIGIN.PAK");
    logo->loadPalette(0);
    logo->setHeldImage(image, 50);
    logo->setTune(WOGShot::NO_TUNE);
    logo->setSweepsPerLevel(3);
    logo->setFadeIn(true);
    logo->setFadeOut(true);
    logo->setNext(next);
    Game->addActivity(logo);
}

void WOGMainMenu::playStartup(void) {
    this->playLogo(1, std::bind(&WOGMainMenu::playSecondLogo, this));
}

void WOGMainMenu::playSecondLogo(void) {
    this->playLogo(2, std::bind(&WOGMainMenu::playIntro, this));
}

void WOGMainMenu::startMenuMusic(void) {
    WOGState &state = WOGState::getInstance();
    Mixer.muteMusic(!state.isMusicOn());
    Mixer.switchBank(0);
    Mixer.playMusic(MENU_TUNE);
    this->music_playing = true;
    this->idle_start = this->now();
}

// 30 s sans choix : le morceau du menu boucle sans fin.
bool WOGMainMenu::isIdle(void) {
    if (this->now() - this->idle_start < MENU_IDLE_TICKS) {
        return false;
    }
    printf("WOG MENU: 30 s sans choix, introduction\n");
    return true;
}

void WOGMainMenu::beginFade(Choice choice) {
    this->fading = true;
    this->fading_choice = choice;
    this->fade_start = this->now();
    Mixer.stopMusic(true);
    printf("WOG MENU: fondu de la musique, choix %d\n", (int)choice);
}

void WOGMainMenu::updateFade(void) {
    if (Mixer.getMusicID() != UINT32_MAX && this->now() - this->fade_start < FADE_LIMIT_TICKS) {
        return;
    }
    Mixer.stopMusic();
    this->fading = false;
    this->music_playing = false;
    if (this->fading_choice == CHOICE_LOAD_GAME) {
        this->openSavedGame(this->chosen_file);
    } else {
        this->choose(this->fading_choice);
    }
    if (this->focused) {
        this->startMenuMusic();
    }
}

bool WOGMainMenu::letterPressed(SDL_Keycode letter) {
    return EventManager::getInstance().isKeyJustPressed(SDL_GetScancodeFromKey(letter));
}

bool WOGMainMenu::anyKeyPressed(void) {
    EventManager &events = EventManager::getInstance();
    for (int code = SDL_SCANCODE_A; code < SDL_NUM_SCANCODES; code++) {
        if (events.isKeyJustPressed((SDL_Scancode)code)) {
            return true;
        }
    }
    return false;
}

// checkHotkeys (HOTKEYS.CPP) : Ctrl+S, Ctrl+T, Ctrl+M, Alt+X et P.
void WOGMainMenu::checkShortcuts(void) {
    int modifiers = EventManager::getInstance().getKeyModifiers();
    if ((modifiers & KEY_MOD_CTRL) != 0) {
        if (WOGMainMenu::letterPressed(SDLK_s)) {
            this->toggleSpeech();
        } else if (WOGMainMenu::letterPressed(SDLK_t)) {
            this->toggleText();
        } else if (WOGMainMenu::letterPressed(SDLK_m)) {
            this->toggleMusic();
        }
    }
    if ((modifiers & KEY_MOD_ALT) != 0 && WOGMainMenu::letterPressed(SDLK_x)) {
        this->showMessage(Message::EXIT_QUESTION, "Exit to DOS? (Y/N)");
    } else if (WOGMainMenu::letterPressed(SDLK_p)) {
        this->showMessage(Message::PAUSE, "Game Paused");
    }
}

void WOGMainMenu::toggleMusic(void) {
    WOGState &state = WOGState::getInstance();
    state.flight_options[WOGState::OPTION_MUSIC] = state.isMusicOn() ? 0 : 1;
    Mixer.muteMusic(!state.isMusicOn());
    this->showMessage(Message::NOTICE, state.isMusicOn() ? "Music on" : "Music off");
}

void WOGMainMenu::toggleSpeech(void) {
    WOGState &state = WOGState::getInstance();
    state.flight_options[WOGState::OPTION_SPEECH] = state.isSpeechOn() ? 0 : 1;
    if (!state.isSpeechOn()) {
        state.flight_options[WOGState::OPTION_TEXT] = 1;
    }
    this->showMessage(Message::NOTICE, state.isSpeechOn() ? "Speech on" : "Speech off");
}

// Sans voix, le texte reste toujours affiché.
void WOGMainMenu::toggleText(void) {
    WOGState &state = WOGState::getInstance();
    if (!state.isSpeechOn()) {
        return;
    }
    state.flight_options[WOGState::OPTION_TEXT] = state.isTextOn() ? 0 : 1;
    this->showMessage(Message::NOTICE, state.isTextOn() ? "Text on" : "Text off");
}

void WOGMainMenu::showMessage(Message kind, const std::string &text) {
    this->message = kind;
    this->message_text = text;
    this->message_start = this->now();
    Mixer.pauseMusic(true);
    printf("WOG MENU: %s\n", text.c_str());
}

void WOGMainMenu::updateMessage(void) {
    bool expired = this->message == Message::NOTICE && this->now() - this->message_start >= NOTICE_TICKS;
    if (!expired && !WOGMainMenu::anyKeyPressed()) {
        return;
    }
    if (this->message == Message::EXIT_QUESTION && WOGMainMenu::letterPressed(SDLK_y)) {
        Game->terminate("Thanks for playing Wings of Glory.");
    }
    this->message = Message::NONE;
    this->idle_start += this->now() - this->message_start;
    Mixer.pauseMusic(false);
}

// showMessage (HOTKEYS.CPP) : bande noire de 20 lignes centrée, 10 pixels de marge de chaque côté du texte.
void WOGMainMenu::drawMessage(void) {
    const int height = 20;
    const int margin = 10;
    const int font_color = 15;
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\SM-FONT.SHP");
    int width = frameBuffer->getTextWidth(font, this->message_text) + 2 * margin;
    int left = 160 - width / 2;
    int top = 100 - height / 2;
    uint8_t black = this->palette.nearestVGAColor(0, 0, 0);
    uint8_t text_color = this->palette.nearestVGAColor(50, 50, 50);
    for (int y = top; y < top + height; y++) {
        frameBuffer->line(left, y, left + width - 1, y, black);
    }
    Point2D position = {
        left + margin,
        top + 5
    };
    frameBuffer->printText(font, position, this->message_text, (uint8_t)(text_color - font_color));
}

void WOGMainMenu::drawMenu(void) {
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    VGA.setPalette(&this->palette);
    frameBuffer->drawShape(&this->background);
    frameBuffer->drawShape(&this->panel);
    for (size_t i = 0; i < this->menu_buttons.size(); i++) {
        MenuButton &button = this->menu_buttons[i];
        if (!button.shown) {
            continue;
        }
        if ((int)i == this->animating) {
            frameBuffer->drawShape(&button.pressed[this->animation_frame]);
        } else {
            frameBuffer->drawShape(&button.image);
        }
    }
    if (this->message != Message::NONE) {
        this->drawMessage();
    } else if (this->animating < 0 && !this->fading) {
        Mouse.draw();
    }
    VGA.vSync();
}

void WOGMainMenu::runFrame(void) {
    uint64_t current = this->now();
    if (this->message != Message::NONE) {
        this->updateMessage();
        this->drawMenu();
        return;
    }
    if (this->fading) {
        this->drawMenu();
        this->updateFade();
        return;
    }
    if (this->animating >= 0) {
        if (current - this->animation_tick >= PRESS_FRAME_TICKS) {
            this->animation_tick = current;
            this->animation_frame++;
            if (this->animation_frame >= PRESS_FRAMES) {
                Choice choice = this->menu_buttons[this->animating].choice;
                this->animating = -1;
                if (choice == CHOICE_LOAD_GAME) {
                    this->choose(choice);
                } else {
                    this->beginFade(choice);
                }
                return;
            }
        }
        this->drawMenu();
        return;
    }
    if (this->isIdle()) {
        this->playIntro();
        if (this->focused) {
            this->startMenuMusic();
        }
        return;
    }
    this->checkShortcuts();
    int hovered = this->buttonUnderMouse();
    if (hovered >= 0) {
        Mouse.setMode(SCMouse::VISOR);
        if (Mouse.buttons[MouseButton::LEFT].event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            this->animating = hovered;
            this->animation_frame = 0;
            this->animation_tick = current;
        }
    } else {
        Mouse.setMode(SCMouse::CURSOR);
    }
    this->drawMenu();
}
