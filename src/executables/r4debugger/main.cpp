//
//  main.cpp
//  libRealSpace
//
//  r4debugger: the debugger of libRealSpace on R4nkine. The screen, the VGA, the loader and the renderer of r4game, the debug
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
#include "R4DebugScreen.h"
#include "R4DebugStrike.h"
#include "R4DebugGame.h"
#include "R4DebugHome.h"

// the files of the game and the managers that read them, in the thread of the loader
static void loadAssets(Loader *loader) {
    AssetManager &assets = AssetManager::getInstance();
    loader->setProgress(0.0f);
    // the files of "Test mission SC" (DebugGame::testMissionSC), with the voices of neosc_r4
    std::vector<std::string> treFiles;
    treFiles.push_back("BIGTRE.TRE");
    treFiles.push_back("LILTRE.TRE");
    treFiles.push_back("VOCLIST.TRE");
    treFiles.push_back("TOBIGTRE.TRE");
    treFiles.push_back("PACIFIC.DAT");
    assets.ReadISOImage("./SC.DAT");
    assets.init(treFiles);
    loader->setProgress(50.0f);
    assets.intel_root_path = "..\\..\\DATA\\INTEL\\";
    assets.mission_root_path = "..\\..\\DATA\\MISSIONS\\";
    assets.object_root_path = "..\\..\\DATA\\OBJECTS\\";
    assets.sound_root_path = "..\\..\\DATA\\SOUND\\";
    assets.texture_root_path = "..\\..\\DATA\\TXM\\";
    assets.gameflow_root_path = "..\\..\\DATA\\GAMEFLOW\\";
    assets.gameflow_filename = assets.gameflow_root_path + "GAMEFLOW.IFF";
    assets.optshps_filename = assets.gameflow_root_path + "OPTSHPS.PAK";
    assets.optpals_filename = assets.gameflow_root_path + "OPTPALS.PAK";
    assets.optfont_filename = assets.gameflow_root_path + "OPTFONT.IFF";
    assets.navmap_filename = "..\\..\\DATA\\COCKPITS\\NAVMAP.IFF";
    assets.conv_pak_filename = assets.gameflow_root_path + "CONVSHPS.PAK";
    assets.option_filename = assets.gameflow_root_path + "OPTIONS.IFF";
    assets.conv_data_filename = assets.gameflow_root_path + "CONVDATA.IFF";
    assets.conv_pal_filename = assets.gameflow_root_path + "CONVPALS.PAK";
    assets.txm_filename = assets.texture_root_path + "TXMPACK.PAK";
    assets.acc_filename = assets.texture_root_path + "ACCPACK.PAK";
    assets.convpak_filename = assets.gameflow_root_path + "CONV.PAK";
    RSMixer::getInstance().init();
    loader->setProgress(60.0f);
    RSFontManager::getInstance().init();
    loader->setProgress(70.0f);
    ConvAssetManager::getInstance().init();
    loader->setProgress(90.0f);
    RSSound::getInstance().init();
    loader->setProgress(100.0f);
}

int main(int argc, char *argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    GameTimer::getInstance().setTimer(std::make_unique<R4Timer>());
    SCRenderer::setInstance(std::make_unique<R4Renderer>());
    SCStrike::registerType<R4DebugStrike>();
    RSScreen::setInstance(std::make_unique<R4DebugScreen>());
    RSVGA::setInstance(std::make_unique<R4VGA>());
    Loader::setInstance(std::make_unique<R4Loader>());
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
    loader.init();
    loader.startLoading(loadAssets);
    while (!loader.isLoadingComplete()) {
        loader.runFrame();
        screen.refresh();
        SDL_PumpEvents();
    }
    GameEngine *game = &GameEngine::instance();
    game->init();
    R4DebugHome *home = new R4DebugHome();
    home->init();
    game->addActivity(home);
    printf("r4debugger: choose an activity in the menu File\n");
    game->run();
    return EXIT_SUCCESS;
}
