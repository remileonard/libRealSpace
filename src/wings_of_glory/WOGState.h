//
//  WOGState.h
//  libRealSpace

#pragma once
#include "WOGInstantPlan.h"
#include "../strike_commander/precomp.h"
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class ByteStream;
class ByteWriter;

class WOGState {
public:
    static const int SLOT_COUNT = 8;
    struct Slot {
        std::string name;
        int16_t value{ 0 };
        int16_t ground_value{ 0 };
        int16_t flag{ 0 };
    };

    static WOGState &getInstance() {
        static WOGState instance;
        return instance;
    }

    // code de sortie du vol (EXIT de MISN2OP.IFF, GameFlow::run d'OPTHANDL.CPP)
    enum FlightExit : uint8_t {
        EXIT_NONE = 0,
        EXIT_LANDED = 1,
        EXIT_KILLED = 3,
        EXIT_CAPTURED = 4,
        EXIT_FAR_FROM_HOME = 5,
        EXIT_ABORTED = 6,
        EXIT_DISHONOURED = 10,
        EXIT_KILLED_DISHONOURED = 11
    };
    // variable posée à la fin du vol : 2 capturé, 1 posé loin de la base, 0 sinon
    static constexpr uint16_t VARIABLE_LANDING = 255;
    static constexpr uint16_t FLAG_MISSION_SUCCESS = 256;
    // seconde partie de la campagne : l'escadrille vit sous la tente
    static constexpr uint16_t FLAG_TENT = 271;

    // numéro du pilote qui porte ce nom dans les missions, -1 pour un autre nom (recrue, bombardier)
    static int findPilot(const std::string &actor_name);
    // victoires du dernier vol ajoutées à l'escadrille
    void applyKills(const std::vector<PilotKills> &flight_kills);
    int16_t getVariable(uint16_t number);
    void setVariable(uint16_t number, int16_t value);
    void Reset();
    bool save(const std::string &filename);
    bool load(const std::string &filename);
    static constexpr const char *RESUME_FILE = "gensave.tmp";
    static constexpr const char *SAVE_FOLDER = "saved";
    static bool checkVersion(const std::string &filename);
    static std::vector<std::string> listSaves();
    static std::string savePath(const std::string &name);
    static bool saveExists(const std::string &name);

    int16_t work_register{ 0 };
    uint8_t mission_accepted{ 0 };
    uint8_t byte_658{ 255 };
    uint8_t byte_982{ 0 };
    std::string rank;
    Slot slots[SLOT_COUNT];
    // victoires des as du tableau : gardées pendant la session, absentes de la sauvegarde
    static constexpr int ACE_COUNT = 13;
    int16_t ace_victories[ACE_COUNT]{};
    bool flight_from_gameflow{ false };
    bool mission_chosen{ false };
    // mission de Create Mission en cours, points du Gauntlet
    std::optional<WOGInstantPlan> instant_plan;
    float mission_score{ 0.0f };
    static constexpr uint16_t FLAG_GAUNTLET = 765;
    bool isGauntlet();
    std::string last_save_name;
    // options du vol : les octets de la structure BCC40h d'EGLORY.EXE, au même décalage (analysis/wings/WOG_OPTIONS.md)
    static const int FLIGHT_OPTION_COUNT = 48;
    uint8_t flight_options[FLIGHT_OPTION_COUNT]{};
    void resetFlightOptions();
    static constexpr int OPTION_MUSIC = 5;
    static constexpr int OPTION_ENGINE_NOISE = 7;
    static constexpr int OPTION_SPEECH = 8;
    static constexpr int OPTION_TEXT = 9;
    bool isMusicOn();
    bool isEngineNoiseOn();
    bool isSpeechOn();
    bool isTextOn();

private:
    static constexpr const char *SAVE_HEADER = "WWI1.00";
    static constexpr size_t SAVE_HEADER_SIZE = 7;
    static constexpr size_t SAVE_SIZE = 1830;
    static constexpr uint8_t NO_MISSION = 255;
    static constexpr int SAVED_OLD_FLAG_COUNT = 256;
    static constexpr int SAVED_MISSION_COUNT = 100;
    static constexpr int SAVED_WEAPON_COUNT = 9;
    static constexpr size_t SAVED_NAME_SIZE = 15;
    static constexpr int SAVED_WINGMEN_SIZE = 60;
    static constexpr int SAVED_STATE_SIZE = 7;
    static constexpr int SAVED_VARIABLE_COUNT = 128;
    static constexpr int FIRST_FLAG = 256;
    static constexpr int SAVED_FLAG_COUNT = 8192;
    static std::string upper(const std::string &text);
    void writeCampaign(ByteWriter &writer);
    void readCampaign(ByteStream &stream);
    void writeVariables(ByteWriter &writer);
    void readVariables(ByteStream &stream);
    WOGState() {
        this->resetFlightOptions();
    }
    std::unordered_map<uint16_t, int16_t> variables;
};
