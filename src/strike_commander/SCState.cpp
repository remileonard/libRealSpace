#include "precomp.h"
#include <fstream>
#include <vector>
#include <cstdint>
#include <iostream>
//
//  SCState.cpp
//  libRealSpace
//
//  Created by Rémi LEONARD on 09/09/2024.
//  Copyright (c) 2013 Fabien Sanglard. All rights reserved.
//
SCState::SCState() {
    
}

bool SCState::checkVersion(std::string filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        printf("SCSTATE: %s absent\n", filename.c_str());
        return false;
    }
    std::string version(7, '\0');
    file.read(&version[0], 7);
    bool valid = version == "SCB1.22";
    printf("SCSTATE: %s, version %s, valide %d\n", filename.c_str(), version.c_str(), valid);
    return valid;
}
bool SCState::Load(std::string filename) {
    const size_t file_size = 593;

    
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        printf("SCSTATE: %s refuse, lecture impossible\n", filename.c_str());
        return false;
    }

    std::vector<uint8_t> buffer((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    if (buffer.size() != file_size) {
        printf("SCSTATE: %s refuse, %zu octets au lieu de %zu\n", filename.c_str(), buffer.size(), file_size);
        return false;
    }
    std::string header = std::string(buffer.begin(), buffer.begin() + 7);
    if (header != "SCB1.22") {
        printf("SCSTATE: %s refuse, en-tete inconnu\n", filename.c_str());
        return false;
    }
    for (int i=0; i<256; i++) {
        this->requierd_flags[i] = buffer[0x0B + i];
    }
    for (int i=0; i<46; i++) {
        this->mission_flyed_success[i] = buffer[0x10B + i];
    }
    /*
        018D - 018E - Amount of money lost
        0189 - 018A - Bank balance
    */
    this->proj_cash = (0 | (buffer[0x18A] << 8) | buffer[0x189]) * 1000;
    this->cash = this->proj_cash;
    this->over_head = (0 | (buffer[0x18E] << 8) | buffer[0x18D]) * 1000;
    /*
        0191 - 0194 - Achats du catalogue pas encore payes, en milliers (Gameflow_SaveGameFile_4DAE8 : dword [partie+643])
    */
    this->weapons_costs = (buffer[0x191] | (buffer[0x192] << 8) | (buffer[0x193] << 16) | (buffer[0x194] << 24)) * 1000;

    /*
        024D - 024E - Current Score
    */
    this->score = 0 | (buffer[0x24E] << 8) | buffer[0x24D];
    /*
        0205 - 0206 - Total des avions perdus (Gameflow_SaveGameFile_4DAE8 : mot [partie+980])
    */
    this->lost_aircraft = (buffer[0x206] << 8) | buffer[0x205];
    /*
        019B - # of ground kills
        0199 - # of Air Kills
    */
    /*
        01C9 - 01DC - Player Last Name
    */
    this->player_name = std::string(buffer.begin() + 0x1C9, buffer.begin() + 0x1DC);
    this->player_name = this->player_name.substr(0, this->player_name.find('\0'));
    this->player_name.shrink_to_fit();
    /*
        01DD - 01F0 - Player First Name
    */
    this->player_firstname = std::string(buffer.begin() + 0x1DD, buffer.begin() + 0x1F0);
    this->player_firstname = this->player_firstname.substr(0, this->player_firstname.find('\0'));
    this->player_firstname.shrink_to_fit();
    /*
        01F1 - 0204 - Player Callsign
    */
    this->player_callsign = std::string(buffer.begin() + 0x1F1, buffer.begin() + 0x204);
    this->player_callsign = this->player_callsign.substr(0, this->player_callsign.find('\0'));
    this->player_callsign.shrink_to_fit();
    /*
        208 - 21B - WingMan
    */
    this->wingman = std::string(buffer.begin() + 0x208, buffer.begin() + 0x21B);
    this->wingman.shrink_to_fit();
    for (int i = 0; i < 8; i++) {
        int record = 0x199 + i * 6;
        this->kill_board[i][KillBoardType::AIR_KILL] = (buffer[record + 1] << 8) | buffer[record];
        this->kill_board[i][KillBoardType::GROUND_KILL] = (buffer[record + 3] << 8) | buffer[record + 2];
        this->pilot_roaster[i] = buffer[record + 4];
    }
    this->air_kills = this->kill_board[PilotsId::PLAYER][KillBoardType::AIR_KILL];
    this->ground_kills = this->kill_board[PilotsId::PLAYER][KillBoardType::GROUND_KILL];

    this->weapon_inventory = {
        {ID_AIM9J, buffer[0x16F]},
        {ID_AIM9M, buffer[0x171]},
        {ID_AGM65D, buffer[0x173]},
        {ID_LAU3, buffer[0x17D]},
        {ID_MK20, buffer[0x177]},
        {ID_MK82, buffer[0x179]},
        {ID_DURANDAL, buffer[0x175]},
        {ID_GBU15, buffer[0x17B]},
        {ID_AIM120, buffer[0x17F]}
    };
    this->current_mission = buffer[0x08];
    this->mission_id = buffer[0x09];
    this->current_scene = buffer[0x0A];
    this->tune_modifier = buffer[0x24C];
    return true;
}

void SCState::Save(std::string filename) {
    std::vector<uint8_t> buffer(0x251, 0); // Create buffer with enough space and initialize with zeros

    // Write header
    std::string header = "SCB1.22";
    std::copy(header.begin(), header.end(), buffer.begin());
    buffer[0x07] = 0xFF;
    // Current mission, mission ID, and scene
    buffer[0x08] = this->current_mission;
    buffer[0x09] = this->mission_id;
    buffer[0x0A] = this->current_scene;

    // Required flags
    for (int i = 0; i < 256; i++) {
        if (i < this->requierd_flags.size())
            buffer[0x0B + i] = this->requierd_flags[i];
    }

    // Mission flown success
    for (int i = 0; i < 46; i++) {
        if (i < this->mission_flyed_success.size())
            buffer[0x10B + i] = this->mission_flyed_success[i];
    }

    // Money values
    buffer[0x189] = (this->proj_cash / 1000) & 0xFF;
    buffer[0x18A] = ((this->proj_cash / 1000) >> 8) & 0xFF;
    buffer[0x18D] = (this->over_head / 1000) & 0xFF;
    buffer[0x18E] = ((this->over_head / 1000) >> 8) & 0xFF;
    int32_t purchases = this->weapons_costs / 1000;
    buffer[0x191] = purchases & 0xFF;
    buffer[0x192] = (purchases >> 8) & 0xFF;
    buffer[0x193] = (purchases >> 16) & 0xFF;
    buffer[0x194] = (purchases >> 24) & 0xFF;

    this->kill_board[PilotsId::PLAYER][KillBoardType::AIR_KILL] = this->air_kills;
    this->kill_board[PilotsId::PLAYER][KillBoardType::GROUND_KILL] = this->ground_kills;
    for (int i = 0; i < 8; i++) {
        int record = 0x199 + i * 6;
        int air = this->kill_board[i][KillBoardType::AIR_KILL];
        int ground = this->kill_board[i][KillBoardType::GROUND_KILL];
        buffer[record] = air & 0xFF;
        buffer[record + 1] = (air >> 8) & 0xFF;
        buffer[record + 2] = ground & 0xFF;
        buffer[record + 3] = (ground >> 8) & 0xFF;
        buffer[record + 4] = this->pilot_roaster[i];
    }

    // Weapon inventory
    if (this->weapon_inventory.count(ID_AIM9J)) buffer[0x16F] = this->weapon_inventory[ID_AIM9J];
    if (this->weapon_inventory.count(ID_AIM9M)) buffer[0x171] = this->weapon_inventory[ID_AIM9M];
    if (this->weapon_inventory.count(ID_AGM65D)) buffer[0x173] = this->weapon_inventory[ID_AGM65D];
    if (this->weapon_inventory.count(ID_DURANDAL)) buffer[0x175] = this->weapon_inventory[ID_DURANDAL];
    if (this->weapon_inventory.count(ID_MK20)) buffer[0x177] = this->weapon_inventory[ID_MK20];
    if (this->weapon_inventory.count(ID_MK82)) buffer[0x179] = this->weapon_inventory[ID_MK82];
    if (this->weapon_inventory.count(ID_GBU15)) buffer[0x17B] = this->weapon_inventory[ID_GBU15];
    if (this->weapon_inventory.count(ID_LAU3)) buffer[0x17D] = this->weapon_inventory[ID_LAU3];
    if (this->weapon_inventory.count(ID_AIM120)) buffer[0x17F] = this->weapon_inventory[ID_AIM120];

    // Player names
    std::copy(this->player_name.begin(), 
              this->player_name.length() > 19 ? this->player_name.begin() + 19 : this->player_name.end(), 
              buffer.begin() + 0x1C9);

    std::copy(this->player_firstname.begin(), 
              this->player_firstname.length() > 19 ? this->player_firstname.begin() + 19 : this->player_firstname.end(), 
              buffer.begin() + 0x1DD);

    std::copy(this->player_callsign.begin(), 
              this->player_callsign.length() > 19 ? this->player_callsign.begin() + 19 : this->player_callsign.end(), 
              buffer.begin() + 0x1F1);

    // Wingman
    std::copy(this->wingman.begin(), 
              this->wingman.length() > 19 ? this->wingman.begin() + 19 : this->wingman.end(), 
              buffer.begin() + 0x208);

    buffer[0x205] = this->lost_aircraft & 0xFF;
    buffer[0x206] = (this->lost_aircraft >> 8) & 0xFF;
    buffer[0x24C] = this->tune_modifier;
    // Score
    buffer[0x24D] = this->score & 0xFF;
    buffer[0x24E] = (this->score >> 8) & 0xFF;
    buffer[0x24F] = 0x00; // Padding byte
    buffer[0x250] = 0x00; // Padding byte
    // Write to file
    std::ofstream file(filename, std::ios::binary);
    if (!file) {
        std::cerr << "Failed to open file for writing: " << filename << std::endl;
        return;
    }

    file.write(reinterpret_cast<const char*>(buffer.data()), buffer.size());
    file.close();
}

void SCState::Reset() {
    this->requierd_flags.clear();
    this->mission_flyed_success.clear();
    this->missions_flags.clear();
    this->weapon_load_out.clear();
    this->aircraftHooks.clear();
    this->kill_board.clear();
    this->weapon_inventory.clear();
    this->current_mission = 0;
    this->next_mission = 0;
    this->current_scene = 0;
    this->over_head = 0;
    this->proj_cash = 0;
    this->tune_modifier = 1;
    this->player_dead = false;
    this->player_ejected = false;
    this->lost_aircraft = 0;
    this->weapons_costs = 0;
    this->kill_board[PilotsId::PLAYER][KillBoardType::AIR_KILL] = 0;
    this->kill_board[PilotsId::PLAYER][KillBoardType::GROUND_KILL] = 0;
}
