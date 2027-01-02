//
//  WOGProg.h
//  libRealSpace
//
//  Scripts de mission de Wings of Glory : machine 0E7F0h d'EGLORY.EXE (analysis/wings/README.md § 8.3). Arguments
//  signés (−1 = l'objet lui-même), variables communes avec le déroulement (WOGState, lues par sub_29BE0), étiquette
//  cherchée depuis le début du programme, et les instructions que la table de Strike Commander n'a pas.
//
#pragma once
#include "../strike_commander/precomp.h"
#include "WOGState.h"

class WOGProg : public SCProg {
public:
    WOGProg(SCMissionActors *profile, std::vector<PROG> prog, SCMission *mission, uint8_t prog_id = 0);
    static std::string instructionName(uint8_t opcode);
    static bool namesObject(uint8_t opcode);

protected:
    WOGState &WOGGameState = WOGState::getInstance();
    enum WOGProgOp : uint8_t {
        WOG_OP_RANDOM_TO_WORK = 21,
        WOG_OP_ADD_VALUE_TO_WORK = 32,
        WOG_OP_SUB_VALUE_FROM_WORK = 36,
        WOG_OP_SUB_FLAG_FROM_WORK = 37,
        WOG_OP_SUB_WORK_FROM_FLAG = 39,
        WOG_OP_CMP_WORK_WITH_FLAG = 66,
        WOG_OP_BRANCH_IF_LESS_EQUAL = 76,
        WOG_OP_BRANCH_IF_GREATER_EQUAL = 77,
        WOG_OP_BRANCH = 78,
        WOG_OP_TOGGLE_FLAG = 84,
        WOG_OP_IS_SCENE_ACTIVE = 130,
        WOG_OP_ROUNDS_TO_WORK = 137,
        WOG_OP_DIST_TO_TARGET_METERS = 153,
        WOG_OP_RESTART_OBJ_WORK = 154,
        WOG_OP_IF_TARGET_IN_AREA_WORK = 155
    };
    // l'objet lui-même : −1 dans Wings of Glory, 255 pour SCProg
    static const uint16_t SELF_OBJECT = 0xFFFF;
    // garde contre une boucle sans fin dans une seule exécution du programme
    static const int MAX_JUMPS = 1000;
    static constexpr int MAX_DISTANCE = 255;
    // GroundWeapon::notify : coups rendus au canon par l'ordre d'attaque
    static constexpr int REARMED_ROUNDS = 6000;
    int jumps{ 0 };

    const std::map<uint8_t, Instruction> &instructionTable() override;
    static std::map<uint8_t, Instruction> buildInstructionTable();

    int16_t value(const PROG &instruction);
    int16_t variable(uint16_t number);
    void setVariable(const char *name, uint16_t number, int value);
    void compare(int left, int right);
    PROG selfAsStrike(const PROG &instruction);
    Vector3D position(SCMissionActors *of);

    void jumpTo(size_t label) override;
    void opMoveValueToWorkRegister(const PROG &instruction) override;
    void opMoveFlagToWorkRegister(const PROG &instruction) override;
    void opMoveWorkRegisterToFlag(const PROG &instruction) override;
    void opAdd1ToFlag(const PROG &instruction) override;
    void opRemove1ToFlag(const PROG &instruction) override;
    void opAddWorkRegisterToFlag(const PROG &instruction) override;
    void opSetFlagToTrue(const PROG &instruction) override;
    void opSetFlagToFalse(const PROG &instruction) override;
    void opTestFlag(const PROG &instruction) override;
    void opCmpWorkWithValue(const PROG &instruction) override;
    void opCmpValueWithWork(const PROG &instruction) override;
    void opMulValueWithWork(const PROG &instruction) override;
    void opSetWaitForSeconds(const PROG &instruction) override;
    void opDeactivateObj(const PROG &instruction) override;
    void opSetObjDestroyTarget(const PROG &instruction) override;
    void opShowHideOnNavMap(const PROG &instruction) override;
    void opJoinLeavePlayerTeam(const PROG &instruction) override;
    void opRandomToWork(const PROG &instruction) override;
    void opAddValueToWork(const PROG &instruction) override;
    void opSubValueFromWork(const PROG &instruction) override;
    void opSubFlagFromWork(const PROG &instruction) override;
    void opSubWorkFromFlag(const PROG &instruction) override;
    void opCmpWorkWithFlag(const PROG &instruction) override;
    void opBranchIfLessEqual(const PROG &instruction) override;
    void opBranchIfGreaterEqual(const PROG &instruction) override;
    void opBranch(const PROG &instruction) override;
    void opToggleFlag(const PROG &instruction);
    void opIsSceneActive(const PROG &instruction);
    void opRoundsToWork(const PROG &instruction);
    void opDistToTargetMeters(const PROG &instruction);
    void opRestartObjWork(const PROG &instruction);
    void opIfTargetInAreaWork(const PROG &instruction);
};
