//
//  PSAnimationPlayer.cpp
//  libRealSpace
//

#include "PSAnimationPlayer.h"

PSAnimationPlayer::PSAnimationPlayer() {
}

PSAnimationPlayer::~PSAnimationPlayer() {
}

// Sous-titres : STRTTEXT.IFF (introduction, Intro_LoadSubtitles_D4FA0) et ENDTEXT1.IFF à ENDTEXT5.IFF (fins,
// Ending_LoadSubtitles_E16DE), clés STRTTEXT et ENDTEXTn des TEXE. Polices : 0 et 1 = CONVFONT (le jeu écrit les
// sous-titres avec CONVFONT ; les fichiers emploient la police 1).
void PSAnimationPlayer::init() {
    this->midgame_text_db = new RSMidgame();
    this->loadSubtitles("STRTTEXT", "..\\..\\DATA\\GAMEFLOW\\STRTTEXT.IFF");
    for (int n = 1; n <= 5; n++) {
        std::string key = "ENDTEXT" + std::to_string(n);
        this->loadSubtitles(key, "..\\..\\DATA\\GAMEFLOW\\" + key + ".IFF");
    }
    RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\CONVFONT.SHP");
    this->fonts.clear();
    this->fonts.push_back(font);
    this->fonts.push_back(font);
    this->original_palette.CopyFromOtherPalette(VGA.getPalette(), false);
    this->previous_palette.CopyFromOtherPalette(VGA.getPalette(), false);
    this->palette.CopyFromOtherPalette(VGA.getPalette(), false);
    this->shot_counter = 0;
    this->fps_counter = 0;
    this->fps = 1;
}

void PSAnimationPlayer::loadSubtitles(const std::string &key, const std::string &filename) {
    TreEntry *entry = Assets.GetEntryByName(filename.c_str());
    if (entry == nullptr) {
        printf("PS MIDGAME: %s introuvable\n", filename.c_str());
        return;
    }
    this->midgame_text_db->InitFromBEGN(key, entry->data, entry->size);
}

bool PSAnimationPlayer::loadFile(const std::string &filename) {
    SCAnimationArchive archive;
    std::vector<MIDGAME_SHOT *> shots;
    if (!archive.LoadFromFile(filename.c_str(), shots)) {
        printf("PS MIDGAME: lecture impossible de %s\n", filename.c_str());
        return false;
    }
    this->midgames_shots[1] = shots;
    for (auto shot : shots) {
        this->resetShot(shot);
    }
    this->shot_counter = 0;
    this->fps = 1;
    this->frame_tick = (uint64_t)SDL_GetTicks() * 60 / 1000;
    printf("PS MIDGAME: %s, %zu plans\n", filename.c_str(), shots.size());
    return true;
}
