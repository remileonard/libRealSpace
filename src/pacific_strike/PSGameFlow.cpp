//
//  PSGameFlow.cpp
//  libRealSpace
//

#include "PSGameFlow.h"
#include "PSConvAssetManager.h"
#include "PSSound.h"
#include "PSFileRequester.h"
#include "PSScene.h"
#include "PSKillBoardScene.h"
#include "PSGameFlowParser.h"
#include "PSConvplayer.h"
#include "PSStrike.h"
#include "PSAnimationPlayer.h"
#include "PSShot.h"
#include "PSDossierShot.h"
#include "PSMissionPlanShot.h"
#include "PSStringParser.h"
#include "PSTravelShot.h"

void PSGameFlow::loadData(Loader *loader) {
    AssetManager &assets = AssetManager::getInstance();
    loader->setProgress(0.0f);
    std::vector<std::string> cdTreFiles = {
        "PACIFIC.DAT",
        "SPEECH.DAT"
    };
    assets.init(cdTreFiles);
    loader->setProgress(50.0f);
    assets.setPaths("GAMEFLOW.IFF", "OPTIONS.IFF", "CONVDATA.IFF", "CONV.PAK", "..\\..\\DATA\\COCKPITS\\NAVMAP.IFF");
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
}

PSGameFlow::PSGameFlow() {
    this->initInstructions();
}

PSGameFlow::~PSGameFlow() {
}

// Copie de SCGameFlow::init avec le lecteur de GAMEFLOW.IFF de Pacific Strike.
void PSGameFlow::init() {
    this->loadArchives();
    this->createMiss();
}

void PSGameFlow::loadArchives() {
    TreEntry *gameflowIFF = Assets.GetEntryByName(Assets.gameflow_filename);
    TreEntry *optionIFF = Assets.GetEntryByName(Assets.option_filename);
    this->optionParser.InitFromRam(optionIFF->data, optionIFF->size);
    PSGameFlowParser psParser;
    psParser.InitFromRam(gameflowIFF->data, gameflowIFF->size);
    this->gameFlowParser = psParser;

    TreEntry *optShapEntry = Assets.GetEntryByName(Assets.optshps_filename);
    this->optShps.InitFromRAM("OPTSHPS.PAK", optShapEntry->data, optShapEntry->size);
    TreEntry *optPalettesEntry = Assets.GetEntryByName(Assets.optpals_filename);
    this->optPals.InitFromRAM("OPTPALS.PAK", optPalettesEntry->data, optPalettesEntry->size);
    this->efect = nullptr;
}

void PSGameFlow::playConv(uint16_t convId) {
    SCConvPlayer *conv = new PSConvPlayer();
    conv->init();
    conv->SetID(convId);
    this->pending_activities.push(conv);
}

void PSGameFlow::autoSave(void) {
    this->saveGame(PSState::RESUME_FILE);
}

void PSGameFlow::saveGame(std::string filename) {
    std::vector<GAMEFLOW_SCEN *> &scenes = this->gameFlowParser.game.game[this->current_miss]->scen;
    if (scenes.empty()) {
        printf("PS GAMEFLOW: mission %d sans ecran, pas de sauvegarde\n", this->current_miss);
        return;
    }
    GameState.current_mission = this->current_miss;
    GameState.current_scene = scenes[this->current_scen]->info.ID;
    PSGameState.mission_chosen = this->missionToFly != nullptr;
    PSGameState.save(filename);
    printf("PS GAMEFLOW: sauvegarde %s, mission %d, ecran %d\n", filename.c_str(), GameState.current_mission, GameState.current_scene);
}

void PSGameFlow::openSavedGame() {
    this->loadArchives();
    this->resumeSavedGame();
    this->autoSave();
}

void PSGameFlow::loadGame(std::string filename) {
    if (!PSGameState.load(filename)) {
        return;
    }
    this->resumeSavedGame();
    this->autoSave();
}

void PSGameFlow::resumeSavedGame() {
    this->efect = nullptr;
    this->mission_script_running = false;
    this->current_miss = GameState.current_mission;
    this->current_scen = 0;
    std::vector<GAMEFLOW_SCEN *> &scenes = this->gameFlowParser.game.game[this->current_miss]->scen;
    for (size_t i = 0; i < scenes.size(); i++) {
        if (scenes[i]->info.ID == GameState.current_scene) {
            this->current_scen = (uint8_t)i;
        }
    }
    this->loadMiss();
    if (PSGameState.mission_chosen) {
        this->playFlyMission(GameState.mission_flyed);
    }
    this->playSceneMusic();
    printf("PS GAMEFLOW: reprise, mission %d, ecran %d, vol choisi %s\n", this->current_miss, GameState.current_scene, this->missionToFly != nullptr ? this->missionToFly : "(aucun)");
}

void PSGameFlow::runEffect() {
    SCGameFlow::runEffect();
    if (this->efect != nullptr || !this->fly_mission.empty() || this->next_miss > 0 || this->isGameOver) {
        return;
    }
    this->playSceneMusic();
}

void PSGameFlow::playSceneMusic() {
    std::vector<GAMEFLOW_SCEN *> &scenes = this->gameFlowParser.game.game[this->current_miss]->scen;
    if (scenes.empty()) {
        return;
    }
    GAMEFLOW_SCEN *scene = scenes[this->current_scen];
    printf("PS GAMEFLOW: ecran %d, morceau %d%s\n", scene->info.ID, scene->tune, scene->tune == 255 ? " (aucun, la musique continue)" : "");
    this->setMusic(scene->tune);
}

void PSGameFlow::opSaveGame(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    PSFileRequester *requester = PSFileRequester::create();
    requester->init();
    requester->open(true, std::bind(&PSGameFlow::saveUnderName, this, std::placeholders::_1));
    this->pending_activities.push(requester);
}

void PSGameFlow::saveUnderName(std::string filename) {
    this->saveGame(filename);
    this->autoSave();
}

void PSGameFlow::opLoadGame(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    PSFileRequester *requester = PSFileRequester::create();
    requester->init();
    requester->open(false, std::bind(&PSGameFlow::loadGame, this, std::placeholders::_1));
    this->pending_activities.push(requester);
}

void PSGameFlow::flyMission(uint8_t missionid) {
    this->autoSave();
    SCStrike *fly = SCStrike::create();
    fly->init();
    fly->player_loadout = this->player_loadout_pending;
    this->player_loadout_pending = false;
    fly->setMission(this->missionToFly);
    this->missionToFly = nullptr;
    fly_mission.push(fly);
    this->next_miss = GameState.mission_id;
}

void PSGameFlow::lookAtKillBoard() {
    this->retireScene();
    this->scen = new PSKillBoardScene(&this->optShps, &this->optPals);
    this->zones = this->scen->init(this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen], nullptr, std::bind(&PSGameFlow::returnFromScene, this, std::placeholders::_1, std::placeholders::_2));
}

void PSGameFlow::chargeFlightCosts(void) {
}

void PSGameFlow::applyMissionReport(void) {
    const PSState::FlightReport &report = PSGameState.report;
    PSGameState.clearPlans();
    if (report.exit_code == PSState::EXIT_ABORTED) {
        printf("PS GAMEFLOW: mission %s abandonnee, compte rendu ignore, retour au menu\n", report.mission_name.c_str());
        this->next_miss = 0;
        this->isGameOver = true;
        return;
    }
    PSGameState.applyReport();
    switch (report.exit_code) {
    case PSState::EXIT_LANDED:
        printf("PS GAMEFLOW: retour de %s, mission suivante %d\n", report.mission_name.c_str(), this->next_miss);
        if (this->next_miss != MISSION_AFTER_AIRFIELD) {
            this->playDeckReturn();
        }
        break;
    case PSState::EXIT_RESCUED:
        PSGameState.setFlag(PSState::FLAG_PLAYER_RESCUED, 1);
        printf("PS GAMEFLOW: retour de %s, joueur recupere, drapeau %d pose\n", report.mission_name.c_str(), PSState::FLAG_PLAYER_RESCUED);
        break;
    case PSState::EXIT_KILLED:
        PSGameState.setFlag(PSState::FLAG_PLAYER_KILLED, 1);
        printf("PS GAMEFLOW: retour de %s, joueur tue, drapeau %d pose\n", report.mission_name.c_str(), PSState::FLAG_PLAYER_KILLED);
        break;
    default:
        printf("PS GAMEFLOW: retour de %s, code de sortie %d sans effet connu\n", report.mission_name.c_str(), report.exit_code);
        break;
    }
}

void PSGameFlow::playDeckReturn(void) {
    std::unordered_map<int, std::string> plane_files = {
        {PSLaunchPlan::FLAG_PLANE_F4F, "F4F"},
        {PSLaunchPlan::FLAG_PLANE_SBD, "SBD5"},
        {PSLaunchPlan::FLAG_PLANE_TBD, "TBD"},
        {PSLaunchPlan::FLAG_PLANE_HELLCAT, "HELLCAT"},
        {PSLaunchPlan::FLAG_PLANE_CORSAIR, "CORSAIR"},
        {PSLaunchPlan::FLAG_PLANE_TBF, "TBF"},
        {PSLaunchPlan::FLAG_PLANE_HELLDIVER, "SB2C"}
    };
    std::string plane = "F4F";
    for (auto &file : plane_files) {
        if (PSGameState.getFlag(file.first) != 0) {
            plane = file.second;
        }
    }
    printf("PS GAMEFLOW: retour au hangar, avion %s\n", plane.c_str());
    PSDeckReturnShot *shot = PSDeckReturnShot::create();
    shot->init();
    shot->setPlane(plane);
    this->pending_activities.push(shot);
}

void PSGameFlow::playFuneral(void) {
    PSShot *shot = PSShot::create();
    shot->init();
    shot->loadPalette("..\\..\\DATA\\MIDGAMES\\FUNERAL.PAL", 0);
    shot->loadImages("..\\..\\DATA\\MIDGAMES\\FUNERAL.PAK", 24);
    shot->setTicksPerImage(10);
    shot->addVoice(3, 5);
    shot->addVoice(3, 6);
    this->pending_activities.push(shot);
}

void PSGameFlow::playDeckLaunch(void) {
    TreEntry *stringsEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
    PSStringParser strings;
    strings.InitFromRam(stringsEntry->data, stringsEntry->size);
    PSGameState.launch_plan.prepare(this->missionToFly != nullptr ? this->missionToFly : "", strings);
    PSDeckLaunchShot *shot = PSDeckLaunchShot::create();
    shot->init();
    shot->setAircraft(PSGameState.launch_plan.aircraft);
    this->pending_activities.push(shot);
}

void PSGameFlow::playTravel(int map_id) {
    TreEntry *stringsEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
    PSStringParser strings;
    strings.InitFromRam(stringsEntry->data, stringsEntry->size);
    TreEntry *mapsEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "MAPDATA.IFF");
    PSMapDataParser maps;
    maps.InitFromRam(mapsEntry->data, mapsEntry->size);
    const std::string &place = strings.places[PSGameState.getFlag(VAR_PLACE)];
    const std::string &month = strings.months[PSGameState.getFlag(VAR_MONTH)];
    std::string date = month + " " + std::to_string(PSGameState.getFlag(VAR_DAY)) + ", 19" + std::to_string(PSGameState.getFlag(VAR_YEAR));
    const PSMapDataParser::RouteMap *route = maps.getMap(map_id);
    printf("PS GAMEFLOW: TRAVEL %d, depart de %s, %s, carte %s\n", map_id, place.c_str(), date.c_str(), route != nullptr ? "presente" : "absente");
    this->travel_skipped = false;
    PSDepartureShot *departure = PSDepartureShot::create();
    departure->init();
    departure->setTexts(place, date);
    departure->setSkipFlag(&this->travel_skipped);
    this->pending_activities.push(departure);
    if (route != nullptr) {
        PSRouteMapShot *map = PSRouteMapShot::create();
        map->init();
        map->setRoute(*route);
        map->setSkipFlag(&this->travel_skipped);
        this->pending_activities.push(map);
    }
    PSArrivalShot *arrival = PSArrivalShot::create();
    arrival->init();
    arrival->setSkipFlag(&this->travel_skipped);
    this->pending_activities.push(arrival);
}

// Table de Gameflow_RunScript_604D4 (§ 3.3). 27, 28, 33 et 39 sont des erreurs dans le jeu : absentes de la table.
void PSGameFlow::initInstructions() {
    this->instructions.clear();
    this->instructions[EFECT_OPT_CONV] = std::bind(&PSGameFlow::opConv, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_SCEN] = std::bind(&PSGameFlow::opPlayScene, this, std::placeholders::_1);
    this->instructions[PS_PLAY_ENDING] = std::bind(&PSGameFlow::opPlayEnding, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_FLYM2] = std::bind(&PSGameFlow::opFlym2, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_NOP_4] = std::bind(&PSGameFlow::opNop, this, std::placeholders::_1);
    this->instructions[PS_CAMPAIGN_RESULT] = std::bind(&PSGameFlow::opCampaignResult, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_SETFLAG_TRUE] = std::bind(&PSGameFlow::opSetFlag, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_SETFLAG_FALSE] = std::bind(&PSGameFlow::opClearFlag, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_SHOT] = std::bind(&PSGameFlow::opShot, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_IF_NOT_FLAG] = std::bind(&PSGameFlow::opIfNotGameFlag, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_IF_FLAG] = std::bind(&PSGameFlow::opIfGameFlag, this, std::placeholders::_1);
    this->instructions[PS_RETURN_TO_MENU] = std::bind(&PSGameFlow::opReturnToMenu, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_FLYM] = std::bind(&PSGameFlow::opFlym, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_MIS2] = std::bind(&PSGameFlow::opMis2, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_START_FLIGHT] = std::bind(&PSGameFlow::opStartFlight, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_GO] = std::bind(&PSGameFlow::opGotoNextMission, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_SAVE_GAME] = std::bind(&PSGameFlow::opSaveGame, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_LOAD_GAME] = std::bind(&PSGameFlow::opLoadGame, this, std::placeholders::_1);
    this->instructions[PS_TRAVEL] = std::bind(&PSGameFlow::opTravel, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_LOOK_AT_KILLBOARD] = std::bind(&PSGameFlow::opLookAtKillboard, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_MISS_ACCEPTED] = std::bind(&PSGameFlow::opMissAccepted, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_MISS_REJECTED] = std::bind(&PSGameFlow::opMissRejected, this, std::placeholders::_1);
    this->instructions[PS_LAUNCH_MISSION] = std::bind(&PSGameFlow::opLaunchMission, this, std::placeholders::_1);
    this->instructions[PS_MEDIT_SCREEN] = std::bind(&PSGameFlow::opMeditScreen, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_SET_MUSIC] = std::bind(&PSGameFlow::opSetMusic, this, std::placeholders::_1);
    this->instructions[PS_SET_SCENE] = std::bind(&PSGameFlow::opSetScene, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_SHOW_KILL_MARKS] = std::bind(&PSGameFlow::opNop, this, std::placeholders::_1);
    this->instructions[PS_SHOW_DOSSIER] = std::bind(&PSGameFlow::opShowDossier, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_MISS_ELSE] = std::bind(&PSGameFlow::opElse, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_MISS_ENDIF] = std::bind(&PSGameFlow::opEndif, this, std::placeholders::_1);
    this->instructions[EFFCT_OPT_IF_MISS_SUCCESS] = std::bind(&PSGameFlow::opIfMissSuccess, this, std::placeholders::_1);
    this->instructions[EFECT_OPT_APPLY_CHANGE] = std::bind(&PSGameFlow::opApplyChange, this, std::placeholders::_1);
    this->instructions[PS_SET_VARIABLE] = std::bind(&PSGameFlow::opSetVariable, this, std::placeholders::_1);
    this->instructions[PS_SET_DATE] = std::bind(&PSGameFlow::opSetDate, this, std::placeholders::_1);
    this->instructions[PS_ADVANCE_MONTHS] = std::bind(&PSGameFlow::opAdvanceMonths, this, std::placeholders::_1);
    this->instructions[PS_SET_BYTE_1382] = std::bind(&PSGameFlow::opSetByte1382, this, std::placeholders::_1);
    this->instructions[PS_SAVE_MISSION_INDEX] = std::bind(&PSGameFlow::opSaveMissionIndex, this, std::placeholders::_1);
    this->instructions[PS_RESTORE_MISSION_INDEX] = std::bind(&PSGameFlow::opRestoreMissionIndex, this, std::placeholders::_1);
}

// Copie de SCGameFlow::createScen : écran de Pacific Strike (PSScene).
void PSGameFlow::createScen() {
    this->clearSceneZones();
    if (this->gameFlowParser.game.game[this->current_miss]->scen.size() > 0) {
        uint8_t optionScenID = this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen]->info.ID;
        this->retireScene();
        this->scen = new PSScene(&this->optShps, &this->optPals);
        this->zones = this->scen->init(this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen], this->optionParser.opts[optionScenID], std::bind(&PSGameFlow::clicked, this, std::placeholders::_1, std::placeholders::_2));
    }
}

// PLAY_SCENE (1) : scène n, puis arrêt du script.
void PSGameFlow::opPlayScene(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    this->opScen(instruction);
    this->script_stopped = true;
}

// PLAY_ENDING (2) : Gameflow_PlayEndingOrFuneral_C798D. n de 1 à 5 : fin n (Gameflow_PlayEndText_E3517), fichier
// PS_ENDING_n.IFF (strike_commander_re/analysis/pacific/PACIFIC_CINEMATIQUES.md § 12 et § 13).
void PSGameFlow::opPlayEnding(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (instruction->value < 1 || instruction->value > 5) {
        printf("PS GAMEFLOW: PLAY_ENDING %d, funerailles\n", instruction->value);
        this->playFuneral();
        return;
    }
    PSAnimationPlayer *ending = PSAnimationPlayer::create();
    ending->init();
    std::string filename = "./assets/PS_ENDING_" + std::to_string(instruction->value) + ".IFF";
    if (ending->loadFile(filename)) {
        this->pending_activities.push(ending);
    } else {
        delete ending;
    }
}

static const std::vector<uint16_t> PHASE_1_VARIABLES = {
    170,
    171,
    172,
    173,
    174,
    175,
    176
};
static const std::vector<uint16_t> PHASE_1_LIMIT_VARIABLES = {
    186,
    187,
    188,
    191
};
static const std::vector<uint16_t> PHASE_2_FLAGS = {
    412,
    413,
    414,
    415,
    416,
    417
};
static const std::vector<uint16_t> PHASE_3_FLAGS = {
    418,
    419
};
static const std::vector<uint16_t> PHASE_5_FIRST_FLAGS = {
    424,
    425,
    426
};
static const std::vector<uint16_t> WON_PHASE_FLAGS = {
    PSState::FLAG_PHASE_1_WON,
    PSState::FLAG_PHASE_2_WON,
    PSState::FLAG_PHASE_3_WON,
    PSState::FLAG_PHASE_4_WON,
    PSState::FLAG_PHASE_5_WON
};

int PSGameFlow::countSet(const std::vector<uint16_t> &numbers) {
    int count = 0;
    for (uint16_t number : numbers) {
        if (PSGameState.getFlag(number) != 0) {
            count++;
        }
    }
    return count;
}

int PSGameFlow::countUnset(const std::vector<uint16_t> &numbers) {
    return (int)numbers.size() - this->countSet(numbers);
}

void PSGameFlow::closePhase(bool won, uint16_t phase_flag) {
    uint16_t flag = won ? phase_flag : (uint16_t)PSState::FLAG_PHASE_LOST;
    PSGameState.setFlag(flag, 1);
    printf("PS GAMEFLOW: CAMPAIGN_RESULT, mission %d, phase %s, drapeau %d pose\n", this->current_miss, won ? "gagnee" : "perdue", flag);
}

void PSGameFlow::opCampaignResult(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    int mission = this->current_miss;
    if (mission <= 11) {
        int left = this->countUnset(PHASE_1_VARIABLES);
        int limit = this->countUnset(PHASE_1_LIMIT_VARIABLES) + PSGameState.getFlag(408) + 1;
        printf("PS GAMEFLOW: CAMPAIGN_RESULT, variables 170 a 176 a zero %d, limite %d\n", left, limit);
        this->closePhase(left <= limit, PSState::FLAG_PHASE_1_WON);
    } else if (mission <= 17) {
        int successes = this->countSet(PHASE_2_FLAGS);
        printf("PS GAMEFLOW: CAMPAIGN_RESULT, missions reussies %d sur 6, 5 demandees\n", successes);
        this->closePhase(successes >= 5, PSState::FLAG_PHASE_2_WON);
    } else if (mission <= 19) {
        this->closePhase(this->countSet(PHASE_3_FLAGS) > 0, PSState::FLAG_PHASE_3_WON);
    } else if (mission <= 23) {
        this->closePhase(PSGameState.getFlag(423) != 0, PSState::FLAG_PHASE_4_WON);
    } else if (mission <= 27) {
        this->closePhase(this->countSet(PHASE_5_FIRST_FLAGS) > 0 && PSGameState.getFlag(427) != 0, PSState::FLAG_PHASE_5_WON);
    }
    PSGameState.setFlag(PSState::FLAG_CAMPAIGN_UNDER_4_PHASES, 0);
    PSGameState.setFlag(PSState::FLAG_CAMPAIGN_4_PHASES, 0);
    int phases = this->countSet(WON_PHASE_FLAGS);
    if (phases < 4) {
        PSGameState.setFlag(PSState::FLAG_CAMPAIGN_UNDER_4_PHASES, 1);
    } else if (phases == 4) {
        PSGameState.setFlag(PSState::FLAG_CAMPAIGN_4_PHASES, 1);
    }
    printf("PS GAMEFLOW: CAMPAIGN_RESULT, %d phases gagnees sur 5\n", phases);
}

// SET_FLAG (6) : GameVar_SetFlag_5646D.
void PSGameFlow::opSetFlag(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    PSGameState.setFlag(instruction->value, 1);
    printf("PS GAMEFLOW: SET_FLAG %d\n", instruction->value);
}

// CLEAR_FLAG (7) : GameVar_ClearFlag_56520.
void PSGameFlow::opClearFlag(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    PSGameState.setFlag(instruction->value, 0);
    printf("PS GAMEFLOW: CLEAR_FLAG %d\n", instruction->value);
}

// IF_NOT_FLAG (9) : réussit si GameVar_Get_56414(n) = 0.
void PSGameFlow::opIfNotGameFlag(EFCT *instruction) {
    this->openTest(PSGameState.getFlag(instruction->value) == 0, "IF_NOT_FLAG");
}

// IF_FLAG (10) : réussit si GameVar_Get_56414(n) != 0.
void PSGameFlow::opIfGameFlag(EFCT *instruction) {
    this->openTest(PSGameState.getFlag(instruction->value) != 0, "IF_FLAG");
}

// RETURN_TO_MENU (11) : [partie+1254] = 0 et arrêt du script.
void PSGameFlow::opReturnToMenu(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("PS GAMEFLOW: RETURN_TO_MENU\n");
    this->script_stopped = true;
    this->next_miss = 0;
    this->isGameOver = true;
}

// GOTO_NEXT_MISSION (15) : passage à la mission suivante et arrêt du script.
void PSGameFlow::opGotoNextMission(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    this->opGo(instruction);
    this->script_stopped = true;
}

// TRAVEL (18) : Gameflow_Travel_D3E8B (départ, carte, arrivée).
void PSGameFlow::opTravel(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    this->playTravel(instruction->value);
}

// LAUNCH_MISSION (22) : Gameflow_LaunchMission_CAD9D ; compté comme un test pendant un saut.
void PSGameFlow::opLaunchMission(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        this->openTest(false, "LAUNCH_MISSION");
        return;
    }
    printf("PS GAMEFLOW: LAUNCH_MISSION, mission %s\n", this->missionToFly != nullptr ? this->missionToFly : "(aucune)");
    this->playDeckLaunch();
    this->openTest(true, "LAUNCH_MISSION");
}

// MEDIT_SCREEN (23) : Gameflow_MeditScreen_E3D9D.
void PSGameFlow::opMeditScreen(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (this->missionToFly == nullptr) {
        printf("PS GAMEFLOW: MEDIT_SCREEN, aucune mission choisie\n");
        return;
    }
    printf("PS GAMEFLOW: MEDIT_SCREEN, mission %s\n", this->missionToFly);
    PSMissionPlanShot *screen = PSMissionPlanShot::create();
    screen->init();
    screen->setMission(this->missionToFly);
    this->pending_activities.push(screen);
}

// SET_SCENE (25) : scène n, sans arrêt du script.
void PSGameFlow::opSetScene(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    this->opScen(instruction);
}

// SHOW_DOSSIER (29) : Gameflow_ShowDossier_D3F00, page n de DOSSIER.PAK (PSDossierShot).
void PSGameFlow::opShowDossier(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    PSDossierShot *dossier = PSDossierShot::create();
    dossier->init();
    dossier->setPage(instruction->value);
    this->pending_activities.push(dossier);
}

// SET_VARIABLE (35) : GameVar_Set_564BB(a, b), a = octet bas, b = octet haut de l'argument.
void PSGameFlow::opSetVariable(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    uint16_t number = instruction->value & 0xFF;
    int16_t value = (int16_t)(instruction->value >> 8);
    PSGameState.setFlag(number, value);
    printf("PS GAMEFLOW: SET_VARIABLE %d = %d\n", number, value);
}

void PSGameFlow::setDate(int total_months) {
    int year = total_months / 12;
    int month = total_months - year * 12;
    PSGameState.setFlag(VAR_MONTH, (int16_t)month);
    PSGameState.setFlag(VAR_YEAR, (int16_t)year);
    printf("PS GAMEFLOW: date, mois %d, annee %d\n", month, year);
}

// SET_DATE (36) : t = année b x 12 + mois a, puis drapeaux 401 à 400 + mission courante (rang pair : + 2 si non posé ;
// rang impair : - 1 si posé ; rang compté à partir de 0), variables 170 à 182 soustraites, 185 à 194 ajoutées deux
// fois ; t au moins date courante + 1 mois (§ 3.4).
void PSGameFlow::opSetDate(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    int month = instruction->value & 0xFF;
    int year = instruction->value >> 8;
    int total = year * 12 + month;
    for (int rank = 0; rank < this->current_miss; rank++) {
        bool set = PSGameState.getFlag((uint16_t)(401 + rank)) != 0;
        if (rank % 2 == 0 && !set) {
            total += 2;
        } else if (rank % 2 == 1 && set) {
            total -= 1;
        }
    }
    for (uint16_t number = 170; number <= 182; number++) {
        total -= PSGameState.getFlag(number);
    }
    for (uint16_t number = 185; number <= 194; number++) {
        total += 2 * PSGameState.getFlag(number);
    }
    int current = PSGameState.getFlag(VAR_YEAR) * 12 + PSGameState.getFlag(VAR_MONTH);
    if (total < current + 1) {
        total = current + 1;
    }
    printf("PS GAMEFLOW: SET_DATE mois %d annee %d\n", month, year);
    this->setDate(total);
}

// ADVANCE_MONTHS (37) : date + n mois.
void PSGameFlow::opAdvanceMonths(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    int total = PSGameState.getFlag(VAR_YEAR) * 12 + PSGameState.getFlag(VAR_MONTH) + instruction->value;
    printf("PS GAMEFLOW: ADVANCE_MONTHS %d\n", instruction->value);
    this->setDate(total);
}

// SET_BYTE_1382 (38) : [partie+1382] = n ; rôle non établi.
void PSGameFlow::opSetByte1382(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    PSGameState.byte_1382 = (uint8_t)instruction->value;
    printf("PS GAMEFLOW: SET_BYTE_1382 %d\n", instruction->value);
}

// SAVE_MISSION_INDEX (40) : variable 130 = mission courante.
void PSGameFlow::opSaveMissionIndex(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    PSGameState.setFlag(VAR_SAVED_MISSION, (int16_t)this->current_miss);
    printf("PS GAMEFLOW: SAVE_MISSION_INDEX %d\n", this->current_miss);
}

// RESTORE_MISSION_INDEX (41) : mission courante = variable 130.
void PSGameFlow::opRestoreMissionIndex(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    this->current_miss = (uint8_t)PSGameState.getFlag(VAR_SAVED_MISSION);
    printf("PS GAMEFLOW: RESTORE_MISSION_INDEX %d\n", this->current_miss);
}
