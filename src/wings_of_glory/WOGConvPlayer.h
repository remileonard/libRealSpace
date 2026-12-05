//
//  WOGConvPlayer.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGConvPlayer : public virtual SCConvPlayer {
public:
    enum WOGConvCommand : uint8_t {
        WOG_CONV_JUMP = 12,
        WOG_CONV_GROUP_SHOT_WWI = 18,
        WOG_CONV_CLOSEUP_SAME = 19
    };

    WOGConvPlayer();
    ~WOGConvPlayer() override;

protected:
    void SetArchive(PakEntry *convPakEntry) override;
    void applyGroupPalette(void) override;
    void drawCloseUpFace(int mouth) override;

private:
    const uint8_t *script{ nullptr };
    size_t script_size{ 0 };
    size_t pos{ 0 };
    std::vector<ConvRecord> records;

    bool readName(std::string &value);
    bool readWord(uint16_t &value);
    bool readSignedWord(int16_t &value);
    bool readByte(uint8_t &value);
    bool readText(ConvRecord &record);
    bool readFigures(bool wwi);
    bool readGroupShot(size_t at, bool wwi);
    bool readCloseUp(size_t at);
    bool readShowText(size_t at);
    bool readJump(size_t at);
    void drawFaceImage(int image);
};
