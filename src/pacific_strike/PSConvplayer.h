#pragma once
#include "../strike_commander/precomp.h"
#include "PSState.h"
#include "PSConvData.h"

// Conversations de Pacific Strike : le script est lu par PSConvData, ses ConvFrame sont préparées par
// SCConvPlayer::buildFrames ; ce joueur ne garde que le dessin propre au jeu (palette des scènes, calque du commandant).
class PSConvPlayer : public virtual SCConvPlayer {
protected:
    PSState &PSGameState = PSState::getInstance();

protected:
    void SetArchive(PakEntry *convPakEntry) override;
    // Scène de groupe : les palettes du décor seules ; la palette FGPL « normal » est complète dans Pacific Strike et
    // écraserait celles du décor (strike_commander_re/tools/ps_doc_images.py).
    void applyGroupPalette(void) override;
    void pushFrame(ConvFrame *frame, const std::vector<ConvRecord> &records, const ConvRecord &record) override;
    void drawGroupScene(void) override;

private:
    // calques du commandant lus par PSConvData (par position dans le script), puis attachés aux scènes par pushFrame
    std::unordered_map<size_t, PSConvData::Commander> commanders;
    std::unordered_map<ConvFrame *, PSConvData::Commander> frame_commanders;
    void drawFullScreenImage(RLEShape *shape);
    void drawCommander(const PSConvData::Commander &commander);

public:
    PSConvPlayer();
    ~PSConvPlayer() override;
};
