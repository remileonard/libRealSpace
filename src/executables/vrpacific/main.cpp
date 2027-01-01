//
//  main.cpp
//  libRealSpace
//
//  Variante VR (OpenXR) de l'exécutable Pacific Strike.
//

#include "../../strike_commander/precomp.h"
#include "../../pacific_strike/PSGameFlow.h"
#include "../../pacific_strike/PSStrike.h"
#include "../../pacific_strike/PSConvplayer.h"
#include "../../pacific_strike/PSRegister.h"
#include "../../pacific_strike/PSMainMenu.h"
#include "../../pacific_strike/PSState.h"
#include "../../pacific_strike/PSConvAssetManager.h"
#include "../../pacific_strike/PSSound.h"
#include "../vrstrike/VRScreen.h"

int main(int argc, char* argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    SCRenderer::setInstance(std::make_unique<SCRenderer>());
    SCStrike::registerType<PSStrike>();
    SCConvPlayer::registerType<PSConvPlayer>();
    SCGameFlow::registerType<PSGameFlow>();
    SCRegister::registerType<PSRegister>();
    SCMainMenu::registerType<PSMainMenu>();
    RSScreen::setInstance(std::make_unique<VRScreen>());
    GameEngine::setInstance(std::make_unique<GameEngine>());

    RSScreen &screen = RSScreen::instance();
    Loader& loader = Loader::getInstance();
    AssetManager& assets = AssetManager::getInstance();

    screen.init(WIDTH, HEIGHT, FULLSCREEN);

    screen.is_spfx_finished = false;
    while (!screen.is_spfx_finished) {
        screen.fxTurnOnTv();
        screen.refresh();
        SDL_PumpEvents();
    }

    assets.SetBase("./assets");
    loader.init();
    loader.startLoading(PSGameFlow::loadData);

    while (!loader.isLoadingComplete()) {
        loader.runFrame();
        screen.refresh();
        SDL_PumpEvents();
    }

    GameEngine *game = &GameEngine::instance();
    game->init();
    SCState::getInstance().Reset();
    PSState::getInstance().Reset();
    SCGameFlow *gameflow = SCGameFlow::create();
    gameflow->init();
    game->addActivity(gameflow);
    game->run();

    return EXIT_SUCCESS;
}
