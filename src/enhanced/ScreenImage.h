//
//  ScreenImage.h
//  libRealSpace
//
//  An RGBA image over the frame of the game, as an overlay of R4nkine in a pass that keeps what the game drew.
//
#pragma once

#include "r4/raster/raster.h"
#include "r4/render/overlay.h"

#include <memory>

namespace enhanced {

class ScreenImage {
public:
    ScreenImage();
    ~ScreenImage();
    // the width and the height of the window, in pixels
    static int screenWidth();
    static int windowWidth();
    static int screenX();
    static int screenHeight();
    // the image in the rectangle x, y, w, h (pixels of the window from its top left), sent again only when it changed
    void show(const r4::raster::Surface &image, int x, int y, int w, int h, float opacity = 1.0f, bool smooth = false);

private:
    std::unique_ptr<r4::render::Overlay> overlay;
};

} // namespace enhanced
