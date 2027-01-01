#pragma once
#include "../engine/precomp.h"
#include "../realspace/precomp.h"
#include "SCenums.h"

// Prolongement du cockpit 2D à gauche et à droite de l'image 320 x 200 sur un écran large, fait avec les pixels de l'image
// d'origine. Les colonnes se comptent depuis le bord de l'image du côté prolongé, vers le centre : 0 est la colonne du bord,
// -1 la première colonne ajoutée. Une vue par objet.
class SCCockpitSides {
public:
    static constexpr int SIDE_WIDTH = 120;
    static constexpr int SIDE_HEIGHT = 200;

    SCCockpitSides();
    virtual ~SCCockpitSides() = default;
    bool build(const std::string &cockpit_name, CockpitFace face, RLEShape *art_shape);
    bool build(const std::string &cockpit_name, CockpitFace face, const std::vector<RLEShape *> &art_shapes);
    void shake(FrameBuffer *fb, int x, int y);
    FrameBuffer *leftImage();
    FrameBuffer *rightImage();

protected:
    static constexpr uint8_t TRANSPARENT_COLOR = 255;

    enum Side {
        SIDE_LEFT,
        SIDE_RIGHT
    };

    FrameBuffer art = FrameBuffer(320, SIDE_HEIGHT);
    FrameBuffer left = FrameBuffer(SIDE_WIDTH, SIDE_HEIGHT);
    FrameBuffer right = FrameBuffer(SIDE_WIDTH, SIDE_HEIGHT);
    FrameBuffer shaken_left = FrameBuffer(SIDE_WIDTH, SIDE_HEIGHT);
    FrameBuffer shaken_right = FrameBuffer(SIDE_WIDTH, SIDE_HEIGHT);
    Side side{ SIDE_LEFT };
    int shake_x{ 0 };
    int shake_y{ 0 };

    virtual bool extendView(const std::string &cockpit_name, CockpitFace face);
    uint8_t widePixel(int x, int y);
    static int roundRow(float row);
    uint8_t artPixel(int x, int y);
    uint8_t sidePixel(int x, int y);
    void plot(int x, int y, uint8_t color);
    bool isEdge(int column, int row, int direction);
    int nearestEdge(int column, int row, int direction, int search_rows);
    void repeatBand(int top, int bottom, int first_column, int columns, float top_rise, float bottom_rise, int head_rows = 0, int first_x = -SIDE_WIDTH);
    void fillColor(int top, int bottom, int column, int row, int columns = 1, float top_rise = 0.0f, float bottom_rise = 0.0f);
    void copyBox(int column, int row, int width, int height, int x, int y);
    void copyOtherSide(int offset, int top, int bottom, int row_shift = 0);
    void mirrorRight(int offset);
    void mirrorBand(int top, int bottom, int first_column, int columns, float top_rise, float bottom_rise, float bend = 0.0f);
    void extendStrut(int top, int rows, int tail_rows, float rise);
    void mirrorBox(int columns, int top, int bottom);
    void mirrorView(int gap);

private:
    bool extendF16(CockpitFace face);
    bool extendF22(CockpitFace face);
    void extendFrontViewSide(int top);
    void extendZoomViewLeftSide();
    void extendZoomViewRightSide();
    void extendF16RightViewLeftSide();
    void extendF16RightViewRightSide();
    void extendF16LeftViewLeftSide();
    void extendF16LeftViewRightSide();
    void extendF16RearViewLeftSide();
    void extendF16RearViewRightSide();
    void extendF22RightViewLeftSide();
    void extendF22RightViewRightSide();
    void extendF22LeftViewLeftSide();
    void extendF22LeftViewRightSide();
    void extendF22RearViewLeftSide();
    void extendF22RearViewRightSide();
};
