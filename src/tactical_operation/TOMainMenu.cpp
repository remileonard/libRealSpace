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
    if (filename != SCGameFlow::gensave_filename) {
        gfl->autoSave();
    }
    Game->addActivity(gfl);
}

bool TOMainMenu::gensaveAvailable(void) {
    return TOState::getInstance().checkVersion(SCGameFlow::gensave_filename);
}

void TOMainMenu::OnStartNewGame() {
    TOState::getInstance().Reset();
    SCMainMenu::OnStartNewGame();
}
