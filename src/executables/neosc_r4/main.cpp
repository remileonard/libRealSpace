//
//  main.cpp
//  libRealSpace
//
//  neosc on R4nkine: the main of neosc with the screen, the VGA, the loader, the renderer and the flights (R4Strike) of r4game.
//
#include "../../strike_commander/precomp.h"
#include "../../tactical_operation/TOGameSelectMenu.h"
#include "../../r4game/R4Loader.h"
#include "../../r4game/R4Strike.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4Screen.h"
#include "../../r4game/R4VGA.h"
#include "../../r4game/R4Timer.h"
#ifdef R4GAME_AUDIO
#include "../../r4game/R4Mixer.h"
#endif
#include "../../engine/gametimer.h"
#define FLOPPY 0

int main(int argc, char *argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    GameTimer::getInstance().setTimer(std::make_unique<R4Timer>());
    SCRenderer::setInstance(std::make_unique<R4Renderer>());
    SCStrike::registerType<R4Strike>();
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
    // Load all TREs and PAKs
    loader.startLoading(std::bind(SCGameFlow::loadData, std::placeholders::_1, FLOPPY));
    while (!loader.isLoadingComplete()) {
        loader.runFrame();
        screen.refresh();
        SDL_PumpEvents();
    }
    GameEngine *game = &GameEngine::instance();
    game->init();
    if (SCFlicPlayer::IsAvailable()) {
        TOGameSelectMenu *select = TOGameSelectMenu::create();
        select->init();
        game->addActivity(select);
        SCFlicPlayer *flic = SCFlicPlayer::create();
        flic->init();
        game->addActivity(flic);
    } else {
        SCMainMenu *main = SCMainMenu::create();
        main->init();
        game->addActivity(main);
        SCAnimationPlayer *intro = SCAnimationPlayer::create();
        intro->init();
        game->addActivity(intro);
    }
    game->run();

    return EXIT_SUCCESS;
}