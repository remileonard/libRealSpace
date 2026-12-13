//
//  R4DebugHome.cpp
//  libRealSpace
//
#include "R4DebugHome.h"

R4DebugHome::R4DebugHome() {
}

R4DebugHome::~R4DebugHome() {
}

void R4DebugHome::init(void) {
}

void R4DebugHome::runFrame(void) {
    VGA.activate();
    VGA.getFrameBuffer()->fillWithColor(0);
    RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\FORMFONT.SHP");
    if (font != nullptr) {
        Point2D title;
        title.x = 10;
        title.y = 30;
        VGA.getFrameBuffer()->printText(font, title, "Neo Strike Commander DebugTool (R4nkine)", 18);
        Point2D hint;
        hint.x = 10;
        hint.y = 40;
        VGA.getFrameBuffer()->printText(font, hint, "Use the file menu to choose your activity", 18);
    }
    VGA.vSync();
}

void R4DebugHome::debugMenus(r4::ui::Context &gui) {
}

std::string R4DebugHome::debugStatus() {
    return "Choose an activity in the menu File";
}

void R4DebugHome::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
}
