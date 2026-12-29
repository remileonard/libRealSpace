//
//  R4MidgamePreview.cpp
//  libRealSpace
//
#include "R4MidgamePreview.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

namespace {

const char *WINGS_TEXT_FILE = "./assets/WOG_MID_TEXT.IFF";
const char *WINGS_TEXT_KEY = "WOG_MID_TEXT";

bool drawsBefore(const MIDGAME_DRAW_ENTRY &a, const MIDGAME_DRAW_ENTRY &b) {
    if (a.depth != b.depth) {
        return a.depth < b.depth;
    }
    return a.category < b.category;
}

} // namespace

R4MidgamePreview::R4MidgamePreview() {
    this->auto_stop = false;
    this->pause = true;
    this->owns_shots = false;
}

R4MidgamePreview::~R4MidgamePreview() {
}

void R4MidgamePreview::setup(R4DebugGame::Game game) {
    if (game == R4DebugGame::Game::STRIKE_COMMANDER || game == R4DebugGame::Game::TACTICAL_OPERATIONS) {
        SCAnimationPlayer::init();
    } else if (game == R4DebugGame::Game::PACIFIC_STRIKE) {
        this->loadPacificTexts();
    } else {
        this->loadWingsTexts();
        this->fonts.clear();
        RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\CONVFONT.SHP");
        if (font != nullptr) {
            this->fonts.push_back(font);
            this->fonts.push_back(font);
        }
        this->original_palette.CopyFromOtherPalette(VGA.getPalette(), false);
        this->previous_palette.CopyFromOtherPalette(VGA.getPalette(), false);
        this->palette.CopyFromOtherPalette(VGA.getPalette(), false);
    }
    this->releaseShots();
    printf("MIDGAME EDITOR: %s, %zu polices, %zu cles de textes\n", R4DebugGame::gameName(game), this->fonts.size(), this->midgame_text_db->midgame_texts.size());
}

void R4MidgamePreview::loadWingsTexts() {
    this->midgame_text_db = new RSMidgame();
    std::ifstream file(WINGS_TEXT_FILE, std::ios::binary);
    if (!file) {
        printf("MIDGAME EDITOR: %s introuvable\n", WINGS_TEXT_FILE);
        return;
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    this->midgame_text_db->InitFromBEGN(WINGS_TEXT_KEY, data.data(), data.size());
    printf("MIDGAME EDITOR: %s, %zu textes\n", WINGS_TEXT_FILE, this->midgame_text_db->midgame_texts[WINGS_TEXT_KEY].DATA.size());
}

void R4MidgamePreview::loadPacificTexts() {
    this->midgame_text_db = new RSMidgame();
    std::vector<std::string> keys;
    keys.push_back("STRTTEXT");
    for (int n = 1; n <= 5; n++) {
        keys.push_back("ENDTEXT" + std::to_string(n));
    }
    for (const std::string &key : keys) {
        std::string filename = "..\\..\\DATA\\GAMEFLOW\\" + key + ".IFF";
        TreEntry *entry = Assets.GetEntryByName(filename.c_str());
        if (entry == nullptr) {
            printf("MIDGAME EDITOR: %s introuvable\n", filename.c_str());
            continue;
        }
        this->midgame_text_db->InitFromBEGN(key, entry->data, entry->size);
    }
    RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\CONVFONT.SHP");
    this->fonts.clear();
    this->fonts.push_back(font);
    this->fonts.push_back(font);
    this->original_palette.CopyFromOtherPalette(VGA.getPalette(), false);
    this->previous_palette.CopyFromOtherPalette(VGA.getPalette(), false);
    this->palette.CopyFromOtherPalette(VGA.getPalette(), false);
}

bool R4MidgamePreview::open(const std::string &filename) {
    SCAnimationArchive archive;
    std::vector<MIDGAME_SHOT *> loaded;
    if (!archive.LoadFromFile(filename.c_str(), loaded)) {
        printf("MIDGAME EDITOR: lecture impossible de %s\n", filename.c_str());
        return false;
    }
    this->midgames_shots[1] = loaded;
    for (MIDGAME_SHOT *shot : loaded) {
        this->resetShot(shot);
        for (MIDGAME_SHOT_SOUND *sound : shot->sounds) {
            this->prepareSound(sound);
        }
    }
    this->invalidate();
    printf("MIDGAME EDITOR: %s, %zu plans\n", filename.c_str(), loaded.size());
    return true;
}

bool R4MidgamePreview::save(const std::string &filename) {
    SCAnimationArchive archive;
    bool saved = archive.SaveToFile(filename.c_str(), this->midgames_shots[1]);
    printf("MIDGAME EDITOR: %s %s, %zu plans\n", filename.c_str(), saved ? "ecrit" : "non ecrit", this->midgames_shots[1].size());
    return saved;
}

std::vector<MIDGAME_SHOT *> &R4MidgamePreview::shots() {
    return this->midgames_shots[1];
}

void R4MidgamePreview::invalidate() {
    this->end_palettes.assign(this->midgames_shots[1].size(), VGAPalette());
    this->end_palette_known.assign(this->midgames_shots[1].size(), false);
    this->rendered_frame = -1;
}

VGAPalette *R4MidgamePreview::framePalette() {
    return &this->palette;
}

FrameBuffer *R4MidgamePreview::frameBuffer() {
    return VGA.getFrameBuffer();
}

RSMidgame *R4MidgamePreview::texts() {
    return this->midgame_text_db;
}

std::vector<RSFont *> &R4MidgamePreview::textFonts() {
    return this->fonts;
}

void R4MidgamePreview::endPalette(size_t shot_index, VGAPalette &palette) {
    if (this->end_palette_known.size() != this->midgames_shots[1].size()) {
        this->invalidate();
    }
    if (!this->end_palette_known[shot_index]) {
        MIDGAME_SHOT *shot = this->midgames_shots[1][shot_index];
        this->render(shot_index, shot->nbframe);
        this->end_palettes[shot_index].CopyFromOtherPalette(&this->palette, false);
        this->end_palette_known[shot_index] = true;
    }
    palette.CopyFromOtherPalette(&this->end_palettes[shot_index], false);
}

void R4MidgamePreview::render(size_t shot_index, int frame) {
    std::vector<MIDGAME_SHOT *> &all = this->midgames_shots[1];
    if (shot_index >= all.size()) {
        return;
    }
    MIDGAME_SHOT *shot = all[shot_index];
    frame = (std::clamp)(frame, 0, (std::max)(0, shot->nbframe));
    bool forward = shot_index == this->rendered_shot && this->rendered_frame >= 0 && frame > this->rendered_frame;
    if (frame == this->rendered_frame && shot_index == this->rendered_shot) {
        return;
    }
    VGA.activate();
    if (forward) {
        for (int f = this->rendered_frame; f < frame; f++) {
            this->drawFrame(shot, f, 1);
        }
    } else {
        if (shot_index > 0 && shot->keep_palette) {
            VGAPalette previous;
            this->endPalette(shot_index - 1, previous);
            this->previous_palette.CopyFromOtherPalette(&previous, false);
        } else {
            this->previous_palette.CopyFromOtherPalette(&this->original_palette, false);
        }
        this->resetShot(shot);
        VGA.getFrameBuffer()->fillWithColor(0);
        for (int f = 0; f < frame; f++) {
            this->drawFrame(shot, f, 1);
        }
    }
    this->drawFrame(shot, frame, 0);
    this->rendered_shot = shot_index;
    this->rendered_frame = frame;
}

void R4MidgamePreview::applyLayerPalette(uint8_t palette_id, PakArchive *pak_palette, RSPalette *pal, bool use_external_palette) {
    if (palette_id != 255) {
        ByteStream reader;
        if (pak_palette == nullptr) {
            PakEntry *entry = this->optPals.GetEntry(palette_id);
            if (entry != nullptr && entry->size > 0) {
                reader.Set(entry->data, 772);
                this->palette.ReadPatch(&reader);
            }
        } else if (palette_id < pak_palette->GetNumEntries()) {
            reader.Set(pak_palette->GetEntry(palette_id)->data, 772);
            this->palette.ReadPatch(&reader);
        }
    }
    if (pal != nullptr && !use_external_palette) {
        this->palette.CopyFromOtherPalette(pal->GetColorPalette());
    }
}

void R4MidgamePreview::shotPalette(MIDGAME_SHOT *shot, int frame) {
    if (shot->clear_palette || (shot->version >= 2 && !shot->keep_palette)) {
        for (int i = 0; i < 256; i++) {
            this->palette.colors[i].r = 0;
            this->palette.colors[i].g = 0;
            this->palette.colors[i].b = 0;
            this->palette.colors[i].a = 255;
        }
    } else if (shot->keep_palette) {
        this->palette.CopyFromOtherPalette(&this->previous_palette, false);
    } else {
        this->palette.CopyFromOtherPalette(&this->original_palette, false);
    }
    for (const MIDGAME_PALETTE_REF &ref : shot->palettes) {
        this->applyPaletteRef(ref);
    }
    for (MIDGAME_SHOT_BG *bg : shot->background) {
        if (this->isInWindow(bg->common.frame_start, bg->common.nb_frames, frame)) {
            this->applyLayerPalette(bg->palette, bg->pak_palette, bg->pal, bg->use_external_palette);
        }
    }
    for (MIDGAME_SHOT_BG *fg : shot->foreground) {
        if (this->isInWindow(fg->common.frame_start, fg->common.nb_frames, frame)) {
            this->applyLayerPalette(fg->palette, fg->pak_palette, fg->pal, fg->use_external_palette);
        }
    }
    for (MIDGAME_SHOT_SPRITE *sprt : shot->sprites) {
        if (this->isInWindow(sprt->common.frame_start, sprt->common.nb_frames, frame)) {
            this->applyLayerPalette(sprt->palette, sprt->pak_palette, sprt->pal, sprt->use_external_palette);
        }
    }
    for (MIDGAME_SHOT_CHARACTER *chara : shot->characters) {
        if (!this->isInWindow(chara->common.frame_start, chara->common.nb_frames, frame) || chara->palette == 255) {
            continue;
        }
        PakEntry *entry = ConvAssetManager::getInstance().convPals.GetEntry(chara->palette);
        if (entry == nullptr || entry->size == 0) {
            continue;
        }
        ByteStream reader;
        reader.Set(entry->data, 772);
        this->palette.ReadPatch(&reader);
    }
}

void R4MidgamePreview::drawFrame(MIDGAME_SHOT *shot, int frame, int fpsupdate) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    if (!shot->full_screen) {
        fb->fillWithColor(0);
    }
    this->fillBackColor(shot);
    this->shotPalette(shot, frame);
    for (MIDGAME_SHOT_BG *bg : shot->background) {
        this->applyPath(bg->common, bg->current_position, frame);
    }
    for (MIDGAME_SHOT_CHARACTER *chara : shot->characters) {
        this->applyPath(chara->common, chara->current_position, frame);
    }
    for (MIDGAME_SHOT_SPRITE *sprt : shot->sprites) {
        this->applyPath(sprt->common, sprt->current_position, frame);
    }
    for (MIDGAME_SHOT_BG *fg : shot->foreground) {
        this->applyPath(fg->common, fg->current_position, frame);
    }
    std::vector<MIDGAME_DRAW_ENTRY> entries;
    for (size_t i = 0; i < shot->background.size(); i++) {
        entries.push_back({
            shot->background[i]->common.depth,
            0,
            (int)i
        });
    }
    for (size_t i = 0; i < shot->characters.size(); i++) {
        entries.push_back({
            shot->characters[i]->common.depth,
            1,
            (int)i
        });
    }
    for (size_t i = 0; i < shot->sprites.size(); i++) {
        entries.push_back({
            shot->sprites[i]->common.depth,
            2,
            (int)i
        });
    }
    for (size_t i = 0; i < shot->foreground.size(); i++) {
        entries.push_back({
            shot->foreground[i]->common.depth,
            3,
            (int)i
        });
    }
    std::stable_sort(entries.begin(), entries.end(), drawsBefore);
    for (const MIDGAME_DRAW_ENTRY &entry : entries) {
        if (entry.category == 0) {
            this->drawBackground(fb, shot, shot->background[entry.index], frame, fpsupdate);
        } else if (entry.category == 1) {
            this->drawCharacter(fb, shot, shot->characters[entry.index], frame, fpsupdate);
        } else if (entry.category == 2) {
            this->drawSprite(fb, shot, shot->sprites[entry.index], frame, fpsupdate);
        } else {
            this->drawBackground(fb, shot, shot->foreground[entry.index], frame, fpsupdate);
        }
    }
    if (!shot->full_screen) {
        for (int i = 0; i < MIDGAME_BAND_TOP; i++) {
            fb->fillLineColor(i, 0x00);
        }
        for (int i = MIDGAME_BAND_BOTTOM - 5; i < 200; i++) {
            fb->fillLineColor(i, 0x00);
        }
    }
    this->clearTextZone(shot, frame);
    for (MIDGAME_TEXT_LINE *line : shot->textes) {
        if (line->key.empty() || !this->isInWindow(line->frame_start, line->nb_frames, frame)) {
            continue;
        }
        auto found = this->midgame_text_db->midgame_texts.find(line->key);
        if (found == this->midgame_text_db->midgame_texts.end()) {
            continue;
        }
        if (line->id < 0 || line->id >= (int)found->second.DATA.size()) {
            continue;
        }
        if (line->font_id < 0 || line->font_id >= (int)this->fonts.size() || this->fonts[line->font_id] == nullptr) {
            continue;
        }
        this->drawText(this->fonts[line->font_id], line, found->second.DATA[line->id]);
    }
}

void R4MidgamePreview::startMusic(MIDGAME_SHOT *shot) {
    if (shot->music == MIDGAME_MUSIC_STOP) {
        if (this->current_music != MIDGAME_MUSIC_STOP) {
            Mixer.stopMusic();
            this->current_music = MIDGAME_MUSIC_STOP;
            printf("MIDGAME EDITOR: arret de la musique\n");
        }
        return;
    }
    if (shot->music == MIDGAME_MUSIC_KEEP || shot->music == -1 || shot->music == this->current_music) {
        return;
    }
    Mixer.switchBank(0);
    Mixer.playMusic(shot->music);
    this->current_music = shot->music;
    printf("MIDGAME EDITOR: musique %d\n", shot->music);
}

void R4MidgamePreview::stopMusic() {
    Mixer.stopMusic();
    Mixer.stopSound();
    this->current_music = 255;
}

int R4MidgamePreview::nextLayerId() {
    int next_id = 0;
    for (MIDGAME_SHOT *shot : this->midgames_shots[1]) {
        for (MIDGAME_SHOT_BG *bg : shot->background) {
            next_id = (std::max)(next_id, bg->common.layer_id + 1);
        }
        for (MIDGAME_SHOT_SPRITE *sprt : shot->sprites) {
            next_id = (std::max)(next_id, sprt->common.layer_id + 1);
        }
        for (MIDGAME_SHOT_BG *fg : shot->foreground) {
            next_id = (std::max)(next_id, fg->common.layer_id + 1);
        }
        for (MIDGAME_SHOT_CHARACTER *chara : shot->characters) {
            next_id = (std::max)(next_id, chara->common.layer_id + 1);
        }
    }
    return next_id;
}
