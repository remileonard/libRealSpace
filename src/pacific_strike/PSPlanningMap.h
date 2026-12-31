#pragma once
//
//  PSPlanningMap.h
//  libRealSpace
//
//  Carte de la mission dans l'écran de préparation de Pacific Strike (MEDIT_SCREEN) : le théâtre, le contour et le nom
//  des zones des scènes actives.
//

#include "../strike_commander/precomp.h"

class PSPlanningMap : public SCNavMap {
public:
    void setMission(SCMission *planned);
    void draw(int offset_x, int offset_y);

protected:
    static const int TEXT_LEFT = 25;
    static const int TEXT_RIGHT = 220;
    static const int TEXT_TOP = 23;
    static const int TEXT_BOTTOM = 177;

    uint8_t navigation_point{ 0 };
    RLEShape *theatre{ nullptr };
    FrameBuffer label_layer{
        320,
        200
    };

    bool boxIsFree(int left, int top, int width, int height) override;
    void clampBox(int &left, int &top, int width, int height) override;
    void printLabel(int left, int top, std::string text, uint8_t label_color) override;
    void drawOutline(AREA *area, Point2D center);
    void drawName(AREA *area, Point2D center);
};
