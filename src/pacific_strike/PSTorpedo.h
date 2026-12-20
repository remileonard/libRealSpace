#pragma once
#include "../strike_commander/precomp.h"

class PSTorpedo : public GunSimulatedObject {
public:
    void Simulate(int tps) override;
    bool isRunning() const { return this->running; }

private:
    bool running{ false };
    float run_left{ 0.0f };
    bool overWater();
    void startRun();
    void run(int tps);
};
