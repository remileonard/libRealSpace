#pragma once
#include "../strike_commander/SCCockpitSides.h"

// Prolongement des cockpits de Pacific Strike, une vue par objet.
class PSCockpitSides : public SCCockpitSides {
public:
    void joinRightEdge(FrameBuffer *fb);

protected:
    bool extendView(const std::string &cockpit_name, CockpitFace face) override;

private:
    bool join_right_edge{ false };

    bool extendWildcat(CockpitFace face);
    bool extendCorsair(CockpitFace face);
    bool extendDauntless(CockpitFace face);
    bool extendVengeance(CockpitFace face);
    bool extendVengeanceGunner(CockpitFace face);
    void extendWildcatFrontView();
    void extendWildcatWing();
    void extendWildcatSill();
    void extendWildcatPost();
    void extendWildcatBeam();
    void extendWildcatZoomViewLeftSide();
    void extendWildcatZoomViewRightSide();
    void extendWildcatRearViewLeftSide();
    void extendWildcatRearViewRightSide();
    void extendWildcatRightViewLeftSide();
    void extendWildcatRightViewRightSide();
    void extendCorsairRightViewLeftSide();
    void extendCorsairRightViewRightSide();
    void extendDauntlessFrontViewLeftSide();
    void extendDauntlessFrontViewRightSide();
    void extendDauntlessZoomViewRightSide();
    void extendDauntlessZoomViewLeftSide();
    void extendDauntlessRearViewLeftSide();
    void extendDauntlessRearViewRightSide();
    void extendDauntlessRightViewLeftSide();
    void extendDauntlessRightViewRightSide();
    void extendVengeanceFrontViewLeftSide();
    void extendVengeanceFrontViewRightSide();
    void extendVengeanceZoomViewLeftSide();
    void extendVengeanceZoomViewRightSide();
    void extendVengeanceRearViewLeftSide();
    void extendVengeanceRearViewRightSide();
    void extendVengeanceRightViewLeftSide();
    void extendVengeanceRightViewRightSide();
    void extendVengeanceGunnerLeftSide();
    void extendVengeanceGunnerRightSide();
};
