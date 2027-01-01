//
//  main.cpp
//  libRealSpace
//
//  Exécutable principal de Pacific Strike.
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
#include "../../engine/gametimer.h"
#include "../../engine/desktoptimer.h"

int main(int argc, char* argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    GameTimer::getInstance().setTimer(std::make_unique<DesktopTimer>());
    SCRenderer::setInstance(std::make_unique<SCRenderer>());
    SCStrike::registerType<PSStrike>();
    SCConvPlayer::registerType<PSConvPlayer>();
    SCGameFlow::registerType<PSGameFlow>();
    SCRegister::registerType<PSRegister>();
    SCMainMenu::registerType<PSMainMenu>();
    RSScreen::setInstance(std::make_unique<RSScreen>());
    GameEngine::setInstance(std::make_unique<GameEngine>());

    RSScreen &screen = RSScreen::instance();
    Loader& loader = Loader::getInstance();
    AssetManager& assets = AssetManager::getInstance();

    int width = config.getInt("Window", "width", 800);
    int height = config.getInt("Window", "height", 600);
    bool fullscreen = config.getBool("Window", "fullscreen", false);
    screen.init(width,height,fullscreen);
    width = screen.width;
    height = screen.height;
    config.setInt("Window", "width", width);
    config.setInt("Window", "height", height);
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
    // Menu principal (MainMenu_Run_C9750) : il joue l'introduction (Intro_Play_D6C6E) avant de s'afficher, puis lance
    // la campagne, Instant Action, la visionneuse d'objets ou le générique.
    SCMainMenu *mainMenu = SCMainMenu::create();
    mainMenu->init();
    game->addActivity(mainMenu);
    game->run();

    return EXIT_SUCCESS;
}
