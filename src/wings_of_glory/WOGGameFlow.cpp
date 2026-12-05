//
//  WOGGameFlow.cpp
//  libRealSpace
//
//  Déroulement de la campagne de Wings of Glory (Gameflow_RunScript_A9C9, README.md § 4.3, IMPL_WOG_DEROULEMENT.md).
//
#include "WOGGameFlow.h"
#include "WOGConvPlayer.h"
#include "WOGGameFlowParser.h"
#include "WOGScene.h"

WOGGameFlow::WOGGameFlow() {
    this->initInstructions();
}

WOGGameFlow::~WOGGameFlow() {
}

// Copie de SCGameFlow::init avec le lecteur de GAMEFLOW.IFF de Wings of Glory (WOGGameFlowParser). Les fichiers sont
// ceux d'AssetManager : GAMEFLOW.IFF, WWIOPTS.IFF, WWISHPS.PAK et WWIPALS.PAK.
void WOGGameFlow::init() {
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
    this->createMiss();
}

// Copie de SCGameFlow::createScen : écran de Wings of Glory (WOGScene).
void WOGGameFlow::createScen() {
    if (this->zones != nullptr) {
        this->zones->clear();
    }
    if (this->gameFlowParser.game.game[this->current_miss]->scen.size() > 0) {
        uint8_t optionScenID = this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen]->info.ID;
        this->scen = new WOGScene(&this->optShps, &this->optPals);
        this->zones = this->scen->init(this->gameFlowParser.game.game[this->current_miss]->scen[this->current_scen], this->optionParser.opts[optionScenID], std::bind(&WOGGameFlow::clicked, this, std::placeholders::_1, std::placeholders::_2));
    }
}

// Copie de SCGameFlow::flyMission ; SCStrike::create rend le vol enregistré (WOGStrike, ou R4WOGStrike pour
// neowog_r4). Dans le jeu, WINGS_OF.EXE écrit op2misn.iff et se termine ; GLORY.EXE fait le vol.
void WOGGameFlow::flyMission(uint8_t missionid) {
    WOGGameState.flight_from_gameflow = true;
    SCStrike *fly = SCStrike::create();
    fly->init();
    fly->player_loadout = false;
    this->player_loadout_pending = false;
    fly->setMission(this->missionToFly);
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

// Table de Gameflow_RunScript_A9C9 (cmp bx, 3Ah / jmp cs:off_AED6[bx]). 22, 39 à 43 et 45 à 49 sont des erreurs dans
// le jeu : absentes de la table. ELSE (30), ENDIF (31) et OR_GROUP (33) sont traités par le jeu avant la table.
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

// PLAY_CONV (0) : Gameflow_PlayConversation_6719B → Conv_PlayScript_14F62, entrée n de GAMEFLOW\CONV.PAK.
void WOGGameFlow::opPlayConv(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: PLAY_CONV %d\n", instruction->value);
    this->playWOGConv(instruction->value);
}

// PLAY_SCENE (1) : scène [partie+271] = n, puis arrêt du script ([partie+247] = 1).
void WOGGameFlow::opPlayScene(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: PLAY_SCENE %d\n", instruction->value);
    this->opScen(instruction);
    this->script_stopped = true;
}

// PLAY_MIDGAME (2) : Gameflow_PlayMidgame_6741E(n, registre) : n = 1 à 14, MIDGAMnn.PAK (14 rejoue MIDGAM03) ;
// 15, le générique. Cinématiques de Wings of Glory pas encore portées.
void WOGGameFlow::opPlayMidgameWOG(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: PLAY_MIDGAME %d (registre %d), cinematique pas encore portee\n", instruction->value, WOGGameState.work_register);
}

// SET_FLAG (6) : GameVar_SetFlag_A455(n).
void WOGGameFlow::opSetFlag(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.setVariable(instruction->value, 1);
}

// CLEAR_FLAG (7) : GameVar_Clear_A4F0(n).
void WOGGameFlow::opClearFlag(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.setVariable(instruction->value, 0);
}

// IF_NOT_FLAG (9) : réussit si la variable n vaut 0.
void WOGGameFlow::opIfNotGameFlag(EFCT *instruction) {
    this->wogTest(WOGGameState.getVariable(instruction->value) == 0, "IF_NOT_FLAG");
}

// IF_FLAG (10) : réussit si la variable n ne vaut pas 0.
void WOGGameFlow::opIfGameFlag(EFCT *instruction) {
    this->wogTest(WOGGameState.getVariable(instruction->value) != 0, "IF_FLAG");
}

// QUIT_TO_DOS (11) : le jeu affiche « You just chose CMD_quit_to_dos. » (sub_9D78).
void WOGGameFlow::opQuitToDos(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: You just chose CMD_quit_to_dos.\n");
}

// GOTO_NEXT_MISSION (15) : sub_13C38(0) ; si sub_D20A rend une valeur, Gameflow_PlayMidgame_6741E(4, cette valeur)
// (pas porté) ; [partie+252] = 2 : passage à la mission [partie+270] (SET_NEXT_MISSION).
void WOGGameFlow::opGotoNextMission(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: GOTO_NEXT_MISSION, mission %d\n", GameState.mission_id);
    this->opGo(instruction);
}

// SAVE_GAME (16) : choix d'un fichier (sub_BA82), sauvegarde dans saved\ puis gensave.tmp (sub_BBDF). Format des
// sauvegardes de Wings of Glory non lu : pas porté.
void WOGGameFlow::opSaveGameWOG(EFCT *instruction) {
    this->notPorted(instruction, "SAVE_GAME");
}

// LOAD_GAME (17) : choix d'un fichier (sub_BE70), puis [partie+252] = 3. Pas porté.
void WOGGameFlow::opLoadGameWOG(EFCT *instruction) {
    this->notPorted(instruction, "LOAD_GAME");
}

// TRAVEL (18) : Gameflow_Map_D51A(n) (chunks MAPS, INFO, WRLD, DATA, SPED). Pas porté.
void WOGGameFlow::opTravel(EFCT *instruction) {
    this->notPorted(instruction, "TRAVEL");
}

// LOOK_AT_KILLBOARD (19) : Gameflow_KillBoard_C6D9(a, b), a et b = octets du mot. Pas porté.
void WOGGameFlow::opKillBoardWOG(EFCT *instruction) {
    this->notPorted(instruction, "LOOK_AT_KILLBOARD");
}

// IF_MISSION_ACCEPTED (20) : réussit si [partie+874] ≠ 0.
void WOGGameFlow::opIfMissionAccepted(EFCT *instruction) {
    this->wogTest(WOGGameState.mission_accepted != 0, "IF_MISSION_ACCEPTED");
}

// IF_MISSION_REFUSED (21) : réussit si [partie+874] = 0.
void WOGGameFlow::opIfMissionRefused(EFCT *instruction) {
    this->wogTest(WOGGameState.mission_accepted == 0, "IF_MISSION_REFUSED");
}

// SET_MUSIC (24) : Music_LoadTune_13AF4(n), le morceau n de MIDGAMES\AMUSIC.PAK (banque 0 de RSMixer, celle du menu
// principal), puis lancement (sub_13BB6).
void WOGGameFlow::opSetMusicWOG(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: SET_MUSIC %d\n", instruction->value);
    Mixer.switchBank(0);
    Mixer.playMusic(instruction->value);
}

// CLEAR_FLAGS_760_764 (25) : sub_D17C, variables 760 à 764 mises à 0.
void WOGGameFlow::opClearFlags760(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    for (uint16_t number = 760; number <= 764; number++) {
        WOGGameState.setVariable(number, 0);
    }
}

// CLEAR_SLOT (27) : si n < 8, mot [partie+690+26×n] = 0.
void WOGGameFlow::opClearSlot(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (instruction->value < WOGState::SLOT_COUNT) {
        WOGGameState.slots[instruction->value].flag = 0;
    }
}

// IF_AT_MOST_658 (28) : réussit si n ≤ [partie+658].
void WOGGameFlow::opIfAtMost658(EFCT *instruction) {
    this->wogTest(instruction->value <= WOGGameState.byte_658, "IF_AT_MOST_658");
}

// CLEAR_FLAGS_261_269 (29) : sub_D1B1, variables 261 à 269 mises à 0.
void WOGGameFlow::opClearFlags261(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    for (uint16_t number = 261; number <= 269; number++) {
        WOGGameState.setVariable(number, 0);
    }
}

// IF_MISSION_SUCCESS (32) : réussit si l'octet [partie+540+n] vaut 1. Dans le jeu, misn2op.iff le remplit au retour
// du vol (Gameflow_ReadMisn2Op_67CD9) ; ici, le compte rendu de la mission de libRealSpace, rangé par
// SCGameFlow::applyMissionReport dans SCState::mission_flyed_success.
void WOGGameFlow::opIfMissionSuccess(EFCT *instruction) {
    this->wogTest(GameState.mission_flyed_success[instruction->value], "IF_MISSION_SUCCESS");
}

// OR_GROUP (33) : les n tests qui suivent forment un « ou » (README.md § 4.3) ; un seul niveau est ouvert, après le
// dernier test du groupe.
void WOGGameFlow::opOrGroupWOG(EFCT *instruction) {
    this->or_remaining = instruction->value;
    this->or_result = false;
}

// IF_NEVER (35) : échoue toujours.
void WOGGameFlow::opIfNever(EFCT *instruction) {
    this->wogTest(false, "IF_NEVER");
}

// LOST_PLANE_WARNING (36) : si [partie+253] ≠ 0, message « CMD_lost_plane_warning » (sub_9D78).
void WOGGameFlow::opLostPlaneWarning(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    printf("WOG GAMEFLOW: LOST_PLANE_WARNING\n");
}

// IF_BYTE_982 (37) : réussit si [partie+982] ≠ 0.
void WOGGameFlow::opIfByte982(EFCT *instruction) {
    this->wogTest(WOGGameState.byte_982 != 0, "IF_BYTE_982");
}

// SET_SLOT (44) : si n < 8, mot [partie+690+26×n] = 1.
void WOGGameFlow::opSetSlot(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    if (instruction->value < WOGState::SLOT_COUNT) {
        WOGGameState.slots[instruction->value].flag = 1;
    }
}

// LOAD_VARIABLE (50) : registre = variable n.
void WOGGameFlow::opLoadVariable(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.work_register = WOGGameState.getVariable(instruction->value);
}

// STORE_VARIABLE (51) : variable n = registre.
void WOGGameFlow::opStoreVariable(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.setVariable(instruction->value, WOGGameState.work_register);
}

// IF_REGISTER_GREATER (52) : réussit si registre > n.
void WOGGameFlow::opIfRegisterGreater(EFCT *instruction) {
    this->wogTest(WOGGameState.work_register > (int)instruction->value, "IF_REGISTER_GREATER");
}

// IF_REGISTER_EQUAL (53) : réussit si registre = n.
void WOGGameFlow::opIfRegisterEqual(EFCT *instruction) {
    this->wogTest(WOGGameState.work_register == (int)instruction->value, "IF_REGISTER_EQUAL");
}

// IF_REGISTER_LESS (54) : réussit si registre < n.
void WOGGameFlow::opIfRegisterLess(EFCT *instruction) {
    this->wogTest(WOGGameState.work_register < (int)instruction->value, "IF_REGISTER_LESS");
}

// LOAD_CONSTANT (55) : registre = n.
void WOGGameFlow::opLoadConstant(EFCT *instruction) {
    if (!this->scriptExecuting()) {
        return;
    }
    WOGGameState.work_register = (int16_t)instruction->value;
}

// SET_SLOT_56 (56) : mot [partie+690+26×n] = 1, sans borne dans le jeu (n ≥ 8 écrirait au-delà des 8 enregistrements :
// ignoré ici).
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

// CLEAR_SLOT_57 (57) : mot [partie+690+26×n] = 0, sans borne dans le jeu.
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

// SET_RANK (58) : texte du grade en [partie+965].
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
