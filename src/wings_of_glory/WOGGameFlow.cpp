//
//  WOGGameFlow.cpp
//  libRealSpace

#include "WOGGameFlow.h"
#include "WOGAnimationPlayer.h"
#include "WOGConvPlayer.h"
#include "WOGCredit.h"
#include "WOGKillBoardScene.h"
#include "WOGFileRequester.h"
#include "WOGGameFlowParser.h"
#include "WOGScene.h"
#include "WOGShot.h"

WOGGameFlow::WOGGameFlow() {
    this->initInstructions();
}

WOGGameFlow::~WOGGameFlow() {
}

void WOGGameFlow::init() {
    this->loadArchives();
    this->createMiss();
}

void WOGGameFlow::loadArchives() {
    TreEntry *gameflowIFF = Assets.GetEntryByName(Assets.gameflow_filename);
    TreEntry *optionIFF = Assets.GetEntryByName(Assets.option_filename);
    this->optionParser.InitFromRam(optionIFF->data, optionIFF->size);
    WOGGameFlowParser wogParser;
    wogParser.InitFromRam(gameflowIFF->data, gameflowIFF->size);
    this->gameFlowParser = wogParser;

    TreEntry *optShapEntry = Assets.GetEntryByName(Assets.optshps_filename);
    this->optShps.InitFromRAM("WWISHPS.PAK", optShapEntry->data, optShapEntry->size);
    TreEntry *optPalettesEntry = Assets.GetEntryByName(Assets.optpals_filename);
    this->optPals.InitFromRAM("WWIPALS.PAK", optPalettesEntry->data, optPalettesEntry->size);
    this->efect = nullptr;
    printf("WOG GAMEFLOW: %zu missions dans GAMEFLOW.IFF\n", this->gameFlowParser.game.game.size());
}

void WOGGameFlow::createScen() {
    this->clearSceneZones();
    if (this->gameFlowParser.game.game[this->current_miss]->scen.size() > 0) {
        uint8_t optionScenID = this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen]->info.ID;
        this->retireScene();
        this->scen = new WOGScene(&this->optShps, &this->optPals);
        this->zones = this->scen->init(this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen], this->optionParser.opts[optionScenID], std::bind(&WOGGameFlow::clicked, this, std::placeholders::_1, std::placeholders::_2));
    }
}

bool WOGGameFlow::isMouseInZone(SCZone *zone) {
    Point2D mouse = Mouse.getPosition();
    if (zone->quad != nullptr && isPointInQuad(mouse, zone->quad)) {
        return true;
    }
    return mouse.x > zone->position.x && mouse.x < zone->position.x + zone->dimension.x && mouse.y > zone->position.y && mouse.y < zone->position.y + zone->dimension.y;
}

SCZone *WOGGameFlow::CheckZones(void) {
    for (auto zone : *this->zones) {
        if (!zone->active || !this->isMouseInZone(zone)) {
            continue;
        }
        Mouse.setMode(SCMouse::VISOR);
        this->drawZoneLabel(*zone->label);
        if (Mouse.buttons[MouseButton::LEFT].event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            if (zone->isEnabled()) {
                zone->onAction();
            } else {
                printf("WOG GAMEFLOW: %s, zone sans action\n", zone->label->c_str());
            }
        }
        return zone;
    }
    Mouse.setMode(SCMouse::CURSOR);
    return nullptr;
}

// Screen::showLabel (SCREEN.CPP) : texte centré à la hauteur 175.
void WOGGameFlow::drawZoneLabel(const std::string &label) {
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\OPTFONT.SHP");
    int width = -LABEL_LETTER_GAP;
    for (char letter : label) {
        int letter_width = letter == ' ' ? LABEL_SPACE_WIDTH : frameBuffer->getJustifiedTextWidth(font, std::string(1, letter), 0);
        width += letter_width + LABEL_LETTER_GAP;
    }
    Point2D position = {
        (LABEL_RIGHT - width) / 2,
        LABEL_Y
    };
    for (char letter : label) {
        if (letter != ' ') {
            frameBuffer->printText(font, &position, &letter, 0, 0, 1, 0, 0);
        } else {
            position.x += LABEL_SPACE_WIDTH;
        }
        position.x += LABEL_LETTER_GAP;
    }
}

void WOGGameFlow::autoSave(void) {
    this->saveGame(WOGState::RESUME_FILE);
}

void WOGGameFlow::saveGame(std::string filename) {
    std::vector<GAMEFLOW_SCEN *> &scenes = this->gameFlowParser.game.game[this->current_miss]->scen;
    if (scenes.empty()) {
        printf("WOG GAMEFLOW: mission %d sans ecran, pas de sauvegarde\n", this->current_miss);
        return;
    }
    GameState.current_mission = this->current_miss;
    GameState.current_scene = scenes[this->current_scen]->info.ID;
    WOGGameState.mission_chosen = this->missionToFly != nullptr;
    WOGGameState.save(filename);
}

void WOGGameFlow::openSavedGame() {
    this->loadArchives();
    this->resumeSavedGame();
    this->autoSave();
}

void WOGGameFlow::loadGame(std::string filename) {
    if (!WOGGameState.load(filename)) {
        return;
    }
    this->resumeSavedGame();
    this->autoSave();
}

// Le script d'entrée de la mission n'est pas rejoué : l'écran, la mission choisie et le morceau sont rétablis.
void WOGGameFlow::resumeSavedGame() {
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
    if (WOGGameState.mission_chosen) {
        this->playFlyMission(GameState.mission_flyed);
    }
    this->playSceneMusic();
    printf("WOG GAMEFLOW: reprise, mission %d, ecran %d, vol choisi %s\n", this->current_miss, GameState.current_scene, this->missionToFly != nullptr ? this->missionToFly : "(aucun)");
}

void WOGGameFlow::playSceneMusic() {
    TUNE *tune = this->optionParser.opts[GameState.current_scene]->tune;
    printf("WOG GAMEFLOW: ecran %d, morceau %d\n", GameState.current_scene, tune->ID);
    Mixer.switchBank(0);
    Mixer.playMusic(tune->ID);
}

// writeMission (OPTHANO.CPP) : drapeau 259 posé, la variante « A » de la mission ; un nom déjà complet (8 lettres) reste tel quel.
std::string WOGGameFlow::missionFileToFly() {
    std::string file = this->missionToFly;
    size_t name_length = file.find('.');
    if (WOGGameState.getVariable(FLAG_ALTERNATE_MISSION) != 0 && name_length != FULL_MISSION_NAME) {
        file.insert(name_length, "A");
    }
    printf("WOG GAMEFLOW: mission %s, drapeau %d = %d, fichier %s\n", this->missionToFly, FLAG_ALTERNATE_MISSION, WOGGameState.getVariable(FLAG_ALTERNATE_MISSION), file.c_str());
    return file;
}

void WOGGameFlow::flyMission(uint8_t missionid) {
    WOGGameState.flight_from_gameflow = true;
    VGA.activate();
    VGA.vSync();
    RSScreen::instance().refresh();
    SCStrike *fly = SCStrike::create();
    fly->init();
    fly->player_loadout = false;
    this->player_loadout_pending = false;
    fly->setMission(this->missionFileToFly().c_str());
    this->missionToFly = nullptr;
    fly_mission.push(fly);
    this->next_miss = GameState.mission_id;
}

void WOGGameFlow::playWOGConv(uint16_t convId) {
    WOGConvPlayer *conv = new WOGConvPlayer();
    conv->init();
    conv->SetID(convId);
    this->pending_activities.push(conv);
}

void WOGGameFlow::wogTest(bool result, const char *name) {
    if (this->or_remaining > 0) {
        this->or_result = this->or_result || result;
        this->or_remaining--;
        if (this->or_remaining == 0) {
            this->openTest(this->or_result, "OR_GROUP");
        }
        return;
    }
    this->openTest(result, name);
}

void WOGGameFlow::notPorted(EFCT *instruction, const char *name) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: %s %d, pas encore porte\n", name, instruction->value);
}

void WOGGameFlow::initInstructions() {
    this->instructions.clear();
    this->instructions[WOG_PLAY_CONV] = std::bind(&WOGGameFlow::opPlayConv, this, std::placeholders::_1);
    this->instructions[WOG_PLAY_SCENE] = std::bind(&WOGGameFlow::opPlayScene, this, std::placeholders::_1);
    this->instructions[WOG_PLAY_MIDGAME] = std::bind(&WOGGameFlow::opPlayMidgameWOG, this, std::placeholders::_1);
    this->instructions[WOG_FLY_MISSION_NOW] = std::bind(&WOGGameFlow::opFlym2, this, std::placeholders::_1);
    this->instructions[WOG_NOP_4] = std::bind(&WOGGameFlow::opNop, this, std::placeholders::_1);
    this->instructions[WOG_SELECT_MISSION_5] = std::bind(&WOGGameFlow::opFlym, this, std::placeholders::_1);
    this->instructions[WOG_SET_FLAG] = std::bind(&WOGGameFlow::opSetFlag, this, std::placeholders::_1);
    this->instructions[WOG_CLEAR_FLAG] = std::bind(&WOGGameFlow::opClearFlag, this, std::placeholders::_1);
    this->instructions[WOG_NOP_8] = std::bind(&WOGGameFlow::opNop, this, std::placeholders::_1);
    this->instructions[WOG_IF_NOT_FLAG] = std::bind(&WOGGameFlow::opIfNotGameFlag, this, std::placeholders::_1);
    this->instructions[WOG_IF_FLAG] = std::bind(&WOGGameFlow::opIfGameFlag, this, std::placeholders::_1);
    this->instructions[WOG_QUIT_TO_DOS] = std::bind(&WOGGameFlow::opQuitToDos, this, std::placeholders::_1);
    this->instructions[WOG_SELECT_MISSION] = std::bind(&WOGGameFlow::opFlym, this, std::placeholders::_1);
    this->instructions[WOG_SET_NEXT_MISSION] = std::bind(&WOGGameFlow::opMis2, this, std::placeholders::_1);
    this->instructions[WOG_START_FLIGHT] = std::bind(&WOGGameFlow::opStartFlight, this, std::placeholders::_1);
    this->instructions[WOG_GOTO_NEXT_MISSION] = std::bind(&WOGGameFlow::opGotoNextMission, this, std::placeholders::_1);
    this->instructions[WOG_SAVE_GAME] = std::bind(&WOGGameFlow::opSaveGameWOG, this, std::placeholders::_1);
    this->instructions[WOG_LOAD_GAME] = std::bind(&WOGGameFlow::opLoadGameWOG, this, std::placeholders::_1);
    this->instructions[WOG_TRAVEL] = std::bind(&WOGGameFlow::opTravel, this, std::placeholders::_1);
    this->instructions[WOG_LOOK_AT_KILLBOARD] = std::bind(&WOGGameFlow::opKillBoardWOG, this, std::placeholders::_1);
    this->instructions[WOG_IF_MISSION_ACCEPTED] = std::bind(&WOGGameFlow::opIfMissionAccepted, this, std::placeholders::_1);
    this->instructions[WOG_IF_MISSION_REFUSED] = std::bind(&WOGGameFlow::opIfMissionRefused, this, std::placeholders::_1);
    this->instructions[WOG_NOP_23] = std::bind(&WOGGameFlow::opNop, this, std::placeholders::_1);
    this->instructions[WOG_SET_MUSIC] = std::bind(&WOGGameFlow::opSetMusicWOG, this, std::placeholders::_1);
    this->instructions[WOG_CLEAR_FLAGS_760_764] = std::bind(&WOGGameFlow::opClearFlags760, this, std::placeholders::_1);
    this->instructions[WOG_SHOW_KILL_MARKS] = std::bind(&WOGGameFlow::opNop, this, std::placeholders::_1);
    this->instructions[WOG_CLEAR_SLOT] = std::bind(&WOGGameFlow::opClearSlot, this, std::placeholders::_1);
    this->instructions[WOG_IF_AT_MOST_658] = std::bind(&WOGGameFlow::opIfAtMost658, this, std::placeholders::_1);
    this->instructions[WOG_CLEAR_FLAGS_261_269] = std::bind(&WOGGameFlow::opClearFlags261, this, std::placeholders::_1);
    this->instructions[WOG_ELSE] = std::bind(&WOGGameFlow::opElse, this, std::placeholders::_1);
    this->instructions[WOG_ENDIF] = std::bind(&WOGGameFlow::opEndif, this, std::placeholders::_1);
    this->instructions[WOG_IF_MISSION_SUCCESS] = std::bind(&WOGGameFlow::opIfMissionSuccess, this, std::placeholders::_1);
    this->instructions[WOG_OR_GROUP] = std::bind(&WOGGameFlow::opOrGroupWOG, this, std::placeholders::_1);
    this->instructions[WOG_APPLY_CHANGE] = std::bind(&WOGGameFlow::opApplyChange, this, std::placeholders::_1);
    this->instructions[WOG_IF_NEVER] = std::bind(&WOGGameFlow::opIfNever, this, std::placeholders::_1);
    this->instructions[WOG_LOST_PLANE_WARNING] = std::bind(&WOGGameFlow::opLostPlaneWarning, this, std::placeholders::_1);
    this->instructions[WOG_IF_BYTE_982] = std::bind(&WOGGameFlow::opIfByte982, this, std::placeholders::_1);
    this->instructions[WOG_NOP_38] = std::bind(&WOGGameFlow::opNop, this, std::placeholders::_1);
    this->instructions[WOG_SET_SLOT] = std::bind(&WOGGameFlow::opSetSlot, this, std::placeholders::_1);
    this->instructions[WOG_LOAD_VARIABLE] = std::bind(&WOGGameFlow::opLoadVariable, this, std::placeholders::_1);
    this->instructions[WOG_STORE_VARIABLE] = std::bind(&WOGGameFlow::opStoreVariable, this, std::placeholders::_1);
    this->instructions[WOG_IF_REGISTER_GREATER] = std::bind(&WOGGameFlow::opIfRegisterGreater, this, std::placeholders::_1);
    this->instructions[WOG_IF_REGISTER_EQUAL] = std::bind(&WOGGameFlow::opIfRegisterEqual, this, std::placeholders::_1);
    this->instructions[WOG_IF_REGISTER_LESS] = std::bind(&WOGGameFlow::opIfRegisterLess, this, std::placeholders::_1);
    this->instructions[WOG_LOAD_CONSTANT] = std::bind(&WOGGameFlow::opLoadConstant, this, std::placeholders::_1);
    this->instructions[WOG_SET_SLOT_56] = std::bind(&WOGGameFlow::opSetSlotUnbounded, this, std::placeholders::_1);
    this->instructions[WOG_CLEAR_SLOT_57] = std::bind(&WOGGameFlow::opClearSlotUnbounded, this, std::placeholders::_1);
    this->instructions[WOG_SET_RANK] = std::bind(&WOGGameFlow::opSetRank, this, std::placeholders::_1);
}
void WOGGameFlow::opPlayConv(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: PLAY_CONV %d\n", instruction->value);
    this->playWOGConv(instruction->value);
}

void WOGGameFlow::opPlayScene(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: PLAY_SCENE %d\n", instruction->value);
    this->opScen(instruction);
}

void WOGGameFlow::opPlayMidgameWOG(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: PLAY_MIDGAME %d (registre %d)\n", instruction->value, WOGGameState.work_register);
    this->playWOGMidgame(instruction->value, WOGGameState.work_register);
}

void WOGGameFlow::queueMidgameFile(const std::string &name) {
    WOGAnimationPlayer *midgame = WOGAnimationPlayer::create();
    midgame->init();
    std::string filename = "./assets/" + name;
    if (midgame->loadFile(filename)) {
        this->pending_activities.push(midgame);
        printf("WOG GAMEFLOW: cinematique, fichier %s\n", filename.c_str());
    } else {
        delete midgame;
        printf("WOG GAMEFLOW: cinematique, fichier %s absent\n", filename.c_str());
    }
}

void WOGGameFlow::startMidgameMusic(uint8_t tune) {
    printf("WOG GAMEFLOW: cinematique, morceau %d\n", tune);
    Mixer.switchBank(0);
    Mixer.playMusic(tune);
}

int WOGGameFlow::planeVariant() {
    for (int v = 0; v < 4; v++) {
        if (WOGGameState.getVariable(760 + v) != 0) {
            printf("WOG GAMEFLOW: cinematique, variante %d (variable %d posee)\n", v, 760 + v);
            return v;
        }
    }
    printf("WOG GAMEFLOW: cinematique, variante 4 (variables 760 a 763 nulles)\n");
    return 4;
}

int WOGGameFlow::midgame11Variant() {
    int variant = 6;
    if (WOGGameState.getVariable(760) != 0) {
        variant = 0;
    } else if (WOGGameState.getVariable(761) != 0) {
        variant = WOGGameState.getVariable(271) != 0 ? 2 : 1;
    } else if (WOGGameState.getVariable(762) != 0) {
        variant = 3;
    } else if (WOGGameState.getVariable(763) != 0) {
        variant = 4;
    } else if (WOGGameState.getVariable(764) != 0) {
        variant = 5;
    }
    printf("WOG GAMEFLOW: cinematique 11, variante %d (variables 760 a 764 : %d %d %d %d %d, variable 271 : %d)\n", variant, WOGGameState.getVariable(760), WOGGameState.getVariable(761), WOGGameState.getVariable(762), WOGGameState.getVariable(763), WOGGameState.getVariable(764), WOGGameState.getVariable(271));
    return variant;
}

void WOGGameFlow::queueNewspaper(int16_t page) {
    WOGShot *shot = WOGShot::create();
    shot->init();
    shot->loadArchive("MIDGAM08.PAK");
    shot->loadPalette(0);
    for (size_t entry = 1; entry <= 6; entry++) {
        shot->addImages(entry);
    }
    shot->setHeldImage((size_t)page + 7, 150);
    shot->setTicksPerImage(6);
    shot->setTune(8);
    shot->setFadeOut(true);
    this->pending_activities.push(shot);
}

void WOGGameFlow::queuePlaneImage(const std::string &archive, uint8_t tune, uint32_t ticks) {
    size_t variant = (size_t)this->planeVariant();
    WOGShot *shot = WOGShot::create();
    shot->init();
    shot->loadArchive(archive);
    shot->loadPalette(2 * variant);
    shot->setHeldImage(2 * variant + 1, ticks);
    shot->setTune(tune);
    shot->setFadeIn(true);
    shot->setFadeOut(true);
    this->pending_activities.push(shot);
}

void WOGGameFlow::queuePlaneAnimation() {
    size_t variant = (size_t)this->planeVariant();
    WOGShot *shot = WOGShot::create();
    shot->init();
    shot->loadArchive("MIDGAM12.PAK");
    shot->loadPalette(2 * variant);
    shot->addImages(2 * variant + 1);
    shot->setTicksPerImage(11);
    shot->setTune(0);
    this->pending_activities.push(shot);
}

void WOGGameFlow::queueDeparture() {
    WOGDepartureShot *shot = WOGDepartureShot::create();
    shot->init();
    shot->setVariant(this->midgame11Variant());
    shot->setTicksPerImage(6);
    shot->setTune(0);
    this->pending_activities.push(shot);
}

void WOGGameFlow::playWOGMidgame(uint8_t number, int16_t reg) {
    bool var271 = WOGGameState.getVariable(271) != 0;
    bool captain = WOGGameState.rank == "Captain";
    switch (number) {
    case 1:
        this->queueMidgameFile("WOG_MID_01.IFF");
        break;
    case 2:
        this->queueMidgameFile("WOG_MID_02.IFF");
        break;
    case 3:
        this->startMidgameMusic(13);
        this->playWOGConv(82);
        this->playWOGConv(186);
        this->queueMidgameFile("WOG_MID_03.IFF");
        this->playWOGConv(187);
        break;
    case 4:
        printf("WOG GAMEFLOW: cinematique 4, conversation %d (registre), variable 271 : %d\n", reg, var271 ? 1 : 0);
        this->startMidgameMusic(11);
        this->playWOGConv((uint16_t)reg);
        this->queueMidgameFile(var271 ? "WOG_MID_04_1.IFF" : "WOG_MID_04_0.IFF");
        break;
    case 5:
        this->startMidgameMusic(9);
        this->playWOGConv(189);
        this->queueMidgameFile("WOG_MID_05_A.IFF");
        this->playWOGConv(188);
        this->queueMidgameFile("WOG_MID_05_B.IFF");
        break;
    case 6: {
        uint16_t conv = 191;
        if (var271) {
            conv = captain ? 193 : 194;
        } else {
            conv = captain ? 192 : 191;
        }
        printf("WOG GAMEFLOW: cinematique 6, conversation %d (variable 271 : %d, grade %s)\n", conv, var271 ? 1 : 0, WOGGameState.rank.c_str());
        this->queueMidgameFile("WOG_MID_06_A.IFF");
        this->playWOGConv(conv);
        this->queueMidgameFile("WOG_MID_06_B.IFF");
    } break;
    case 7:
        this->queueMidgameFile("WOG_MID_07.IFF");
        break;
    case 8:
        printf("WOG GAMEFLOW: cinematique 8, page du registre %d\n", reg);
        this->queueNewspaper(reg);
        break;
    case 9:
        this->queuePlaneImage("MIDGAM09.PAK", 5, 150);
        break;
    case 10:
        this->queueMidgameFile("WOG_MID_10_A.IFF");
        this->playWOGConv(190);
        this->queueMidgameFile("WOG_MID_10_B.IFF");
        this->playWOGCredits();
        this->endCampaign();
        this->script_stopped = true;
        break;
    case 11:
        this->queueDeparture();
        break;
    case 12:
        this->queuePlaneAnimation();
        break;
    case 13:
        this->queuePlaneImage("MIDGAM13.PAK", 7, 200);
        break;
    case 14: {
        uint16_t conv = var271 ? 274 : 275;
        printf("WOG GAMEFLOW: cinematique 14, conversation %d (variable 271 : %d)\n", conv, var271 ? 1 : 0);
        this->startMidgameMusic(13);
        this->playWOGConv(conv);
        this->queueMidgameFile("WOG_MID_14.IFF");
    } break;
    default:
        printf("WOG GAMEFLOW: cinematique %d inconnue\n", number);
        break;
    }
}

void WOGGameFlow::opSetFlag(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.setVariable(instruction->value, 1);
}

void WOGGameFlow::opClearFlag(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.setVariable(instruction->value, 0);
}

void WOGGameFlow::opIfNotGameFlag(EFCT *instruction) {
    this->wogTest(WOGGameState.getVariable(instruction->value) == 0, "IF_NOT_FLAG");
}

void WOGGameFlow::opIfGameFlag(EFCT *instruction) {
    this->wogTest(WOGGameState.getVariable(instruction->value) != 0, "IF_FLAG");
}

void WOGGameFlow::opQuitToDos(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: You just chose CMD_quit_to_dos.\n");
}

void WOGGameFlow::opGotoNextMission(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: GOTO_NEXT_MISSION, mission %d\n", GameState.mission_id);
    Mixer.stopMusic();
    uint16_t conv = this->medalConversation();
    if (conv != 0) {
        this->playWOGMidgame(4, (int16_t)conv);
    }
    this->opGo(instruction);
}

// Retour de vol (GameFlow::run et debrief du jeu) : cinématique selon le code de sortie, puis la campagne ou le menu.
void WOGGameFlow::applyMissionReport(void) {
    const MissionReport &report = GameState.mission_report;
    printf("WOG GAMEFLOW: retour de %s, sortie %d\n", report.mission_name.c_str(), report.exit_code);
    if (report.exit_code == WOGState::EXIT_ABORTED) {
        this->loadGame(WOGState::RESUME_FILE);
        return;
    }
    GameState.mission_flyed_success[GameState.mission_flyed] = WOGGameState.getVariable(WOGState::FLAG_MISSION_SUCCESS) != 0;
    WOGGameState.applyKills(report.kills);
    switch (report.exit_code) {
    case WOGState::EXIT_LANDED:
        this->playWOGMidgame(MIDGAME_LANDED, 0);
        break;
    case WOGState::EXIT_FAR_FROM_HOME:
        this->playWOGMidgame(MIDGAME_FAR_FROM_HOME, 0);
        break;
    case WOGState::EXIT_CAPTURED:
        this->playWOGMidgame(MIDGAME_CAPTURED, 0);
        this->endCampaign();
        break;
    case WOGState::EXIT_KILLED:
        this->playWOGMidgame(MIDGAME_KILLED, 0);
        this->playWOGCredits();
        this->endCampaign();
        break;
    case WOGState::EXIT_DISHONOURED:
        this->playWOGMidgame(MIDGAME_DISHONOURED, 0);
        this->playWOGCredits();
        this->endCampaign();
        break;
    case WOGState::EXIT_KILLED_DISHONOURED:
        this->playWOGCredits();
        this->endCampaign();
        break;
    default:
        printf("WOG GAMEFLOW: code de sortie %d sans effet connu\n", report.exit_code);
        break;
    }
}

void WOGGameFlow::playWOGCredits() {
    WOGTitleShot *title = new WOGTitleShot();
    title->init();
    title->setNext(std::bind(&WOGGameFlow::queueCreditPages, this, title));
    this->pending_activities.push(title);
}

void WOGGameFlow::queueCreditPages(WOGTitleShot *title) {
    WOGCredit *credit = new WOGCredit();
    credit->init();
    credit->setTitleImage(title->getScreen(), title->palette);
    this->pending_activities.push(credit);
}

// retour au menu une fois les cinématiques en attente jouées
void WOGGameFlow::endCampaign() {
    printf("WOG GAMEFLOW: fin de la partie, retour au menu\n");
    this->next_miss = 0;
    this->isGameOver = true;
}

uint16_t WOGGameFlow::medalConversation() {
    struct Medal {
        int16_t victories;
        uint16_t variable;
        bool needs_271_clear;
        uint16_t conv;
        uint16_t conv_271;
    };
    const Medal medals[6] = {
        {
            5,
            261,
            true,
            207,
            0
        },
        {
            10,
            262,
            true,
            208,
            0
        },
        {
            15,
            263,
            true,
            209,
            0
        },
        {
            20,
            264,
            true,
            210,
            0
        },
        {
            30,
            266,
            false,
            212,
            211
        },
        {
            60,
            270,
            false,
            214,
            213
        }
    };
    int16_t victories = WOGGameState.slots[0].value;
    bool var271 = WOGGameState.getVariable(271) != 0;
    for (const Medal &medal : medals) {
        if (victories < medal.victories) {
            continue;
        }
        if (WOGGameState.getVariable(medal.variable) != 0) {
            continue;
        }
        if (medal.needs_271_clear && var271) {
            continue;
        }
        WOGGameState.setVariable(medal.variable, 1);
        uint16_t conv = var271 ? medal.conv_271 : medal.conv;
        printf("WOG GAMEFLOW: medaille, %d victoires, variable %d posee, conversation %d (variable 271 : %d)\n", victories, medal.variable, conv, var271 ? 1 : 0);
        return conv;
    }
    printf("WOG GAMEFLOW: pas de medaille, %d victoires\n", victories);
    return 0;
}

void WOGGameFlow::opSaveGameWOG(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGFileRequester *requester = WOGFileRequester::create();
    requester->init();
    requester->open(WOGFileRequester::Mode::SAVE, std::bind(&WOGGameFlow::saveUnderName, this, std::placeholders::_1));
    this->pending_activities.push(requester);
}

void WOGGameFlow::saveUnderName(std::string filename) {
    this->saveGame(filename);
    this->autoSave();
}

void WOGGameFlow::opLoadGameWOG(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGFileRequester *requester = WOGFileRequester::create();
    requester->init();
    requester->open(WOGFileRequester::Mode::LOAD, std::bind(&WOGGameFlow::loadGame, this, std::placeholders::_1));
    this->pending_activities.push(requester);
}

void WOGGameFlow::opTravel(EFCT *instruction) {
    this->notPorted(instruction, "TRAVEL");
}

void WOGGameFlow::opKillBoardWOG(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    uint8_t date = (uint8_t)(instruction->value & 255);
    uint8_t headline = (uint8_t)(instruction->value >> 8);
    this->board_zones = static_cast<WOGScene *>(this->scen)->zoneStates();
    this->retireScene();
    WOGKillBoardScene *board = new WOGKillBoardScene(&this->optShps, &this->optPals);
    board->setPage(this->current_miss, date, headline);
    this->scen = board;
    this->zones = board->init(this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen], nullptr, std::bind(&WOGGameFlow::returnFromKillBoard, this, std::placeholders::_1, std::placeholders::_2));
}

void WOGGameFlow::returnFromKillBoard(std::vector<EFCT *> *script, uint8_t id) {
    this->returnFromScene(script, id);
    static_cast<WOGScene *>(this->scen)->keepZones(this->board_zones);
    printf("WOG GAMEFLOW: retour du tableau des victoires, personnages gardes\n");
}

void WOGGameFlow::opIfMissionAccepted(EFCT *instruction) {
    this->wogTest(WOGGameState.mission_accepted != 0, "IF_MISSION_ACCEPTED");
}

void WOGGameFlow::opIfMissionRefused(EFCT *instruction) {
    this->wogTest(WOGGameState.mission_accepted == 0, "IF_MISSION_REFUSED");
}

void WOGGameFlow::opSetMusicWOG(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: SET_MUSIC %d\n", instruction->value);
    Mixer.switchBank(0);
    Mixer.playMusic(instruction->value);
}

void WOGGameFlow::opClearFlags760(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    for (uint16_t number = 760; number <= 764; number++) {
        WOGGameState.setVariable(number, 0);
    }
}

void WOGGameFlow::opClearSlot(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (instruction->value < WOGState::SLOT_COUNT) {
        WOGGameState.slots[instruction->value].flag = 0;
    }
}

void WOGGameFlow::opIfAtMost658(EFCT *instruction) {
    this->wogTest(instruction->value <= WOGGameState.byte_658, "IF_AT_MOST_658");
}

void WOGGameFlow::opClearFlags261(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    for (uint16_t number = 261; number <= 269; number++) {
        WOGGameState.setVariable(number, 0);
    }
}

void WOGGameFlow::opIfMissionSuccess(EFCT *instruction) {
    this->wogTest(GameState.mission_flyed_success[instruction->value], "IF_MISSION_SUCCESS");
}

void WOGGameFlow::opOrGroupWOG(EFCT *instruction) {
    this->or_remaining = instruction->value;
    this->or_result = false;
}

void WOGGameFlow::opIfNever(EFCT *instruction) {
    this->wogTest(false, "IF_NEVER");
}

void WOGGameFlow::opLostPlaneWarning(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: LOST_PLANE_WARNING\n");
}

void WOGGameFlow::opIfByte982(EFCT *instruction) {
    this->wogTest(WOGGameState.byte_982 != 0, "IF_BYTE_982");
}

void WOGGameFlow::opSetSlot(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (instruction->value < WOGState::SLOT_COUNT) {
        WOGGameState.slots[instruction->value].flag = 1;
    }
}

void WOGGameFlow::opLoadVariable(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.work_register = WOGGameState.getVariable(instruction->value);
}

void WOGGameFlow::opStoreVariable(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.setVariable(instruction->value, WOGGameState.work_register);
}

void WOGGameFlow::opIfRegisterGreater(EFCT *instruction) {
    this->wogTest(WOGGameState.work_register > (int)instruction->value, "IF_REGISTER_GREATER");
}

void WOGGameFlow::opIfRegisterEqual(EFCT *instruction) {
    this->wogTest(WOGGameState.work_register == (int)instruction->value, "IF_REGISTER_EQUAL");
}

void WOGGameFlow::opIfRegisterLess(EFCT *instruction) {
    this->wogTest(WOGGameState.work_register < (int)instruction->value, "IF_REGISTER_LESS");
}

void WOGGameFlow::opLoadConstant(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.work_register = (int16_t)instruction->value;
}

void WOGGameFlow::opSetSlotUnbounded(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (instruction->value < WOGState::SLOT_COUNT) {
        WOGGameState.slots[instruction->value].flag = 1;
    } else {
        printf("WOG GAMEFLOW: SET_SLOT_56 %d hors des 8 enregistrements\n", instruction->value);
    }
}

void WOGGameFlow::opClearSlotUnbounded(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (instruction->value < WOGState::SLOT_COUNT) {
        WOGGameState.slots[instruction->value].flag = 0;
    } else {
        printf("WOG GAMEFLOW: CLEAR_SLOT_57 %d hors des 8 enregistrements\n", instruction->value);
    }
}

void WOGGameFlow::opSetRank(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    switch (instruction->value) {
    case 1:
        WOGGameState.rank = "1st Lt.";
        break;
    case 2:
        WOGGameState.rank = "Captain";
        break;
    case 3:
        WOGGameState.rank = "Major";
        break;
    case 4:
        WOGGameState.rank = "Lt. Colonel";
        break;
    default:
        WOGGameState.rank = "2nd Lt.";
        break;
    }
    printf("WOG GAMEFLOW: SET_RANK %s\n", WOGGameState.rank.c_str());
}
