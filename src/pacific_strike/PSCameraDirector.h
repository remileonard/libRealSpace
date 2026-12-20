#pragma once
#include "../strike_commander/precomp.h"
#include "../strike_commander/SCCameraDirector.h"

class PSCameraDirector : public SCCameraDirector {
public:
    void init(RSWorld *world, SCMissionActors *player_entity) override;

protected:
    SCProceduralCamera *createProceduralCamera(const RSCameraDef *def) const override;
};
