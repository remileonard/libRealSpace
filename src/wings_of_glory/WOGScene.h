//
//  WOGScene.h
//  libRealSpace
//
//  Écran du déroulement de Wings of Glory : celui de Strike Commander (SCScene), dont les conditions REQU portent sur
//  les variables de WOGState (IMPL_WOG_DEROULEMENT.md).
//
#pragma once
#include "../strike_commander/precomp.h"
#include "WOGState.h"

class WOGScene : public SCScene {
public:
    WOGScene(PakArchive *optShps, PakArchive *optPals) : SCScene(optShps, optPals) {};
    std::vector<SCZone *> *init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) override;
    // les conditions REQU sont recalculées à chaque image : un script (SET_FLAG…) peut faire paraître ou disparaître
    // une figure sans que la scène soit refaite
    void Render() override;
    // Gameflow_TestRequ_A911
    static bool testRequ(std::vector<REQU *> *requ);

protected:
    WOGState &WOGGameState = WOGState::getInstance();

private:
    void updateZones(void);
};
