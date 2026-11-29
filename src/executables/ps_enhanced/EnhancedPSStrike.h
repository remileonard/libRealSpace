#pragma once
#include "../../r4game/R4PSStrike.h"
#include "../../enhanced/EnhancedOrbit.h"

// Pacific Strike on R4nkine with the mouse orbit of the external cameras
class EnhancedPSStrike : public EnhancedOrbit<R4PSStrike> {
public:
    void init() override;

protected:
    void afterInput() override;
    void afterCameraPlaced() override;
};
