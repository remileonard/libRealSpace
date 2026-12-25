//
//  R4MidgamePreview.h
//  libRealSpace
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "R4DebugGame.h"

#include <string>
#include <vector>

class R4MidgamePreview : public SCAnimationPlayer {
public:
    R4MidgamePreview();
    ~R4MidgamePreview();
    void setup(R4DebugGame::Game game);
    bool open(const std::string &filename);
    bool save(const std::string &filename);
    std::vector<MIDGAME_SHOT *> &shots();
    void render(size_t shot_index, int frame);
    void invalidate();
    VGAPalette *framePalette();
    FrameBuffer *frameBuffer();
    RSMidgame *texts();
    std::vector<RSFont *> &textFonts();
    void startMusic(MIDGAME_SHOT *shot);
    void stopMusic();
    int nextLayerId();

private:
    void drawFrame(MIDGAME_SHOT *shot, int frame, int fpsupdate);
    void shotPalette(MIDGAME_SHOT *shot, int frame);
    void applyLayerPalette(uint8_t palette_id, PakArchive *pak_palette, RSPalette *pal, bool use_external_palette);
    void endPalette(size_t shot_index, VGAPalette &palette);
    void loadPacificTexts();
    void loadWingsTexts();

    std::vector<VGAPalette> end_palettes;
    std::vector<bool> end_palette_known;
    size_t rendered_shot{0};
    int rendered_frame{-1};
};
