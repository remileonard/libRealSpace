#include "EnhancedPSStrike.h"

void EnhancedPSStrike::init() {
    PSStrike::init();
    this->orbitInit();
}

void EnhancedPSStrike::afterInput() {
    this->orbitAfterInput(false);
}

void EnhancedPSStrike::afterCameraPlaced() {
    this->orbitAfterCameraPlaced();
    // the APP step of the graph of the mission, with the camera of this frame
    R4Strike::afterCameraPlaced();
}
