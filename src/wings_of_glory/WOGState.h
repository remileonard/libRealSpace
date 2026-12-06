//
//  WOGState.h
//  libRealSpace

#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

class WOGState {
public:
    static const int SLOT_COUNT = 8;
    struct Slot {
        std::string name;
        int16_t value{ 0 };
        int16_t flag{ 0 };
    };

    static WOGState &getInstance() {
        static WOGState instance;
        return instance;
    }

    int16_t getVariable(uint16_t number);
    void setVariable(uint16_t number, int16_t value);
    void Reset();

    int16_t work_register{ 0 };
    uint8_t mission_accepted{ 0 };
    uint8_t byte_658{ 255 };
    uint8_t byte_982{ 0 };
    std::string rank;
    Slot slots[SLOT_COUNT];
    bool flight_from_gameflow{ false };
    // options du vol : les octets de la structure BCC40h d'EGLORY.EXE, au même décalage (analysis/wings/WOG_OPTIONS.md)
    static const int FLIGHT_OPTION_COUNT = 48;
    uint8_t flight_options[FLIGHT_OPTION_COUNT]{};
    void resetFlightOptions();

private:
    WOGState() {
        this->resetFlightOptions();
    }
    std::unordered_map<uint16_t, int16_t> variables;
};
