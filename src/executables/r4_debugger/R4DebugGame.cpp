//
//  R4DebugGame.cpp
//  libRealSpace
//
#include "R4DebugGame.h"
#include "../../engine/Loader.h"
#include "../../engine/gametimer.h"
#include "../../pacific_strike/PSConvAssetManager.h"
#include "../../pacific_strike/PSConvplayer.h"
#include "../../pacific_strike/PSGameFlow.h"
#include "../../pacific_strike/PSSound.h"
#include "../../pacific_strike/PSState.h"
#include "../../r4game/R4PSStrike.h"
#include "../../r4game/R4Renderer.h"
#include "../../r4game/R4WOGStrike.h"
#ifdef R4GAME_AUDIO
#include "../../r4game/R4Mixer.h"
#endif
#include "../../tactical_operation/TOConvAssetManager.h"
#include "../../tactical_operation/TOConvPlayer.h"
#include "../../tactical_operation/TOGameflow.h"
#include "../../tactical_operation/TOCredit.h"
#include "../../tactical_operation/TOState.h"
#include "../../wings_of_glory/WOGAssetManager.h"
#include "../../wings_of_glory/WOGConvAssetManager.h"
#include "../../wings_of_glory/WOGNavMap.h"
#include "../../wings_of_glory/WOGConvPlayer.h"
#include "../../wings_of_glory/WOGGameFlow.h"
#include "../../wings_of_glory/WOGSound.h"
#include "R4DebugGameFlow.h"
#include "R4DebugHome.h"
#include "R4DebugPSGameFlow.h"
#include "R4DebugTOGameFlow.h"
#include "R4DebugWOGGameFlow.h"
#include "R4DebugMissionViewer.h"
#include "R4DebugObjectViewer.h"
#include "R4DebugMidgameEditor.h"
#include "R4DebugSoundPlayer.h"
#include "R4DebugPSStrike.h"
#include "R4DebugStrike.h"
#include "R4DebugWOGStrike.h"

namespace {

// the archives of Wings of Glory (neowog_r4)
const char *const kWogArchives[] = {
    "WOGDATA1.TRE",
    "WOGDATA2.TRE",
    "WOGDATA3.TRE",
    "WOGDAT3F.TRE",
    "WOGDAT3G.TRE",
    "FLIGHTHD.TRE",
    "FLIGHTCD.TRE",
};

} // namespace

R4DebugGame::R4DebugGame() {
}

R4DebugGame::~R4DebugGame() {
}

void R4DebugGame::init(void) {
    Config &config = Config::getInstance();
    VGA.init(config.getInt("Window", "width", 1200), config.getInt("Window", "height", 800));
    Mouse.init();
    this->initKeyboard();
}

R4DebugGame *R4DebugGame::current() {
    return dynamic_cast<R4DebugGame *>(&GameEngine::getInstance());
}

void R4DebugGame::request(Launch launch, Game game) {
    this->pending_ = launch;
    this->pending_game_ = game;
}

void R4DebugGame::request(Launch launch) {
    this->request(launch, this->game_);
}

R4DebugGame::Game R4DebugGame::game() const {
    return this->game_;
}

const char *R4DebugGame::gameName(Game game) {
    switch (game) {
    case Game::STRIKE_COMMANDER:
        return "Strike Commander";
    case Game::TACTICAL_OPERATIONS:
        return "Tactical Operations";
    case Game::PACIFIC_STRIKE:
        return "Pacific Strike";
    case Game::WINGS_OF_GLORY:
        return "Wings of Glory";
    default:
        return "-";
    }
}

R4DebugGame::Game R4DebugGame::gameAt(int index) {
    switch (index) {
    case 0:
        return Game::STRIKE_COMMANDER;
    case 1:
        return Game::TACTICAL_OPERATIONS;
    case 2:
        return Game::PACIFIC_STRIKE;
    case 3:
        return Game::WINGS_OF_GLORY;
    default:
        return Game::NONE;
    }
}

int R4DebugGame::gameIndex(Game game) {
    for (int i = 0; i < GAME_COUNT; i++) {
        if (gameAt(i) == game) {
            return i;
        }
    }
    return -1;
}

// GameEngine::run, with the activity asked by the menu started at the start of the frame
void R4DebugGame::run(void) {
    IActivity *currentActivity;
    while (activities.size() > 0) {
        GameTimer::getInstance().update();
        pumpEvents();
        this->launchPending();
        currentActivity = activities.top();
        if (currentActivity->isRunning()) {
            currentActivity->focus();
            currentActivity->runFrame();
        } else {
            activities.pop();
            delete currentActivity;
        }
        Screen->refresh();
        Mouse.flushEvents();
    }
}

// all the activities, and the map of the renderer: a new area can take the address of the old one, that R4Renderer::useArea would
// take for the area already made
void R4DebugGame::closeActivities() {
    while (!activities.empty()) {
        IActivity *activity = activities.top();
        activities.pop();
        delete activity;
    }
    R4Renderer *renderer = R4Renderer::current();
    if (renderer != nullptr && renderer->active()) {
        renderer->useArea(nullptr);
    }
    printf("R4DebugGame: activities closed, map of the renderer reset\n");
}

namespace {

void setPaths(const std::string &gameflow, const std::string &options, const std::string &conv_data, const std::string &convpak, const std::string &navmap) {
    AssetManager &assets = AssetManager::getInstance();
    assets.intel_root_path = "..\\..\\DATA\\INTEL\\";
    assets.mission_root_path = "..\\..\\DATA\\MISSIONS\\";
    assets.object_root_path = "..\\..\\DATA\\OBJECTS\\";
    assets.sound_root_path = "..\\..\\DATA\\SOUND\\";
    assets.texture_root_path = "..\\..\\DATA\\TXM\\";
    assets.gameflow_root_path = "..\\..\\DATA\\GAMEFLOW\\";
    assets.gameflow_filename = assets.gameflow_root_path + gameflow;
    assets.optshps_filename = assets.gameflow_root_path + "OPTSHPS.PAK";
    assets.optpals_filename = assets.gameflow_root_path + "OPTPALS.PAK";
    assets.optfont_filename = assets.gameflow_root_path + "OPTFONT.IFF";
    assets.navmap_filename = navmap;
    assets.navmap_add_filename = "";
    assets.conv_pak_filename = assets.gameflow_root_path + "CONVSHPS.PAK";
    assets.option_filename = assets.gameflow_root_path + options;
    assets.conv_data_filename = assets.gameflow_root_path + conv_data;
    assets.conv_pal_filename = assets.gameflow_root_path + "CONVPALS.PAK";
    assets.txm_filename = assets.texture_root_path + "TXMPACK.PAK";
    assets.acc_filename = assets.texture_root_path + "ACCPACK.PAK";
    assets.convpak_filename = assets.gameflow_root_path + convpak;
}

// the managers read from the archives, in the thread of the loader as the executables do: the mixer, the fonts, the
// conversations and the sounds
void loadManagers(Loader *loader, std::unique_ptr<ConvAssetManager> conv, std::unique_ptr<RSSound> sound) {
    RSMixer::getInstance().init();
    loader->setProgress(60.0f);
    RSFontManager::getInstance().init();
    loader->setProgress(70.0f);
    ConvAssetManager::setInstance(std::move(conv));
    ConvAssetManager::getInstance().init();
    loader->setProgress(90.0f);
    RSSound::setInstance(std::move(sound));
    RSSound::getInstance().init();
    loader->setProgress(100.0f);
}

// neosc_r4
void loadStrikeCommander(Loader *loader) {
    AssetManager &assets = AssetManager::getInstance();
    loader->setProgress(0.0f);
    std::vector<std::string> archives;
    archives.push_back("BIGTRE.TRE");
    archives.push_back("LILTRE.TRE");
    archives.push_back("VOCLIST.TRE");
    assets.ReadISOImage("./SC.DAT");
    assets.init(archives);
    loader->setProgress(50.0f);
    setPaths("GAMEFLOW.IFF", "OPTIONS.IFF", "CONVDATA.IFF", "CONV.PAK", "..\\..\\DATA\\COCKPITS\\NAVMAP.IFF");
    loadManagers(loader, std::make_unique<ConvAssetManager>(), std::make_unique<RSSound>());
}

// DebugGame::loadTO
void loadTacticalOperations(Loader *loader) {
    AssetManager &assets = AssetManager::getInstance();
    loader->setProgress(0.0f);
    std::vector<std::string> archives;
    archives.push_back("TOBIGTRE.TRE");
    archives.push_back("LILTRE.TRE");
    archives.push_back("TOVOCLST.TRE");
    assets.ReadISOImage("./SC.DAT");
    assets.init(archives);
    loader->setProgress(50.0f);
    setPaths("GAMEFLO2.IFF", "OPTIONS2.IFF", "CONVDAT2.IFF", "CONV2.PAK", "..\\..\\DATA\\COCKPITS\\NAVMAP2.IFF");
    loadManagers(loader, std::make_unique<TOConvAssetManager>(), std::make_unique<RSSound>());
}

// neops_r4
void loadPacificStrike(Loader *loader) {
    AssetManager &assets = AssetManager::getInstance();
    loader->setProgress(0.0f);
    std::vector<std::string> archives;
    archives.push_back("PACIFIC.DAT");
    assets.init(archives);
    loader->setProgress(50.0f);
    setPaths("GAMEFLOW.IFF", "OPTIONS.IFF", "CONVDATA.IFF", "CONV.PAK", "..\\..\\DATA\\COCKPITS\\NAVMAP.IFF");
    loadManagers(loader, std::make_unique<PSConvAssetManager>(), std::make_unique<PSSound>());
}

// neowog_r4: AssetManager is a WOGAssetManager for its archives XTRE
void loadWingsOfGlory(Loader *loader) {
    AssetManager &assets = AssetManager::getInstance();
    loader->setProgress(0.0f);
    std::vector<std::string> archives;
    for (const char *archive : kWogArchives) {
        archives.push_back(archive);
    }
    assets.init(archives);
    loader->setProgress(50.0f);
    setPaths("GAMEFLOW.IFF", "WWIOPTS.IFF", "CONVDATA.IFF", "CONV.PAK", "..\\..\\DATA\\COCKPITS\\NAVMAP.IFF");
    assets.optshps_filename = assets.gameflow_root_path + "WWISHPS.PAK";
    assets.optpals_filename = assets.gameflow_root_path + "WWIPALS.PAK";
    assets.acc_filename = assets.txm_filename;
    loadManagers(loader, std::make_unique<WOGConvAssetManager>(), std::make_unique<WOGSound>());
}

} // namespace

// the types of flight, conversation and game flow of the game
void R4DebugGame::registerTypes(Game game) {
    switch (game) {
    case Game::STRIKE_COMMANDER:
        SCNavMap::registerType<SCNavMap>();
        SCStrike::registerType<R4DebugStrike>();
        SCConvPlayer::registerType<SCConvPlayer>();
        SCGameFlow::registerType<R4DebugGameFlow>();
        SCCredit::registerType<SCCredit>();
        SCGameFlow::gensave_filename = "scgsave.tmp";
        SCGameFlow::save_extension = ".SAV";
        break;
    case Game::TACTICAL_OPERATIONS:
        SCNavMap::registerType<SCNavMap>();
        SCStrike::registerType<R4DebugStrike>();
        SCConvPlayer::registerType<TOConvPlayer>();
        SCGameFlow::registerType<R4DebugTOGameFlow>();
        SCCredit::registerType<TOCredit>();
        SCGameFlow::gensave_filename = "togsave.tmp";
        SCGameFlow::save_extension = ".TO1";
        break;
    case Game::PACIFIC_STRIKE:
        SCNavMap::registerType<SCNavMap>();
        SCStrike::registerType<R4DebugPSStrike>();
        SCConvPlayer::registerType<PSConvPlayer>();
        SCGameFlow::registerType<R4DebugPSGameFlow>();
        SCCredit::registerType<SCCredit>();
        break;
    case Game::WINGS_OF_GLORY:
        SCNavMap::registerType<WOGNavMap>();
        SCStrike::registerType<R4DebugWOGStrike>();
        SCConvPlayer::registerType<WOGConvPlayer>();
        SCGameFlow::registerType<R4DebugWOGGameFlow>();
        SCCredit::registerType<SCCredit>();
        break;
    default:
        break;
    }
}

// as DebugGame: one AssetManager emptied by AssetManager::init for each game, a WOGAssetManager for Wings of Glory only; the
// archives and the managers in the thread of the loader, with its bar and its log; the mixer and the renderer made again (they
// keep the music, the palette and the textures of a game)
void R4DebugGame::loadGame(Game game) {
    if (game == this->game_ || game == Game::NONE) {
        return;
    }
    this->closeActivities();
    printf("R4DebugGame: loading %s\n", gameName(game));
#ifdef R4GAME_AUDIO
    RSMixer::setInstance(std::make_unique<R4Mixer>());
#else
    RSMixer::setInstance(std::make_unique<RSMixer>());
#endif
    const bool wings = game == Game::WINGS_OF_GLORY;
    const bool wog_manager = dynamic_cast<WOGAssetManager *>(&AssetManager::getInstance()) != nullptr;
    if (wings && !wog_manager) {
        AssetManager::setInstance(std::make_unique<WOGAssetManager>());
        printf("R4DebugGame: WOGAssetManager for Wings of Glory\n");
    } else if (!wings && wog_manager) {
        AssetManager::setInstance(std::make_unique<AssetManager>());
        printf("R4DebugGame: AssetManager\n");
    }
    AssetManager::getInstance().SetBase("./assets");
    Loader &loader = Loader::getInstance();
    loader.init();
    switch (game) {
    case Game::STRIKE_COMMANDER:
        loader.startLoading(loadStrikeCommander);
        break;
    case Game::TACTICAL_OPERATIONS:
        loader.startLoading(loadTacticalOperations);
        break;
    case Game::PACIFIC_STRIKE:
        loader.startLoading(loadPacificStrike);
        break;
    case Game::WINGS_OF_GLORY:
        loader.startLoading(loadWingsOfGlory);
        break;
    default:
        break;
    }
    while (!loader.isLoadingComplete()) {
        loader.runFrame();
        Screen->refresh();
        SDL_PumpEvents();
    }
    loader.close();
    this->registerTypes(game);
    // the renderer of the program is used for the first game; the next ones have a new one, without the palette, the textures and
    // the models of the game before (R4Renderer keeps them by the addresses of the objects, that a new game can take again)
    if (this->game_ != Game::NONE) {
        SCRenderer::setInstance(std::make_unique<R4Renderer>());
    }
    Config &config = Config::getInstance();
    SCRenderer::getInstance().init(config.getInt("Window", "width", 1200), config.getInt("Window", "height", 800));
    SCMouse::getInstance().init();
    this->game_ = game;
    R4DebugHome *home = new R4DebugHome();
    home->init();
    this->addActivity(home);
    printf("R4DebugGame: %s loaded\n", gameName(game));
}

// DebugGame::loadSCCD and loadPacificConv: a player of debug, no flag
void R4DebugGame::resetState() {
    SCState &state = SCState::getInstance();
    state.Reset();
    if (this->game_ == Game::TACTICAL_OPERATIONS) {
        TOState::getInstance().Reset();
    }
    state.player_callsign = "Debug";
    state.player_name = "Debug Player";
    state.player_firstname = "Debug";
    for (int i = 0; i < 256; i++) {
        state.requierd_flags[i] = false;
    }
    if (this->game_ == Game::PACIFIC_STRIKE) {
        PSState::getInstance().Reset();
        state.current_mission = 1;
    }
}

// the first mission of the game, as "Test mission SC" and loadPacificMISN
void R4DebugGame::startMission() {
    const char *mission = "MISN-1A.IFF";
    if (this->game_ == Game::TACTICAL_OPERATIONS) {
        mission = "MISN-a1.IFF";
    } else if (this->game_ == Game::PACIFIC_STRIKE) {
        mission = "PRLH-M1.IFF";
    } else if (this->game_ == Game::WINGS_OF_GLORY) {
        mission = "MISN-1.IFF";
    }
    this->resetState();
    SCStrike *flight = SCStrike::create();
    flight->init();
    flight->setMission(mission);
    this->addActivity(flight);
    printf("R4DebugGame: %s, mission %s\n", gameName(this->game_), mission);
}

void R4DebugGame::startGameflow() {
    this->resetState();
    SCGameFlow *flow = SCGameFlow::create();
    flow->init();
    this->addActivity(flow);
    printf("R4DebugGame: %s, game flow\n", gameName(this->game_));
}

void R4DebugGame::launchPending() {
    const Launch launch = this->pending_;
    const Game game = this->pending_game_;
    if (launch == Launch::NONE) {
        return;
    }
    this->pending_ = Launch::NONE;
    this->pending_game_ = Game::NONE;
    if (game != this->game_) {
        this->loadGame(game);
    }
    // the activities over the home
    while (activities.size() > 1) {
        IActivity *activity = activities.top();
        activities.pop();
        delete activity;
    }
    R4Renderer *renderer = R4Renderer::current();
    if (renderer != nullptr && renderer->active()) {
        renderer->useArea(nullptr);
    }
    switch (launch) {
    case Launch::MISSION:
        this->startMission();
        break;
    case Launch::GAMEFLOW:
        this->startGameflow();
        break;
    case Launch::OBJECT_VIEWER: {
        R4DebugObjectViewer *viewer = new R4DebugObjectViewer();
        viewer->init();
        this->addActivity(viewer);
        printf("R4DebugGame: %s, object viewer\n", gameName(this->game_));
    } break;
    case Launch::MISSION_VIEWER: {
        R4DebugMissionViewer *viewer = new R4DebugMissionViewer();
        viewer->init();
        this->addActivity(viewer);
        printf("R4DebugGame: %s, mission viewer\n", gameName(this->game_));
    } break;
    case Launch::MIDGAME_EDITOR: {
        R4DebugMidgameEditor *editor = new R4DebugMidgameEditor();
        editor->init();
        this->addActivity(editor);
        printf("R4DebugGame: %s, midgame editor\n", gameName(this->game_));
    } break;
    case Launch::SOUND_PLAYER: {
        R4DebugSoundPlayer *player = new R4DebugSoundPlayer();
        player->init();
        this->addActivity(player);
        printf("R4DebugGame: %s, sound player\n", gameName(this->game_));
    } break;
    default:
        printf("R4DebugGame: home\n");
        break;
    }
}
