#include "PSMissionParser.h"
#include "../strike_commander/SCenums.h"


bool PSMissionParser::isFlagInstruction(uint8_t opcode) {
    switch (opcode) {
    case 17:
    case 18:
    case 33:
    case 34:
    case 35:
    case 37:
    case 38:
    case 39:
    case 41:
    case 43:
    case 45:
    case 47:
    case 49:
    case 66:
    case 67:
    case 69:
    case 80:
    case 81:
    case 82:
    case 83:
    case 85:
    case 86:
        return true;
    default:
        return false;
    }
}


void PSMissionParser::paseMissionScript(uint8_t *data, size_t size) {
    std::vector<PROG> *prog = new std::vector<PROG>();
    size_t i = 0;
    while (i + 1 < size) {
        PROG tmp;
        tmp.opcode = data[i];
        tmp.arg = data[i + 1];
        i += 2;
        if (tmp.opcode == OP_NOOP && tmp.arg == 0) {
            printf("PSMissionParser: programme %zu, %zu instructions, fin a l'octet %zu\n", this->mission_data.prog.size(), prog->size(), i);
            this->mission_data.prog.push_back(prog);
            prog = new std::vector<PROG>();
            continue;
        }
        std::vector<PROG> extras;
        while (extras.size() < 3 && i + 1 < size && data[i] == OP_SPOT_DATA) {
            PROG extra;
            extra.opcode = OP_SPOT_DATA;
            extra.arg = data[i + 1];
            extras.push_back(extra);
            i += 2;
        }
        if (isFlagInstruction(tmp.opcode) && i + 1 < size) {
            tmp.arg = (uint16_t)(tmp.arg | (data[i] << 8));
            if (data[i + 1] != 5) {
                printf("PSMissionParser: instruction %d a l'octet %zu, marque 5 attendue, %d lu\n", tmp.opcode, i - 2, data[i + 1]);
            }
            i += 2;
        }
        prog->push_back(tmp);
        for (auto &extra : extras) {
            prog->push_back(extra);
        }
    }
    if (prog->size() > 0) {
        printf("PSMissionParser: %zu instructions apres le dernier mot nul\n", prog->size());
    }
    delete prog;
    printf("PSMissionParser: PROG de %zu octets, %zu programmes\n", size, this->mission_data.prog.size());
}

void PSMissionParser::parseMISN(uint8_t *data, size_t size) {
    RSMission::parseMISN(data, size);
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["CAMP"] = std::bind(&PSMissionParser::parseMISN_CAMP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSMissionParser::parseMISN_CAMP(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->campaign.present = true;
    this->campaign.sets_plane_stock = stream.ReadByte() != 0;
    for (uint8_t &stock : this->campaign.plane_stock) {
        stock = stream.ReadByte();
    }
    for (uint8_t &value : this->campaign.unknown_10) {
        value = stream.ReadByte();
    }
    for (uint8_t &wingman : this->campaign.wingmen) {
        wingman = stream.ReadByte();
    }
    this->campaign.variable_71 = stream.ReadByte();
    for (uint8_t &value : this->campaign.variables_150) {
        value = stream.ReadByte();
    }
    this->campaign.flag_6975 = stream.ReadByte();
}

PSMissionParser::PSMissionParser() {
}

PSMissionParser::~PSMissionParser() {
}
