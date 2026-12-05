//
//  WOGScene.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGState.h"

class WOGScene : public SCScene {
public:
    WOGScene(PakArchive *optShps, PakArchive *optPals) : SCScene(optShps, optPals) {};
    std::vector<SCZone *> *init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) override;
    void Render() override;
    static bool testRequ(std::vector<REQU *> *requ);

protected:
    WOGState &WOGGameState = WOGState::getInstance();

private:
    void updateZones(void);
};
