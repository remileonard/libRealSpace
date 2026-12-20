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
    enum FlightOption {
        OPTION_OBJECT_SHADING = 21,
        OPTION_OBJECT_TEXTURES = 22,
        OPTION_OBJECT_DETAIL = 23,
        OPTION_SKY_TEXTURE = 26,
        OPTION_WATER_TEXTURE = 27,
        OPTION_TERRAIN_DISTANCE = 29,
        OPTION_FLIGHT_CONTROL = 31,
        OPTION_PANNING_CONTROL = 33,
        OPTION_FLIGHT_MODEL = 35,
        OPTION_EASY_LANDINGS = 37,
        OPTION_MIDAIR_COLLISIONS = 38,
        OPTION_SHOW_WEAPON = 39,
        OPTION_RUDDER_PEDALS = 40,
        OPTION_UNLIMITED_AMMO = 41,
        OPTION_EASY_GUN_HITS = 42,
        OPTION_UNNAMED_43 = 43,
        OPTION_UNNAMED_44 = 44,
        OPTION_ENEMY_AI = 45,
        OPTION_UNNAMED_47 = 47,
        OPTION_PALETTE_EFFECTS = 48,
        OPTION_UNNAMED_49 = 49,
        OPTION_WEAPON_CAMERA = 50,
        OPTION_VICTIM_CAMERA = 51,
        OPTION_AUTO_CAMERA_SWITCH = 52,
        OPTION_MUSIC = 53,
        OPTION_SOUND_EFFECTS = 54,
        OPTION_SPEECH = 55,
        OPTION_ENGINE_SOUND = 57
    };
    static const int FLIGHT_OPTION_COUNT = 64;
    uint8_t flight_options[FLIGHT_OPTION_COUNT]{};
    // valeurs posées par la fonction pas encore nommée sub_9E638 de PACIFIC.EXE
    void resetFlightOptions();
    void loadFlightOptions();
    void saveFlightOptions();
    int flightOption(int offset, bool word);
    void setFlightOption(int offset, bool word, int value);

private:
    PSState() {
        this->resetFlightOptions();
        this->loadFlightOptions();
    }
};
