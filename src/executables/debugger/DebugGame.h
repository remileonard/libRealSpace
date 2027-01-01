#pragma once


#include <stack>
#include <vector>
#include <string>
#include <SDL.h>
#include "../../commons/Maths.h"
#include "../../engine/GameEngine.h"
#include "../../engine/SCMouse.h"
#include "../../engine/RSScreen.h"
#include "../../engine/RSVGA.h"
#include "../../engine/SCRenderer.h"
#include "../../engine/IActivity.h"
#include "../../engine/Loader.h"
#include "../../strike_commander/SCState.h"

class DebugGame : public GameEngine {

public:
    DebugGame();
    ~DebugGame();

    void init(void) override;
    void run(void) override;
    void loadSC();
    void loadSCCD();
    void loadTO();
    void loadPacific();
    void loadPacificConv();
    void loadPacificMISN();
    void testMissionSC();
    void testObjects();
    void testController();
    void testMidGames();
    void setupMapping();
    void loadWingsOfGlory();

private:
    static void loadSCData(Loader* loader);
    static void loadSCCDData(Loader* loader);
    static void loadMissionData(Loader* loader);
    static void loadTOData(Loader* loader);
    static void loadObjectsData(Loader* loader);
    static void loadMidGamesData(Loader* loader);
    // l'état du jeu remis à zéro, avec le joueur « Debug »
    static void resetDebugPlayer();
};
