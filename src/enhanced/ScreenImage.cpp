//
//  ScreenImage.cpp
//  libRealSpace
//
#include "ScreenImage.h"

#include "../r4game/R4Screen.h"

namespace enhanced {

ScreenImage::ScreenImage() = default;

ScreenImage::~ScreenImage() = default;

int ScreenImage::screenWidth() {
    R4Screen *screen = R4Screen::current();
    return screen ? screen->width : 1;
}

int ScreenImage::windowWidth() {
    R4Screen *screen = R4Screen::current();
    return screen ? screen->windowWidth() : 1;
}

int ScreenImage::screenX() {
    R4Screen *screen = R4Screen::current();
    return screen ? screen->gameX() : 0;
}

int ScreenImage::screenHeight() {
    R4Screen *screen = R4Screen::current();
    return screen ? screen->height : 1;
}

void ScreenImage::show(const r4::raster::Surface &image, int x, int y, int w, int h, float opacity, bool smooth) {
    R4Screen *screen = R4Screen::current();
    if (!screen || !screen->hasDevice() || image.width() <= 0 || w <= 0 || h <= 0) {
        return;
    }
    if (!this->overlay) {
        this->overlay = std::make_unique<r4::render::Overlay>(screen->device());
    }
    screen->beginGamePass();
    this->overlay->opacity = opacity;
    this->overlay->smooth = smooth;
    this->overlay->update(image);
    this->overlay->draw(x, y, w, h, screen->width, screen->height);
    screen->endGamePass();
}

} // namespace enhanced
