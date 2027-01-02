//
//  WOGProg.cpp
//  libRealSpace
//
#include "WOGProg.h"
#include "WOGMission.h"
#include "WOGPlane.h"

WOGProg::WOGProg(SCMissionActors *profile, std::vector<PROG> prog, SCMission *mission, uint8_t prog_id) : SCProg(profile, prog, mission, prog_id) {
}

std::map<uint8_t, SCProg::Instruction> WOGProg::buildInstructionTable() {
    std::map<uint8_t, Instruction> table = SCProg::buildInstructionTable();
    table[OP_MOVE_VALUE_TO_WORK_REGISTER] = static_cast<Instruction>(&WOGProg::opMoveValueToWorkRegister);
    table[OP_MOVE_FLAG_TO_WORK_REGISTER] = static_cast<Instruction>(&WOGProg::opMoveFlagToWorkRegister);
    table[OP_MOVE_WORK_REGISTER_TO_FLAG] = static_cast<Instruction>(&WOGProg::opMoveWorkRegisterToFlag);
    table[OP_ADD_1_TO_FLAG] = static_cast<Instruction>(&WOGProg::opAdd1ToFlag);
    table[OP_REMOVE_1_TO_FLAG] = static_cast<Instruction>(&WOGProg::opRemove1ToFlag);
    table[OP_ADD_WORK_REGISTER_TO_FLAG] = static_cast<Instruction>(&WOGProg::opAddWorkRegisterToFlag);
    table[OP_SET_FLAG_TO_TRUE] = static_cast<Instruction>(&WOGProg::opSetFlagToTrue);
    table[OP_SET_FLAG_TO_FALSE] = static_cast<Instruction>(&WOGProg::opSetFlagToFalse);
    table[OP_TEST_FLAG] = static_cast<Instruction>(&WOGProg::opTestFlag);
    table[OP_CMP_WORK_WITH_VALUE] = static_cast<Instruction>(&WOGProg::opCmpWorkWithValue);
    table[OP_CMP_VALUE_WITH_WORK] = static_cast<Instruction>(&WOGProg::opCmpValueWithWork);
    table[OP_MUL_VALUE_WITH_WORK] = static_cast<Instruction>(&WOGProg::opMulValueWithWork);
    table[OP_SET_WAIT_FOR_SECONDS] = static_cast<Instruction>(&WOGProg::opSetWaitForSeconds);
    table[OP_DEACTIVATE_OBJ] = static_cast<Instruction>(&WOGProg::opDeactivateObj);
    table[OP_SET_OBJ_DESTROY_TARGET] = static_cast<Instruction>(&WOGProg::opSetObjDestroyTarget);
    table[OP_SHOW_ON_NAV_MAP] = static_cast<Instruction>(&WOGProg::opShowHideOnNavMap);
    table[OP_HIDE_FROM_NAV_MAP] = static_cast<Instruction>(&WOGProg::opShowHideOnNavMap);
    table[OP_JOIN_PLAYER_TEAM] = static_cast<Instruction>(&WOGProg::opJoinLeavePlayerTeam);
    table[OP_LEAVE_PLAYER_TEAM] = static_cast<Instruction>(&WOGProg::opJoinLeavePlayerTeam);
    table[WOG_OP_RANDOM_TO_WORK] = static_cast<Instruction>(&WOGProg::opRandomToWork);
    table[WOG_OP_ADD_VALUE_TO_WORK] = static_cast<Instruction>(&WOGProg::opAddValueToWork);
    table[WOG_OP_SUB_VALUE_FROM_WORK] = static_cast<Instruction>(&WOGProg::opSubValueFromWork);
    table[WOG_OP_SUB_FLAG_FROM_WORK] = static_cast<Instruction>(&WOGProg::opSubFlagFromWork);
    table[WOG_OP_SUB_WORK_FROM_FLAG] = static_cast<Instruction>(&WOGProg::opSubWorkFromFlag);
    table[WOG_OP_CMP_WORK_WITH_FLAG] = static_cast<Instruction>(&WOGProg::opCmpWorkWithFlag);
    table[WOG_OP_BRANCH_IF_LESS_EQUAL] = static_cast<Instruction>(&WOGProg::opBranchIfLessEqual);
    table[WOG_OP_BRANCH_IF_GREATER_EQUAL] = static_cast<Instruction>(&WOGProg::opBranchIfGreaterEqual);
    table[WOG_OP_BRANCH] = static_cast<Instruction>(&WOGProg::opBranch);
    table[WOG_OP_TOGGLE_FLAG] = static_cast<Instruction>(&WOGProg::opToggleFlag);
    table[WOG_OP_IS_SCENE_ACTIVE] = static_cast<Instruction>(&WOGProg::opIsSceneActive);
    table[WOG_OP_ROUNDS_TO_WORK] = static_cast<Instruction>(&WOGProg::opRoundsToWork);
    table[WOG_OP_DIST_TO_TARGET_METERS] = static_cast<Instruction>(&WOGProg::opDistToTargetMeters);
    table[WOG_OP_RESTART_OBJ_WORK] = static_cast<Instruction>(&WOGProg::opRestartObjWork);
    table[WOG_OP_IF_TARGET_IN_AREA_WORK] = static_cast<Instruction>(&WOGProg::opIfTargetInAreaWork);
    return table;
}

const std::map<uint8_t, SCProg::Instruction> &WOGProg::instructionTable() {
    static const std::map<uint8_t, Instruction> table = WOGProg::buildInstructionTable();
    return table;
}

int16_t WOGProg::value(const PROG &instruction) {
    return (int16_t)instruction.arg;
}

int16_t WOGProg::variable(uint16_t number) {
    return this->WOGGameState.getVariable(number);
}

void WOGProg::setVariable(const char *name, uint16_t number, int value) {
    int16_t before = this->WOGGameState.getVariable(number);
    this->WOGGameState.setVariable(number, (int16_t)value);
    int16_t after = this->WOGGameState.getVariable(number);
    if (before != after) {
        printf("WOGProg %d: %s %d, %d -> %d\n", this->prog_id, name, number, before, after);
    }
}

// résultat de comparaison : bit inférieur, égal, supérieur (README § 8.3, [ctx+24h])
void WOGProg::compare(int left, int right) {
    this->compare_flag = prog_compare_return_values::PROG_CMP_UNSET;
    if (left == right) {
        this->compare_flag |= PROG_CMP_EQUAL;
    }
    if (left < right) {
        this->compare_flag |= PROG_CMP_LESS;
    }
    if (left > right) {
        this->compare_flag |= PROG_CMP_GREATER;
    }
}

PROG WOGProg::selfAsStrike(const PROG &instruction) {
    PROG converted = instruction;
    if (instruction.arg == SELF_OBJECT) {
        converted.arg = 255;
    }
    return converted;
}

// étiquette (0E65Ch) : recherche depuis le début du programme de l'opcode 8 d'argument n ; introuvable : erreur 901Fh, le
// programme s'arrête
void WOGProg::jumpTo(size_t label) {
    for (size_t index = 0; index < this->prog.size(); index++) {
        if (this->prog[index].opcode == OP_SET_LABEL && this->prog[index].arg == label) {
            this->jumps++;
            if (this->jumps > MAX_JUMPS) {
                printf("WOGProg %d: plus de %d sauts, programme arrete (etiquette %d)\n", this->prog_id, MAX_JUMPS, (int)label);
                this->stopped = true;
                return;
            }
            this->pc = index;
            this->exec = true;
            return;
        }
    }
    printf("WOGProg %d: etiquette %d introuvable (erreur 901Fh), programme arrete\n", this->prog_id, (int)label);
    this->stopped = true;
}

void WOGProg::opMoveValueToWorkRegister(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register = this->value(instruction);
}

void WOGProg::opMoveFlagToWorkRegister(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register = this->variable(instruction.arg);
}

void WOGProg::opMoveWorkRegisterToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable = registre", instruction.arg, this->work_register);
}

void WOGProg::opAdd1ToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable + 1", instruction.arg, this->variable(instruction.arg) + 1);
}

void WOGProg::opRemove1ToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable - 1", instruction.arg, this->variable(instruction.arg) - 1);
}

void WOGProg::opAddWorkRegisterToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable + registre", instruction.arg, this->variable(instruction.arg) + this->work_register);
}

void WOGProg::opSetFlagToTrue(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable = 1", instruction.arg, 1);
}

void WOGProg::opSetFlagToFalse(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable = 0", instruction.arg, 0);
}

// opcode 69 : comparer la variable n à 1
void WOGProg::opTestFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->compare(this->variable(instruction.arg), 1);
}

void WOGProg::opCmpWorkWithValue(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->compare(this->work_register, this->value(instruction));
}

void WOGProg::opCmpValueWithWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->compare(this->value(instruction), this->work_register);
}

void WOGProg::opMulValueWithWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register *= this->value(instruction);
}

// attente de 0 seconde : minuteur remis à zéro, commande terminée
void WOGProg::opSetWaitForSeconds(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    if (instruction.arg != 0) {
        SCProg::opSetWaitForSeconds(instruction);
        return;
    }
    float &timer = this->scene_script ? this->mission->scene_wait_timer : this->actor->wait_timer;
    timer = 0.0f;
    this->task_state = 0;
    printf("WOGProg %d: minuteur remis a zero\n", this->prog_id);
}

void WOGProg::opDeactivateObj(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    PROG converted = instruction;
    if (instruction.arg == SELF_OBJECT) {
        converted.arg = this->actor->actor_id;
    }
    printf("WOGProg %d: objet %d retire par %s#%d\n", this->prog_id, converted.arg, this->actor->actor_name.c_str(), this->actor->actor_id);
    SCProg::opDeactivateObj(converted);
}

// un canon au sol est réarmé par l'ordre d'attaque (GroundWeapon::notify)
void WOGProg::opSetObjDestroyTarget(const PROG &instruction) {
    SCProg::opSetObjDestroyTarget(instruction);
    if (!this->exec || this->findActor(instruction.arg) == nullptr) {
        return;
    }
    RSEntity *entity = this->actor->object->entity;
    if (entity->entity_type != EntityType::swpn || entity->swpn_data == nullptr) {
        return;
    }
    if (entity->swpn_data->weapons_round <= 0) {
        printf("WOGProg %d: canon %s#%d rearme, %d coups\n", this->prog_id, this->actor->actor_name.c_str(), this->actor->actor_id, REARMED_ROUNDS);
    }
    entity->swpn_data->weapons_round = REARMED_ROUNDS;
}

void WOGProg::opShowHideOnNavMap(const PROG &instruction) {
    SCProg::opShowHideOnNavMap(this->selfAsStrike(instruction));
}

void WOGProg::opJoinLeavePlayerTeam(const PROG &instruction) {
    SCProg::opJoinLeavePlayerTeam(this->selfAsStrike(instruction));
}

// opcode 21 : registre = hasard (164BCh avec n + 1, soit 0 à n)
void WOGProg::opRandomToWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    int range = this->value(instruction) + 1;
    if (range <= 0) {
        this->work_register = 0;
        return;
    }
    this->work_register = rand() % range;
}

void WOGProg::opAddValueToWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register += this->value(instruction);
}

void WOGProg::opSubValueFromWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register -= this->value(instruction);
}

void WOGProg::opSubFlagFromWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register -= this->variable(instruction.arg);
}

void WOGProg::opSubWorkFromFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable - registre", instruction.arg, this->variable(instruction.arg) - this->work_register);
}

void WOGProg::opCmpWorkWithFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->compare(this->work_register, this->variable(instruction.arg));
}

void WOGProg::opBranchIfLessEqual(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    if (this->compare_flag & (PROG_CMP_LESS | PROG_CMP_EQUAL)) {
        this->jumpTo(instruction.arg);
    }
}

void WOGProg::opBranchIfGreaterEqual(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    if (this->compare_flag & (PROG_CMP_GREATER | PROG_CMP_EQUAL)) {
        this->jumpTo(instruction.arg);
    }
}

void WOGProg::opBranch(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->jumpTo(instruction.arg);
}

// opcode 84 : variable n inversée (29D14h)
void WOGProg::opToggleFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVariable("variable inversee", instruction.arg, this->variable(instruction.arg) == 0 ? 1 : 0);
}

void WOGProg::opIsSceneActive(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->compare_flag &= ~PROG_CMP_EQUAL;
    for (auto scene : this->mission->mission->mission_data.scenes) {
        if (scene->area_id == (int16_t)instruction.arg) {
            if (scene->is_enabled != 0) {
                this->compare_flag |= PROG_CMP_EQUAL;
            }
            return;
        }
    }
    printf("WOGProg %d: OP_IS_SCENE_ACTIVE, aucune scene pour la zone %d\n", this->prog_id, instruction.arg);
}

// opcode 137 : registre = coups restants de la première arme de l'avion n (WeaponSet::roundsOf)
void WOGProg::opRoundsToWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register = 0;
    SCMissionActors *armed = this->findActor(instruction.arg);
    if (armed == nullptr || armed->plane == nullptr) {
        return;
    }
    this->work_register = dynamic_cast<WOGPlane *>(armed->plane)->mainRounds();
}

// opcode 153 : registre = distance de l'objet n, en mètres, 255 au plus
void WOGProg::opDistToTargetMeters(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register = 0;
    SCMissionActors *other = this->findActor(instruction.arg);
    if (other == nullptr || this->scene_script) {
        return;
    }
    Vector3D way = this->position(other) - this->position(this->actor);
    this->work_register = (std::min)((int)way.Length(), MAX_DISTANCE);
}

Vector3D WOGProg::position(SCMissionActors *of) {
    if (of->plane != nullptr) {
        return Vector3D(of->plane->x, of->plane->y, of->plane->z);
    }
    return of->object->position;
}

// opcode 154 : remet en jeu l'objet numéro registre (unitEnd du jeu)
void WOGProg::opRestartObjWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    WOGMission *wog_mission = dynamic_cast<WOGMission *>(this->mission);
    wog_mission->restartActor(this->work_register);
}

// opcode 155 : l'objet numéro registre est-il actif (un avion abattu le reste jusqu'au sol)
void WOGProg::opIfTargetInAreaWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->compare_flag = prog_compare_return_values::PROG_CMP_NOT_EQUAL;
    for (auto actor : this->mission->actors) {
        if (actor->actor_id == this->work_register && actor->is_active) {
            this->compare_flag = prog_compare_return_values::PROG_CMP_EQUAL;
        }
    }
}

std::string WOGProg::instructionName(uint8_t opcode) {
    switch (opcode) {
    case WOG_OP_RANDOM_TO_WORK:
        return "OP_RANDOM_TO_WORK";
    case WOG_OP_ADD_VALUE_TO_WORK:
        return "OP_ADD_VALUE_TO_WORK";
    case WOG_OP_SUB_VALUE_FROM_WORK:
        return "OP_SUB_VALUE_FROM_WORK";
    case WOG_OP_SUB_FLAG_FROM_WORK:
        return "OP_SUB_FLAG_FROM_WORK";
    case WOG_OP_SUB_WORK_FROM_FLAG:
        return "OP_SUB_WORK_FROM_FLAG";
    case WOG_OP_CMP_WORK_WITH_FLAG:
        return "OP_CMP_WORK_WITH_FLAG";
    case WOG_OP_BRANCH_IF_LESS_EQUAL:
        return "OP_BRANCH_IF_LESS_EQUAL";
    case WOG_OP_BRANCH_IF_GREATER_EQUAL:
        return "OP_BRANCH_IF_GREATER_EQUAL";
    case WOG_OP_BRANCH:
        return "OP_BRANCH";
    case WOG_OP_TOGGLE_FLAG:
        return "OP_TOGGLE_FLAG";
    case WOG_OP_IS_SCENE_ACTIVE:
        return "OP_IS_SCENE_ACTIVE";
    case WOG_OP_ROUNDS_TO_WORK:
        return "OP_ROUNDS_TO_WORK";
    case WOG_OP_DIST_TO_TARGET_METERS:
        return "OP_DIST_TO_TARGET_METERS";
    case WOG_OP_RESTART_OBJ_WORK:
        return "OP_RESTART_OBJ_WORK";
    case WOG_OP_IF_TARGET_IN_AREA_WORK:
        return "OP_IF_TARGET_IN_AREA_WORK";
    default:
        break;
    }
    auto name = prog_op_names.find((prog_op)opcode);
    if (name != prog_op_names.end()) {
        return name->second;
    }
    return opcode == OP_NOOP ? "OP_NOOP" : "opcode " + std::to_string(opcode);
}

bool WOGProg::namesObject(uint8_t opcode) {
    switch (opcode) {
    case WOG_OP_ROUNDS_TO_WORK:
    case WOG_OP_DIST_TO_TARGET_METERS:
        return true;
    default:
        return false;
    }
}
