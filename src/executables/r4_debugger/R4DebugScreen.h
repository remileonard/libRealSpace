//
//  R4DebugScreen.h
//  libRealSpace
//
//  The screen of r4_debugger: the window of R4Screen, with the debug interface of the activity (R4DebugView) over the frame,
//  drawn with the GUI of R4nkine. The bar of menus is always shown; F12 shows and hides the windows and the panel, and while they
//  are shown, the cursor is shown and the mouse is not relative.
//
#pragma once

#include "../../r4game/R4Screen.h"
#include "R4DebugView.h"

#include <memory>
#include <string>
#include <vector>

class R4DebugScreen : public R4Screen {
public:
    R4DebugScreen();
    ~R4DebugScreen() override;
    void init(int width, int height, bool fullscreen) override;

protected:
    void drawOverlay(SDL_Window *window, int pixelWidth, int pixelHeight) override;

private:
    static int watch(void *screen, SDL_Event *event);
    void show(bool shown);
    r4::ui::Input readInput();
    R4DebugView *currentView();

    std::unique_ptr<r4::ui::Context> gui_;
    bool watching_ = false;
    bool shown_ = true;
    bool toggleDown_ = false;
    bool leftDown_ = false;
    bool rightDown_ = false;
    float wheel_ = 0;
    std::string text_;
    std::vector<r4::ui::Key> keys_;
    SDL_bool gameRelative_ = SDL_FALSE;
    int gameCursor_ = SDL_DISABLE;
};
