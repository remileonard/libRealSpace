//
//  main.cpp
//  libRealSpace
//
//  r4_debugger: the debugger of libRealSpace on R4nkine. The screen, the VGA, the loader and the renderer of r4game, the debug
//  interface of R4DebugScreen, and the activities of R4DebugGame chosen in the menu File (a mission, the object viewer, the sound
//  player), as the legacy debugger.
//
#include "../../strike_commander/precomp.h"
#include "../../r4game/R4Loader.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4VGA.h"
#include "../../r4game/R4Timer.h"
#ifdef R4GAME_AUDIO
#include "../../r4game/R4Mixer.h"
#endif
#include "../../engine/gametimer.h"
#include "../../wings_of_glory/WOGAssetManager.h"
#include "R4DebugScreen.h"
#include "R4DebugStrike.h"
#include "R4DebugGame.h"
#include "R4DebugHome.h"

int main(int argc, char *argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    GameTimer::getInstance().setTimer(std::make_unique<R4Timer>());
    SCRenderer::setInstance(std::make_unique<R4Renderer>());
    SCStrike::registerType<R4DebugStrike>();
    RSScreen::setInstance(std::make_unique<R4DebugScreen>());
    RSVGA::setInstance(std::make_unique<R4VGA>());
    Loader::setInstance(std::make_unique<R4Loader>());
    // WOGAssetManager reads the archives XTRE of Wings of Glory and gives the others to AssetManager: one manager for the four
    // games, set before GameEngine and the managers that keep a reference on it
    AssetManager::setInstance(std::make_unique<WOGAssetManager>());
    GameEngine::setInstance(std::make_unique<R4DebugGame>());
#ifdef R4GAME_AUDIO
    RSMixer::setInstance(std::make_unique<R4Mixer>());
#endif

    RSScreen &screen = RSScreen::instance();
    Loader &loader = Loader::getInstance();
    AssetManager &assets = AssetManager::getInstance();

    int width = config.getInt("Window", "width", 1200);
    int height = config.getInt("Window", "height", 800);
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
    R4DebugGame *game = static_cast<R4DebugGame *>(&GameEngine::instance());
    // the game first: R4Renderer::init, VGA.init and Mouse.init read the palette and the cursor in its archives
    game->loadGame(R4DebugGame::Game::STRIKE_COMMANDER);
    game->init();
    printf("r4_debugger: choose an activity in the menu File\n");
    game->run();
    return EXIT_SUCCESS;
}
