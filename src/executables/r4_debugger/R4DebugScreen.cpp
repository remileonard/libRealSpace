//
//  R4DebugScreen.cpp
//  libRealSpace
//
#include "../../strike_commander/precomp.h"
#include "R4DebugScreen.h"
#include "R4DebugGame.h"

#include <cstdio>
#include <cstdlib>

namespace {

constexpr float kBarHeight = 22;
// the share of the width of the window for the windows of the menus; the panel at the right has the rest
constexpr float kWindowsShare = 0.7f;

r4::ui::Rect rect(float x, float y, float w, float h) {
    r4::ui::Rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

} // namespace

R4DebugScreen::R4DebugScreen() {
}

R4DebugScreen::~R4DebugScreen() {
    if (watching_) {
        SDL_DelEventWatch(watch, this);
    }
}

void R4DebugScreen::init(int width, int height, bool fullscreen) {
    R4Screen::init(width, height, fullscreen);
    if (!hasDevice()) {
        printf("R4DebugScreen: no device of R4nkine, no debug interface\n");
        return;
    }
    gui_ = std::make_unique<r4::ui::Context>(device());
    SDL_AddEventWatch(watch, this);
    watching_ = true;
    SDL_StartTextInput();
    printf("R4DebugScreen: debug interface ready (F12 shows and hides it)\n");
}

int R4DebugScreen::watch(void *screen, SDL_Event *event) {
    R4DebugScreen *self = static_cast<R4DebugScreen *>(screen);
    if (!self->shown_) {
        return 0;
    }
    if (event->type == SDL_MOUSEWHEEL) {
        self->wheel_ += event->wheel.preciseY;
    } else if (event->type == SDL_TEXTINPUT) {
        self->text_ += event->text.text;
    } else if (event->type == SDL_KEYDOWN) {
        switch (event->key.keysym.sym) {
        case SDLK_BACKSPACE:
            self->keys_.push_back(r4::ui::Key::BACKSPACE);
            break;
        case SDLK_DELETE:
            self->keys_.push_back(r4::ui::Key::DELETE_FORWARD);
            break;
        case SDLK_LEFT:
            self->keys_.push_back(r4::ui::Key::LEFT);
            break;
        case SDLK_RIGHT:
            self->keys_.push_back(r4::ui::Key::RIGHT);
            break;
        case SDLK_HOME:
            self->keys_.push_back(r4::ui::Key::HOME);
            break;
        case SDLK_END:
            self->keys_.push_back(r4::ui::Key::END);
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            self->keys_.push_back(r4::ui::Key::ENTER);
            break;
        case SDLK_ESCAPE:
            self->keys_.push_back(r4::ui::Key::ESCAPE);
            break;
        default:
            break;
        }
    }
    return 0;
}

// the game hides the cursor in its window, and its flight uses the relative mouse
void R4DebugScreen::show(bool shown) {
    shown_ = shown;
    if (shown) {
        gameRelative_ = SDL_GetRelativeMouseMode();
        gameCursor_ = SDL_ShowCursor(SDL_QUERY);
        wheel_ = 0;
        text_.clear();
        keys_.clear();
    } else {
        SDL_SetRelativeMouseMode(gameRelative_);
        SDL_ShowCursor(gameCursor_);
    }
    printf("R4DebugScreen: debug windows %s\n", shown ? "shown" : "hidden");
}

r4::ui::Input R4DebugScreen::readInput() {
    int mx = 0;
    int my = 0;
    const Uint32 buttons = SDL_GetMouseState(&mx, &my);
    r4::ui::Input input;
    input.mouseX = (float)mx;
    input.mouseY = (float)my;
    input.left = (buttons & SDL_BUTTON_LMASK) != 0;
    input.right = (buttons & SDL_BUTTON_RMASK) != 0;
    input.pressed = (input.left && !leftDown_) || (input.right && !rightDown_);
    input.released = (!input.left && leftDown_) || (!input.right && rightDown_);
    leftDown_ = input.left;
    rightDown_ = input.right;
    input.wheel = wheel_;
    wheel_ = 0;
    input.text = text_;
    text_.clear();
    input.keys = keys_;
    keys_.clear();
    return input;
}

R4DebugView *R4DebugScreen::currentView() {
    GameEngine &game = GameEngine::getInstance();
    if (!game.hasActivity()) {
        return nullptr;
    }
    return dynamic_cast<R4DebugView *>(game.getCurrentActivity());
}

void R4DebugScreen::drawOverlay(SDL_Window *window, int pixelWidth, int pixelHeight) {
    if (!gui_) {
        return;
    }
    const Uint8 *keys = SDL_GetKeyboardState(nullptr);
    const bool toggle = keys[SDL_SCANCODE_F12] != 0;
    if (toggle && !toggleDown_) {
        show(!shown_);
    }
    toggleDown_ = toggle;
    // the bar of menus is always drawn; F12 hides the windows and the panel, and gives the mouse back to the game
    if (shown_) {
        if (SDL_GetRelativeMouseMode()) {
            SDL_SetRelativeMouseMode(SDL_FALSE);
        }
        SDL_ShowCursor(SDL_ENABLE);
    }
    int pointWidth = 0;
    int pointHeight = 0;
    SDL_GetWindowSize(window, &pointWidth, &pointHeight);
    const r4::ui::Input input = readInput();
    const float w = (float)pointWidth;
    const float h = (float)pointHeight;
    gui_->beginFrame(pointWidth, pointHeight, input, pointWidth > 0 ? (float)pixelWidth / pointWidth : 1);
    R4DebugView *view = currentView();
    gui_->beginMenuBar(rect(0, 0, w, kBarHeight));
    if (gui_->beginMenu("File")) {
        R4DebugGame *game = R4DebugGame::current();
        if (game != nullptr) {
            for (int g = 0; g < R4DebugGame::GAME_COUNT; g++) {
                const R4DebugGame::Game game_of_menu = R4DebugGame::gameAt(g);
                if (gui_->beginMenu(R4DebugGame::gameName(game_of_menu))) {
                    if (gui_->menuItem("Mission")) {
                        game->request(R4DebugGame::Launch::MISSION, game_of_menu);
                    }
                    if (gui_->menuItem("Gameflow")) {
                        game->request(R4DebugGame::Launch::GAMEFLOW, game_of_menu);
                    }
                    gui_->endMenu();
                }
            }
            gui_->menuSeparator();
            if (gui_->menuItem("Object Viewer")) {
                game->request(R4DebugGame::Launch::OBJECT_VIEWER);
            }
            if (gui_->menuItem("Mission Viewer")) {
                game->request(R4DebugGame::Launch::MISSION_VIEWER);
            }
            if (gui_->menuItem("Sound Player")) {
                game->request(R4DebugGame::Launch::SOUND_PLAYER);
            }
            if (gui_->menuItem("Midgame Editor")) {
                game->request(R4DebugGame::Launch::MIDGAME_EDITOR);
            }
            gui_->menuSeparator();
            if (gui_->menuItem("Close the Activity")) {
                game->request(R4DebugGame::Launch::HOME);
            }
            gui_->menuSeparator();
        }
        if (gui_->menuItem(shown_ ? "Hide the Windows (F12)" : "Show the Windows (F12)")) {
            show(!shown_);
        }
        gui_->menuSeparator();
        if (gui_->menuItem("Exit")) {
            printf("R4DebugScreen: exit\n");
            exit(0);
        }
        gui_->endMenu();
    }
    if (view != nullptr) {
        view->debugMenus(*gui_);
    }
    gui_->endMenuBar();
    if (view != nullptr) {
        const std::string status = view->debugStatus();
        const float tw = gui_->textWidth(status.c_str());
        r4::ui::Color ink;
        ink.r = 0;
        ink.g = 0;
        ink.b = 25;
        gui_->text(w - tw - 8, 4, status.c_str(), ink, r4::ui::Font::REGULAR);
    }
    if (view != nullptr && shown_) {
        const float split = std::floor(w * kWindowsShare);
        view->debugPanels(*gui_, rect(0, kBarHeight, split, h - kBarHeight), rect(split, kBarHeight, w - split, h - kBarHeight));
    }
    gui_->endFrame();
    gui_->render();
}
