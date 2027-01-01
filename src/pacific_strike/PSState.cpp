#include "PSState.h"
#include "PSFlagsParser.h"
#include "PSMiscParser.h"
#include "PSStringParser.h"
#include "../commons/ByteStream.h"
#include "../commons/ByteWriter.h"
#include "../engine/Config.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>

static const char *OPTIONS_SECTION = "PacificStrike";
static const char *CONFIG_FILE = "./assets/config.ini";

static const std::map<int, std::string> BYTE_OPTIONS = {
    {PSState::OPTION_OBJECT_SHADING, "object_shading"},
    {PSState::OPTION_OBJECT_TEXTURES, "object_textures"},
    {PSState::OPTION_SKY_TEXTURE, "sky_texture"},
    {PSState::OPTION_WATER_TEXTURE, "water_texture"},
    {PSState::OPTION_EASY_LANDINGS, "easy_landings"},
    {PSState::OPTION_MIDAIR_COLLISIONS, "midair_collisions"},
    {PSState::OPTION_SHOW_WEAPON, "show_weapon"},
    {PSState::OPTION_RUDDER_PEDALS, "rudder_pedals"},
    {PSState::OPTION_UNLIMITED_AMMO, "unlimited_ammo"},
    {PSState::OPTION_EASY_GUN_HITS, "easy_gun_hits"},
    {PSState::OPTION_UNNAMED_43, "option_43"},
    {PSState::OPTION_UNNAMED_44, "option_44"},
    {PSState::OPTION_UNNAMED_47, "option_47"},
    {PSState::OPTION_PALETTE_EFFECTS, "palette_effects"},
    {PSState::OPTION_UNNAMED_49, "option_49"},
    {PSState::OPTION_WEAPON_CAMERA, "weapon_camera"},
    {PSState::OPTION_VICTIM_CAMERA, "victim_camera"},
    {PSState::OPTION_AUTO_CAMERA_SWITCH, "auto_camera_switch"},
    {PSState::OPTION_MUSIC, "music"},
    {PSState::OPTION_SOUND_EFFECTS, "sound_effects"},
    {PSState::OPTION_SPEECH, "speech"},
    {PSState::OPTION_ENGINE_SOUND, "engine_sound"}
};

static const std::map<int, std::string> WORD_OPTIONS = {
    {PSState::OPTION_OBJECT_DETAIL, "object_detail"},
    {PSState::OPTION_TERRAIN_DISTANCE, "terrain_distance"},
    {PSState::OPTION_FLIGHT_CONTROL, "flight_control"},
    {PSState::OPTION_PANNING_CONTROL, "panning_control"},
    {PSState::OPTION_FLIGHT_MODEL, "flight_model"},
    {PSState::OPTION_ENEMY_AI, "enemy_ai"}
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

void PSState::clearPlans() {
    this->launch_plan = PSLaunchPlan();
    this->flight_plan.reset();
    this->original_plan.reset();
    this->instant_plan.reset();
    this->setFlag(FLAG_MISSION_EDITED, 0);
}

void PSState::Reset() {
    this->flags.clear();
    this->score = 0;
    this->mission_chosen = false;
    this->byte_1382 = 0;
    this->report = FlightReport();
    this->clearPlans();
    this->loadStartingFlags();
    this->loadPilots();
}

std::string PSState::upper(const std::string &text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(), ::toupper);
    return result;
}

bool PSState::checkVersion(const std::string &filename) {
    std::ifstream file(filename, std::ios::binary);
    std::string version(SAVE_HEADER_SIZE, '\0');
    file.read(&version[0], (std::streamsize)SAVE_HEADER_SIZE);
    return version == SAVE_HEADER;
}

std::vector<std::string> PSState::listSaves() {
    std::multimap<std::filesystem::file_time_type, std::string, std::greater<std::filesystem::file_time_type>> by_date;
    for (const auto &entry : std::filesystem::directory_iterator(".")) {
        std::string filename = entry.path().filename().string();
        bool save_name = PSState::upper(entry.path().extension().string()) == ".SAV";
        if (save_name && entry.is_regular_file() && PSState::checkVersion(filename)) {
            by_date.emplace(entry.last_write_time(), entry.path().stem().string());
        }
    }
    std::vector<std::string> names;
    for (auto &file : by_date) {
        names.push_back(file.second);
    }
    printf("PSState: %zu sauvegardes trouvees\n", names.size());
    return names;
}

std::string PSState::savePath(const std::string &name) {
    std::string wanted = PSState::upper(name) + ".SAV";
    for (const auto &entry : std::filesystem::directory_iterator(".")) {
        std::string filename = entry.path().filename().string();
        if (PSState::upper(filename) == wanted) {
            return filename;
        }
    }
    return wanted;
}

bool PSState::saveExists(const std::string &name) {
    return std::filesystem::exists(PSState::savePath(name));
}

bool PSState::checkFormat(const std::string &filename, const std::vector<uint8_t> &content) {
    if (content.size() < SAVE_SIZE || !std::equal(content.begin(), content.begin() + SAVE_HEADER_SIZE, SAVE_HEADER)) {
        printf("PSState: %s refuse, %zu octets, absent ou d'un autre format\n", filename.c_str(), content.size());
        return false;
    }
    bool has_plan = content[SAVE_SIZE - 2] != 0 || content[SAVE_SIZE - 1] != 0;
    if (has_plan && content.size() < SAVE_SIZE + SAVED_PLAN_SIZE) {
        printf("PSState: %s refuse, plan de vol incomplet\n", filename.c_str());
        return false;
    }
    return true;
}

void PSState::writeCampaign(ByteWriter &writer) {
    SCState &game = SCState::getInstance();
    writer.WriteByte(this->mission_chosen ? game.mission_flyed : NO_MISSION);
    writer.WriteByte(game.current_mission);
    writer.WriteByte(game.mission_id != 0 ? game.mission_id : NO_MISSION);
    writer.WriteByte(game.current_scene);
    for (int i = 0; i < SAVED_MISSION_COUNT; i++) {
        writer.WriteByte(game.mission_flyed_success[(uint8_t)i] ? 1 : 0);
    }
    for (int i = 0; i < DEPARTURE_PLACES; i++) {
        writer.WriteByte(255);
        writer.WriteShort(0);
    }
    writer.WriteZeros(4);
    writer.WriteByte(this->byte_1382);
    writer.WriteInt32LE(this->score);
    for (int i = 0; i < PILOT_COUNT; i++) {
        bool available = i == PILOT_PLAYER || this->getFlag(PSState::pilotStatusVariable(i)) == PILOT_AVAILABLE;
        writer.WriteFixedString(this->pilots[i].name, SAVED_NAME_SIZE);
        writer.WriteShort((int16_t)this->pilots[i].air);
        writer.WriteShort((int16_t)this->pilots[i].ground);
        writer.WriteShort((int16_t)this->pilots[i].ships);
        writer.WriteByte(available ? 1 : 0);
    }
}

void PSState::readCampaign(ByteStream &stream) {
    SCState &game = SCState::getInstance();
    uint8_t chosen_mission = stream.ReadByte();
    this->mission_chosen = chosen_mission != NO_MISSION;
    game.mission_flyed = this->mission_chosen ? chosen_mission : 0;
    game.current_mission = stream.ReadByte();
    uint8_t next_mission = stream.ReadByte();
    game.mission_id = next_mission != NO_MISSION ? next_mission : 0;
    game.current_scene = stream.ReadByte();
    for (int i = 0; i < SAVED_MISSION_COUNT; i++) {
        game.mission_flyed_success[(uint8_t)i] = stream.ReadByte() == 1;
    }
    stream.MoveForward(DEPARTURE_PLACES * 3 + 4);
    uint8_t saved_1382 = stream.ReadByte();
    this->byte_1382 = saved_1382 != 0 ? saved_1382 : 1;
    this->score = stream.ReadInt32LE();
    for (PilotRecord &pilot : this->pilots) {
        pilot.name = stream.ReadFixedString(SAVED_NAME_SIZE);
        pilot.air = stream.ReadShort();
        pilot.ground = stream.ReadShort();
        pilot.ships = stream.ReadShort();
        stream.MoveForward(1);
    }
}

void PSState::writeFlags(ByteWriter &writer) {
    for (int i = 0; i < SAVED_VARIABLE_COUNT; i++) {
        writer.WriteShort(this->getFlag((uint16_t)i));
    }
    for (int i = 0; i < SAVED_FLAG_COUNT; i += 8) {
        uint8_t packed = 0;
        for (int bit = 0; bit < 8; bit++) {
            if (this->getFlag((uint16_t)(SAVED_VARIABLE_COUNT + i + bit)) != 0) {
                packed |= (uint8_t)(1 << bit);
            }
        }
        writer.WriteByte(packed);
    }
}

void PSState::readFlags(ByteStream &stream) {
    this->flags.clear();
    for (int i = 0; i < SAVED_VARIABLE_COUNT; i++) {
        int16_t value = stream.ReadShort();
        if (value != 0) {
            this->setFlag((uint16_t)i, value);
        }
    }
    for (int i = 0; i < SAVED_FLAG_COUNT; i += 8) {
        uint8_t packed = stream.ReadByte();
        for (int bit = 0; bit < 8; bit++) {
            if ((packed & (1 << bit)) != 0) {
                this->setFlag((uint16_t)(SAVED_VARIABLE_COUNT + i + bit), 1);
            }
        }
    }
}

void PSState::writePlan(ByteWriter &writer) {
    if (!this->flight_plan.has_value()) {
        writer.WriteUShort(0);
        return;
    }
    ByteWriter plan;
    this->flight_plan->write(plan);
    writer.WriteByte(plan.GetBytes()[0]);
    writer.WriteByte(plan.GetBytes()[1]);
    writer.WriteBytes(plan.GetBytes());
}

void PSState::readPlan(ByteStream &stream) {
    if (stream.ReadUShort() == 0) {
        return;
    }
    AssetManager &Assets = AssetManager::getInstance();
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
    PSStringParser strings;
    strings.InitFromRam(entry->data, entry->size);
    PSFlightPlan plan(strings);
    plan.read(stream);
    this->flight_plan = plan;
}

bool PSState::save(const std::string &filename) {
    SCState &game = SCState::getInstance();
    this->setFlag(VAR_SAVED, VAR_SAVED);
    ByteWriter writer;
    writer.WriteText(SAVE_HEADER);
    this->writeCampaign(writer);
    this->writeFlags(writer);
    writer.WriteFixedString(game.player_firstname, SAVED_NAME_SIZE);
    writer.WriteFixedString(game.player_name, SAVED_NAME_SIZE);
    writer.WriteFixedString(game.player_callsign, SAVED_NAME_SIZE);
    writer.WriteShort((int16_t)game.lost_aircraft);
    writer.WriteByte(game.mission_accepted ? 1 : 0);
    writer.WriteFixedString(game.wingman, SAVED_NAME_SIZE);
    writer.WriteFixedString(game.wingman_second, SAVED_NAME_SIZE);
    writer.WriteFixedString(game.wingman_third, SAVED_NAME_SIZE);
    this->writePlan(writer);
    if (!writer.SaveToFile(filename)) {
        printf("PSState: ecriture de %s impossible\n", filename.c_str());
        return false;
    }
    printf("PSState: %s ecrit, %zu octets, mission %d, ecran %d, plan de vol %s\n", filename.c_str(), writer.GetSize(), game.current_mission, game.current_scene, this->flight_plan.has_value() ? "present" : "absent");
    return true;
}

bool PSState::load(const std::string &filename) {
    std::ifstream file(filename, std::ios::binary);
    std::vector<uint8_t> content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (!this->checkFormat(filename, content)) {
        return false;
    }
    SCState &game = SCState::getInstance();
    game.Reset();
    this->clearPlans();
    this->report = FlightReport();
    ByteStream stream(content.data(), content.size());
    stream.MoveForward(SAVE_HEADER_SIZE);
    this->readCampaign(stream);
    this->readFlags(stream);
    game.player_firstname = stream.ReadFixedString(SAVED_NAME_SIZE);
    game.player_name = stream.ReadFixedString(SAVED_NAME_SIZE);
    game.player_callsign = stream.ReadFixedString(SAVED_NAME_SIZE);
    game.lost_aircraft = stream.ReadShort();
    game.mission_accepted = stream.ReadByte() != 0;
    game.wingman = stream.ReadFixedString(SAVED_NAME_SIZE);
    game.wingman_second = stream.ReadFixedString(SAVED_NAME_SIZE);
    game.wingman_third = stream.ReadFixedString(SAVED_NAME_SIZE);
    this->readPlan(stream);
    printf("PSState: %s lu, pilote %s, mission %d, ecran %d, score %d, %zu variables et drapeaux, plan de vol %s\n", filename.c_str(), game.player_callsign.c_str(), game.current_mission, game.current_scene, this->score, this->flags.size(), this->flight_plan.has_value() ? "present" : "absent");
    return true;
}

void PSState::loadStartingFlags() {
    AssetManager &Assets = AssetManager::getInstance();
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "FLAGS.IFF");
    if (entry == nullptr) {
        printf("PSState: FLAGS.IFF introuvable\n");
        return;
    }
    PSFlagsParser parser;
    parser.InitFromRam(entry->data, entry->size);
    for (size_t i = 0; i < parser.values.size(); i++) {
        if (parser.values[i] == 0) {
            continue;
        }
        this->setFlag((uint16_t)i, parser.values[i]);
        printf("PSState: FLAGS.IFF, variable %zu = %d\n", i, parser.values[i]);
    }
}

void PSState::loadPilots() {
    for (auto &pilot : this->pilots) {
        pilot = PilotRecord();
    }
    AssetManager &Assets = AssetManager::getInstance();
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "MISC.IFF");
    if (entry == nullptr) {
        printf("PSState: MISC.IFF introuvable\n");
        return;
    }
    PSMiscParser parser;
    parser.InitFromRam(entry->data, entry->size);
    for (size_t i = 0; i < parser.kills.size() && i + 1 < this->pilots.size(); i++) {
        PilotRecord &pilot = this->pilots[i + 1];
        pilot.name = parser.kills[i].name;
        pilot.air = parser.kills[i].air;
        pilot.ground = parser.kills[i].ground;
        pilot.ships = parser.kills[i].ships;
        printf("PSState: MISC.IFF, pilote %zu %s, victoires %d air %d sol %d navires\n", i + 1, pilot.name.c_str(), pilot.air, pilot.ground, pilot.ships);
    }
}

int PSState::pilotIndex(const std::string &name) {
    std::string wanted = name;
    std::transform(wanted.begin(), wanted.end(), wanted.begin(), ::toupper);
    for (int i = 1; i < PILOT_COUNT; i++) {
        std::string known = this->pilots[i].name;
        std::transform(known.begin(), known.end(), known.begin(), ::toupper);
        if (!known.empty() && known == wanted) {
            return i;
        }
    }
    return -1;
}

uint16_t PSState::pilotStatusVariable(int pilot) {
    return (uint16_t)(72 + pilot);
}

uint16_t PSState::pilotDeathFlag(int pilot) {
    if (pilot < PILOT_SQUINTS || pilot > PILOT_SLICK) {
        return 0;
    }
    return (uint16_t)(2338 + pilot);
}

void PSState::applyKills() {
    this->setFlag(VAR_SHIP_KILLED, 0);
    this->setFlag(FLAG_GROUND_KILLED, 0);
    for (uint16_t number = FLAG_PLAYER_FEW_KILLS; number <= FLAG_WINGMEN_MANY_KILLS; number++) {
        this->setFlag(number, 0);
    }
    for (int i = 1; i < PILOT_COUNT; i++) {
        this->setFlag((uint16_t)(VAR_PILOT_HAS_KILLS + i), 0);
    }
    int player_air = 0;
    int others_air = 0;
    for (const FlightKills &kills : this->report.kills) {
        if (kills.ground != 0) {
            this->setFlag(FLAG_GROUND_KILLED, 1);
        }
        if (kills.ships != 0) {
            this->setFlag(VAR_SHIP_KILLED, 1);
        }
        int index = kills.player ? (int)PILOT_PLAYER : this->pilotIndex(kills.pilot);
        if (kills.player) {
            player_air += kills.air;
        } else {
            others_air += kills.air;
        }
        printf("PSState: %s (pilote %d), victoires du vol %d air %d sol %d navires\n", kills.pilot.c_str(), index, kills.air, kills.ground, kills.ships);
        if (index < 0 || kills.air + kills.ground + kills.ships == 0) {
            continue;
        }
        if (!kills.player) {
            this->setFlag((uint16_t)(VAR_PILOT_HAS_KILLS + index), 1);
        }
        this->pilots[index].air += kills.air;
        this->pilots[index].ground += kills.ground;
        this->pilots[index].ships += kills.ships;
    }
    uint16_t player_flag = FLAG_PLAYER_FEW_KILLS;
    if (player_air > 5) {
        player_flag = FLAG_PLAYER_MANY_KILLS;
    } else if (player_air > 2) {
        player_flag = FLAG_PLAYER_SOME_KILLS;
    }
    uint16_t others_flag = FLAG_WINGMEN_FEW_KILLS;
    if (others_air > 5) {
        others_flag = FLAG_WINGMEN_MANY_KILLS;
    } else if (others_air > 2) {
        others_flag = FLAG_WINGMEN_SOME_KILLS;
    }
    this->setFlag(player_flag, 1);
    this->setFlag(others_flag, 1);
    if (this->pilots[PILOT_NOODLES].air + this->pilots[PILOT_NOODLES].ships > 1) {
        this->setFlag(FLAG_NOODLES_HAS_KILLS, 1);
    }
    printf("PSState: avions abattus, joueur %d (drapeau %d), equipiers %d (drapeau %d)\n", player_air, player_flag, others_air, others_flag);
}

void PSState::applyScore() {
    static const std::map<int, uint16_t> medals = {
        {12000, 2173},
        {19000, 2175},
        {26000, 2176},
        {33000, 2170},
        {40000, 2177},
        {47000, 2171}
    };
    this->score += this->report.score;
    printf("PSState: score du vol %d, total %d\n", this->report.score, this->score);
    if (this->score >= 2500 && this->getFlag(2127) == 0) {
        this->setFlag(2130, 1);
        printf("PSState: palier de 2500 points, drapeau 2130 pose\n");
    }
    if (this->score >= 5000 && this->getFlag(2128) == 0 && this->getFlag(2130) == 0) {
        this->setFlag(2131, 1);
        printf("PSState: palier de 5000 points, drapeau 2131 pose\n");
    }
    for (auto &medal : medals) {
        uint16_t already_given = medal.second + 20;
        if (this->score >= medal.first && this->getFlag(already_given) == 0) {
            this->setFlag(medal.second, 1);
            this->setFlag(FLAG_SCORE_MEDAL, 1);
            printf("PSState: palier de %d points, drapeau %d pose\n", medal.first, medal.second);
        }
    }
}

void PSState::applyReport() {
    this->applyKills();
    this->applyScore();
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
    for (auto &option : BYTE_OPTIONS) {
        this->setFlightOption(option.first, false, config.getInt(OPTIONS_SECTION, option.second, this->flightOption(option.first, false)));
    }
    for (auto &option : WORD_OPTIONS) {
        this->setFlightOption(option.first, true, config.getInt(OPTIONS_SECTION, option.second, this->flightOption(option.first, true)));
    }
    printf("PSState: options du vol lues dans [%s], modele de vol %d, IA ennemie %d\n", OPTIONS_SECTION, this->flightOption(OPTION_FLIGHT_MODEL, true), this->flightOption(OPTION_ENEMY_AI, true));
}

void PSState::saveFlightOptions() {
    Config &config = Config::getInstance();
    for (auto &option : BYTE_OPTIONS) {
        config.setInt(OPTIONS_SECTION, option.second, this->flightOption(option.first, false));
    }
    for (auto &option : WORD_OPTIONS) {
        config.setInt(OPTIONS_SECTION, option.second, this->flightOption(option.first, true));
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
