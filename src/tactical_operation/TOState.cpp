#include "TOState.h"
#include <algorithm>
#include <fstream>

static const std::string FILE_HEADER = "SCB1.22";
static const uint8_t NO_VALUE = 255;

static const weapon_ids STOCK_ORDER[] = {
    ID_AIM9J,
    ID_AIM9M,
    ID_AGM65D,
    ID_DURANDAL,
    ID_MK20,
    ID_MK82,
    ID_GBU15,
    ID_LAU3,
    ID_AIM120
};

TOState::TOState() {
    this->wing.assign(WING_SIZE, 0);
    this->characters.assign(CHARACTER_COUNT, 1);
}

void TOState::Reset() {
    this->wing.assign(WING_SIZE, 0);
    this->characters.assign(CHARACTER_COUNT, 1);
    GameState.Reset();
    GameState.mission_report = MissionReport();
    GameState.mission_id = 0;
    GameState.mission_flyed = 0;
    GameState.mission_accepted = false;
    GameState.cash = 0;
    GameState.f16_replacements = 0;
    GameState.score = 0;
    GameState.air_kills = 0;
    GameState.ground_kills = 0;
    for (int i = 0; i < PILOT_COUNT; i++) {
        GameState.pilot_roaster[i] = 1;
    }
    GameState.wingman = "";
}

bool TOState::checkFormat(const std::string &filename, const std::vector<uint8_t> &content) {
    if (content.size() != FILE_SIZE) {
        printf("TOSTATE: %s refuse, %zu octets au lieu de %zu\n", filename.c_str(), content.size(), FILE_SIZE);
        return false;
    }
    if (!std::equal(FILE_HEADER.begin(), FILE_HEADER.end(), content.begin())) {
        printf("TOSTATE: %s refuse, en-tete inconnu\n", filename.c_str());
        return false;
    }
    return true;
}

std::string TOState::readText(ByteStream &stream, int size) {
    std::vector<uint8_t> bytes = stream.ReadBytes(size);
    std::string text(bytes.begin(), bytes.end());
    return text.substr(0, text.find('\0'));
}

void TOState::writeWord(std::vector<uint8_t> &content, int value) {
    content.push_back((uint8_t)(value & 255));
    content.push_back((uint8_t)((value >> 8) & 255));
}

void TOState::writeDword(std::vector<uint8_t> &content, int32_t value) {
    this->writeWord(content, value & 65535);
    this->writeWord(content, (value >> 16) & 65535);
}

void TOState::writeText(std::vector<uint8_t> &content, const std::string &text, int size) {
    std::string written = text.substr(0, size - 1);
    written.resize(size, '\0');
    content.insert(content.end(), written.begin(), written.end());
}

bool TOState::checkVersion(const std::string &filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        printf("TOSTATE: %s absent\n", filename.c_str());
        return false;
    }
    std::string version(FILE_HEADER.size(), '\0');
    file.read(&version[0], FILE_HEADER.size());
    bool valid = version == FILE_HEADER;
    printf("TOSTATE: %s, version %s, valide %d\n", filename.c_str(), version.c_str(), valid);
    return valid;
}

bool TOState::load(const std::string &filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        printf("TOSTATE: %s refuse, lecture impossible\n", filename.c_str());
        return false;
    }
    std::vector<uint8_t> content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (!this->checkFormat(filename, content)) {
        return false;
    }
    this->Reset();
    ByteStream stream(content.data(), content.size());
    stream.ReadBytes(FILE_HEADER.size());
    stream.ReadByte();
    GameState.current_mission = stream.ReadByte();
    GameState.mission_id = stream.ReadByte();
    GameState.current_scene = stream.ReadByte();
    for (int i = 0; i < FLAG_COUNT; i++) {
        GameState.requierd_flags[i] = stream.ReadByte() != 0;
    }
    for (int i = 0; i < MISSION_COUNT; i++) {
        GameState.mission_flyed_success[i] = stream.ReadByte() != 0;
    }
    for (weapon_ids weapon : STOCK_ORDER) {
        GameState.weapon_inventory[weapon] = (int16_t)stream.ReadUShort();
    }
    stream.ReadBytes(HARDPOINT_COUNT * 2);
    GameState.proj_cash = stream.ReadInt32LE() * 1000;
    GameState.cash = GameState.proj_cash;
    GameState.over_head = stream.ReadInt32LE() * 1000;
    GameState.weapons_costs = stream.ReadInt32LE() * 1000;
    GameState.f16_replacements = stream.ReadInt32LE() * 1000;
    for (int i = 0; i < PILOT_COUNT; i++) {
        GameState.kill_board[i][KillBoardType::AIR_KILL] = (int16_t)stream.ReadUShort();
        GameState.kill_board[i][KillBoardType::GROUND_KILL] = (int16_t)stream.ReadUShort();
        GameState.pilot_roaster[i] = (uint8_t)stream.ReadUShort();
    }
    GameState.air_kills = GameState.kill_board[PilotsId::PLAYER][KillBoardType::AIR_KILL];
    GameState.ground_kills = GameState.kill_board[PilotsId::PLAYER][KillBoardType::GROUND_KILL];
    GameState.player_name = this->readText(stream, NAME_SIZE);
    GameState.player_firstname = this->readText(stream, NAME_SIZE);
    GameState.player_callsign = this->readText(stream, NAME_SIZE);
    GameState.lost_aircraft = stream.ReadUShort();
    this->wing = stream.ReadBytes(WING_SIZE);
    std::string wingman(this->wing.begin() + 1, this->wing.begin() + 1 + NAME_SIZE);
    GameState.wingman = wingman.substr(0, wingman.find('\0'));
    this->characters = stream.ReadBytes(CHARACTER_COUNT);
    for (int i = 2; i < 7; i++) {
        GameState.mission_report.results[i] = stream.ReadByte();
    }
    GameState.tune_modifier = stream.ReadByte();
    GameState.score = stream.ReadInt32LE();
    printf("TOSTATE: %s lu, mission %d, scene %d, argent %d, score %d\n", filename.c_str(), GameState.current_mission, GameState.current_scene, GameState.proj_cash, GameState.score);
    return true;
}

bool TOState::save(const std::string &filename) {
    std::vector<uint8_t> content(FILE_HEADER.begin(), FILE_HEADER.end());
    content.push_back(NO_VALUE);
    content.push_back(GameState.current_mission);
    content.push_back(GameState.mission_id);
    content.push_back(GameState.current_scene);
    for (int i = 0; i < FLAG_COUNT; i++) {
        content.push_back(GameState.requierd_flags[i] ? 1 : 0);
    }
    for (int i = 0; i < MISSION_COUNT; i++) {
        content.push_back(GameState.mission_flyed_success[i] ? 1 : 0);
    }
    for (weapon_ids weapon : STOCK_ORDER) {
        this->writeWord(content, GameState.weapon_inventory[weapon]);
    }
    for (int i = 0; i < HARDPOINT_COUNT; i++) {
        content.push_back(NO_VALUE);
        content.push_back(0);
    }
    this->writeDword(content, GameState.proj_cash / 1000);
    this->writeDword(content, GameState.over_head / 1000);
    this->writeDword(content, GameState.weapons_costs / 1000);
    this->writeDword(content, GameState.f16_replacements / 1000);
    for (int i = 0; i < PILOT_COUNT; i++) {
        this->writeWord(content, GameState.kill_board[i][KillBoardType::AIR_KILL]);
        this->writeWord(content, GameState.kill_board[i][KillBoardType::GROUND_KILL]);
        this->writeWord(content, GameState.pilot_roaster[i]);
    }
    this->writeText(content, GameState.player_name, NAME_SIZE);
    this->writeText(content, GameState.player_firstname, NAME_SIZE);
    this->writeText(content, GameState.player_callsign, NAME_SIZE);
    this->writeWord(content, GameState.lost_aircraft);
    std::vector<uint8_t> wingman;
    this->writeText(wingman, GameState.wingman, NAME_SIZE);
    std::copy(wingman.begin(), wingman.end(), this->wing.begin() + 1);
    content.insert(content.end(), this->wing.begin(), this->wing.end());
    content.insert(content.end(), this->characters.begin(), this->characters.end());
    for (int i = 2; i < 7; i++) {
        content.push_back((uint8_t)GameState.mission_report.results[i]);
    }
    content.push_back(GameState.tune_modifier);
    this->writeDword(content, GameState.score);

    std::ofstream file(filename, std::ios::binary);
    file.write(reinterpret_cast<const char *>(content.data()), content.size());
    file.close();
    if (!file) {
        printf("TOSTATE: ecriture de %s impossible\n", filename.c_str());
        return false;
    }
    printf("TOSTATE: %s ecrit, %zu octets, mission %d, scene %d\n", filename.c_str(), content.size(), GameState.current_mission, GameState.current_scene);
    return true;
}
