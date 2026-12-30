#pragma once
#include "../strike_commander/precomp.h"

class PSTurretShell : public GunSimulatedObject {
public:
    float life{ 0.0f };
    bool bursts{ false };
    void Simulate(int tps) override;
};
