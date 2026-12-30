#pragma once

#include "PSMapDataParser.h"
#include "PSShot.h"

class PSPaletteFade {
public:
    void start(const VGAPalette &from, const VGAPalette &to);
    bool step(void);
    void apply(VGAPalette &palette) const;
    static void fill(VGAPalette &palette, uint8_t red, uint8_t green, uint8_t blue);

private:
    static const int COMPONENT_COUNT = 768;
    std::vector<int> values;
    std::vector<int> gaps;
    std::vector<int> directions;
    std::vector<int> accumulators;
    int step_count{ 0 };
    int steps_left{ 0 };

    static std::vector<int> readComponents(const VGAPalette &palette);
};

class PSTravelShot : public PSShot, public Creatable<PSTravelShot> {
public:
    using Creatable<PSTravelShot>::create;
    using Creatable<PSTravelShot>::registerType;

    void setSkipFlag(bool *skip_travel);
    void runFrame(void) override;

protected:
    enum class Phase {
        START,
        OPENING,
        IMAGES,
        CLOSING
    };
    static const uint32_t FADE_STEPS_PER_SECOND = 70;

    Phase phase{ Phase::START };
    bool *skip_travel{ nullptr };
    bool skipped{ false };
    std::vector<VGAPalette> opening_palettes;
    size_t opening_index{ 0 };
    VGAPalette target_palette;
    int fade_steps_per_image{ 0 };
    bool has_closing{ false };
    VGAPalette closing_palette;
    PSPaletteFade fade;
    uint32_t fade_start{ 0 };
    uint32_t fade_steps{ 0 };

    void checkKeyboard(void) override;
    virtual void prepare(void);
    virtual void openingDone(void);
    void loadTargetPalette(const std::string &filename, size_t entry);
    void startTimedFade(const VGAPalette &target);
    bool runTimedFade(void);
    void startOpening(void);
    void runImages(void);
    void startClosing(void);
    void stop(void);
};

class PSDepartureShot : public PSTravelShot, public Creatable<PSDepartureShot> {
public:
    using Creatable<PSDepartureShot>::create;
    using Creatable<PSDepartureShot>::registerType;

    void init() override;
    void setTexts(const std::string &place, const std::string &date);

protected:
    static const int TEXT_TOP = 159;
    static const int TEXT_WIDTH = 319;
    static const int LINE_HEIGHT = 8;
    static const uint8_t TEXT_COLOR = 32;

    void prepare(void) override;
    void printCentered(const std::string &text, int line);
};

class PSArrivalShot : public PSTravelShot, public Creatable<PSArrivalShot> {
public:
    using Creatable<PSArrivalShot>::create;
    using Creatable<PSArrivalShot>::registerType;

    void init() override;

protected:
    void prepare(void) override;
    void openingDone(void) override;
};

class PSRouteMapShot : public PSTravelShot, public Creatable<PSRouteMapShot> {
public:
    using Creatable<PSRouteMapShot>::create;
    using Creatable<PSRouteMapShot>::registerType;

    ~PSRouteMapShot() override;
    void init() override;
    void setRoute(const PSMapDataParser::RouteMap &route);

protected:
    static const int MAP_WIDTH = 640;
    static const int MAP_HEIGHT = 480;
    static const int VIEW_WIDTH = 320;
    static const int VIEW_HEIGHT = 200;
    static const int LABEL_HEIGHT = 16;
    static const int LABEL_OFFSET = 5;
    static const int SPACE_WIDTH = 4;
    static const int FULL_SEGMENT = 4096;
    static const uint32_t TICKS_PER_IMAGE = 2;
    static const uint32_t LAST_IMAGE_TICKS = 30;

    PSMapDataParser::RouteMap route;
    FrameBuffer *map{ nullptr };
    std::vector<FrameBuffer *> label_texts;
    std::vector<FrameBuffer *> point_texts;
    Point2D view{
        0,
        0
    };
    Point2D current{
        0,
        0
    };
    size_t segment{ 0 };
    size_t points_reached{ 0 };
    int progress{ 0 };
    bool finished{ false };

    void prepare(void) override;
    bool drawNextImage(void) override;
    void loadMap(void);
    bool moveView(void);
    static int moveAxis(int &position, int wanted, int maximum);
    FrameBuffer *renderText(const std::string &text);
    void drawMap(void);
    void drawLabel(const PSMapDataParser::Point &point, FrameBuffer *text);
    Point2D drawSegment(const PSMapDataParser::Point &from, const PSMapDataParser::Point &to, int travelled);
};
