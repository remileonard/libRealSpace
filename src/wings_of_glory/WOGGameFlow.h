//
//  WOGGameFlow.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGState.h"

class WOGTitleShot;

class WOGGameFlow : public virtual SCGameFlow {
public:
    void autoSave(void) override;
    void saveGame(std::string filename) override;
    void loadGame(std::string filename) override;
    // Ouvre le déroulement sur la partie déjà lue par WOGState::load.
    void openSavedGame();
    enum WOGGameflowCommand : uint8_t {
        WOG_PLAY_CONV = 0,
        WOG_PLAY_SCENE = 1,
        WOG_PLAY_MIDGAME = 2,
        WOG_FLY_MISSION_NOW = 3,
        WOG_NOP_4 = 4,
        WOG_SELECT_MISSION_5 = 5,
        WOG_SET_FLAG = 6,
        WOG_CLEAR_FLAG = 7,
        WOG_NOP_8 = 8,
        WOG_IF_NOT_FLAG = 9,
        WOG_IF_FLAG = 10,
        WOG_QUIT_TO_DOS = 11,
        WOG_SELECT_MISSION = 12,
        WOG_SET_NEXT_MISSION = 13,
        WOG_START_FLIGHT = 14,
        WOG_GOTO_NEXT_MISSION = 15,
        WOG_SAVE_GAME = 16,
        WOG_LOAD_GAME = 17,
        WOG_TRAVEL = 18,
        WOG_LOOK_AT_KILLBOARD = 19,
        WOG_IF_MISSION_ACCEPTED = 20,
        WOG_IF_MISSION_REFUSED = 21,
        WOG_NOP_23 = 23,
        WOG_SET_MUSIC = 24,
        WOG_CLEAR_FLAGS_760_764 = 25,
        WOG_SHOW_KILL_MARKS = 26,
        WOG_CLEAR_SLOT = 27,
        WOG_IF_AT_MOST_658 = 28,
        WOG_CLEAR_FLAGS_261_269 = 29,
        WOG_ELSE = 30,
        WOG_ENDIF = 31,
        WOG_IF_MISSION_SUCCESS = 32,
        WOG_OR_GROUP = 33,
        WOG_APPLY_CHANGE = 34,
        WOG_IF_NEVER = 35,
        WOG_LOST_PLANE_WARNING = 36,
        WOG_IF_BYTE_982 = 37,
        WOG_NOP_38 = 38,
        WOG_SET_SLOT = 44,
        WOG_LOAD_VARIABLE = 50,
        WOG_STORE_VARIABLE = 51,
        WOG_IF_REGISTER_GREATER = 52,
        WOG_IF_REGISTER_EQUAL = 53,
        WOG_IF_REGISTER_LESS = 54,
        WOG_LOAD_CONSTANT = 55,
        WOG_SET_SLOT_56 = 56,
        WOG_CLEAR_SLOT_57 = 57,
        WOG_SET_RANK = 58
    };

    WOGGameFlow();
    ~WOGGameFlow();
    void init() override;
    void initInstructions() override;
    void createScen() override;
    SCZone *CheckZones(void) override;
    void flyMission(uint8_t missionid) override;
    void applyMissionReport(void) override;

protected:
    WOGState &WOGGameState = WOGState::getInstance();
    int or_remaining{ 0 };
    bool or_result{ false };

    enum WOGMidgame : uint8_t {
        MIDGAME_KILLED = 6,
        MIDGAME_CAPTURED = 9,
        MIDGAME_LANDED = 12,
        MIDGAME_FAR_FROM_HOME = 13,
        MIDGAME_DISHONOURED = 14
    };
    static constexpr uint16_t FLAG_ALTERNATE_MISSION = 259;
    static constexpr size_t FULL_MISSION_NAME = 8;

    static constexpr int LABEL_Y = 175;
    static constexpr int LABEL_RIGHT = 319;
    static constexpr int LABEL_SPACE_WIDTH = 5;
    static constexpr int LABEL_LETTER_GAP = 1;
    std::vector<bool> board_zones;

    bool isMouseInZone(SCZone *zone);
    void drawZoneLabel(const std::string &label);
    void returnFromKillBoard(std::vector<EFCT *> *script, uint8_t id);
    void loadArchives();
    std::string missionFileToFly();
    void resumeSavedGame();
    void playSceneMusic();
    void saveUnderName(std::string filename);
    void playWOGConv(uint16_t convId);
    void playWOGMidgame(uint8_t number, int16_t reg);
    void playWOGCredits();
    void queueCreditPages(WOGTitleShot *title);
    void endCampaign();
    void queueMidgameFile(const std::string &name);
    void queueNewspaper(int16_t page);
    void queuePlaneImage(const std::string &archive, uint8_t tune, uint32_t ticks);
    void queuePlaneAnimation();
    void queueDeparture();
    void startMidgameMusic(uint8_t tune);
    int planeVariant();
    int midgame11Variant();
    uint16_t medalConversation();
    void wogTest(bool result, const char *name);
    void notPorted(EFCT *instruction, const char *name);

    void opPlayConv(EFCT *instruction);
    void opPlayScene(EFCT *instruction);
    void opPlayMidgameWOG(EFCT *instruction);
    void opSetFlag(EFCT *instruction);
    void opClearFlag(EFCT *instruction);
    void opIfNotGameFlag(EFCT *instruction);
    void opIfGameFlag(EFCT *instruction);
    void opQuitToDos(EFCT *instruction);
    void opGotoNextMission(EFCT *instruction);
    void opSaveGameWOG(EFCT *instruction);
    void opLoadGameWOG(EFCT *instruction);
    void opTravel(EFCT *instruction);
    void opKillBoardWOG(EFCT *instruction);
    void opIfMissionAccepted(EFCT *instruction);
    void opIfMissionRefused(EFCT *instruction);
    void opSetMusicWOG(EFCT *instruction);
    void opClearFlags760(EFCT *instruction);
    void opClearSlot(EFCT *instruction);
    void opIfAtMost658(EFCT *instruction);
    void opClearFlags261(EFCT *instruction);
    void opIfMissionSuccess(EFCT *instruction);
    void opOrGroupWOG(EFCT *instruction);
    void opIfNever(EFCT *instruction);
    void opLostPlaneWarning(EFCT *instruction);
    void opIfByte982(EFCT *instruction);
    void opSetSlot(EFCT *instruction);
    void opLoadVariable(EFCT *instruction);
    void opStoreVariable(EFCT *instruction);
    void opIfRegisterGreater(EFCT *instruction);
    void opIfRegisterEqual(EFCT *instruction);
    void opIfRegisterLess(EFCT *instruction);
    void opLoadConstant(EFCT *instruction);
    void opSetSlotUnbounded(EFCT *instruction);
    void opClearSlotUnbounded(EFCT *instruction);
    void opSetRank(EFCT *instruction);
};
