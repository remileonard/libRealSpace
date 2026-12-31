#pragma once
//
//  PSKillBoardScene.h
//  libRealSpace
//
//  Tableau des victoires de Pacific Strike (LOOK_AT_KILLBOARD, Gameflow_KillBoard_D47D0) : les 9 pilotes de PSState.
//

#include "../strike_commander/precomp.h"
#include "PSState.h"

class PSKillBoardScene : public KillBoardScene {
protected:
    PSState &PSGameState = PSState::getInstance();
    RLEShape board;

public:
    PSKillBoardScene(PakArchive *optShps, PakArchive *optPals) : KillBoardScene(optShps, optPals) {};
    std::vector<SCZone *> *init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) override;
    void Render() override;

private:
    static const int PLAYER_NAME_WIDTH = 140;
    std::vector<int> order;
    std::string player_name;
    void sortPilots();
    bool pilotShown(int pilot);
    int pilotTotal(int pilot);
    int textWidth(const std::string &text);
    void printLeft(int x, int y, const std::string &text);
    void printRight(int x, int y, const std::string &text);
    void checkEscape();
};
