//
//  WOGMainMenu.cpp
//  libRealSpace


#include "WOGMainMenu.h"
#include "WOGAnimationPlayer.h"
#include "WOGState.h"
#include <filesystem>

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
    std::error_code error;
    this->has_resume_file = std::filesystem::exists("gensave.tmp", error);
    this->has_save_files = false;
    for (std::filesystem::directory_iterator it("saved", error), end; !error && it != end; it.increment(error)) {
        std::string extension = it->path().extension().string();
        if (extension == ".sav" || extension == ".SAV") {
            this->has_save_files = true;
            break;
        }
    }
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
    this->idle_start = this->now();
    this->animating = -1;
    if (!this->music_playing) {
        Mixer.switchBank(0);
        Mixer.playMusic(17);
        this->music_playing = true;
    }
}

void WOGMainMenu::unFocus(void) {
    this->focused = false;
    if (this->music_playing) {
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
    printf("WOG MENU: Continue Game, pas encore porte\n");
}

void WOGMainMenu::OnLoadGame() {
    printf("WOG MENU: Load Game, pas encore porte\n");
}

void WOGMainMenu::OnCreateMission(void) {
    printf("WOG MENU: Create Mission, pas encore porte\n");
}


void WOGMainMenu::OnFlightRecorder(void) {
    printf("WOG MENU: Flight Recorder, pas encore porte\n");
}


void WOGMainMenu::OnViewObject() {
    printf("WOG MENU: View Objects, pas encore porte\n");
}

void WOGMainMenu::playIntro(void) {
    WOGAnimationPlayer *intro = WOGAnimationPlayer::create();
    intro->init();
    if (!intro->loadFile("./assets/WOG_MID_01.IFF")) {
        delete intro;
        return;
    }
    Game->addActivity(intro);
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
    Mouse.draw();
    VGA.vSync();
}

void WOGMainMenu::runFrame(void) {
    uint64_t current = this->now();
    if (this->animating >= 0) {
        if (current - this->animation_tick >= PRESS_FRAME_TICKS) {
            this->animation_tick = current;
            this->animation_frame++;
            if (this->animation_frame >= PRESS_FRAMES) {
                Choice choice = this->menu_buttons[this->animating].choice;
                this->animating = -1;
                this->idle_start = current;
                this->choose(choice);
                return;
            }
        }
        this->drawMenu();
        return;
    }
    if (current - this->idle_start >= MENU_IDLE_TICKS) {
        this->idle_start = current;
        printf("WOG MENU: 30 s sans choix, introduction\n");
        this->playIntro();
        return;
    }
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
