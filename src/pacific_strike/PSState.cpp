#include "PSState.h"
#include "../engine/Config.hpp"
#include <cstdio>

struct SavedOption {
    PSState::FlightOption option;
    bool word;
    const char *key;
};

static const char *OPTIONS_SECTION = "PacificStrike";
static const char *CONFIG_FILE = "./assets/config.ini";

static const SavedOption SAVED_OPTIONS[] = {
    {
        PSState::OPTION_OBJECT_SHADING,
        false,
        "object_shading"
    },
    {
        PSState::OPTION_OBJECT_TEXTURES,
        false,
        "object_textures"
    },
    {
        PSState::OPTION_OBJECT_DETAIL,
        true,
        "object_detail"
    },
    {
        PSState::OPTION_SKY_TEXTURE,
        false,
        "sky_texture"
    },
    {
        PSState::OPTION_WATER_TEXTURE,
        false,
        "water_texture"
    },
    {
        PSState::OPTION_TERRAIN_DISTANCE,
        true,
        "terrain_distance"
    },
    {
        PSState::OPTION_FLIGHT_CONTROL,
        true,
        "flight_control"
    },
    {
        PSState::OPTION_PANNING_CONTROL,
        true,
        "panning_control"
    },
    {
        PSState::OPTION_FLIGHT_MODEL,
        true,
        "flight_model"
    },
    {
        PSState::OPTION_EASY_LANDINGS,
        false,
        "easy_landings"
    },
    {
        PSState::OPTION_MIDAIR_COLLISIONS,
        false,
        "midair_collisions"
    },
    {
        PSState::OPTION_SHOW_WEAPON,
        false,
        "show_weapon"
    },
    {
        PSState::OPTION_RUDDER_PEDALS,
        false,
        "rudder_pedals"
    },
    {
        PSState::OPTION_UNLIMITED_AMMO,
        false,
        "unlimited_ammo"
    },
    {
        PSState::OPTION_EASY_GUN_HITS,
        false,
        "easy_gun_hits"
    },
    {
        PSState::OPTION_UNNAMED_43,
        false,
        "option_43"
    },
    {
        PSState::OPTION_UNNAMED_44,
        false,
        "option_44"
    },
    {
        PSState::OPTION_ENEMY_AI,
        true,
        "enemy_ai"
    },
    {
        PSState::OPTION_UNNAMED_47,
        false,
        "option_47"
    },
    {
        PSState::OPTION_PALETTE_EFFECTS,
        false,
        "palette_effects"
    },
    {
        PSState::OPTION_UNNAMED_49,
        false,
        "option_49"
    },
    {
        PSState::OPTION_WEAPON_CAMERA,
        false,
        "weapon_camera"
    },
    {
        PSState::OPTION_VICTIM_CAMERA,
        false,
        "victim_camera"
    },
    {
        PSState::OPTION_AUTO_CAMERA_SWITCH,
        false,
        "auto_camera_switch"
    },
    {
        PSState::OPTION_MUSIC,
        false,
        "music"
    },
    {
        PSState::OPTION_SOUND_EFFECTS,
        false,
        "sound_effects"
    },
    {
        PSState::OPTION_SPEECH,
        false,
        "speech"
    },
    {
        PSState::OPTION_ENGINE_SOUND,
        false,
        "engine_sound"
    }
};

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
    this->flight_options[OPTION_AUTO_CAMERA_SWITCH] = 1;
    this->flight_options[OPTION_WATER_TEXTURE] = 1;
    this->flight_options[OPTION_MUSIC] = 1;
    this->flight_options[OPTION_SOUND_EFFECTS] = 1;
    this->flight_options[OPTION_SPEECH] = 1;
    this->flight_options[OPTION_ENGINE_SOUND] = 1;
}

void PSState::loadFlightOptions() {
    Config &config = Config::getInstance();
    for (const SavedOption &saved : SAVED_OPTIONS) {
        int value = config.getInt(OPTIONS_SECTION, saved.key, this->flightOption(saved.option, saved.word));
        this->setFlightOption(saved.option, saved.word, value);
    }
    printf("PSState: options du vol lues dans [%s], modele de vol %d, IA ennemie %d\n", OPTIONS_SECTION, this->flightOption(OPTION_FLIGHT_MODEL, true), this->flightOption(OPTION_ENEMY_AI, true));
}

void PSState::saveFlightOptions() {
    Config &config = Config::getInstance();
    for (const SavedOption &saved : SAVED_OPTIONS) {
        config.setInt(OPTIONS_SECTION, saved.key, this->flightOption(saved.option, saved.word));
    }
    config.save(CONFIG_FILE);
    printf("PSState: options du vol ecrites dans %s, section [%s]\n", CONFIG_FILE, OPTIONS_SECTION);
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
