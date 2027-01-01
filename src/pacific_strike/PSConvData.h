//
//  PSConvData.h
//  libRealSpace
//
//  Lecture d'un script de conversation de Pacific Strike en ConvRecord, comme ConvData pour Strike Commander ;
//  PSConvPlayer en fait les ConvFrame par SCConvPlayer::buildFrames. Conv_PlayScript_C2ED0 de PACIFIC.EXE
//  (strike_commander_re/analysis/pacific/README.md § 4.2). Les blocs IF_FLAG sont choisis à la lecture.
//
#pragma once
#include "../strike_commander/precomp.h"
#include "PSState.h"

class PSConvData {
public:
    enum PSConvCommand : uint8_t {
        PS_CONV_IF_FLAG = 5,
        PS_CONV_ELSE = 12,
        PS_CONV_ENDIF = 13,
        PS_CONV_GROUP_SHOT_COMMANDER = 17
    };
    // GROUP_SHOT_COMMANDER (17) : calque du commandant à la carte (PointerLayer_Construct_62E1B)
    struct Commander {
        std::vector<uint16_t> images;
        int16_t x{ 0 };
        int16_t y{ 0 };
    };

    // voix d'une réplique dans STRTSPCH.PAK
    struct Voice {
        uint16_t bank{ 0 };
        uint16_t rank{ 0 };
    };

    PSConvData(uint8_t *data, size_t size, int32_t conversationID);
    // vrai si tout le script a été lu
    bool parse();
    const std::vector<ConvRecord> &records() const;
    // calque du commandant de chaque enregistrement, par sa position dans le script (le GROUP_SHOT et ses textes)
    const std::unordered_map<size_t, Commander> &commanders() const;
    // voix des répliques qui en ont une, par position dans le script
    const std::unordered_map<size_t, Voice> &voices() const;

private:
    static constexpr uint16_t NO_VOICE = 65535;

    PSState &PSGameState = PSState::getInstance();
    ByteStream stream;
    size_t size{ 0 };
    int32_t conversation{ 0 };
    bool skipping{ false };
    size_t group_offset{ 0 };
    bool commander_open{ false };
    Commander open_commander;
    std::vector<ConvRecord> recordList;
    std::unordered_map<size_t, Commander> commanderList;
    std::unordered_map<size_t, Voice> voiceList;

    bool enough(size_t count);
    bool atCommand(uint8_t op);
    std::string readName();
    void keep(const ConvRecord &record);
    void readVoice(size_t at);
    bool readFigure(size_t at, int level);
    bool readShowText(size_t at, uint8_t op, int level);
    bool readCommander(size_t at);
    bool readGroupShot(size_t at);
    bool readCloseUp(size_t at);
};
