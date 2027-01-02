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
    void pushFrame(ConvFrame *frame, const std::vector<ConvRecord> &records, const ConvRecord &record) override;
    void applyGroupPalette(void) override;
    void drawCloseUpFace(int mouth) override;
    // options Speech et Text (Ctrl+S et Ctrl+T du menu)
    void startVoice(void) override;
    void DrawText(void) override;
    void drawTextLine(const std::string &line, int y) override;
    uint32_t faceImages(uint32_t elapsed) override;

private:
    static constexpr int VOICE_CHANNEL = 6;
    // bruit d'un SHOW_TEXT de couleur 255 (klaxon) : il continue pendant les répliques suivantes
    static constexpr int NOISE_CHANNEL = 7;
    static constexpr uint32_t SAME_VOICE_DURATION = 1000;
    static constexpr size_t SOUND_HEADER_SIZE = 32;
    static constexpr const char *SPEECH_LIPS = "i hear that dawn patrol is not everything it is cracked up to be.";
    // sons à 11 025 Hz au moins, 15 bouches par seconde, 2 lettres lues au plus par bouche
    static constexpr size_t SOUND_BYTES_PER_LETTER = 11025 / 30;
    // scène à 13 images par seconde demandées : 4 tics de 1/60 s par image
    static constexpr uint32_t FACE_IMAGES_PER_SECOND = 15;
    static constexpr uint8_t FACE_BLINK_IMAGE = 11;
    static constexpr uint8_t FACE_LAST_BLINKING_EXPRESSION = 20;
    // couleur 255 : les lettres gardent la couleur de la police
    static constexpr uint8_t COLOR_OF_FONT = 255;
    // sons de la conversation : l'entrée de CDCONVNS.PAK qui porte son numéro, un son brut par réplique
    PakArchive speech;
    int played_voice{ -1 };
    void loadSpeech(void);
    void removeVoice(void);
    void drawFaceImage(int image);
};
