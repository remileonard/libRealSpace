//
//  WOGAnimationPlayer.cpp
//  libRealSpace
//

#include "WOGAnimationPlayer.h"

#include <fstream>
#include <iterator>

static const char *WOG_TEXT_FILE = "./assets/WOG_MID_TEXT.IFF";
static const char *WOG_TEXT_KEY = "WOG_MID_TEXT";

WOGAnimationPlayer::WOGAnimationPlayer() {
}

WOGAnimationPlayer::~WOGAnimationPlayer() {
}

void WOGAnimationPlayer::init() {
    this->loadTexts();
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

void WOGAnimationPlayer::loadTexts() {
    this->midgame_text_db = new RSMidgame();
    std::ifstream file(WOG_TEXT_FILE, std::ios::binary);
    if (!file) {
        printf("WOG MIDGAME: %s introuvable\n", WOG_TEXT_FILE);
        return;
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    this->midgame_text_db->InitFromBEGN(WOG_TEXT_KEY, data.data(), data.size());
    printf("WOG MIDGAME: %s, %zu textes\n", WOG_TEXT_FILE, this->midgame_text_db->midgame_texts[WOG_TEXT_KEY].DATA.size());
}

bool WOGAnimationPlayer::loadFile(const std::string &filename) {
    SCAnimationArchive archive;
    std::vector<MIDGAME_SHOT *> shots;
    if (!archive.LoadFromFile(filename.c_str(), shots)) {
        printf("WOG MIDGAME: lecture impossible de %s\n", filename.c_str());
        return false;
    }
    this->setShots(shots);
    for (auto shot : shots) {
        this->resetShot(shot);
    }
    this->shot_counter = 0;
    this->fps = 1;
    this->frame_tick = (uint64_t)SDL_GetTicks() * 60 / 1000;
    printf("WOG MIDGAME: %s, %zu plans\n", filename.c_str(), shots.size());
    return true;
}

void WOGAnimationPlayer::setNarration(bool speech, bool text) {
    for (auto shot : this->midgames_shots[1]) {
        if (!speech) {
            for (auto sound : shot->sounds) {
                delete sound->sound;
                sound->sound = nullptr;
            }
        }
        if (!text) {
            for (auto line : shot->textes) {
                delete line;
            }
            shot->textes.clear();
        }
    }
}
