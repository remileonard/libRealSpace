#include "precomp.h"
#include "../commons/ByteWriter.h"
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
    const size_t name_size = 20;
    ByteWriter writer;
    writer.WriteText("SCB1.22");
    writer.WriteByte(0xFF);
    writer.WriteByte(this->current_mission);
    writer.WriteByte(this->mission_id);
    writer.WriteByte(this->current_scene);
    for (int i = 0; i < 256; i++) {
        writer.WriteByte(this->requierd_flags[i] ? 1 : 0);
    }
    for (int i = 0; i < 46; i++) {
        writer.WriteByte(this->mission_flyed_success[i] ? 1 : 0);
    }
    writer.WriteZeros(54);
    for (weapon_ids weapon : STOCK_ORDER) {
        writer.WriteByte((uint8_t)this->weapon_inventory[weapon]);
        writer.WriteByte(0);
    }
    writer.WriteZeros(8);
    writer.WriteUShort((uint16_t)(this->proj_cash / 1000));
    writer.WriteZeros(2);
    writer.WriteUShort((uint16_t)(this->over_head / 1000));
    writer.WriteZeros(2);
    writer.WriteInt32LE(this->weapons_costs / 1000);
    writer.WriteZeros(4);

    this->kill_board[PilotsId::PLAYER][KillBoardType::AIR_KILL] = this->air_kills;
    this->kill_board[PilotsId::PLAYER][KillBoardType::GROUND_KILL] = this->ground_kills;
    for (int i = 0; i < 8; i++) {
        writer.WriteShort(this->kill_board[i][KillBoardType::AIR_KILL]);
        writer.WriteShort(this->kill_board[i][KillBoardType::GROUND_KILL]);
        writer.WriteByte(this->pilot_roaster[i]);
        writer.WriteByte(0);
    }
    writer.WriteFixedString(this->player_name, name_size);
    writer.WriteFixedString(this->player_firstname, name_size);
    writer.WriteFixedString(this->player_callsign, name_size);
    writer.WriteUShort((uint16_t)this->lost_aircraft);
    writer.WriteByte(0);
    writer.WriteFixedString(this->wingman, name_size);
    writer.WriteZeros(48);
    writer.WriteByte(this->tune_modifier);
    writer.WriteUShort((uint16_t)this->score);
    writer.WriteZeros(2);
    if (!writer.SaveToFile(filename)) {
        std::cerr << "Failed to open file for writing: " << filename << std::endl;
    }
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

// Le tableau de Strike Commander n'a pas de colonne pour les navires : ils comptent au sol.
void SCState::applyKills() {
    for (const PilotKills &kills : this->mission_report.kills) {
        int ground = kills.ground + kills.ships;
        if (kills.player) {
            this->air_kills += kills.air;
            this->ground_kills += ground;
            printf("SCState: joueur, victoires du vol %d air %d sol, total %d air %d sol\n", kills.air, ground, this->air_kills, this->ground_kills);
            continue;
        }
        auto pilot = pilot_profile.find(kills.pilot);
        if (pilot == pilot_profile.end()) {
            printf("SCState: %s n'est pas un pilote de campagne, victoires %d air %d sol non gardees\n", kills.pilot.c_str(), kills.air, ground);
            continue;
        }
        this->kill_board[pilot->second][KillBoardType::AIR_KILL] += kills.air;
        this->kill_board[pilot->second][KillBoardType::GROUND_KILL] += ground;
        printf("SCState: %s (pilote %d), victoires du vol %d air %d sol\n", kills.pilot.c_str(), pilot->second, kills.air, ground);
    }
    this->kill_board[PilotsId::PLAYER][KillBoardType::AIR_KILL] = this->air_kills;
    this->kill_board[PilotsId::PLAYER][KillBoardType::GROUND_KILL] = this->ground_kills;
}

int SCState::playerFlightKills() {
    int total = 0;
    for (const PilotKills &kills : this->mission_report.kills) {
        if (kills.player) {
            total += kills.air + kills.ground + kills.ships;
        }
    }
    return total;
}
