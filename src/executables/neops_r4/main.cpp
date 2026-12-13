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
    loader.startLoading([](Loader *loader) {
        AssetManager &assets = AssetManager::getInstance();
        loader->setProgress(0.0f);
        std::vector<std::string> cdTreFiles = {"PACIFIC.DAT"};
        assets.init(cdTreFiles);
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
        ConvAssetManager::setInstance(std::make_unique<PSConvAssetManager>());
        ConvAssetManager::getInstance().init();
        loader->setProgress(90.0f);
        RSSound::setInstance(std::make_unique<PSSound>());
        RSSound::getInstance().init();
        loader->setProgress(100.0f);
    });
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
