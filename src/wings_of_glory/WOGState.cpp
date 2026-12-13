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
    this->resetFlightOptions();
}

// valeurs de départ choisies par libRealSpace (le fichier OPTIONS.CFG du jeu n'est pas lu) : le réalisme comme les
// réglages par défaut de WOGPlane, caméras, son, armes et ombres actifs, détail à 100 %
void WOGState::resetFlightOptions() {
    for (int i = 0; i < FLIGHT_OPTION_COUNT; i++) {
        this->flight_options[i] = 0;
    }
    this->flight_options[2] = 1;
    this->flight_options[3] = 1;
    this->flight_options[4] = 1;
    this->flight_options[5] = 1;
    this->flight_options[6] = 1;
    this->flight_options[7] = 1;
    this->flight_options[12] = 1;
    this->flight_options[13] = 1;
    this->flight_options[16] = 4;
    this->flight_options[20] = 4;
    this->flight_options[22] = 4;
    this->flight_options[30] = 5;
    this->flight_options[32] = 1;
    this->flight_options[33] = 1;
    this->flight_options[38] = 1;
    this->flight_options[39] = 1;
    this->flight_options[40] = 1;
    this->flight_options[44] = 1;
}
