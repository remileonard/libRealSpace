#pragma once
#include "../strike_commander/precomp.h"

class PSMapDataParser {
public:
    enum class TextAlign : uint8_t {
        LEFT = 0,
        RIGHT = 1,
        CENTER = 2
    };
    struct Point {
        int x{ 0 };
        int y{ 0 };
        std::string text;
        TextAlign align{ TextAlign::LEFT };
        bool marker{ false };
        bool next_label{ false };
        int length{ 0 };
        uint8_t color{ 0 };
        int speed{ 0 };
    };
    struct RouteMap {
        int id{ 0 };
        std::vector<Point> labels;
        std::vector<Point> points;
    };
    std::vector<RouteMap> maps;
    void InitFromRam(uint8_t *data, size_t size);
    const RouteMap *getMap(int id) const;

private:
    void parseWRLD(uint8_t *data, size_t size);
    void parseWRLD_MAPS(uint8_t *data, size_t size);
    void parseWRLD_MAPS_INFO(uint8_t *data, size_t size);
    void parseWRLD_MAPS_LABL(uint8_t *data, size_t size);
    void parseWRLD_MAPS_LINE(uint8_t *data, size_t size);
};
