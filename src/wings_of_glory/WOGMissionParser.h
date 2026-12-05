//
//  WOGMissionParser.h
//  libRealSpace

#pragma once
#include "../realspace/RSMission.h"
struct WOGPolygonArea : public AREA {
    std::vector<Vector3D> points;
    bool contains(const Vector3D &point) const override;
};
class WOGMissionParser : public RSMission {
public:
    static uint8_t readLoadoutType(uint8_t *data, size_t size);

protected:
    void parseMISN_AREA(uint8_t *data, size_t size) override;
};
