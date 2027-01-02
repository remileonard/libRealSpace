//
//  WOGFileRequester.cpp
//  libRealSpace
//

#include "WOGFileRequester.h"
#include "WOGState.h"
#include "../engine/EventManager.h"
#include <algorithm>
#include <cctype>
#include <cstring>

static const int WINDOW_X = 78;
static const int WINDOW_Y = 52;
static const int QUESTION_X = 85;
static const int QUESTION_Y = 67;
static const int NAME_X = 99;
static const int NAME_Y = 81;
static const int LIST_X = 118;
static const int LIST_Y = 100;
static const int LIST_RIGHT = 215;
static const int LIST_BOTTOM = 138;
static const int ROW_HEIGHT = 8;
static const int SLIDER_X = 96;
static const int SLIDER_RIGHT = 103;
static const int SLIDER_Y = 109;
static const int SLIDER_BOTTOM = 127;
static const int SLIDER_TRAVEL = 16;
static const int KNOB_HEIGHT = 3;
static const uint8_t FONT_COLOR = 15;

WOGFileRequester::~WOGFileRequester() {
    this->buttons.clear();
    for (SCButton *button : this->window_buttons) {
        delete button;
    }
    for (SCButton *button : this->question_buttons) {
        delete button;
    }
    SCShot::releaseImages(this->images);
    delete this->screen;
}

void WOGFileRequester::init() {
    this->screen = new FrameBuffer(320, 200);
}

void WOGFileRequester::open(Mode mode, std::function<void(std::string)> on_choice) {
    this->mode = mode;
    this->callback = on_choice;
    this->files = WOGState::listSaves();
    this->last_first_file = std::max(0, (int)this->files.size() - VISIBLE_FILES);
    this->current_file = WOGState::getInstance().last_save_name;
    std::memcpy(this->screen->framebuffer, VGA.getFrameBuffer()->framebuffer, 320 * 200);
    this->palette = *VGA.getPalette();
    this->black_color = this->palette.nearestVGAColor(0, 0, 0);
    this->white_color = this->palette.nearestVGAColor(63, 63, 63);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\SM-FONT.SHP");
    this->loadImages();
    this->createButtons();
    EventManager &events = EventManager::getInstance();
    events.setTextInputCallback(nullptr);
    events.setKeyPressCallback(nullptr);
    events.startTextInput();
    events.clearTextInputBuffer();
}

void WOGFileRequester::loadImages(void) {
    std::string name = "SLBG.SHP";
    if (this->mode == Mode::LOAD_FROM_MENU) {
        name = "SLTP.SHP";
        this->first_image = 25;
    } else {
        if (WOGState::getInstance().getVariable(271) != 0) {
            name = "SLAG.SHP";
        }
        this->first_image = this->mode == Mode::SAVE ? 0 : 15;
    }
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + name);
    PakArchive shapes;
    shapes.InitFromRAM(name.c_str(), entry->data, entry->size);
    this->images = new RSImageSet();
    this->images->InitFromSubPakEntry(&shapes);
    shapes.release();
    printf("WOG REQUESTER: %s, premiere image %zu, %zu fichiers\n", name.c_str(), this->first_image, this->files.size());
}

SCButton *WOGFileRequester::addImageButton(std::vector<SCButton *> &group, std::function<void()> action, WindowImage image, Point2D position, Point2D size) {
    SCButton *button = new SCButton();
    button->initBehavior(action, position, size);
    button->appearance[SCButton::APR_UP] = *this->images->GetShape(this->first_image + image);
    button->appearance[SCButton::APR_DOWN] = *this->images->GetShape(this->first_image + image + 1);
    button->appearance[SCButton::APR_UP].SetPosition(&button->position);
    button->appearance[SCButton::APR_DOWN].SetPosition(&button->position);
    group.push_back(button);
    return button;
}

void WOGFileRequester::createButtons(void) {
    this->addImageButton(this->window_buttons, std::bind(&WOGFileRequester::validate, this), IMAGE_OK, { WINDOW_X + 18, WINDOW_Y + 93 }, { 47, 11 });
    this->addImageButton(this->window_buttons, std::bind(&WOGFileRequester::close, this), IMAGE_CANCEL, { WINDOW_X + 88, WINDOW_Y + 93 }, { 47, 11 });
    this->addImageButton(this->window_buttons, std::bind(&WOGFileRequester::fileUp, this), IMAGE_UP, { WINDOW_X + 15, WINDOW_Y + 45 }, { 14, 7 });
    this->addImageButton(this->window_buttons, std::bind(&WOGFileRequester::fileDown, this), IMAGE_DOWN, { WINDOW_X + 15, WINDOW_Y + 80 }, { 14, 7 });
    this->addImageButton(this->question_buttons, std::bind(&WOGFileRequester::accept, this), IMAGE_YES, { QUESTION_X + 20, QUESTION_Y + 43 }, { 38, 11 });
    this->addImageButton(this->question_buttons, std::bind(&WOGFileRequester::questionNo, this), IMAGE_NO, { QUESTION_X + 91, QUESTION_Y + 43 }, { 38, 11 });
    this->buttons = this->window_buttons;
    for (int row = 0; row < VISIBLE_FILES && row < (int)this->files.size(); row++) {
        SCButton *line = new SCButton();
        line->initBehavior(std::bind(&WOGFileRequester::selectFile, this, row), { LIST_X, LIST_Y + row * ROW_HEIGHT }, { LIST_RIGHT - LIST_X, ROW_HEIGHT - 1 });
        this->window_buttons.push_back(line);
        this->buttons.push_back(line);
    }
}

void WOGFileRequester::checkKeyboard(void) {
    EventManager &events = EventManager::getInstance();
    if (this->buttons == this->question_buttons) {
        if (events.isKeyJustPressed(SDL_SCANCODE_Y)) {
            this->accept();
        } else if (events.isKeyJustPressed(SDL_SCANCODE_N) || events.isKeyJustPressed(SDL_SCANCODE_ESCAPE)) {
            this->questionNo();
        }
    } else if (events.isKeyJustPressed(SDL_SCANCODE_ESCAPE)) {
        if (this->typing) {
            this->current_file.clear();
            this->typing = false;
        } else {
            this->close();
        }
    } else if (events.isKeyJustPressed(SDL_SCANCODE_RETURN) || events.isKeyJustPressed(SDL_SCANCODE_KP_ENTER)) {
        this->validate();
    } else if (events.isKeyJustPressed(SDL_SCANCODE_UP)) {
        this->moveSelection(-1);
    } else if (events.isKeyJustPressed(SDL_SCANCODE_DOWN)) {
        this->moveSelection(1);
    } else if (events.isKeyJustPressed(SDL_SCANCODE_PAGEUP)) {
        this->moveSelection(-VISIBLE_FILES);
    } else if (events.isKeyJustPressed(SDL_SCANCODE_PAGEDOWN)) {
        this->moveSelection(VISIBLE_FILES);
    } else {
        this->readTypedName();
    }
}

// Le premier caractère tapé remplace le nom affiché.
void WOGFileRequester::readTypedName(void) {
    EventManager &events = EventManager::getInstance();
    if (events.isKeyJustPressed(SDL_SCANCODE_BACKSPACE) && !this->current_file.empty()) {
        this->current_file.pop_back();
        this->typing = !this->current_file.empty();
        this->selected_file = NO_FILE;
    }
    for (const std::string &text : events.getTextInput()) {
        for (char letter : text) {
            bool accepted = letter > 0 && (isalnum(letter) || letter == '-');
            if (!accepted) {
                continue;
            }
            if (!this->typing) {
                this->current_file.clear();
                this->selected_file = NO_FILE;
                this->typing = true;
            }
            if (this->current_file.size() < NAME_MAX_LENGTH) {
                this->current_file += (char)toupper(letter);
            }
        }
    }
}

int WOGFileRequester::knobY(void) {
    if (this->last_first_file == 0) {
        return SLIDER_Y;
    }
    return SLIDER_Y + this->first_file * SLIDER_TRAVEL / this->last_first_file;
}

// Clic au-dessus ou au-dessous du curseur : une page ; sur le curseur : il suit la souris.
void WOGFileRequester::checkSlider(void) {
    Point2D mouse = Mouse.getPosition();
    MouseButton::EventType event = Mouse.buttons[MouseButton::LEFT].event;
    if (this->dragging) {
        int travel = std::clamp(mouse.y - SLIDER_Y, 0, SLIDER_TRAVEL);
        this->scrollTo(travel * this->last_first_file / SLIDER_TRAVEL);
        this->dragging = event != MouseButton::RELEASED;
        return;
    }
    bool inside = mouse.x >= SLIDER_X && mouse.x <= SLIDER_RIGHT && mouse.y >= SLIDER_Y && mouse.y <= SLIDER_BOTTOM;
    if (!inside) {
        return;
    }
    Mouse.setMode(SCMouse::VISOR);
    if (event != MouseButton::PRESSED) {
        return;
    }
    int knob = this->knobY();
    if (mouse.y < knob) {
        this->scrollTo(this->first_file - VISIBLE_FILES);
    } else if (mouse.y >= knob + KNOB_HEIGHT) {
        this->scrollTo(this->first_file + VISIBLE_FILES);
    } else {
        this->dragging = true;
    }
}

void WOGFileRequester::scrollTo(int first) {
    this->first_file = std::clamp(first, 0, this->last_first_file);
}

void WOGFileRequester::fileUp(void) {
    this->scrollTo(this->first_file - 1);
}

void WOGFileRequester::fileDown(void) {
    this->scrollTo(this->first_file + 1);
}

void WOGFileRequester::moveSelection(int step) {
    if (this->files.empty()) {
        return;
    }
    this->selected_file = std::clamp(this->selected_file + step, 0, (int)this->files.size() - 1);
    this->current_file = this->files[this->selected_file];
    this->typing = false;
    if (this->selected_file < this->first_file) {
        this->scrollTo(this->selected_file);
    } else if (this->selected_file >= this->first_file + VISIBLE_FILES) {
        this->scrollTo(this->selected_file - VISIBLE_FILES + 1);
    }
}

// Un deuxième clic sur le nom choisi vaut OK.
void WOGFileRequester::selectFile(int row) {
    int file = this->first_file + row;
    if (this->selected_file == file) {
        this->validate();
        return;
    }
    this->selected_file = file;
    this->current_file = this->files[file];
    this->typing = false;
}

void WOGFileRequester::validate(void) {
    if (this->current_file.empty()) {
        return;
    }
    bool exists = WOGState::saveExists(this->current_file);
    if (this->mode == Mode::SAVE && exists) {
        this->buttons = this->question_buttons;
        return;
    }
    if (this->mode != Mode::SAVE && !exists) {
        printf("WOG REQUESTER: %s n'existe pas\n", this->current_file.c_str());
        return;
    }
    this->accept();
}

void WOGFileRequester::accept(void) {
    std::string filename = WOGState::savePath(this->current_file);
    WOGState::getInstance().last_save_name = this->current_file;
    printf("WOG REQUESTER: %s\n", filename.c_str());
    this->close();
    this->callback(filename);
}

void WOGFileRequester::questionNo(void) {
    this->buttons = this->window_buttons;
}

void WOGFileRequester::close(void) {
    EventManager::getInstance().stopTextInput();
    Mouse.setMode(SCMouse::CURSOR);
    this->stop();
}

void WOGFileRequester::drawImage(WindowImage image, int x, int y) {
    Point2D position = {
        x,
        y
    };
    RLEShape *shape = this->images->GetShape(this->first_image + image);
    shape->SetPosition(&position);
    VGA.getFrameBuffer()->drawShape(shape);
}

void WOGFileRequester::drawWindow(void) {
    this->drawImage(IMAGE_WINDOW, WINDOW_X, WINDOW_Y);
    for (int i = 0; i < 4; i++) {
        SCButton *button = this->window_buttons[i];
        VGA.getFrameBuffer()->drawShape(&button->appearance[button->getAppearance()]);
    }
    this->drawImage(IMAGE_KNOB, SLIDER_X, this->knobY());
    std::string name = this->current_file;
    if (this->typing || name.empty()) {
        name += "_";
    }
    VGA.getFrameBuffer()->printText(this->font, { NAME_X, NAME_Y }, name, (uint8_t)(0 - FONT_COLOR));
    this->drawList();
}

void WOGFileRequester::drawList(void) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    for (int row = 0; row < VISIBLE_FILES && this->first_file + row < (int)this->files.size(); row++) {
        int file = this->first_file + row;
        int y = LIST_Y + row * ROW_HEIGHT;
        uint8_t color = this->black_color;
        if (file == this->selected_file) {
            color = this->white_color;
            for (int line = y; line < y + ROW_HEIGHT && line <= LIST_BOTTOM; line++) {
                fb->line(LIST_X, line, LIST_RIGHT, line, this->black_color);
            }
        }
        fb->printText(this->font, { LIST_X + 1, y }, this->files[file], (uint8_t)(color - FONT_COLOR));
    }
}

void WOGFileRequester::runFrame(void) {
    bool question = this->buttons == this->question_buttons;
    this->checkButtons();
    if (this->isRunning() && !question) {
        this->checkSlider();
    }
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
    if (this->buttons == this->question_buttons) {
        this->drawImage(IMAGE_QUESTION, QUESTION_X, QUESTION_Y);
        for (SCButton *button : this->question_buttons) {
            VGA.getFrameBuffer()->drawShape(&button->appearance[button->getAppearance()]);
        }
    }
    Mouse.draw();
    VGA.vSync();
}
