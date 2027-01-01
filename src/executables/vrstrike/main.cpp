//
//  main.cpp
//  libRealSpace
//
//  Variante VR (OpenXR) de l'exécutable principal.
//

#include "../../strike_commander/precomp.h"
#include "VRScreen.h"
#include "../../engine/gametimer.h"
#include "../../engine/desktoptimer.h"

#define FLOPPY 0

// les données de Strike Commander, puis le menu et l'introduction
static void loadVRStrike(Loader *loader) {
    SCGameFlow::loadData(loader, FLOPPY);
    RSVGA &VGA = RSVGA::getInstance();
    GameEngine *game = &GameEngine::instance();
    VGA.upscale = true;
    game->init();

    // Add MainMenu activity on the game stack.
    SCMainMenu* main = SCMainMenu::create();
    main->init();
    game->addActivity(main);

    SCAnimationPlayer *intro = SCAnimationPlayer::create();
    intro->init();
    game->addActivity(intro);

    loader->setProgress(100.0f);
}

int main(int argc, char* argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    SCRenderer::setInstance(std::make_unique<SCRenderer>());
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

    // Load all TREs and PAKs
    loader.startLoading(loadVRStrike);

    while (!loader.isLoadingComplete()) {
        loader.runFrame();
        screen.refresh();
        SDL_PumpEvents();
    }

    GameEngine *game = &GameEngine::instance();
    game->run();

    return EXIT_SUCCESS;
}
