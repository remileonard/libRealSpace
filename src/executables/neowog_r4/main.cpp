//
//  main.cpp
//  libRealSpace
//
//  Wings of Glory on R4nkine: the main of neowog with the screen, the VGA, the loader, the renderer and the timer of
//  r4game. Les archives du jeu sont montées par WOGAssetManager (archives TRE à noms en clair et archives XTRE à noms
//  hachés), puis le menu principal s'ouvre (WOGMainMenu) ; New Game mène au déroulement (WOGGameFlow), aux
//  conversations (WOGConvPlayer) et au vol (R4WOGStrike) ; strike_commander_re/analysis/wings/IMPL_WOG_CHARGEMENT.md,
//  IMPL_WOG_MENU.md et IMPL_WOG_DEROULEMENT.md.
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
#include "../../wings_of_glory/WOGAssetManager.h"
#include "../../wings_of_glory/WOGConvAssetManager.h"
#include "../../wings_of_glory/WOGConvPlayer.h"
#include "../../wings_of_glory/WOGGameFlow.h"
#include "../../wings_of_glory/WOGMainMenu.h"
#include "../../wings_of_glory/WOGRegister.h"
#include "../../engine/gametimer.h"

// Archives de Wings of Glory, dans l'ordre de recherche. Les lignes « = » de WG.CFG (WINGS_OF.EXE) : WOGDATA1 à
// WOGDATA3, WOGDAT3F et WOGDAT3G (cinématique 1 en français et en allemand) ; les lignes « @ » (GLORY.EXE) :
// FLIGHTHD et FLIGHTCD, archives XTRE. Un fichier présent dans les deux sortes d'archives y est identique.
static const char *WOG_ARCHIVES[] = {
    "WOGDATA1.TRE",
    "WOGDATA2.TRE",
    "WOGDATA3.TRE",
    "WOGDAT3F.TRE",
    "WOGDAT3G.TRE",
    "FLIGHTHD.TRE",
    "FLIGHTCD.TRE"
};

// Fichiers attendus après le chargement, un par sorte de données.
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
    // Dossiers construits par le jeu (Path_BuildDataPath_1F0C4 de WINGS_OF.EXE) ; les fichiers d'options et
    // d'images sont WWIOPTS, WWISHPS et WWIPALS (chaînes de WINGS_OF.EXE), pas OPTIONS, OPTSHPS et OPTPALS.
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
    // RSArea::InitFromRam lit un second jeu de textures (ACCPACK.PAK de Strike Commander, absent de Wings of Glory) :
    // TXMPACK.PAK une seconde fois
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
    loader->setProgress(100.0f);
}

int main(int argc, char *argv[]) {
    Config &config = Config::getInstance();
    config.load("./assets/config.ini");
    // Options de [R4nkine] qui lisent les données avec le sens de Strike Commander : forêts et bâtiments d'après ses numéros
    // de texture (bois, villes), terrain éclairé d'après les gammes RANG par type de sol. Les textures de TXMPACK.PAK et les
    // classes de sol de Wings of Glory n'ont pas ce sens : désactivées (R4Settings::load les lit ensuite).
    config.setString("R4nkine", "forests", "off");
    config.setBool("R4nkine", "buildings", false);
    config.setBool("R4nkine", "sun_terrain", false);
    GameTimer::getInstance().setTimer(std::make_unique<R4Timer>());
    SCRenderer::setInstance(std::make_unique<R4Renderer>());
    SCMainMenu::registerType<WOGMainMenu>();
    SCGameFlow::registerType<WOGGameFlow>();
    SCRegister::registerType<WOGRegister>();
    SCConvPlayer::registerType<WOGConvPlayer>();
    SCStrike::registerType<R4WOGStrike>();
    RSScreen::setInstance(std::make_unique<R4Screen>());
    RSVGA::setInstance(std::make_unique<R4VGA>());
    Loader::setInstance(std::make_unique<R4Loader>());
    // Après le chargeur : AssetManager garde une référence au chargeur dès sa construction.
    AssetManager::setInstance(std::make_unique<WOGAssetManager>());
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
    // Menu principal (MainMenu_Run_68D43). Dans le jeu, le logo ORIGIN.PAK et l'introduction (MIDGAM01.PAK) passent
    // avant : pas encore portés.
    SCMainMenu *mainMenu = SCMainMenu::create();
    mainMenu->init();
    game->addActivity(mainMenu);
    game->run();

    return EXIT_SUCCESS;
}
