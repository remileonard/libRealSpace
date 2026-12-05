//
//  WOGState.cpp
//  libRealSpace

#include "WOGState.h"

int16_t WOGState::getVariable(uint16_t number) {
    auto found = this->variables.find(number);
    if (found == this->variables.end()) {
        return 0;
    }
    return found->second;
}

void WOGState::setVariable(uint16_t number, int16_t value) {
    if (number < 256) {
        this->variables[number] = value;
    } else {
        this->variables[number] = value != 0 ? 1 : 0;
    }
}
void WOGState::Reset() {
    this->variables.clear();
    this->work_register = 0;
    this->mission_accepted = 0;
    this->byte_658 = 255;
    this->byte_982 = 0;
    this->rank.clear();
    for (int i = 0; i < SLOT_COUNT; i++) {
        this->slots[i] = Slot();
    }
    this->slots[0].flag = 1;
    this->flight_from_gameflow = false;
}
