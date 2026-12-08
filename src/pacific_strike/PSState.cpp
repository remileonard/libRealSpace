#include "PSState.h"

int16_t PSState::getFlag(uint16_t number) {
    auto found = this->flags.find(number);
    if (found == this->flags.end()) {
        return 0;
    }
    if (number < 256) {
        return found->second;
    }
    return found->second != 0 ? 1 : 0;
}

void PSState::setFlag(uint16_t number, int16_t value) {
    if (number < 256) {
        this->flags[number] = value;
    } else {
        this->flags[number] = value != 0 ? 1 : 0;
    }
}

void PSState::Reset() {
    this->flags.clear();
}

void PSState::resetFlightOptions() {
    for (int i = 0; i < FLIGHT_OPTION_COUNT; i++) {
        this->flight_options[i] = 0;
    }
    this->flight_options[4] = 2;
    this->flight_options[14] = 2;
    this->flight_options[21] = 1;
    this->flight_options[22] = 1;
    this->flight_options[25] = 1;
    this->setFlightOption(29, true, 4);
    this->setFlightOption(31, true, 2);
    this->setFlightOption(33, true, 2);
    this->setFlightOption(35, true, 1);
    this->flight_options[38] = 1;
    this->flight_options[48] = 1;
    this->flight_options[49] = 1;
    this->flight_options[52] = 1;
}

int PSState::flightOption(int offset, bool word) {
    if (word) {
        return (int)(int16_t)(this->flight_options[offset] | (this->flight_options[offset + 1] << 8));
    }
    return this->flight_options[offset];
}

void PSState::setFlightOption(int offset, bool word, int value) {
    this->flight_options[offset] = (uint8_t)(value & 0xFF);
    if (word) {
        this->flight_options[offset + 1] = (uint8_t)((value >> 8) & 0xFF);
    }
}
