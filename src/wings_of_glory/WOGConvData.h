//
//  WOGConvData.h
//  libRealSpace
//
//  Lecture d'un script de conversation de Wings of Glory en ConvRecord, comme ConvData pour Strike Commander ;
//  WOGConvPlayer en fait les ConvFrame par SCConvPlayer::buildFrames.
//
#pragma once
#include "../strike_commander/precomp.h"

class WOGConvData {
public:
    enum WOGConvCommand : uint8_t {
        WOG_CONV_JUMP = 12,
        WOG_CONV_GROUP_SHOT_WWI = 18,
        WOG_CONV_CLOSEUP_SAME = 19
    };

    // ConvRecord::value d'une réplique dont le texte continue dans un CLOSEUP_SAME
    static constexpr uint16_t TEXT_CONTINUES = 1;
    // ConvRecord::value d'un plan d'ensemble : sa durée en ms
    static constexpr uint16_t GROUP_SHOT_DURATION = 500;
    static constexpr uint16_t GROUP_SHOT_WWI_DURATION = 2000;

    WOGConvData(uint8_t *data, size_t size, int32_t conversationID);
    // vrai si tout le script a été lu
    bool parse();
    const std::vector<ConvRecord> &records() const;
    size_t stopOffset();

private:
    ByteStream stream;
    size_t size{ 0 };
    int32_t conversation{ 0 };
    std::vector<ConvRecord> recordList;
    // rang du prochain son de la conversation dans CDCONVNS.PAK
    int next_voice{ 0 };

    bool enough(size_t count);
    bool atCommand(uint8_t op);
    std::string readName();
    std::string nextVoice(const std::string &text);
    bool readFigures(bool wwi);
    bool readGroupShot(size_t at, bool wwi);
    bool readCloseUp(size_t at);
    bool readShowText(size_t at);
    bool readJump(size_t at);
};
