//
//  main.cpp
//  libRealSpace
//
//

#include "../../strike_commander/precomp.h"
#include "../../r4game/R4Loader.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4Screen.h"
#include "../../r4game/R4VGA.h"
#include "../../r4game/R4Timer.h"
#include "../../r4game/R4WOGStrike.h"
#ifdef R4GAME_AUDIO
#include "../../r4game/R4Mixer.h"
#endif
#include "../../wings_of_glory/WOGAnimationPlayer.h"
#include "../../wings_of_glory/WOGAssetManager.h"
#include "../../wings_of_glory/WOGConvAssetManager.h"
#include "../../wings_of_glory/WOGNavMap.h"
#include "../../wings_of_glory/WOGConvPlayer.h"
#include "../../wings_of_glory/WOGGameFlow.h"
#include "../../wings_of_glory/WOGMainMenu.h"
#include "../../wings_of_glory/WOGRegister.h"
#include "../../wings_of_glory/WOGSound.h"
#include "../../engine/gametimer.h"

static const char *WOG_ARCHIVES[] = {
    "WOGDATA1.TRE",
    "WOGDATA2.TRE",
    "WOGDATA3.TRE",
    "WOGDAT3F.TRE",
    "WOGDAT3G.TRE",
    "FLIGHTHD.TRE",
    "FLIGHTCD.TRE"
};

static const char *WOG_CHECKS[] = {
    "..\\..\\DATA\\GAMEFLOW\\GAMEFLOW.IFF",
    "..\\..\\DATA\\GAMEFLOW\\WWIOPTS.IFF",
    "..\\..\\DATA\\GAMEFLOW\\WWISHPS.PAK",
    "..\\..\\DATA\\GAMEFLOW\\WWIPALS.PAK",
    "..\\..\\DATA\\GAMEFLOW\\CONVDATA.IFF",
    "..\\..\\DATA\\PALETTE\\PALETTE.IFF",
    "..\\..\\DATA\\MIDGAMES\\MIDGAM01.PAK",
    "..\\..\\DATA\\NOISE\\CDCONVNS.PAK",
    "..\\..\\DATA\\TERRAIN\\MAP2.PAK",
    "..\\..\\DATA\\TXM\\TXMPACK.PAK",
    "..\\..\\DATA\\MISSIONS\\MISN-1.IFF"
};

static void loadWingsOfGlory(Loader *loader) {
    AssetManager &assets = AssetManager::getInstance();
    loader->setProgress(0.0f);
    std::vector<std::string> archives;
    for (const char *archive : WOG_ARCHIVES) {
        archives.push_back(archive);
    }
    assets.init(archives);
    loader->setProgress(50.0f);
    assets.intel_root_path = "..\\..\\DATA\\INTEL\\";
    assets.mission_root_path = "..\\..\\DATA\\MISSIONS\\";
    assets.object_root_path = "..\\..\\DATA\\OBJECTS\\";
    assets.sound_root_path = "..\\..\\DATA\\SOUND\\";
    assets.texture_root_path = "..\\..\\DATA\\TXM\\";
    assets.gameflow_root_path = "..\\..\\DATA\\GAMEFLOW\\";
    assets.gameflow_filename = assets.gameflow_root_path + "GAMEFLOW.IFF";
    assets.option_filename = assets.gameflow_root_path + "WWIOPTS.IFF";
    assets.optshps_filename = assets.gameflow_root_path + "WWISHPS.PAK";
    assets.optpals_filename = assets.gameflow_root_path + "WWIPALS.PAK";
    assets.navmap_filename = "..\\..\\DATA\\COCKPITS\\NAVMAP.IFF";
    assets.conv_pak_filename = assets.gameflow_root_path + "CONVSHPS.PAK";
    assets.conv_data_filename = assets.gameflow_root_path + "CONVDATA.IFF";
    assets.conv_pal_filename = assets.gameflow_root_path + "CONVPALS.PAK";
    assets.convpak_filename = assets.gameflow_root_path + "CONV.PAK";
    assets.txm_filename = assets.texture_root_path + "TXMPACK.PAK";
    assets.acc_filename = assets.txm_filename;
    int missing = 0;
    for (const char *check : WOG_CHECKS) {
        TreEntry *entry = assets.GetEntryByName(check);
        if (entry == nullptr) {
            printf("WOG: fichier absent : %s\n", check);
            missing++;
        } else {
            printf("WOG: %s, %zu octets\n", check, entry->size);
        }
    }
    printf("WOG: %d fichier(s) absent(s)\n", missing);
    loader->setProgress(70.0f);
    RSMixer::getInstance().init();
    loader->setProgress(90.0f);
    RSFontManager::getInstance().init();
    ConvAssetManager::setInstance(std::make_unique<WOGConvAssetManager>());
    ConvAssetManager::getInstance().init();
    loader->setProgress(95.0f);
    RSSound::getInstance().init();
    loader->setProgress(100.0f);
}

int main(int argc, char *argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    GameTimer::getInstance().setTimer(std::make_unique<R4Timer>());
    SCRenderer::setInstance(std::make_unique<R4Renderer>());
    SCMainMenu::registerType<WOGMainMenu>();
    SCGameFlow::registerType<WOGGameFlow>();
    SCRegister::registerType<WOGRegister>();
    SCConvPlayer::registerType<WOGConvPlayer>();
    SCNavMap::registerType<WOGNavMap>();
    SCStrike::registerType<R4WOGStrike>();
    RSScreen::setInstance(std::make_unique<R4Screen>());
    RSVGA::setInstance(std::make_unique<R4VGA>());
    Loader::setInstance(std::make_unique<R4Loader>());
    AssetManager::setInstance(std::make_unique<WOGAssetManager>());
    // avant GameEngine, qui garde une référence sur RSSound
    RSSound::setInstance(std::make_unique<WOGSound>());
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
    loader.startLoading(loadWingsOfGlory);
    while (!loader.isLoadingComplete()) {
        loader.runFrame();
        screen.refresh();
        SDL_PumpEvents();
    }
    GameEngine *game = &GameEngine::instance();
    game->init();
    SCState::getInstance().Reset();
    SCMainMenu *mainMenu = SCMainMenu::create();
    mainMenu->init();
    game->addActivity(mainMenu);
    WOGAnimationPlayer *intro = WOGAnimationPlayer::create();
    intro->init();
    if (intro->loadFile("./assets/WOG_MID_01.IFF")) {
        game->addActivity(intro);
    } else {
        delete intro;
    }
    game->run();

    return EXIT_SUCCESS;
}
