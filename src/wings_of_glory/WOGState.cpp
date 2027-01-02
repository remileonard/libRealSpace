//
//  WOGState.cpp
//  libRealSpace

#include "WOGState.h"
#include "../commons/ByteStream.h"
#include "../commons/ByteWriter.h"
#include "../strike_commander/precomp.h"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>

static const int16_t START_VICTORIES[WOGState::SLOT_COUNT] = {
    0,
    15,
    2,
    3,
    2,
    1,
    1,
    2
};

static const std::string PILOT_NAMES[WOGState::SLOT_COUNT] = {
    "Player",
    "Charles Dearing",
    "Ned Lifeson",
    "Oliver Hallock",
    "Edmond Shikes",
    "Henry Brooks",
    "Jimmy Shaffer",
    "Wilson Turvey"
};

static const std::string MISSION_NAMES[WOGState::SLOT_COUNT] = {
    "PLAYER",
    "CHARLES",
    "LIFESON",
    "HALLOCK",
    "SHIKES",
    "BROOKS",
    "SHAFFER",
    "TURVEY"
};

int WOGState::findPilot(const std::string &actor_name) {
    std::string name = WOGState::upper(actor_name);
    for (int i = 0; i < SLOT_COUNT; i++) {
        if (name.rfind(MISSION_NAMES[i], 0) == 0) {
            return i;
        }
    }
    return -1;
}

// debrief du jeu : victoires aériennes des pilotes du vol ; un pilote présent resté à la base en gagne une, une fois sur deux
void WOGState::applyKills(const std::vector<PilotKills> &flight_kills) {
    std::map<int, int> flown;
    for (const PilotKills &kills : flight_kills) {
        int slot = WOGState::findPilot(kills.pilot);
        if (slot < 0) {
            printf("WOGState: %s n'est pas un pilote de l'escadrille, %d victoires non gardees\n", kills.pilot.c_str(), kills.air);
            continue;
        }
        flown[slot] += kills.air;
    }
    if (flown.empty()) {
        return;
    }
    for (int i = 0; i < SLOT_COUNT; i++) {
        Slot &pilot = this->slots[i];
        bool in_flight = flown.count(i) != 0;
        int victories = 0;
        if (in_flight) {
            victories = flown[i];
        } else if (pilot.flag != 0 && std::rand() % 100 < 50) {
            victories = 1;
        }
        pilot.value += victories;
        printf("WOGState: %s, %s, %d victoires de plus, total %d\n", pilot.name.c_str(), in_flight ? "en vol" : "a la base", victories, pilot.value);
    }
}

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
bool WOGState::isGauntlet() {
    return this->getVariable(FLAG_GAUNTLET) != 0;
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
        this->slots[i].name = PILOT_NAMES[i];
        this->slots[i].value = START_VICTORIES[i];
    }
    this->slots[0].flag = 1;
    this->flight_from_gameflow = false;
    this->mission_chosen = false;
    this->instant_plan.reset();
    this->mission_score = 0.0f;
    uint8_t music = this->flight_options[OPTION_MUSIC];
    uint8_t speech = this->flight_options[OPTION_SPEECH];
    uint8_t text = this->flight_options[OPTION_TEXT];
    this->resetFlightOptions();
    this->flight_options[OPTION_MUSIC] = music;
    this->flight_options[OPTION_SPEECH] = speech;
    this->flight_options[OPTION_TEXT] = text;
}

bool WOGState::isMusicOn() {
    return this->flight_options[OPTION_MUSIC] != 0;
}

bool WOGState::isEngineNoiseOn() {
    return this->flight_options[OPTION_ENGINE_NOISE] != 0;
}

bool WOGState::isSpeechOn() {
    return this->flight_options[OPTION_SPEECH] != 0;
}

bool WOGState::isTextOn() {
    return this->flight_options[OPTION_TEXT] != 0;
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
    this->flight_options[OPTION_SPEECH] = 1;
    this->flight_options[OPTION_TEXT] = 1;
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

std::string WOGState::upper(const std::string &text) {
    std::string result = text;
    for (char &letter : result) {
        letter = (char)toupper((unsigned char)letter);
    }
    return result;
}

bool WOGState::checkVersion(const std::string &filename) {
    std::ifstream file(filename, std::ios::binary);
    std::string version(SAVE_HEADER_SIZE, '\0');
    file.read(&version[0], (std::streamsize)SAVE_HEADER_SIZE);
    return version == SAVE_HEADER;
}

// Noms sans extension, du plus récent au plus ancien.
std::vector<std::string> WOGState::listSaves() {
    std::multimap<std::filesystem::file_time_type, std::string, std::greater<std::filesystem::file_time_type>> by_date;
    std::error_code error;
    for (const auto &entry : std::filesystem::directory_iterator(SAVE_FOLDER, error)) {
        bool save_name = WOGState::upper(entry.path().extension().string()) == ".SAV";
        if (save_name && entry.is_regular_file() && WOGState::checkVersion(entry.path().string())) {
            by_date.emplace(entry.last_write_time(), WOGState::upper(entry.path().stem().string()));
        }
    }
    std::vector<std::string> names;
    for (auto &file : by_date) {
        names.push_back(file.second);
    }
    printf("WOGState: %zu sauvegardes dans %s\n", names.size(), SAVE_FOLDER);
    return names;
}

std::string WOGState::savePath(const std::string &name) {
    std::string wanted = WOGState::upper(name) + ".SAV";
    std::error_code error;
    for (const auto &entry : std::filesystem::directory_iterator(SAVE_FOLDER, error)) {
        if (WOGState::upper(entry.path().filename().string()) == wanted) {
            return entry.path().string();
        }
    }
    return std::string(SAVE_FOLDER) + "/" + wanted;
}

bool WOGState::saveExists(const std::string &name) {
    return std::filesystem::exists(WOGState::savePath(name));
}

void WOGState::writeCampaign(ByteWriter &writer) {
    SCState &game = SCState::getInstance();
    writer.WriteByte(this->mission_chosen ? game.mission_flyed : NO_MISSION);
    writer.WriteByte(game.current_mission);
    writer.WriteByte(game.mission_id != 0 ? game.mission_id : NO_MISSION);
    writer.WriteByte(game.current_scene);
    writer.WriteZeros(SAVED_OLD_FLAG_COUNT);
    for (int i = 0; i < SAVED_MISSION_COUNT; i++) {
        writer.WriteByte(game.mission_flyed_success[(uint8_t)i] ? 1 : 0);
    }
    writer.WriteZeros(SAVED_WEAPON_COUNT * 2);
    for (const Slot &slot : this->slots) {
        writer.WriteShort(slot.value);
        writer.WriteShort(slot.ground_value);
        writer.WriteShort(slot.flag);
    }
}

void WOGState::readCampaign(ByteStream &stream) {
    SCState &game = SCState::getInstance();
    uint8_t chosen_mission = stream.ReadByte();
    this->mission_chosen = chosen_mission != NO_MISSION;
    game.mission_flyed = this->mission_chosen ? chosen_mission : 0;
    game.current_mission = stream.ReadByte();
    uint8_t next_mission = stream.ReadByte();
    game.mission_id = next_mission != NO_MISSION ? next_mission : 0;
    game.current_scene = stream.ReadByte();
    stream.MoveForward(SAVED_OLD_FLAG_COUNT);
    for (int i = 0; i < SAVED_MISSION_COUNT; i++) {
        game.mission_flyed_success[(uint8_t)i] = stream.ReadByte() == 1;
    }
    stream.MoveForward(SAVED_WEAPON_COUNT * 2);
    for (Slot &slot : this->slots) {
        slot.value = stream.ReadShort();
        slot.ground_value = stream.ReadShort();
        slot.flag = stream.ReadShort();
    }
}

// Le jeu n'écrit que 256 octets pour ses 256 variables de 16 bits : les variables 0 à 127.
void WOGState::writeVariables(ByteWriter &writer) {
    for (int i = 0; i < SAVED_VARIABLE_COUNT; i++) {
        writer.WriteShort(this->getVariable((uint16_t)i));
    }
    for (int i = 0; i < SAVED_FLAG_COUNT; i += 8) {
        uint8_t packed = 0;
        for (int bit = 0; bit < 8; bit++) {
            if (this->getVariable((uint16_t)(FIRST_FLAG + i + bit)) != 0) {
                packed |= (uint8_t)(1 << bit);
            }
        }
        writer.WriteByte(packed);
    }
}

void WOGState::readVariables(ByteStream &stream) {
    for (int i = 0; i < SAVED_VARIABLE_COUNT; i++) {
        int16_t value = stream.ReadShort();
        if (value != 0) {
            this->setVariable((uint16_t)i, value);
        }
    }
    for (int i = 0; i < SAVED_FLAG_COUNT; i += 8) {
        uint8_t packed = stream.ReadByte();
        for (int bit = 0; bit < 8; bit++) {
            if ((packed & (1 << bit)) != 0) {
                this->setVariable((uint16_t)(FIRST_FLAG + i + bit), 1);
            }
        }
    }
}

bool WOGState::save(const std::string &filename) {
    SCState &game = SCState::getInstance();
    ByteWriter writer;
    writer.WriteText(SAVE_HEADER);
    this->writeCampaign(writer);
    writer.WriteFixedString(game.player_name, SAVED_NAME_SIZE);
    writer.WriteFixedString(game.player_firstname, SAVED_NAME_SIZE);
    writer.WriteFixedString(this->rank, SAVED_NAME_SIZE);
    writer.WriteShort((int16_t)game.lost_aircraft);
    writer.WriteByte(this->mission_accepted);
    writer.WriteZeros(SAVED_WINGMEN_SIZE);
    writer.WriteZeros(SAVED_STATE_SIZE);
    writer.WriteByte(this->byte_982);
    writer.WriteByte(0);
    this->writeVariables(writer);
    std::filesystem::path folder = std::filesystem::path(filename).parent_path();
    if (!folder.empty()) {
        std::error_code error;
        std::filesystem::create_directories(folder, error);
    }
    if (!writer.SaveToFile(filename)) {
        printf("WOGState: ecriture de %s impossible\n", filename.c_str());
        return false;
    }
    printf("WOGState: %s ecrit, %zu octets, mission %d, ecran %d, %zu variables et drapeaux\n", filename.c_str(), writer.GetSize(), game.current_mission, game.current_scene, this->variables.size());
    return true;
}

bool WOGState::load(const std::string &filename) {
    std::ifstream file(filename, std::ios::binary);
    std::vector<uint8_t> content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (content.size() < SAVE_SIZE || !WOGState::checkVersion(filename)) {
        printf("WOGState: %s refuse, %zu octets, absent ou d'un autre format\n", filename.c_str(), content.size());
        return false;
    }
    SCState &game = SCState::getInstance();
    game.Reset();
    this->Reset();
    ByteStream stream(content.data(), content.size());
    stream.MoveForward(SAVE_HEADER_SIZE);
    this->readCampaign(stream);
    game.player_name = stream.ReadFixedString(SAVED_NAME_SIZE);
    game.player_firstname = stream.ReadFixedString(SAVED_NAME_SIZE);
    this->rank = stream.ReadFixedString(SAVED_NAME_SIZE);
    game.lost_aircraft = stream.ReadShort();
    this->mission_accepted = stream.ReadByte();
    stream.MoveForward(SAVED_WINGMEN_SIZE + SAVED_STATE_SIZE);
    this->byte_982 = stream.ReadByte();
    stream.MoveForward(1);
    this->readVariables(stream);
    printf("WOGState: %s lu, pilote %s %s, %s, mission %d, ecran %d, %d victoires, %zu variables et drapeaux\n", filename.c_str(), game.player_firstname.c_str(), game.player_name.c_str(), this->rank.c_str(), game.current_mission, game.current_scene, this->slots[0].value, this->variables.size());
    return true;
}
