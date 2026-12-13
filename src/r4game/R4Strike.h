//
//  R4Strike.h
//  libRealSpace
//
//  The view of a flight on R4nkine. The graph belongs to the mission (R4Mission, made by createMission); R4Strike runs its APP step
//  once a frame, after the camera, and puts it in the pass of the renderer with the effects (smoke, explosions, tracers) and the
//  cockpit of the game.
//
#pragma once

#include "R4Mission.h"

class R4Strike : public virtual SCStrike {
public:
    R4Strike();
    ~R4Strike() override;
    void runFrame() override;

    // the flight made last, null when none is alive
    static R4Strike *current();
    // [Sound] engine_volume of config.ini, again (0 to 128; -1: as SCStrike, 5): runFrame gives it to the engine channel at each frame
    void loadEngineVolume();

protected:
    SCMission *createMission(char const *missionName) override;
    void afterCameraPlaced() override;
    void renderScene(int32_t viewportW, int32_t viewportH, float projVerticalOffset, bool forceVirtualCockpit) override;
    void renderWorld() override;
    void renderPlayerPlane() override;

private:
    // the mission of the flight when it is a R4Mission, else null
    R4Mission *mission() const;
    bool playerPlaneShown() const;
    void drawTargetSquare();
    int32_t viewport_h_ = 1;
};
