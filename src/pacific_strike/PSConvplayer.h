#pragma once
#include "../strike_commander/precomp.h"
#include "PSState.h"
#include "PSConvData.h"

// Conversations de Pacific Strike : le script est lu par PSConvData, ses ConvFrame sont préparées par
// SCConvPlayer::buildFrames ; ce joueur ne garde que ce qui est propre au jeu (Conv::play, OV7571.CPP) : palette et
// animation des figurants, calque du commandant, date, pilotes assis au briefing, tenue après la promotion, voix.
class PSConvPlayer : public virtual SCConvPlayer {
protected:
    PSState &PSGameState = PSState::getInstance();

protected:
    void SetArchive(PakEntry *convPakEntry) override;
    // Scène de groupe : les palettes du décor, puis celle du figurant ; la palette FGPL « normal » est complète dans
    // Pacific Strike et écraserait celles du décor (strike_commander_re/tools/ps_doc_images.py).
    void applyGroupPalette(void) override;
    void pushFrame(ConvFrame *frame, const std::vector<ConvRecord> &records, const ConvRecord &record) override;
    void drawGroupScene(void) override;
    void drawCloseUpFace(int mouth) override;
    void CheckFrameExpired(void) override;
    void startVoice(void) override;
    std::string expandTextCodes(const std::string &raw) override;

private:
    static constexpr uint16_t VAR_DAY = 81;
    static constexpr uint16_t VAR_MONTH = 82;
    static constexpr uint16_t VAR_YEAR = 83;
    static constexpr int VOICE_CHANNEL = 6;
    static constexpr int PROMOTED_IMAGE = 36;
    // scènes avec figurants (funérailles) : la couleur 15 du script est sombre dans leur palette, 244 = celle des gros plans
    static constexpr uint8_t FUNERAL_TEXT_COLOR = 244;
    // attente après la dernière lettre d'un gros plan, en ms : 40 images dans SCConvPlayer, 200 tics dans Pacific Strike
    static constexpr uint32_t SC_CLOSEUP_HOLD = 4000;
    static constexpr uint32_t CLOSEUP_HOLD = 200 * 1000 / 60;

    // calques du commandant lus par PSConvData (par position dans le script), puis attachés aux scènes par pushFrame
    std::unordered_map<size_t, PSConvData::Commander> commanders;
    std::unordered_map<ConvFrame *, PSConvData::Commander> frame_commanders;
    // voix lues par PSConvData, attachées aux répliques par pushFrame ; banques de STRTSPCH.PAK ouvertes
    std::unordered_map<size_t, PSConvData::Voice> voices;
    std::unordered_map<ConvFrame *, PSConvData::Voice> frame_voices;
    PakArchive speech;
    std::unordered_map<uint16_t, PakArchive *> speech_banks;
    std::string date;
    void prepareDate(void);
    bool pilotPresent(int pilot);
    std::string briefingBackground(const std::string &name);
    bool showsDate(void);
    void drawDate(void);
    void drawFigures(void);
    void drawBlackBars(void);
    void drawSceneImage(RLEShape *shape, Point2D anchor);
    void drawCommander(const PSConvData::Commander &commander);

public:
    PSConvPlayer();
    ~PSConvPlayer() override;
};
