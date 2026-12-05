//
//  WOGGameFlowParser.cpp
//  libRealSpace

#include "WOGGameFlowParser.h"

static bool wordArgument(uint8_t opcode) {
    switch (opcode) {
    case 0:
    case 6:
    case 7:
    case 9:
    case 10:
    case 19:
    case 50:
    case 51:
    case 55:
        return true;
    default:
        return false;
    }
}

void WOGGameFlowParser::parseOpCode(uint8_t *data, size_t size, std::vector<EFCT *> *efct_list) {
    size_t i = 0;
    while (i + 1 < size) {
        EFCT *efct = new EFCT();
        efct->opcode = data[i];
        if (wordArgument(efct->opcode) && i + 2 < size) {
            efct->value = (uint16_t)(data[i + 1] | (data[i + 2] << 8));
            i += 3;
        } else {
            efct->value = data[i + 1];
            i += 2;
        }
        efct_list->push_back(efct);
    }
}

void WOGGameFlowParser::parseRequBytes(uint8_t *data, size_t size, std::vector<REQU *> *requ_list) {
    for (size_t i = 0; i + 2 < size; i += 3) {
        REQU *requ = new REQU();
        requ->op = data[i];
        requ->value = (uint16_t)(data[i + 1] | (data[i + 2] << 8));
        requ_list->push_back(requ);
    }
}
