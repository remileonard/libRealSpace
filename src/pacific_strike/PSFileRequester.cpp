#include "PSFileRequester.h"
#include "PSState.h"
#include "../engine/EventManager.h"
#include <cctype>
#include <cstring>

static const int WINDOW_X = 60;
static const int WINDOW_Y = 30;
static const int WINDOW_WIDTH = 199;
static const int DIALOG_X = 70;
static const int DIALOG_Y = 70;
static const int ROW_HEIGHT = 10;
static const uint8_t LINE_COLOR = 15;
static const int FIRST_GRAY = 96;

PSFileRequester::~PSFileRequester() {
    this->buttons.clear();
    for (std::vector<SCButton *> *group : { &this->window_buttons, &this->confirm_buttons, &this->not_found_buttons }) {
        for (SCButton *button : *group) {
            delete button;
        }
    }
    SCShot::releaseImages(this->panel);
    SCShot::releaseImages(this->board);
}

void PSFileRequester::init() {
    PSShot::init();
    SCShot::init();
}

void PSFileRequester::open(bool save, std::function<void(std::string)> on_choice) {
    this->save_mode = save;
    this->callback = on_choice;
    this->files = PSState::listSaves();
    this->grayBackground();
    this->loadPalette(Assets.optpals_filename, 12);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\CSML.SHP");
    this->panel = this->getShape(66);
    TreEntry *entry = Assets.GetEntryByName("..\\..\\DATA\\FONTS\\GAMEBRD.SHP");
    PakArchive archive;
    archive.InitFromRAM("GAMEBRD.SHP", entry->data, entry->size);
    this->board = new RSImageSet();
    this->board->InitFromSubPakEntry(&archive);
    archive.release();
    this->createButtons();
    EventManager &events = EventManager::getInstance();
    events.setTextInputCallback(nullptr);
    events.setKeyPressCallback(nullptr);
    events.startTextInput();
    events.clearTextInputBuffer();
    printf("PS REQUESTER: %s, %zu fichiers\n", this->save_mode ? "Save Game" : "Load Game", this->files.size());
}

void PSFileRequester::grayBackground(void) {
    uint8_t *source = VGA.getFrameBuffer()->framebuffer;
    for (int i = 0; i < 320 * 200; i++) {
        Texel *color = VGA.getPalette()->GetRGBColor(source[i]);
        int luminance = (color->r * 63 / 255 * 11 + color->g * 63 / 255 * 59 + color->b * 63 / 255 * 30) / 100;
        this->screen->framebuffer[i] = (uint8_t)(FIRST_GRAY + luminance);
    }
}

void PSFileRequester::createButtons(void) {
    SCButton *button;
    for (int row = 0; row < VISIBLE_FILES; row++) {
        button = new SCButton();
        button->initBehavior(std::bind(&PSFileRequester::selectFile, this, row), { WINDOW_X + 30, WINDOW_Y + 50 + row * ROW_HEIGHT }, { 150, ROW_HEIGHT - 1 });
        this->window_buttons.push_back(button);
    }
    button = new SCButton();
    button->initBehavior(std::bind(&PSFileRequester::validate, this), { WINDOW_X + 50, WINDOW_Y + 30 }, { 40, 19 });
    this->window_buttons.push_back(button);
    button = new SCButton();
    button->initBehavior(std::bind(&PSFileRequester::cancel, this), { WINDOW_X + 80, WINDOW_Y + 110 }, { 40, 20 });
    this->window_buttons.push_back(button);

    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "SAVELOAD.PAK");
    PakArchive arrows;
    arrows.InitFromRAM("SAVELOAD.PAK", entry->data, entry->size);
    RSImageSet images;
    images.InitFromPakEntry(arrows.GetEntry(1));
    this->up_button = new SCButton();
    this->up_button->initBehavior(std::bind(&PSFileRequester::fileUp, this), { WINDOW_X + 8, WINDOW_Y + 42 }, { 15, 10 });
    this->up_button->appearance[SCButton::APR_UP] = *images.GetShape(1);
    this->up_button->appearance[SCButton::APR_DOWN] = *images.GetShape(2);
    this->window_buttons.push_back(this->up_button);
    RSImageSet down_images;
    down_images.InitFromPakEntry(arrows.GetEntry(0));
    this->down_button = new SCButton();
    this->down_button->initBehavior(std::bind(&PSFileRequester::fileDown, this), { WINDOW_X + 8, WINDOW_Y + 98 }, { 15, 10 });
    this->down_button->appearance[SCButton::APR_UP] = *down_images.GetShape(1);
    this->down_button->appearance[SCButton::APR_DOWN] = *down_images.GetShape(2);
    this->window_buttons.push_back(this->down_button);
    arrows.release();
    images.releaseShapes();
    down_images.releaseShapes();
    for (SCButton *arrow : { this->up_button, this->down_button }) {
        arrow->appearance[SCButton::APR_UP].SetPosition(&arrow->position);
        arrow->appearance[SCButton::APR_DOWN].SetPosition(&arrow->position);
    }

    button = new SCButton();
    button->initBehavior(std::bind(&PSFileRequester::dialogYes, this), { DIALOG_X + 53, DIALOG_Y + 45 }, { 40, 20 });
    this->confirm_buttons.push_back(button);
    button = new SCButton();
    button->initBehavior(std::bind(&PSFileRequester::dialogNo, this), { DIALOG_X + 103, DIALOG_Y + 45 }, { 40, 20 });
    this->confirm_buttons.push_back(button);
    button = new SCButton();
    button->initBehavior(std::bind(&PSFileRequester::dialogNo, this), { DIALOG_X + 60, DIALOG_Y + 45 }, { 40, 20 });
    this->not_found_buttons.push_back(button);
    this->buttons = this->window_buttons;
    this->updateButtons();
}

void PSFileRequester::updateButtons(void) {
    for (int row = 0; row < VISIBLE_FILES; row++) {
        this->window_buttons[row]->setEnable(this->first_file + row < (int)this->files.size());
    }
    this->up_button->setEnable(this->first_file > 0);
    this->down_button->setEnable(this->first_file + VISIBLE_FILES < (int)this->files.size());
}

void PSFileRequester::checkKeyboard(void) {
    EventManager &events = EventManager::getInstance();
    if (this->buttons == this->confirm_buttons) {
        if (events.isKeyJustPressed(SDL_SCANCODE_Y)) {
            this->dialogYes();
        } else if (events.isKeyJustPressed(SDL_SCANCODE_N)) {
            this->dialogNo();
        }
    } else if (this->buttons == this->not_found_buttons) {
        if (events.isKeyJustPressed(SDL_SCANCODE_ESCAPE)) {
            this->dialogNo();
        }
    } else if (events.isKeyJustPressed(SDL_SCANCODE_ESCAPE)) {
        this->cancel();
    } else if (events.isKeyJustPressed(SDL_SCANCODE_RETURN) || events.isKeyJustPressed(SDL_SCANCODE_KP_ENTER)) {
        this->validate();
    } else if (events.isKeyJustPressed(SDL_SCANCODE_UP) && this->up_button->isEnabled()) {
        this->fileUp();
    } else if (events.isKeyJustPressed(SDL_SCANCODE_DOWN) && this->down_button->isEnabled()) {
        this->fileDown();
    } else {
        this->readTypedName();
    }
}

void PSFileRequester::readTypedName(void) {
    EventManager &events = EventManager::getInstance();
    if (events.isKeyJustPressed(SDL_SCANCODE_BACKSPACE) && !this->current_file.empty()) {
        this->current_file.pop_back();
        this->typing = true;
    }
    for (const std::string &text : events.getTextInput()) {
        for (char letter : text) {
            bool accepted = letter > 0 && (isalnum(letter) || letter == '-');
            if (accepted && this->current_file.size() < NAME_MAX_LENGTH) {
                this->current_file += (char)tolower(letter);
                this->typing = true;
            }
        }
    }
}

void PSFileRequester::fileUp(void) {
    this->first_file--;
    this->updateButtons();
}

void PSFileRequester::fileDown(void) {
    this->first_file++;
    this->updateButtons();
}

void PSFileRequester::selectFile(int row) {
    const std::string &file = this->files[this->first_file + row];
    if (this->typing || this->current_file == file) {
        this->validate();
        return;
    }
    this->current_file = file;
}

void PSFileRequester::validate(void) {
    this->typing = false;
    if (this->current_file.empty()) {
        return;
    }
    bool missing = !this->save_mode && !PSState::saveExists(this->current_file);
    this->buttons = missing ? this->not_found_buttons : this->confirm_buttons;
}

void PSFileRequester::dialogNo(void) {
    this->buttons = this->window_buttons;
}

void PSFileRequester::dialogYes(void) {
    std::string filename = PSState::savePath(this->current_file);
    this->cancel();
    printf("PS REQUESTER: %s\n", filename.c_str());
    this->callback(filename);
}

void PSFileRequester::cancel(void) {
    EventManager::getInstance().stopTextInput();
    Mouse.setMode(SCMouse::CURSOR);
    this->stop();
}

void PSFileRequester::drawWindow(void) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    std::string label = this->save_mode ? "Save" : "Load";
    Point2D corner = { WINDOW_X, WINDOW_Y };
    this->panel->GetShape(1)->SetPosition(&corner);
    fb->drawShape(this->panel->GetShape(1));
    fb->line(WINDOW_X + 10, WINDOW_Y + 20, WINDOW_X + 189, WINDOW_Y + 20, LINE_COLOR);
    fb->rect_slow(WINDOW_X + 100, WINDOW_Y + 29, WINDOW_X + 189, WINDOW_Y + 40, LINE_COLOR);
    fb->rect_slow(WINDOW_X + 27, WINDOW_Y + 49, WINDOW_X + 189, WINDOW_Y + 100, LINE_COLOR);
    std::string title = label + " Game";
    Point2D title_position = { WINDOW_X, WINDOW_Y + 10 };
    fb->printText(this->font, &title_position, (char *)title.c_str(), 0, 0, (uint32_t)title.size(), 1, 0, TEXT_JUSTIFY_CENTER, WINDOW_WIDTH);
    fb->printText(this->font, { WINDOW_X + 50, WINDOW_Y + 30 }, label + " -", 0);
    fb->printText(this->font, { WINDOW_X + 105, WINDOW_Y + 30 }, this->current_file, 0);
    fb->printText(this->font, { WINDOW_X + 80, WINDOW_Y + 110 }, "Exit", 0);
    for (int row = 0; row < VISIBLE_FILES && this->first_file + row < (int)this->files.size(); row++) {
        fb->printText(this->font, { WINDOW_X + 30, WINDOW_Y + 50 + row * ROW_HEIGHT }, this->files[this->first_file + row], 0);
    }
    for (SCButton *arrow : { this->up_button, this->down_button }) {
        if (arrow->isEnabled()) {
            fb->drawShape(&arrow->appearance[arrow->getAppearance()]);
        }
    }
}

void PSFileRequester::drawDialog(void) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    Point2D corner = { DIALOG_X, DIALOG_Y };
    this->board->GetShape(1)->SetPosition(&corner);
    fb->drawShape(this->board->GetShape(1));
    if (this->buttons == this->not_found_buttons) {
        fb->printText(this->font, { DIALOG_X + 35, DIALOG_Y + 20 }, "File Not Found!", 0);
        fb->printText(this->font, { DIALOG_X + 60, DIALOG_Y + 45 }, "Continue", 0);
        return;
    }
    if (this->save_mode && PSState::saveExists(this->current_file)) {
        fb->printText(this->font, { DIALOG_X + 30, DIALOG_Y + 20 }, "Replace", 0);
        fb->printText(this->font, { DIALOG_X + 95, DIALOG_Y + 20 }, this->current_file + "?", 0);
    } else {
        fb->printText(this->font, { DIALOG_X + 40, DIALOG_Y + 20 }, this->save_mode ? "Save" : "Load", 0);
        fb->printText(this->font, { DIALOG_X + 85, DIALOG_Y + 20 }, this->current_file + "?", 0);
    }
    fb->printText(this->font, { DIALOG_X + 53, DIALOG_Y + 45 }, "Yes", 0);
    fb->printText(this->font, { DIALOG_X + 103, DIALOG_Y + 45 }, "No", 0);
}

void PSFileRequester::runFrame(void) {
    this->checkButtons();
    if (this->isRunning()) {
        this->checkKeyboard();
    }
    if (!this->isRunning()) {
        return;
    }
    VGA.activate();
    VGA.setPalette(&this->palette);
    std::memcpy(VGA.getFrameBuffer()->framebuffer, this->screen->framebuffer, 320 * 200);
    this->drawWindow();
    if (this->buttons != this->window_buttons) {
        this->drawDialog();
    }
    Mouse.draw();
    VGA.vSync();
}
