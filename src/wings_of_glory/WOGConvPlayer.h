//
//  WOGConvPlayer.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

// Conversations de Wings of Glory : le script est lu par WOGConvData, ses ConvFrame sont préparées par
// SCConvPlayer::buildFrames ; ce joueur ne garde que le dessin propre au jeu (palette des scènes, visage en couches).
class WOGConvPlayer : public virtual SCConvPlayer {
public:
    WOGConvPlayer();
    ~WOGConvPlayer() override;

protected:
    void SetArchive(PakEntry *convPakEntry) override;
    void applyGroupPalette(void) override;
    void drawCloseUpFace(int mouth) override;
    // options Speech et Text (Ctrl+S et Ctrl+T du menu)
    void startVoice(void) override;
    void DrawText(void) override;

private:
    void drawFaceImage(int image);
};
