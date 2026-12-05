//
//  WOGConvPlayer.h
//  libRealSpace
//
//  Conversations de Wings of Glory (Conv_PlayScript_14F62 de WINGS_OF.EXE, strike_commander_re/analysis/wings/README.md
//  § 5, IMPL_WOG_DEROULEMENT.md) : le script est lu en ConvRecord, affichés ensuite par SCConvPlayer::buildFrames.
//
#pragma once
#include "../strike_commander/precomp.h"

class WOGConvPlayer : public virtual SCConvPlayer {
public:
    // Commandes de Conv_PlayScript_14F62 propres à Wings of Glory (noms proposés dans l'analyse).
    enum WOGConvCommand : uint8_t {
        WOG_CONV_JUMP = 12,
        WOG_CONV_GROUP_SHOT_WWI = 18,
        WOG_CONV_CLOSEUP_SAME = 19
    };

    WOGConvPlayer();
    ~WOGConvPlayer() override;

protected:
    void SetArchive(PakEntry *convPakEntry) override;
    // les palettes du décor seules : les figures de WWISHPS.PAK n'en ajoutent pas
    void applyGroupPalette(void) override;
    // TalkingHead_Draw_1C860 : image 0, puis l'image de base (octet « image ») si elle n'est ni 0 ni 255, puis la bouche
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
