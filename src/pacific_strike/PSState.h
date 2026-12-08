#pragma once
#include <cstdint>
#include <unordered_map>

class PSState {
public:
    static PSState &getInstance() {
        static PSState instance;
        return instance;
    }
    std::unordered_map<uint16_t, int16_t> flags;

    int16_t getFlag(uint16_t number);
    void setFlag(uint16_t number, int16_t value);
    void Reset();

    // bloc des options du vol de PACIFIC.EXE (dword_7CAE4) : un octet par décalage du bloc ; les listes de valeurs y
    // occupent un mot (deux octets, poids faible d'abord). strike_commander_re/analysis/pacific/PACIFIC_OPTIONS.md
    static const int FLIGHT_OPTION_COUNT = 64;
    uint8_t flight_options[FLIGHT_OPTION_COUNT]{};
    // valeurs posées par la fonction pas encore nommée sub_9E638 de PACIFIC.EXE
    void resetFlightOptions();
    int flightOption(int offset, bool word);
    void setFlightOption(int offset, bool word, int value);

private:
    PSState() {
        this->resetFlightOptions();
    }
};
