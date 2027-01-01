#include "PSProg.h"
#include "PSMission.h"
#include "PSEntity.h"
#include "PSPlane.h"
#include "../engine/gametimer.h"
#include <set>

PSProg::PSProg(SCMissionActors *profile, std::vector<PROG> prog, SCMission *mission, uint8_t prog_id) : SCProg(profile, prog, mission, prog_id) {
}

std::map<uint8_t, SCProg::Instruction> PSProg::buildInstructionTable() {
    std::map<uint8_t, Instruction> table = SCProg::buildInstructionTable();
    table[PS_OP_NOOP_5] = static_cast<Instruction>(&PSProg::opNoop5);
    table[PS_OP_SWAP_WORK_AND_FLAG] = static_cast<Instruction>(&PSProg::opSwapWorkAndFlag);
    table[PS_OP_ADD_FLAG_TO_WORK] = static_cast<Instruction>(&PSProg::opAddFlagToWork);
    table[PS_OP_ADD_VALUE_TO_FLAG] = static_cast<Instruction>(&PSProg::opAddValueToFlag);
    table[PS_OP_SUB_FLAG_FROM_WORK] = static_cast<Instruction>(&PSProg::opSubFlagFromWork);
    table[PS_OP_SUB_VALUE_FROM_FLAG] = static_cast<Instruction>(&PSProg::opSubValueFromFlag);
    table[PS_OP_SUB_WORK_FROM_FLAG] = static_cast<Instruction>(&PSProg::opSubWorkFromFlag);
    table[PS_OP_OR_FLAG_WITH_WORK] = static_cast<Instruction>(&PSProg::opOrFlagWithWork);
    table[PS_OP_AND_FLAG_WITH_WORK] = static_cast<Instruction>(&PSProg::opAndFlagWithWork);
    table[PS_OP_XOR_FLAG_WITH_WORK] = static_cast<Instruction>(&PSProg::opXorFlagWithWork);
    table[PS_OP_MUL_FLAG_WITH_WORK] = static_cast<Instruction>(&PSProg::opMulFlagWithWork);
    table[PS_OP_DIV_WORK_BY_FLAG] = static_cast<Instruction>(&PSProg::opDivWorkByFlag);
    table[PS_OP_CMP_WORK_WITH_FLAG] = static_cast<Instruction>(&PSProg::opCmpWorkWithFlag);
    table[PS_OP_CMP_FLAG_WITH_WORK] = static_cast<Instruction>(&PSProg::opCmpFlagWithWork);
    table[PS_OP_MOVE_RESULT_TO_FLAG] = static_cast<Instruction>(&PSProg::opMoveResultToFlag);
    table[PS_OP_ORDER_FRIENDLY_OF_TYPE] = static_cast<Instruction>(&PSProg::opOrderFriendlyOfType);
    table[PS_OP_IS_SCENE_ENABLED] = static_cast<Instruction>(&PSProg::opIsSceneEnabled);
    table[PS_OP_SPAWN_EFFECT_ON_OBJ] = static_cast<Instruction>(&PSProg::opSpawnEffectOnObj);
    table[PS_OP_FIRE_AT_SPOT] = static_cast<Instruction>(&PSProg::opFireAtSpot);
    table[PS_OP_SPAWN_AT_SPOT] = static_cast<Instruction>(&PSProg::opSpawnAtSpot);
    table[PS_OP_DETACH_CARRIED] = static_cast<Instruction>(&PSProg::opDetachCarried);
    table[PS_OP_LAUNCH_FROM_OBJ] = static_cast<Instruction>(&PSProg::opLaunchFromObj);
    table[PS_OP_SET_OBJ_DESTROY_TARGET_B] = static_cast<Instruction>(&PSProg::opSetObjDestroyTargetB);
    table[PS_OP_ATTACK_RANDOM_ENEMY_OF_TYPE] = static_cast<Instruction>(&PSProg::opAttackRandomEnemyOfType);
    table[PS_OP_DIVE_ON_RANDOM_ENEMY_OF_TYPE] = static_cast<Instruction>(&PSProg::opDiveOnRandomEnemyOfType);
    table[PS_OP_ORDER_OBJ_AND_SPOT] = static_cast<Instruction>(&PSProg::opOrderObjAndSpot);
    return table;
}

const std::map<uint8_t, SCProg::Instruction> &PSProg::instructionTable() {
    static const std::map<uint8_t, Instruction> table = PSProg::buildInstructionTable();
    return table;
}


int16_t PSProg::flag(uint16_t number) {
    return this->mission->mission->mission_data.flags[number];
}

void PSProg::setVar(const char *name, uint16_t number, int value) {
    std::vector<int16_t> &flags = this->mission->mission->mission_data.flags;
    int16_t before = flags[number];
    int16_t after = (int16_t)value;
    if (number >= 256) {
        after = value != 0 ? 1 : 0;
    }
    flags[number] = after;
    PSGameState.setFlag(number, after);
    if (before != after) {
        printf("PSProg %d: %s %d, %d -> %d\n", this->prog_id, name, number, before, after);
    }
}


uint16_t PSProg::extraArg(size_t rank) {
    for (size_t k = 1; k <= rank; k++) {
        if (this->pc + k >= this->prog.size() || this->prog[this->pc + k].opcode != OP_SPOT_DATA) {
            return 65535;
        }
    }
    return this->prog[this->pc + rank].arg;
}

SCMissionActors *PSProg::actorOrSelf(uint16_t actor_id) {
    if (actor_id == 255) {
        return this->actor;
    }
    return this->findActor(actor_id);
}

// objet en vol ou posé dans la mission ; 255 = l'objet qui joue le script
SCMissionActors *PSProg::presentActor(uint16_t actor_id) {
    SCMissionActors *present = this->actorOrSelf(actor_id);
    if (present == nullptr || (!present->is_active && present != this->mission->player)) {
        return nullptr;
    }
    return present;
}

// position dans le monde d'un SPOT donné dans le repère d'un objet
Vector3D PSProg::spotOnActor(SCMissionActors *carrier, uint16_t spot_id) {
    Vector3D offset = this->mission->mission->mission_data.spots[spot_id]->origin;
    Vector3D position = carrier->object->position;
    Matrix orientation;
    orientation.Identity();
    if (carrier->plane != nullptr) {
        position = Vector3D(carrier->plane->x, carrier->plane->y, carrier->plane->z);
        orientation.rotateM(tenthOfDegreeToRad(carrier->plane->yaw), 0, 1, 0);
        orientation.rotateM(tenthOfDegreeToRad(carrier->plane->pitch), 1, 0, 0);
        orientation.rotateM(tenthOfDegreeToRad(carrier->plane->roll), 0, 0, 1);
    } else {
        orientation.rotateM(tenthOfDegreeToRad((360.0f - (float)carrier->object->azymuth) * 10.0f), 0, 1, 0);
    }
    position.x += offset.x * orientation.v[0][0] + offset.y * orientation.v[1][0] + offset.z * orientation.v[2][0];
    position.y += offset.x * orientation.v[0][1] + offset.y * orientation.v[1][1] + offset.z * orientation.v[2][1];
    position.z += offset.x * orientation.v[0][2] + offset.y * orientation.v[1][2] + offset.z * orientation.v[2][2];
    return position;
}

PSKind PSProg::actorKind(SCMissionActors *candidate) {
    return static_cast<PSEntity *>(candidate->object->entity)->kind;
}


SCMissionActors *PSProg::pickRandomOfKind(PSKind kind, int team) {
    std::vector<SCMissionActors *> found;
    for (auto candidate : this->mission->actors) {
        if (found.size() >= 6) {
            break;
        }
        if (candidate->is_destroyed || candidate->object == nullptr || candidate->object->entity == nullptr) {
            continue;
        }
        if (!candidate->is_active && candidate != this->mission->player) {
            continue;
        }
        if (candidate->is_hidden && candidate != this->mission->player) {
            continue;
        }
        if (actorKind(candidate) != kind) {
            continue;
        }
        if (candidate->plane != nullptr && candidate->team_id != team) {
            continue;
        }
        found.push_back(candidate);
    }
    if (found.empty()) {
        return nullptr;
    }
    return found[rand() % found.size()];
}

SCMissionActors *PSProg::randomEnemyOfKind(PSKind kind) {
    PSMission *ps_mission = dynamic_cast<PSMission *>(this->mission);
    SCMissionActors *enemy = nullptr;
    auto kept = ps_mission->random_targets.find(this->actor);
    if (kept != ps_mission->random_targets.end()) {
        enemy = kept->second;
    }
    if (enemy == nullptr || enemy->is_destroyed) {
        int team = this->actor->team_id == 1 ? 0xFF : 1;
        enemy = this->pickRandomOfKind(kind, team);
        ps_mission->random_targets[this->actor] = enemy;
        if (enemy != nullptr) {
            printf("PSProg %d: %s#%d tire au hasard la cible %s#%d (type %d, camp %d)\n", this->prog_id, this->actor->actor_name.c_str(), this->actor->actor_id, enemy->actor_name.c_str(), enemy->actor_id, kind, team);
        }
    }
    return enemy;
}

void PSProg::traceOnce(const char *text) {
    static std::set<std::string> done;
    std::string line = "PSProg " + std::to_string(this->prog_id) + ", " + this->actor->actor_name + "#" + std::to_string(this->actor->actor_id) + ": " + text;
    if (done.insert(line).second) {
        printf("%s\n", line.c_str());
    }
}

void PSProg::opAdd1ToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_ADD_1_TO_FLAG", instruction.arg, this->flag(instruction.arg) + 1);
}

void PSProg::opRemove1ToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_REMOVE_1_TO_FLAG", instruction.arg, this->flag(instruction.arg) - 1);
}

void PSProg::opAddWorkRegisterToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_ADD_WORK_REGISTER_TO_FLAG", instruction.arg, this->flag(instruction.arg) + this->work_register);
}

void PSProg::opMoveFlagToWorkRegister(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register = this->flag(instruction.arg);
}

void PSProg::opMoveWorkRegisterToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_MOVE_WORK_REGISTER_TO_FLAG", instruction.arg, this->work_register);
}

void PSProg::opSetFlagToTrue(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_SET_FLAG_TO_TRUE", instruction.arg, 1);
}

void PSProg::opSetFlagToFalse(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_SET_FLAG_TO_FALSE", instruction.arg, 0);
}

void PSProg::opTestFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    if (this->flag(instruction.arg) != 0) {
        this->compare_flag = prog_compare_return_values::PROG_CMP_EQUAL;
    } else {
        this->compare_flag = prog_compare_return_values::PROG_CMP_NOT_EQUAL;
    }
}

void PSProg::opNoop5(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    return;
}

void PSProg::opSwapWorkAndFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    int flag = this->flag(instruction.arg);
    this->setVar("OP_SWAP_WORK_AND_FLAG", instruction.arg, this->work_register);
    this->work_register = flag;
}

void PSProg::opAddFlagToWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register += this->flag(instruction.arg);
}

void PSProg::opAddValueToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_ADD_VALUE_TO_FLAG", instruction.arg, this->flag(instruction.arg) + instruction.arg);
}

void PSProg::opSubFlagFromWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register -= this->flag(instruction.arg);
}

void PSProg::opSubValueFromFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_SUB_VALUE_FROM_FLAG", instruction.arg, this->flag(instruction.arg) - instruction.arg);
}

void PSProg::opSubWorkFromFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_SUB_WORK_FROM_FLAG", instruction.arg, this->flag(instruction.arg) - this->work_register);
}

void PSProg::opOrFlagWithWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register |= this->flag(instruction.arg);
}

void PSProg::opAndFlagWithWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register &= this->flag(instruction.arg);
}

void PSProg::opXorFlagWithWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register ^= this->flag(instruction.arg);
}

void PSProg::opMulFlagWithWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register *= this->flag(instruction.arg);
}

void PSProg::opDivWorkByFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->work_register /= this->flag(instruction.arg);
}

void PSProg::opCmpWorkWithFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    int flag = this->flag(instruction.arg);
    this->compare_flag = prog_compare_return_values::PROG_CMP_UNSET;
    if (this->work_register == flag) {
        this->compare_flag |= PROG_CMP_EQUAL;
    }
    if (this->work_register < flag) {
        this->compare_flag |= PROG_CMP_LESS;
    }
    if (this->work_register > flag) {
        this->compare_flag |= PROG_CMP_GREATER;
    }
}

void PSProg::opCmpFlagWithWork(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    int flag = this->flag(instruction.arg);
    this->compare_flag = prog_compare_return_values::PROG_CMP_UNSET;
    if (flag == this->work_register) {
        this->compare_flag |= PROG_CMP_EQUAL;
    }
    if (flag < this->work_register) {
        this->compare_flag |= PROG_CMP_LESS;
    }
    if (flag > this->work_register) {
        this->compare_flag |= PROG_CMP_GREATER;
    }
}

void PSProg::opMoveResultToFlag(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->setVar("OP_MOVE_RESULT_TO_FLAG", instruction.arg, this->task_state);
}

void PSProg::opOrderFriendlyOfType(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *friendly = nullptr;
    if (this->actor->plane != nullptr) {
        friendly = this->pickRandomOfKind((PSKind)instruction.arg, this->actor->team_id);
    }
    if (friendly == nullptr) {
        this->task_state = 0;
        return;
    }
    this->task_state = this->actor->setObjective(OP_SET_OBJ_DEFEND_TARGET, (uint8_t)friendly->actor_id) ? 1 : 0;
}

// PartEntry_ResolveSpawnPositionAndActivate_5313D : un objet détruit ne revit pas
void PSProg::opActivateObj(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    for (auto target : this->mission->actors) {
        if (target->actor_id != instruction.arg || target->is_active) {
            continue;
        }
        if (target->is_destroyed) {
            std::string text = "OP_ACTIVATE_OBJ " + target->actor_name + "#" + std::to_string(target->actor_id) + " : detruit, pas reactive";
            this->traceOnce(text.c_str());
            return;
        }
        target->is_active = true;
        target->is_hidden = false;
        MISN_PART *part = target->object;
        if (part->placement != 0) {
            this->mission->placeRelativeToPlayer(target);
        } else if (part->area_id < this->mission->mission->mission_data.areas.size()) {
            part->position += this->mission->mission->mission_data.areas[part->area_id]->position;
        }
        float ground_y = this->mission->groundUnder(target);
        if (part->position.y < ground_y) {
            part->position.y = ground_y;
        } else if (target->plane != nullptr && part->speed != 0) {
            target->pilot->target_climb = (int)(part->position.y);
            target->pilot->target_speed = -20;
            target->plane->vz = -20;
        }
        if (target->plane != nullptr) {
            if (part->position.y <= ground_y) {
                part->position.y = ground_y + 10.0f;
                target->plane->on_ground = true;
            } else {
                target->plane->on_ground = part->speed == 0;
            }
            if (target->plane->on_ground && target->plane->GetWheel() == 0) {
                target->plane->SetWheel();
            }
            target->plane->x = part->position.x;
            target->plane->y = part->position.y;
            target->plane->z = part->position.z;
        } else if (part->position.y != ground_y) {
            part->position.y = ground_y + 2.0f;
        }
        target->wait_timer = 0.0f;
        printf("PSProg %d: OP_ACTIVATE_OBJ %s#%d, zone %d, placement %d, position (%.1f, %.1f, %.1f), sol %.1f\n", this->prog_id, target->actor_name.c_str(), target->actor_id, part->area_id, part->placement, part->position.x, part->position.y, part->position.z, ground_y);
        if (target->on_is_activated.size() > 0) {
            SCProg *activation = this->mission->createProg(target, target->on_is_activated, part->on_is_activated);
            activation->execute();
            delete activation;
        }
        if (part->entity != nullptr && part->entity->entity_type == EntityType::rnwy) {
            for (auto runway : this->mission->area->objectOverlay) {
                if (part->position.x >= runway.lx && part->position.x <= runway.hx && part->position.z >= runway.ly && part->position.z <= runway.hy) {
                    float width = (float)std::abs(runway.lx - runway.hx);
                    float length = (float)std::abs(runway.ly - runway.hy);
                    float angle = (float)std::atan2(runway.ly - runway.hy, runway.lx - runway.hx);
                    part->entity->bb.min.x = -width / 2.0f;
                    part->entity->bb.max.x = width / 2.0f;
                    part->entity->bb.min.y = -5;
                    part->entity->bb.max.y = 5;
                    part->entity->bb.min.z = -length / 2.0f;
                    part->entity->bb.max.z = length / 2.0f;
                    part->azymuth = angle * 180.0f / M_PI;
                    break;
                }
            }
        }
        return;
    }
}

// 255 = l'objet qui joue le script
void PSProg::opDeactivateObj(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *target = this->actorOrSelf(instruction.arg);
    if (target == nullptr) {
        return;
    }
    if (target->is_active) {
        printf("PSProg %d: OP_DEACTIVATE_OBJ %s#%d\n", this->prog_id, target->actor_name.c_str(), target->actor_id);
    }
    target->is_active = false;
}

void PSProg::opIsSceneEnabled(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->compare_flag = prog_compare_return_values::PROG_CMP_NOT_EQUAL;
    for (auto scene : this->mission->mission->mission_data.scenes) {
        if (scene->area_id == (int16_t)instruction.arg) {
            if (scene->is_enabled != 0) {
                this->compare_flag = prog_compare_return_values::PROG_CMP_EQUAL;
            }
            break;
        }
    }
    char text[120];
    snprintf(text, sizeof(text), "OP_IS_SCENE_ENABLED zone %d : %s", instruction.arg, this->compare_flag == prog_compare_return_values::PROG_CMP_EQUAL ? "oui" : "non");
    this->traceOnce(text);
}

void PSGunFlash::render() {
    const float image_seconds = 7.0f * TUNED_FRAME_SECONDS;
    if (this->is_finished) {
        return;
    }
    this->image_time += GameTimer::getInstance().getDeltaTime();
    this->current_frame = (int)(this->image_time / image_seconds);
    if (this->current_frame >= (int)this->obj->animations.size()) {
        this->is_finished = true;
        return;
    }
    SCRenderer::getInstance().drawBillboard(this->position, this->obj->animations[this->current_frame], this->obj->anim_size);
}

// MissionScript_SpawnEffectOnObj_537DF : objet, SPOT dans le repère de l'objet, rang de la liste LOAD
void PSProg::opSpawnEffectOnObj(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *target = this->presentActor(instruction.arg);
    if (target == nullptr) {
        return;
    }
    Vector3D position = this->spotOnActor(target, this->extraArg(1));
    RSEntity *effect = dynamic_cast<PSMission *>(this->mission)->loadListEntity(this->extraArg(2));
    this->mission->explosions.push_back(new PSGunFlash(effect, position));
    this->mission->playEffect(SoundEffectIds::EXPLOSION_1, position);
    printf("PSProg %d: OP_SPAWN_EFFECT_ON_OBJ %s sur %s#%d, position (%.0f, %.0f, %.0f)\n", this->prog_id, effect->name.c_str(), target->actor_name.c_str(), target->actor_id, position.x, position.y, position.z);
}

// MissionScript_FireAtSpot_539B4 : objet, SPOT de départ dans le repère de l'objet, rang de la liste LOAD, SPOT lu
// comme une vitesse en m/s dans le repère du monde
void PSProg::opFireAtSpot(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *target = this->presentActor(instruction.arg);
    if (target == nullptr) {
        return;
    }
    Vector3D position = this->spotOnActor(target, this->extraArg(1));
    Vector3D velocity = this->mission->mission->mission_data.spots[this->extraArg(3)]->position;
    GunSimulatedObject *shell = new GunSimulatedObject();
    shell->obj = dynamic_cast<PSMission *>(this->mission)->loadListEntity(this->extraArg(2));
    shell->shooter = this->actor;
    shell->mission = this->mission;
    shell->weight = (float)shell->obj->weight_in_kg;
    shell->x = position.x;
    shell->y = position.y;
    shell->z = position.z;
    shell->vx = velocity.x;
    shell->vy = velocity.y;
    shell->vz = velocity.z;
    if (this->actor->plane != nullptr) {
        this->actor->plane->weaps_object.push_back(shell);
    } else {
        this->actor->weapons_shooted.push_back(shell);
    }
    this->mission->onWeaponSpawned(shell);
    printf("PSProg %d: OP_FIRE_AT_SPOT %s#%d, %s pres de %s#%d, position (%.0f, %.0f, %.0f), vitesse (%.0f, %.0f, %.0f)\n", this->prog_id, this->actor->actor_name.c_str(), this->actor->actor_id, shell->obj->name.c_str(), target->actor_name.c_str(), target->actor_id, position.x, position.y, position.z, velocity.x, velocity.y, velocity.z);
}

// Instruction 155 de PACIFIC.EXE : objet porteur, SPOT dans son repère ; l'objet porté est nommé par le chunk BAKA du porteur
void PSProg::opSpawnAtSpot(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *carrier = this->presentActor(instruction.arg);
    if (carrier == nullptr) {
        return;
    }
    PSPlane *plane = dynamic_cast<PSPlane *>(carrier->plane);
    const std::string &name = static_cast<PSEntity *>(carrier->object->entity)->carried_name;
    if (plane == nullptr || name.empty()) {
        return;
    }
    Vector3D offset = this->mission->mission->mission_data.spots[this->extraArg(1)]->origin;
    plane->attachCarried(dynamic_cast<PSMission *>(this->mission)->scriptEntity(name), offset);
    printf("PSProg %d: OP_SPAWN_AT_SPOT %s accroche sous %s#%d en (%.1f, %.1f, %.1f)\n", this->prog_id, name.c_str(), carrier->actor_name.c_str(), carrier->actor_id, offset.x, offset.y, offset.z);
}

void PSProg::opDetachCarried(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *carrier = this->presentActor(instruction.arg);
    if (carrier == nullptr) {
        return;
    }
    PSPlane *plane = dynamic_cast<PSPlane *>(carrier->plane);
    if (plane != nullptr && plane->detachCarried()) {
        printf("PSProg %d: OP_DETACH_CARRIED %s#%d\n", this->prog_id, carrier->actor_name.c_str(), carrier->actor_id);
    }
}

void PSProg::opLaunchFromObj(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *launched = this->actorOrSelf(instruction.arg);
    SCMissionActors *carrier = this->actorOrSelf(this->extraArg(1));
    uint16_t spot_id = this->extraArg(2);
    if (launched == nullptr || carrier == nullptr || spot_id >= this->mission->mission->mission_data.spots.size() || launched->is_active || launched->is_destroyed) {
        return;
    }
    this->actor->activateTarget((uint8_t)launched->actor_id);
    Vector3D offset = this->mission->mission->mission_data.spots[spot_id]->origin;
    Vector3D position = this->spotOnActor(carrier, spot_id);
    launched->object->position = position;
    launched->object->azymuth = carrier->object->azymuth;
    if (launched->plane != nullptr) {
        launched->plane->x = position.x;
        launched->plane->y = position.y;
        launched->plane->z = position.z;
        if (carrier->plane != nullptr) {
            launched->plane->yaw = carrier->plane->yaw;
            launched->plane->pitch = carrier->plane->pitch;
            launched->plane->roll = carrier->plane->roll;
        } else {
            launched->plane->yaw = (360.0f - (float)carrier->object->azymuth) * 10.0f;
        }
        launched->plane->on_ground = false;
    }
    printf("PSProg %d: OP_LAUNCH_FROM_OBJ %s#%d part de %s#%d, SPOT %d (%.1f, %.1f, %.1f), position (%.1f, %.1f, %.1f)\n", this->prog_id, launched->actor_name.c_str(), launched->actor_id, carrier->actor_name.c_str(), carrier->actor_id, spot_id, offset.x, offset.y, offset.z, position.x, position.y, position.z);
}

void PSProg::opSetObjDestroyTargetB(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    this->task_state = this->actor->setObjective(OP_SET_OBJ_DESTROY_TARGET, (uint8_t)instruction.arg) ? 1 : 0;
}

void PSProg::opAttackRandomEnemyOfType(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *enemy = this->randomEnemyOfKind((PSKind)instruction.arg);
    if (enemy == nullptr) {
        this->task_state = 0;
        return;
    }
    this->task_state = this->actor->setObjective(OP_SET_OBJ_DESTROY_TARGET, (uint8_t)enemy->actor_id) ? 1 : 0;
}

void PSProg::opDiveOnRandomEnemyOfType(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *enemy = this->randomEnemyOfKind((PSKind)instruction.arg);
    if (enemy == nullptr) {
        this->task_state = 0;
        return;
    }
    this->traceOnce("OP_DIVE_ON_RANDOM_ENEMY_OF_TYPE : attaque en pique sans arme pas encore portee, joue comme OP_SET_OBJ_DESTROY_TARGET");
    this->task_state = this->actor->setObjective(OP_SET_OBJ_DESTROY_TARGET, (uint8_t)enemy->actor_id) ? 1 : 0;
}


void PSProg::opOrderObjAndSpot(const PROG &instruction) {
    if (!this->exec) {
        return;
    }
    SCMissionActors *carrier = this->actorOrSelf(instruction.arg);
    uint16_t spot_id = this->extraArg(1);
    if (carrier == nullptr || spot_id == 65535) {
        char text[160];
        snprintf(text, sizeof(text), "OP_ORDER_OBJ_AND_SPOT objet %d, SPOT %d : objet introuvable ou SPOT absent", instruction.arg, spot_id);
        this->traceOnce(text);
        return;
    }
    std::vector<SPOT *> &spots = this->mission->mission->mission_data.spots;
    Vector3D touchdown = carrier->object->position;
    if (carrier->plane != nullptr) {
        touchdown = Vector3D(carrier->plane->x, carrier->plane->y, carrier->plane->z);
    }
    if (spot_id < spots.size()) {
        touchdown += spots[spot_id]->position;
    }
    Vector3D approach = touchdown + Vector3D(0.0f, 1000.0f, -3000.0f);
    PSMission *ps_mission = dynamic_cast<PSMission *>(this->mission);
    auto kept = ps_mission->landing_spots.find(this->actor);
    if (kept == ps_mission->landing_spots.end()) {
        SPOT *approach_spot = new SPOT();
        approach_spot->id = (int)spots.size();
        approach_spot->area_id = -1;
        spots.push_back(approach_spot);
        SPOT *touchdown_spot = new SPOT();
        touchdown_spot->id = (int)spots.size();
        touchdown_spot->area_id = -1;
        spots.push_back(touchdown_spot);
        ps_mission->landing_spots[this->actor] = spots.size() - 2;
        kept = ps_mission->landing_spots.find(this->actor);
        printf("PSProg %d: OP_ORDER_OBJ_AND_SPOT %s#%d se pose sur %s#%d, SPOT %d, toucher (%.1f, %.1f, %.1f), approche (%.1f, %.1f, %.1f), SPOT ajoutes %zu et %zu\n", this->prog_id, this->actor->actor_name.c_str(), this->actor->actor_id, carrier->actor_name.c_str(), carrier->actor_id, spot_id, touchdown.x, touchdown.y, touchdown.z, approach.x, approach.y, approach.z, kept->second, kept->second + 1);
    }
    size_t approach_rank = kept->second;
    spots[approach_rank]->position = approach;
    spots[approach_rank]->origin = approach;
    spots[approach_rank + 1]->position = touchdown;
    spots[approach_rank + 1]->origin = touchdown;
    this->task_state = this->actor->setObjective(OP_SET_OBJ_LAND, (uint8_t)approach_rank) ? 1 : 0;
    if (this->actor->current_command == OP_SET_OBJ_LAND && this->actor->current_command_arg == (uint8_t)approach_rank) {
        this->actor->current_command_arg2 = (uint8_t)(approach_rank + 1);
    }
}

std::string PSProg::instructionName(uint8_t opcode) {
    switch (opcode) {
    case PS_OP_NOOP_5:
        return "OP_NOOP_5";
    case PS_OP_SWAP_WORK_AND_FLAG:
        return "OP_SWAP_WORK_AND_FLAG";
    case PS_OP_ADD_FLAG_TO_WORK:
        return "OP_ADD_FLAG_TO_WORK";
    case PS_OP_ADD_VALUE_TO_FLAG:
        return "OP_ADD_VALUE_TO_FLAG";
    case PS_OP_SUB_FLAG_FROM_WORK:
        return "OP_SUB_FLAG_FROM_WORK";
    case PS_OP_SUB_VALUE_FROM_FLAG:
        return "OP_SUB_VALUE_FROM_FLAG";
    case PS_OP_SUB_WORK_FROM_FLAG:
        return "OP_SUB_WORK_FROM_FLAG";
    case PS_OP_OR_FLAG_WITH_WORK:
        return "OP_OR_FLAG_WITH_WORK";
    case PS_OP_AND_FLAG_WITH_WORK:
        return "OP_AND_FLAG_WITH_WORK";
    case PS_OP_XOR_FLAG_WITH_WORK:
        return "OP_XOR_FLAG_WITH_WORK";
    case PS_OP_MUL_FLAG_WITH_WORK:
        return "OP_MUL_FLAG_WITH_WORK";
    case PS_OP_DIV_WORK_BY_FLAG:
        return "OP_DIV_WORK_BY_FLAG";
    case PS_OP_CMP_WORK_WITH_FLAG:
        return "OP_CMP_WORK_WITH_FLAG";
    case PS_OP_CMP_FLAG_WITH_WORK:
        return "OP_CMP_FLAG_WITH_WORK";
    case PS_OP_MOVE_RESULT_TO_FLAG:
        return "OP_MOVE_RESULT_TO_FLAG";
    case PS_OP_ORDER_FRIENDLY_OF_TYPE:
        return "OP_ORDER_FRIENDLY_OF_TYPE";
    case PS_OP_IS_SCENE_ENABLED:
        return "OP_IS_SCENE_ENABLED";
    case PS_OP_SPAWN_EFFECT_ON_OBJ:
        return "OP_SPAWN_EFFECT_ON_OBJ";
    case PS_OP_FIRE_AT_SPOT:
        return "OP_FIRE_AT_SPOT";
    case PS_OP_SPAWN_AT_SPOT:
        return "OP_SPAWN_AT_SPOT";
    case PS_OP_DETACH_CARRIED:
        return "OP_DETACH_CARRIED";
    case PS_OP_LAUNCH_FROM_OBJ:
        return "OP_LAUNCH_FROM_OBJ";
    case PS_OP_SET_OBJ_DESTROY_TARGET_B:
        return "OP_SET_OBJ_DESTROY_TARGET_B";
    case PS_OP_ATTACK_RANDOM_ENEMY_OF_TYPE:
        return "OP_ATTACK_RANDOM_ENEMY_OF_TYPE";
    case PS_OP_DIVE_ON_RANDOM_ENEMY_OF_TYPE:
        return "OP_DIVE_ON_RANDOM_ENEMY_OF_TYPE";
    case PS_OP_ORDER_OBJ_AND_SPOT:
        return "OP_ORDER_OBJ_AND_SPOT";
    default:
        break;
    }
    auto name = prog_op_names.find((prog_op)opcode);
    if (name != prog_op_names.end()) {
        return name->second;
    }
    return opcode == OP_NOOP ? "OP_NOOP" : "opcode " + std::to_string(opcode);
}

bool PSProg::namesObject(uint8_t opcode) {
    switch (opcode) {
    case PS_OP_SPAWN_EFFECT_ON_OBJ:
    case PS_OP_FIRE_AT_SPOT:
    case PS_OP_SPAWN_AT_SPOT:
    case PS_OP_DETACH_CARRIED:
    case PS_OP_LAUNCH_FROM_OBJ:
    case PS_OP_SET_OBJ_DESTROY_TARGET_B:
    case PS_OP_ORDER_OBJ_AND_SPOT:
        return true;
    default:
        return false;
    }
}
