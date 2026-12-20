//
//  TOMainMenu.cpp
//  libRealSpace
//

#include "TOMainMenu.h"
#include "TOState.h"

void TOMainMenu::LoadGame(std::string filename) {
    if (this->frequest) {
        this->frequest->requested_file = "";
    }
    if (filename.empty() || !TOState::getInstance().load(filename)) {
        return;
    }
    SCGameFlow *gfl = SCGameFlow::create();
    gfl->InitFromGameState();
    Game->addActivity(gfl);
}

void TOMainMenu::OnStartNewGame() {
    TOState::getInstance().Reset();
    SCMainMenu::OnStartNewGame();
}
