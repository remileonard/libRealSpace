//
//  WOGKillBoardScene.h
//  libRealSpace
//
//  Tableau des victoires de Wings of Glory (LOOK_AT_KILLBOARD, Gameflow_KillBoard_C6D9) : les pilotes présents de
//  WOGState, puis les as, avec la date et le journal de l'écran.

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGState.h"

class WOGKillBoardScene : public KillBoardScene {
public:
    WOGKillBoardScene(PakArchive *optShps, PakArchive *optPals) : KillBoardScene(optShps, optPals) {};
    ~WOGKillBoardScene() override;
    // mission : mission courante du déroulement ; date et headline : arguments de LOOK_AT_KILLBOARD
    void setPage(uint8_t mission, uint8_t date, uint8_t headline);
    std::vector<SCZone *> *init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) override;
    void Render() override;

protected:
    WOGState &WOGGameState = WOGState::getInstance();
    uint8_t mission{ 0 };
    uint8_t date_page{ 0 };
    uint8_t headline_page{ 0 };
    int first_ace{ 0 };
    int ace_count{ 0 };
    std::string player_name;
    PakArchive dates;
    PakArchive headlines;
    RLEShape board;
    RSImageSet date;
    RSImageSet headline;

    void chooseAces();
    std::string fitPlayerName();
    std::string pilotName(int slot);
    int textWidth(const std::string &text);
    void printText(int x, int y, const std::string &text);
    void printLine(int y, const std::string &name, int victories);
    void checkEscape();
};
