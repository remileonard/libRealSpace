//
//  main.cpp
//  libRealSpace
//
//  Pacific Strike on R4nkine: the main of neops with the screen, the VGA, the loader, the renderer and the flights (R4PSStrike) of r4game.
//

#include "../../strike_commander/precomp.h"
#include "../../pacific_strike/PSGameFlow.h"
#include "../../r4game/R4Loader.h"
#include "../../r4game/R4PSStrike.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4Screen.h"
#include "../../r4game/R4VGA.h"
#include "../../r4game/R4Timer.h"
#ifdef R4GAME_AUDIO
#include "../../r4game/R4Mixer.h"
#endif
#include "../../pacific_strike/PSConvplayer.h"
#include "../../pacific_strike/PSRegister.h"
#include "../../pacific_strike/PSMainMenu.h"
#include "../../pacific_strike/PSState.h"
#include "../../pacific_strike/PSConvAssetManager.h"
#include "../../pacific_strike/PSSound.h"
#include "../../engine/gametimer.h"

int main(int argc, char *argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    GameTimer::getInstance().setTimer(std::make_unique<R4Timer>());
    SCRenderer::setInstance(std::make_unique<R4Renderer>());
    SCStrike::registerType<R4PSStrike>();
    SCConvPlayer::registerType<PSConvPlayer>();
    SCGameFlow::registerType<PSGameFlow>();
    SCRegister::registerType<PSRegister>();
    SCMainMenu::registerType<PSMainMenu>();
    RSScreen::setInstance(std::make_unique<R4Screen>());
    RSVGA::setInstance(std::make_unique<R4VGA>());
    Loader::setInstance(std::make_unique<R4Loader>());
    GameEngine::setInstance(std::make_unique<GameEngine>());
#ifdef R4GAME_AUDIO
    RSMixer::setInstance(std::make_unique<R4Mixer>());
#endif

    RSScreen &screen = RSScreen::instance();
    Loader &loader = Loader::getInstance();
    AssetManager &assets = AssetManager::getInstance();

    int width = config.getInt("Window", "width", 800);
    int height = config.getInt("Window", "height", 600);
    bool fullscreen = config.getBool("Window", "fullscreen", false);
    screen.init(width, height, fullscreen);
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
