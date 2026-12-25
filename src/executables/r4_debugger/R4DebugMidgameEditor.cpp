//
//  R4DebugMidgameEditor.cpp
//  libRealSpace
//
#include "R4DebugMidgameEditor.h"
#include "../../r4game/R4Screen.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <tuple>

namespace {

constexpr float kHeaderWidth = 120.0f;
constexpr float kRulerHeight = 24.0f;
constexpr float kVideoRow = 46.0f;
constexpr float kTextRow = 24.0f;
constexpr float kMusicRow = 24.0f;
constexpr float kSoundRow = 36.0f;
constexpr float kTrimWidth = 6.0f;
constexpr float kOldCadence = 100.0f / 7.0f;
constexpr float kScrollBar = 14.0f;
constexpr float kScrollThumb = 24.0f;

std::string fmt(const char *f, ...) {
    char buf[512];
    va_list args;
    va_start(args, f);
    std::vsnprintf(buf, sizeof buf, f, args);
    va_end(args);
    return buf;
}

r4::ui::Rect rect(float x, float y, float w, float h) {
    r4::ui::Rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

bool isAnimation(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    char head[12];
    if (!file.read(head, sizeof head)) {
        return false;
    }
    return std::memcmp(head, "FORM", 4) == 0 && std::memcmp(head + 8, "ANIM", 4) == 0;
}

std::string shortName(const std::string &name) {
    size_t slash = name.find_last_of("/\\");
    if (slash == std::string::npos) {
        return name;
    }
    return name.substr(slash + 1);
}

std::vector<int> integers(const std::string &text) {
    std::vector<int> values;
    std::string number;
    for (size_t i = 0; i <= text.size(); i++) {
        char c = i < text.size() ? text[i] : ' ';
        bool digit = (c >= '0' && c <= '9') || (c == '-' && number.empty());
        if (digit) {
            number += c;
        } else if (!number.empty()) {
            if (number != "-") {
                values.push_back(std::atoi(number.c_str()));
            }
            number.clear();
        }
    }
    return values;
}

std::string pathText(const std::vector<Point2D> &path) {
    std::string text;
    for (const Point2D &point : path) {
        if (!text.empty()) {
            text += " ";
        }
        text += std::to_string(point.x) + " " + std::to_string(point.y);
    }
    return text;
}

std::string sequenceText(const std::vector<uint8_t> &sequence) {
    std::string text;
    for (uint8_t value : sequence) {
        if (!text.empty()) {
            text += " ";
        }
        text += std::to_string(value);
    }
    return text;
}

const r4::ui::Color kInk = r4::ui::Color::rgb(0.9f, 0.9f, 0.92f);
const r4::ui::Color kDim = r4::ui::Color::rgb(0.55f, 0.55f, 0.6f);
const r4::ui::Color kTrack = r4::ui::Color::rgb(0.16f, 0.16f, 0.19f);
const r4::ui::Color kTrackAlt = r4::ui::Color::rgb(0.19f, 0.19f, 0.22f);
const r4::ui::Color kHeader = r4::ui::Color::rgb(0.12f, 0.12f, 0.15f);
const r4::ui::Color kRuler = r4::ui::Color::rgb(0.1f, 0.1f, 0.12f);
const r4::ui::Color kShotLine = r4::ui::Color::rgb(0.95f, 0.75f, 0.2f);
const r4::ui::Color kPlayhead = r4::ui::Color::rgb(0.95f, 0.2f, 0.2f);
const r4::ui::Color kWave = r4::ui::Color::rgb(0.75f, 0.95f, 0.75f);

} // namespace

R4DebugMidgameEditor::R4DebugMidgameEditor() {
    R4Screen *screen = R4Screen::current();
    if (screen != nullptr && screen->hasDevice()) {
        this->device_ = &screen->device();
    }
}

R4DebugMidgameEditor::~R4DebugMidgameEditor() {
    if (this->preview_ != nullptr) {
        this->preview_->stopMusic();
    }
    if (this->device_ != nullptr) {
        this->device_->beginHostInterop();
        R4Screen::countInterop();
        this->releaseTextures();
        this->device_->endHostInterop();
    }
    delete this->preview_;
}

void R4DebugMidgameEditor::init(void) {
    R4DebugGame *engine = R4DebugGame::current();
    this->game_ = engine != nullptr ? engine->game() : R4DebugGame::Game::STRIKE_COMMANDER;
    this->preview_ = new R4MidgamePreview();
    this->preview_->setup(this->game_);
    this->listFiles();
    this->listArchives();
    this->last_ticks_ = SDL_GetPerformanceCounter();
    printf("MIDGAME EDITOR: %s, %zu fichiers, %zu archives\n", R4DebugGame::gameName(this->game_), this->files_.size(), this->archive_names_.size());
}

void R4DebugMidgameEditor::listFiles() {
    this->files_.clear();
    std::error_code error;
    for (std::filesystem::directory_iterator it("./assets", error), end; !error && it != end; it.increment(error)) {
        if (!it->is_regular_file()) {
            continue;
        }
        std::string ext = it->path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::toupper);
        if (ext != ".IFF" || !isAnimation(it->path())) {
            continue;
        }
        this->files_.push_back(it->path().string());
    }
    std::sort(this->files_.begin(), this->files_.end());
}

void R4DebugMidgameEditor::listArchives() {
    this->archive_names_.clear();
    for (auto &entry : Assets.treEntries) {
        const std::string &name = entry.first;
        if (name.size() > 4 && name.compare(name.size() - 4, 4, ".PAK") == 0) {
            this->archive_names_.push_back(name);
        }
    }
    std::sort(this->archive_names_.begin(), this->archive_names_.end());
}

void R4DebugMidgameEditor::openFile(size_t index) {
    if (index >= this->files_.size()) {
        return;
    }
    this->preview_->stopMusic();
    this->playing_ = false;
    if (this->device_ != nullptr) {
        this->releaseTextures();
    }
    this->waveforms_.clear();
    if (!this->preview_->open(this->files_[index])) {
        this->status_ = "Cannot read " + this->files_[index];
        return;
    }
    this->file_index_ = (int)index;
    this->file_ = this->files_[index];
    this->save_name_ = std::filesystem::path(this->file_).stem().string();
    this->shot_ = 0;
    this->frame_ = 0;
    this->scroll_ = 0.0f;
    this->selected_kind_ = CLIP_NONE;
    this->preview_dirty_ = true;
    this->preload_pending_ = true;
    this->status_ = fmt("%s, %zu shots, %d frames", shortName(this->file_).c_str(), this->preview_->shots().size(), this->totalFrames());
}

bool R4DebugMidgameEditor::readyToSave() {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    for (size_t s = 0; s < shots.size(); s++) {
        for (MIDGAME_SHOT_BG *bg : shots[s]->background) {
            if (bg->pak == nullptr && bg->face.empty()) {
                this->status_ = fmt("Shot %zu: a background has no image, not saved", s);
                return false;
            }
        }
        for (MIDGAME_SHOT_BG *fg : shots[s]->foreground) {
            if (fg->pak == nullptr && fg->face.empty()) {
                this->status_ = fmt("Shot %zu: a foreground has no image, not saved", s);
                return false;
            }
        }
        for (MIDGAME_SHOT_SPRITE *sprite : shots[s]->sprites) {
            if (sprite->pak == nullptr && sprite->face.empty()) {
                this->status_ = fmt("Shot %zu: a sprite has no image, not saved", s);
                return false;
            }
        }
        for (MIDGAME_SHOT_SOUND *sound : shots[s]->sounds) {
            if (sound->pak == nullptr) {
                this->status_ = fmt("Shot %zu: a sound has no archive, not saved", s);
                return false;
            }
        }
    }
    return true;
}

void R4DebugMidgameEditor::saveFile(const std::string &filename) {
    if (this->preview_->shots().empty() || !this->readyToSave()) {
        printf("MIDGAME EDITOR: %s non ecrit : %s\n", filename.c_str(), this->status_.c_str());
        return;
    }
    if (this->preview_->save(filename)) {
        this->file_ = filename;
        this->status_ = "Saved " + filename;
        this->listFiles();
    } else {
        this->status_ = "Cannot write " + filename;
    }
}

PakArchive *R4DebugMidgameEditor::archive(const std::string &name) {
    auto found = this->archives_.find(name);
    if (found != this->archives_.end()) {
        return found->second;
    }
    PakArchive *pak = nullptr;
    size_t hash = name.rfind('#');
    if (hash != std::string::npos) {
        PakArchive *parent = this->archive(name.substr(0, hash));
        PakEntry *inner = parent != nullptr ? parent->GetEntry((size_t)std::atoi(name.substr(hash + 1).c_str())) : nullptr;
        if (inner == nullptr || inner->size == 0) {
            printf("MIDGAME EDITOR: archive %s introuvable\n", name.c_str());
            return nullptr;
        }
        pak = new PakArchive();
        pak->InitFromRAM(name.c_str(), inner->data, inner->size);
    } else {
        TreEntry *entry = Assets.GetEntryByName(name.c_str());
        if (entry == nullptr) {
            printf("MIDGAME EDITOR: archive %s introuvable\n", name.c_str());
            return nullptr;
        }
        pak = new PakArchive();
        pak->InitFromRAM(name.c_str(), entry->data, entry->size);
    }
    this->archives_[name] = pak;
    printf("MIDGAME EDITOR: archive %s, %zu entrees\n", name.c_str(), pak->GetNumEntries());
    return pak;
}

std::string R4DebugMidgameEditor::archiveLabel(PakArchive *pak) {
    if (pak == nullptr) {
        return "(none)";
    }
    return shortName(pak->GetName());
}

RSImageSet *R4DebugMidgameEditor::loadImage(PakArchive *pak, int entry_id, MIDGAME_LAYER_COMMON &common) {
    if (pak == nullptr) {
        return nullptr;
    }
    PakEntry *entry = pak->GetEntry(entry_id);
    if (entry == nullptr || entry->size == 0) {
        printf("MIDGAME EDITOR: %s, entree %d vide\n", pak->GetName(), entry_id);
        return nullptr;
    }
    RSImageSet *images = new RSImageSet();
    PakArchive *inner = new PakArchive();
    inner->InitFromRAM("temp", entry->data, entry->size);
    images->InitFromPakArchive(inner, 0);
    common.image_offset = 0;
    if (images->GetNumImages() == 0) {
        delete images;
        images = nullptr;
        if (this->entryIsArchive(pak, entry_id)) {
            this->status_ = fmt("Entry %d of %s is an archive: open it as the archive", entry_id, shortName(pak->GetName()).c_str());
            printf("MIDGAME EDITOR: %s, entree %d : archive, pas une suite d'images\n", pak->GetName(), entry_id);
            return nullptr;
        }
        uint32_t first_image = entry->size >= 8 ? *(uint32_t *)(entry->data + 4) : 0;
        if (first_image < 8 || first_image >= entry->size) {
            this->status_ = fmt("Entry %d of %s has no image", entry_id, shortName(pak->GetName()).c_str());
            printf("MIDGAME EDITOR: %s, entree %d : pas d'image (premiere image a %u sur %zu octets)\n", pak->GetName(), entry_id, first_image, entry->size);
            return nullptr;
        }
        images = new RSImageSet();
        images->InitFromPakEntry(entry);
        common.image_offset = 1;
    }
    printf("MIDGAME EDITOR: %s, entree %d, %zu images\n", pak->GetName(), entry_id, images->GetNumImages());
    return images;
}

bool R4DebugMidgameEditor::entryIsArchive(PakArchive *pak, int entry_id) {
    if (pak == nullptr) {
        return false;
    }
    PakEntry *entry = pak->GetEntry(entry_id);
    if (entry == nullptr || entry->size < 8) {
        return false;
    }
    return *(uint32_t *)entry->data == entry->size;
}

bool R4DebugMidgameEditor::openEntryAsArchive(r4::ui::Context &gui, PakArchive *&pak, int &entry, RSImageSet *image) {
    if (image != nullptr || !this->entryIsArchive(pak, entry)) {
        return false;
    }
    std::string name = std::string(pak->GetName()) + "#" + std::to_string(entry);
    if (!gui.button(fmt("Entry %d is an archive: open %s", entry, shortName(name).c_str()).c_str())) {
        return false;
    }
    PakArchive *inner = this->archive(name);
    if (inner == nullptr) {
        return false;
    }
    pak = inner;
    entry = 0;
    return true;
}

void R4DebugMidgameEditor::reloadImage(MIDGAME_SHOT_BG *bg) {
    bg->face.clear();
    bg->image = this->loadImage(bg->pak, bg->pak_entry_id, bg->common);
    bg->pal = nullptr;
    if (bg->image != nullptr && bg->image->palettes.size() > 0) {
        bg->pal = bg->image->palettes[0];
    }
    this->editedImage(bg);
}

void R4DebugMidgameEditor::reloadImage(MIDGAME_SHOT_SPRITE *sprite) {
    sprite->face.clear();
    sprite->image = this->loadImage(sprite->pak, sprite->pak_entry_id, sprite->common);
    sprite->pal = nullptr;
    if (sprite->image != nullptr && sprite->image->palettes.size() > 0) {
        sprite->pal = sprite->image->palettes[0];
    }
    this->editedImage(sprite);
}

int R4DebugMidgameEditor::shotLength(size_t shot) const {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (shot >= shots.size()) {
        return 0;
    }
    return (std::max)(0, shots[shot]->nbframe) + 1;
}

int R4DebugMidgameEditor::shotStart(size_t shot) const {
    int start = 0;
    for (size_t i = 0; i < shot; i++) {
        start += this->shotLength(i);
    }
    return start;
}

int R4DebugMidgameEditor::totalFrames() const {
    return this->shotStart(this->preview_->shots().size());
}

int R4DebugMidgameEditor::globalFrame() const {
    return this->shotStart(this->shot_) + this->frame_;
}

void R4DebugMidgameEditor::seek(int global) {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (shots.empty()) {
        return;
    }
    global = (std::clamp)(global, 0, this->totalFrames() - 1);
    size_t shot = 0;
    while (shot + 1 < shots.size() && global >= this->shotLength(shot)) {
        global -= this->shotLength(shot);
        shot++;
    }
    this->seekShot(shot, global);
}

void R4DebugMidgameEditor::seekShot(size_t shot, int frame) {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (shot >= shots.size()) {
        return;
    }
    frame = (std::clamp)(frame, 0, this->shotLength(shot) - 1);
    if (shot != this->shot_ || frame != this->frame_) {
        this->preview_dirty_ = true;
    }
    if (shot != this->shot_ && this->playing_) {
        this->preview_->startMusic(shots[shot]);
    }
    this->shot_ = shot;
    this->frame_ = frame;
}

float R4DebugMidgameEditor::framesPerSecond(MIDGAME_SHOT *shot) const {
    if (shot->fps > 0) {
        return (float)shot->fps;
    }
    return kOldCadence;
}

void R4DebugMidgameEditor::edited() {
    this->preview_->invalidate();
    this->preview_dirty_ = true;
}

void R4DebugMidgameEditor::editedImage(const void *id) {
    auto found = this->thumbnails_.find(id);
    if (found != this->thumbnails_.end()) {
        if (this->device_ != nullptr) {
            this->device_->destroyTexture(found->second.texture);
        }
        this->thumbnails_.erase(found);
    }
    this->edited();
}

MIDGAME_SHOT *R4DebugMidgameEditor::currentShot() {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (this->shot_ >= shots.size()) {
        return nullptr;
    }
    return shots[this->shot_];
}

void R4DebugMidgameEditor::select(ClipKind kind, size_t shot, size_t index) {
    this->selected_kind_ = kind;
    this->selected_shot_ = shot;
    this->selected_index_ = index;
    this->properties_tab_ = kind == CLIP_MUSIC ? 1 : 2;
}

std::vector<R4DebugMidgameEditor::Clip> R4DebugMidgameEditor::clips(std::vector<Row> &rows) {
    std::vector<Clip> result;
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    size_t lanes_bg = 1;
    size_t lanes_sprite = 1;
    size_t lanes_chara = 1;
    size_t lanes_fg = 1;
    size_t lanes_text = 1;
    size_t lanes_sound = 1;
    for (MIDGAME_SHOT *shot : shots) {
        lanes_bg = (std::max)(lanes_bg, shot->background.size());
        lanes_sprite = (std::max)(lanes_sprite, shot->sprites.size());
        lanes_chara = (std::max)(lanes_chara, shot->characters.size());
        lanes_fg = (std::max)(lanes_fg, shot->foreground.size());
        lanes_text = (std::max)(lanes_text, shot->textes.size());
        lanes_sound = (std::max)(lanes_sound, shot->sounds.size());
    }
    rows.clear();
    float top = 0.0f;
    struct Group {
        ClipKind kind;
        size_t lanes;
        const char *name;
        float height;
    };
    const Group groups[] = {
        {
            CLIP_BACKGROUND,
            lanes_bg,
            "Background",
            kVideoRow
        },
        {
            CLIP_SPRITE,
            lanes_sprite,
            "Sprite",
            kVideoRow
        },
        {
            CLIP_CHARACTER,
            lanes_chara,
            "Character",
            kVideoRow
        },
        {
            CLIP_FOREGROUND,
            lanes_fg,
            "Foreground",
            kVideoRow
        },
        {
            CLIP_TEXT,
            lanes_text,
            "Text",
            kTextRow
        },
        {
            CLIP_MUSIC,
            1,
            "Music",
            kMusicRow
        },
        {
            CLIP_SOUND,
            lanes_sound,
            "Sound",
            kSoundRow
        },
    };
    for (const Group &group : groups) {
        for (size_t lane = 0; lane < group.lanes; lane++) {
            Row row;
            row.kind = group.kind;
            row.lane = lane;
            row.label = group.lanes > 1 ? fmt("%s %zu", group.name, lane + 1) : group.name;
            row.top = top;
            row.height = group.height;
            rows.push_back(row);
            top += group.height;
        }
    }
    for (size_t s = 0; s < shots.size(); s++) {
        MIDGAME_SHOT *shot = shots[s];
        int length = this->shotLength(s);
        for (size_t i = 0; i < shot->background.size(); i++) {
            Clip clip;
            clip.kind = CLIP_BACKGROUND;
            clip.shot = s;
            clip.index = i;
            clip.id = shot->background[i];
            result.push_back(clip);
        }
        for (size_t i = 0; i < shot->sprites.size(); i++) {
            Clip clip;
            clip.kind = CLIP_SPRITE;
            clip.shot = s;
            clip.index = i;
            clip.id = shot->sprites[i];
            result.push_back(clip);
        }
        for (size_t i = 0; i < shot->characters.size(); i++) {
            Clip clip;
            clip.kind = CLIP_CHARACTER;
            clip.shot = s;
            clip.index = i;
            clip.id = shot->characters[i];
            result.push_back(clip);
        }
        for (size_t i = 0; i < shot->foreground.size(); i++) {
            Clip clip;
            clip.kind = CLIP_FOREGROUND;
            clip.shot = s;
            clip.index = i;
            clip.id = shot->foreground[i];
            result.push_back(clip);
        }
        for (size_t i = 0; i < shot->textes.size(); i++) {
            Clip clip;
            clip.kind = CLIP_TEXT;
            clip.shot = s;
            clip.index = i;
            clip.id = shot->textes[i];
            result.push_back(clip);
        }
        Clip music;
        music.kind = CLIP_MUSIC;
        music.shot = s;
        music.index = 0;
        music.start = 0;
        music.length = length;
        music.id = shot;
        result.push_back(music);
        for (size_t i = 0; i < shot->sounds.size(); i++) {
            Clip clip;
            clip.kind = CLIP_SOUND;
            clip.shot = s;
            clip.index = i;
            clip.id = shot->sounds[i];
            clip.start = shot->sounds[i]->frame_start;
            clip.length = (std::max)(1, this->soundFrames(shot->sounds[i], shot));
            result.push_back(clip);
        }
    }
    for (Clip &clip : result) {
        uint16_t *start = this->clipFrameStart(clip);
        uint16_t *count = this->clipFrameCount(clip);
        if (start == nullptr || count == nullptr) {
            continue;
        }
        int length = this->shotLength(clip.shot);
        clip.start = (std::min)((int)*start, length - 1);
        clip.length = *count == 0 ? length - clip.start : (std::min)((int)*count, length - clip.start);
        clip.length = (std::max)(1, clip.length);
    }
    return result;
}

MIDGAME_LAYER_COMMON *R4DebugMidgameEditor::clipCommon(const Clip &clip) {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (clip.shot >= shots.size()) {
        return nullptr;
    }
    MIDGAME_SHOT *shot = shots[clip.shot];
    if (clip.kind == CLIP_BACKGROUND && clip.index < shot->background.size()) {
        return &shot->background[clip.index]->common;
    }
    if (clip.kind == CLIP_SPRITE && clip.index < shot->sprites.size()) {
        return &shot->sprites[clip.index]->common;
    }
    if (clip.kind == CLIP_CHARACTER && clip.index < shot->characters.size()) {
        return &shot->characters[clip.index]->common;
    }
    if (clip.kind == CLIP_FOREGROUND && clip.index < shot->foreground.size()) {
        return &shot->foreground[clip.index]->common;
    }
    return nullptr;
}

uint16_t *R4DebugMidgameEditor::clipFrameStart(const Clip &clip) {
    MIDGAME_LAYER_COMMON *common = this->clipCommon(clip);
    if (common != nullptr) {
        return &common->frame_start;
    }
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (clip.shot >= shots.size()) {
        return nullptr;
    }
    if (clip.kind == CLIP_TEXT && clip.index < shots[clip.shot]->textes.size()) {
        return &shots[clip.shot]->textes[clip.index]->frame_start;
    }
    if (clip.kind == CLIP_SOUND && clip.index < shots[clip.shot]->sounds.size()) {
        return &shots[clip.shot]->sounds[clip.index]->frame_start;
    }
    return nullptr;
}

uint16_t *R4DebugMidgameEditor::clipFrameCount(const Clip &clip) {
    MIDGAME_LAYER_COMMON *common = this->clipCommon(clip);
    if (common != nullptr) {
        return &common->nb_frames;
    }
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (clip.kind == CLIP_TEXT && clip.shot < shots.size() && clip.index < shots[clip.shot]->textes.size()) {
        return &shots[clip.shot]->textes[clip.index]->nb_frames;
    }
    return nullptr;
}

std::string R4DebugMidgameEditor::clipLabel(const Clip &clip) {
    MIDGAME_SHOT *shot = this->preview_->shots()[clip.shot];
    switch (clip.kind) {
    case CLIP_BACKGROUND: {
        MIDGAME_SHOT_BG *bg = shot->background[clip.index];
        std::string source = bg->face.empty() ? fmt("%s %d", this->archiveLabel(bg->pak).c_str(), bg->pak_entry_id) : "FACE:" + bg->face;
        return fmt("#%d %s img %d", bg->common.layer_id, source.c_str(), bg->shapeid);
    }
    case CLIP_FOREGROUND: {
        MIDGAME_SHOT_BG *fg = shot->foreground[clip.index];
        std::string source = fg->face.empty() ? fmt("%s %d", this->archiveLabel(fg->pak).c_str(), fg->pak_entry_id) : "FACE:" + fg->face;
        return fmt("#%d %s img %d", fg->common.layer_id, source.c_str(), fg->shapeid);
    }
    case CLIP_SPRITE: {
        MIDGAME_SHOT_SPRITE *sprite = shot->sprites[clip.index];
        std::string source = sprite->face.empty() ? fmt("%s %d", this->archiveLabel(sprite->pak).c_str(), sprite->pak_entry_id) : "FACE:" + sprite->face;
        return fmt("#%d %s", sprite->common.layer_id, source.c_str());
    }
    case CLIP_CHARACTER: {
        MIDGAME_SHOT_CHARACTER *chara = shot->characters[clip.index];
        return fmt("#%d %s", chara->common.layer_id, chara->character_name.c_str());
    }
    case CLIP_TEXT: {
        MIDGAME_TEXT_LINE *line = shot->textes[clip.index];
        RSMidgame *texts = this->preview_->texts();
        auto found = texts->midgame_texts.find(line->key);
        if (found != texts->midgame_texts.end() && line->id >= 0 && line->id < (int)found->second.DATA.size()) {
            return fmt("%s %d: %s", line->key.c_str(), line->id, found->second.DATA[line->id].c_str());
        }
        return fmt("%s %d", line->key.c_str(), line->id);
    }
    case CLIP_MUSIC: {
        if (shot->music == MIDGAME_MUSIC_STOP) {
            return fmt("Shot %zu: stop the music", clip.shot);
        }
        if (shot->music == MIDGAME_MUSIC_KEEP || shot->music == -1) {
            return fmt("Shot %zu: keep the music", clip.shot);
        }
        return fmt("Shot %zu: tune %d", clip.shot, shot->music);
    }
    case CLIP_SOUND: {
        MIDGAME_SHOT_SOUND *sound = shot->sounds[clip.index];
        return fmt("%s %d", this->archiveLabel(sound->pak).c_str(), sound->pak_entry_id);
    }
    default:
        return "";
    }
}

r4::ui::Color R4DebugMidgameEditor::clipColor(ClipKind kind, bool selected) {
    float light = selected ? 1.0f : 0.7f;
    switch (kind) {
    case CLIP_BACKGROUND:
        return r4::ui::Color::rgb(0.25f * light, 0.45f * light, 0.85f * light);
    case CLIP_SPRITE:
        return r4::ui::Color::rgb(0.3f * light, 0.7f * light, 0.4f * light);
    case CLIP_CHARACTER:
        return r4::ui::Color::rgb(0.8f * light, 0.45f * light, 0.25f * light);
    case CLIP_FOREGROUND:
        return r4::ui::Color::rgb(0.55f * light, 0.35f * light, 0.8f * light);
    case CLIP_TEXT:
        return r4::ui::Color::rgb(0.7f * light, 0.7f * light, 0.3f * light);
    case CLIP_MUSIC:
        return r4::ui::Color::rgb(0.75f * light, 0.3f * light, 0.55f * light);
    case CLIP_SOUND:
        return r4::ui::Color::rgb(0.2f * light, 0.55f * light, 0.55f * light);
    default:
        return kDim;
    }
}

const R4DebugMidgameEditor::Waveform &R4DebugMidgameEditor::waveform(MIDGAME_SHOT_SOUND *sound) {
    static const Waveform empty;
    if (sound->sound == nullptr || sound->sound->data == nullptr) {
        return empty;
    }
    auto found = this->waveforms_.find(sound->sound);
    if (found != this->waveforms_.end()) {
        return found->second;
    }
    const uint8_t *data = sound->sound->data;
    size_t size = sound->sound->size;
    const uint8_t *samples = data;
    size_t count = size;
    float rate = 11025.0f;
    if (size > 26 && std::memcmp(data, "Creative Voice File", 19) == 0) {
        size_t offset = data[20] | (data[21] << 8);
        if (offset + 6 < size && data[offset] == 1) {
            size_t block = data[offset + 1] | (data[offset + 2] << 8) | (data[offset + 3] << 16);
            rate = 1000000.0f / (256.0f - (float)data[offset + 4]);
            samples = data + offset + 6;
            count = (std::min)(block >= 2 ? block - 2 : 0, size - offset - 6);
        } else if (offset + 16 < size && data[offset] == 9) {
            size_t block = data[offset + 1] | (data[offset + 2] << 8) | (data[offset + 3] << 16);
            rate = (float)(data[offset + 4] | (data[offset + 5] << 8) | (data[offset + 6] << 16));
            samples = data + offset + 16;
            count = (std::min)(block >= 12 ? block - 12 : 0, size - offset - 16);
        }
    }
    Waveform wave;
    wave.seconds = (float)count / rate;
    const size_t buckets = 256;
    for (size_t b = 0; b < buckets; b++) {
        size_t from = count * b / buckets;
        size_t to = count * (b + 1) / buckets;
        float peak = 0.0f;
        for (size_t i = from; i < to; i++) {
            peak = (std::max)(peak, std::fabs(((float)samples[i] - 128.0f) / 128.0f));
        }
        wave.peaks.push_back(peak);
    }
    printf("MIDGAME EDITOR: son %s %d, %.2f s a %.0f Hz\n", this->archiveLabel(sound->pak).c_str(), sound->pak_entry_id, wave.seconds, rate);
    return this->waveforms_.emplace(sound->sound, wave).first->second;
}

int R4DebugMidgameEditor::soundFrames(MIDGAME_SHOT_SOUND *sound, MIDGAME_SHOT *shot) {
    const Waveform &wave = this->waveform(sound);
    return (int)std::ceil(wave.seconds * this->framesPerSecond(shot));
}

r4::gpu::TextureHandle R4DebugMidgameEditor::frameTexture(FrameBuffer *fb, VGAPalette *palette) {
    Texel *pixels = fb->getTexture(palette);
    std::vector<uint8_t> flipped((size_t)320 * 200 * 4);
    const uint8_t *src = reinterpret_cast<const uint8_t *>(pixels);
    for (int y = 0; y < 200; y++) {
        std::memcpy(&flipped[(size_t)(199 - y) * 320 * 4], &src[(size_t)y * 320 * 4], 320 * 4);
    }
    delete[] pixels;
    for (size_t i = 3; i < flipped.size(); i += 4) {
        flipped[i] = 255;
    }
    r4::gpu::TextureDesc desc;
    desc.width = 320;
    desc.height = 200;
    desc.format = r4::gpu::TextureFormat::RGBA8;
    desc.minFilter = r4::gpu::Filter::NEAREST;
    desc.magFilter = r4::gpu::Filter::NEAREST;
    desc.mipmaps = false;
    desc.wrapS = r4::gpu::Wrap::CLAMP;
    desc.wrapT = r4::gpu::Wrap::CLAMP;
    return this->device_->createTexture(desc, flipped.data());
}

void R4DebugMidgameEditor::uploadPreview() {
    if (this->device_ == nullptr || !this->texture_dirty_) {
        return;
    }
    if (this->preview_texture_made_) {
        this->device_->destroyTexture(this->preview_texture_);
    }
    this->preview_texture_ = this->frameTexture(this->preview_->frameBuffer(), this->preview_->framePalette());
    this->preview_texture_made_ = true;
    this->texture_dirty_ = false;
}

bool R4DebugMidgameEditor::thumbnailOf(const Clip &clip, r4::gpu::TextureHandle &texture) {
    auto found = this->thumbnails_.find(clip.id);
    if (found != this->thumbnails_.end()) {
        texture = found->second.texture;
        return true;
    }
    if (this->device_ == nullptr) {
        return false;
    }
    MIDGAME_SHOT *shot = this->preview_->shots()[clip.shot];
    RSImageSet *images = nullptr;
    std::vector<int> layers;
    if (clip.kind == CLIP_BACKGROUND || clip.kind == CLIP_FOREGROUND) {
        MIDGAME_SHOT_BG *bg = clip.kind == CLIP_BACKGROUND ? shot->background[clip.index] : shot->foreground[clip.index];
        images = bg->image;
        int shape = bg->common.game_numbering ? bg->shapeid + bg->common.image_offset : bg->shapeid;
        layers.push_back(shape);
    } else if (clip.kind == CLIP_SPRITE) {
        MIDGAME_SHOT_SPRITE *sprite = shot->sprites[clip.index];
        images = sprite->image;
        layers.push_back(sprite->common.game_numbering ? sprite->common.image_offset : 1);
    } else if (clip.kind == CLIP_CHARACTER) {
        MIDGAME_SHOT_CHARACTER *chara = shot->characters[clip.index];
        images = chara->image;
        layers.push_back(1);
        layers.push_back(chara->head_id);
        layers.push_back(chara->cloth_id);
        layers.push_back(chara->expression_id);
    } else {
        return false;
    }
    if (images == nullptr || images->GetNumImages() == 0) {
        return false;
    }
    this->preview_->render(clip.shot, clip.start);
    this->preview_dirty_ = true;
    FrameBuffer fb(320, 200);
    fb.fillWithColor(0);
    for (int layer : layers) {
        if (layer >= 0 && layer < (int)images->GetNumImages()) {
            fb.drawShape(images->GetShape(layer));
        }
    }
    Thumbnail thumbnail;
    thumbnail.texture = this->frameTexture(&fb, this->preview_->framePalette());
    this->thumbnails_[clip.id] = thumbnail;
    texture = thumbnail.texture;
    return true;
}

void R4DebugMidgameEditor::preloadThumbnails(const std::vector<Clip> &all) {
    this->preload_pending_ = false;
    if (this->device_ == nullptr) {
        return;
    }
    Uint64 start = SDL_GetPerformanceCounter();
    std::vector<std::tuple<size_t, int, size_t>> order;
    for (size_t i = 0; i < all.size(); i++) {
        ClipKind kind = all[i].kind;
        if (kind == CLIP_BACKGROUND || kind == CLIP_FOREGROUND || kind == CLIP_SPRITE || kind == CLIP_CHARACTER) {
            order.push_back(std::make_tuple(all[i].shot, all[i].start, i));
        }
    }
    std::sort(order.begin(), order.end());
    size_t made = 0;
    for (const std::tuple<size_t, int, size_t> &entry : order) {
        r4::gpu::TextureHandle texture;
        if (this->thumbnailOf(all[std::get<2>(entry)], texture)) {
            made++;
        }
    }
    this->preview_dirty_ = true;
    float ms = (float)(SDL_GetPerformanceCounter() - start) * 1000.0f / (float)SDL_GetPerformanceFrequency();
    printf("MIDGAME EDITOR: %zu vignettes preparees en %.0f ms\n", made, ms);
}

void R4DebugMidgameEditor::releaseTextures() {
    for (auto &thumbnail : this->thumbnails_) {
        this->device_->destroyTexture(thumbnail.second.texture);
    }
    this->thumbnails_.clear();
    if (this->preview_texture_made_) {
        this->device_->destroyTexture(this->preview_texture_);
        this->preview_texture_made_ = false;
    }
    this->texture_dirty_ = true;
}

void R4DebugMidgameEditor::runFrame(void) {
    Uint64 now = SDL_GetPerformanceCounter();
    float dt = (float)(now - this->last_ticks_) / (float)SDL_GetPerformanceFrequency();
    this->last_ticks_ = now;
    MIDGAME_SHOT *shot = this->currentShot();
    if (this->playing_ && shot != nullptr) {
        this->play_clock_ += (std::min)(dt, 0.25f);
        float frame_time = 1.0f / this->framesPerSecond(shot);
        while (this->play_clock_ >= frame_time && this->playing_) {
            this->play_clock_ -= frame_time;
            int next = this->globalFrame() + 1;
            if (next >= this->totalFrames()) {
                this->playing_ = false;
                this->preview_->stopMusic();
                printf("MIDGAME EDITOR: fin de la lecture\n");
                break;
            }
            this->seek(next);
            shot = this->currentShot();
            frame_time = 1.0f / this->framesPerSecond(shot);
            for (MIDGAME_SHOT_SOUND *sound : shot->sounds) {
                if (sound->frame_start == this->frame_ && sound->sound != nullptr) {
                    Mixer.playSoundVoc(sound->sound->data, sound->sound->size);
                }
            }
        }
    }
    if (this->preview_dirty_ && shot != nullptr) {
        this->preview_->render(this->shot_, this->frame_);
        this->preview_dirty_ = false;
        this->texture_dirty_ = true;
    }
}

void R4DebugMidgameEditor::debugMenus(r4::ui::Context &gui) {
    if (gui.beginMenu("Midgame")) {
        if (gui.menuItem("Save", false, this->file_index_ >= 0)) {
            this->saveFile(this->file_);
        }
        if (gui.menuItem("Reload the list of files")) {
            this->listFiles();
        }
        gui.endMenu();
    }
}

std::string R4DebugMidgameEditor::debugStatus() {
    if (this->preview_ == nullptr || this->preview_->shots().empty()) {
        return fmt("Midgame editor (%s): open a file", R4DebugGame::gameName(this->game_));
    }
    return fmt("%s  shot %zu frame %d  (%d / %d)", shortName(this->file_).c_str(), this->shot_, this->frame_, this->globalFrame(), this->totalFrames() - 1);
}

void R4DebugMidgameEditor::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    this->keyboard(gui);
    float preview_height = (std::min)(windows.h * 0.55f, windows.w * 200.0f / 320.0f + 80.0f);
    this->previewPanel(gui, rect(windows.x, windows.y, windows.w, preview_height));
    this->timelinePanel(gui, rect(windows.x, windows.y + preview_height, windows.w, windows.h - preview_height));
    this->propertiesPanel(gui, side);
}

void R4DebugMidgameEditor::keyboard(r4::ui::Context &gui) {
    const Uint8 *keys = SDL_GetKeyboardState(nullptr);
    bool space = keys[SDL_SCANCODE_SPACE] != 0;
    bool left = keys[SDL_SCANCODE_LEFT] != 0;
    bool right = keys[SDL_SCANCODE_RIGHT] != 0;
    if (!gui.wantsKeyboard() && !this->preview_->shots().empty()) {
        if (space && !this->space_down_) {
            this->playing_ = !this->playing_;
            this->play_clock_ = 0.0f;
            if (this->playing_) {
                this->preview_->startMusic(this->currentShot());
            } else {
                this->preview_->stopMusic();
            }
        }
        if (left && !this->left_down_) {
            this->seek(this->globalFrame() - 1);
        }
        if (right && !this->right_down_) {
            this->seek(this->globalFrame() + 1);
        }
    }
    this->space_down_ = space;
    this->left_down_ = left;
    this->right_down_ = right;
}

void R4DebugMidgameEditor::previewPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginPanel("midgame_preview", area, "Preview");
    this->transport(gui);
    this->uploadPreview();
    if (this->preview_texture_made_) {
        gui.image(this->preview_texture_, 320.0f / 200.0f, gui.remainingHeight() - 8.0f);
    } else {
        gui.message("Open a midgame file in the panel at the right (tab File).");
    }
    gui.endPanel();
}

void R4DebugMidgameEditor::transport(r4::ui::Context &gui) {
    bool loaded = !this->preview_->shots().empty();
    gui.columns(7);
    if (gui.button("|< Shot", loaded)) {
        this->seekShot(this->shot_ > 0 && this->frame_ == 0 ? this->shot_ - 1 : this->shot_, 0);
    }
    if (gui.button("< Frame", loaded)) {
        this->seek(this->globalFrame() - 1);
    }
    if (gui.button(this->playing_ ? "Pause" : "Play", loaded)) {
        this->playing_ = !this->playing_;
        this->play_clock_ = 0.0f;
        if (this->playing_) {
            this->preview_->startMusic(this->currentShot());
        } else {
            this->preview_->stopMusic();
        }
    }
    if (gui.button("Frame >", loaded)) {
        this->seek(this->globalFrame() + 1);
    }
    if (gui.button("Shot >|", loaded)) {
        this->seekShot(this->shot_ + 1, 0);
    }
    if (gui.button("Zoom -", loaded)) {
        this->zoom_ = (std::max)(0.5f, this->zoom_ / 1.5f);
    }
    if (gui.button("Zoom +", loaded)) {
        this->zoom_ = (std::min)(60.0f, this->zoom_ * 1.5f);
    }
    gui.columns(1);
    MIDGAME_SHOT *shot = this->currentShot();
    if (shot != nullptr) {
        gui.label(fmt("Shot %zu / %zu   frame %d / %d   %.1f frames/s%s   (space: play, arrows: frame)", this->shot_, this->preview_->shots().size() - 1, this->frame_, shot->nbframe, this->framesPerSecond(shot), shot->fade_in > 0 ? "   fade in not shown" : "").c_str(), kDim, r4::ui::Font::SMALL);
    }
}

void R4DebugMidgameEditor::timelinePanel(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginPanel("midgame_timeline", area, "Timeline");
    if (this->preview_->shots().empty()) {
        gui.message("No midgame open.");
        gui.endPanel();
        return;
    }
    r4::ui::Rect canvas = gui.next((std::max)(80.0f, gui.remainingHeight() - 4.0f));
    gui.beginCanvas("midgame_timeline_canvas", canvas);
    std::vector<Row> rows;
    std::vector<Clip> all = this->clips(rows);
    if (this->preload_pending_) {
        this->preloadThumbnails(all);
    }
    float left = canvas.x + kHeaderWidth;
    float inner_width = canvas.w - kScrollBar;
    float width = inner_width - kHeaderWidth;
    r4::ui::Rect tracks = rect(canvas.x, canvas.y + kRulerHeight, inner_width, canvas.h - kRulerHeight - kScrollBar);
    float rows_height = rows.empty() ? 0.0f : rows.back().top + rows.back().height;
    float wheel = gui.wheel(rect(canvas.x, tracks.y, inner_width, tracks.h));
    if (wheel != 0.0f) {
        this->track_scroll_ -= wheel * kVideoRow;
    }
    float visible = width / this->zoom_;
    Uint64 now = SDL_GetPerformanceCounter();
    float dt = this->timeline_ticks_ == 0 ? 0.0f : (float)(now - this->timeline_ticks_) / (float)SDL_GetPerformanceFrequency();
    this->timeline_ticks_ = now;
    int current = this->globalFrame();
    if (current != this->followed_frame_) {
        this->followed_frame_ = current;
        float margin = visible * 0.15f;
        if (this->playing_) {
            this->scroll_target_ = (float)current - visible * 0.35f;
            this->scroll_following_ = true;
        } else if ((float)current < this->scroll_ + margin || (float)current + 1.0f > this->scroll_ + visible - margin) {
            this->scroll_target_ = (float)current - visible * 0.5f;
            this->scroll_following_ = true;
        }
    }
    if (this->scroll_following_) {
        this->scroll_target_ = (std::clamp)(this->scroll_target_, 0.0f, (std::max)(0.0f, (float)this->totalFrames() - visible * 0.5f));
        float step = (std::min)(1.0f, dt * 8.0f);
        this->scroll_ += (this->scroll_target_ - this->scroll_) * step;
        if (std::fabs(this->scroll_target_ - this->scroll_) < 0.05f) {
            this->scroll_ = this->scroll_target_;
            this->scroll_following_ = false;
        }
    }
    this->scroll_ = (std::clamp)(this->scroll_, 0.0f, (std::max)(0.0f, (float)this->totalFrames() - visible * 0.5f));
    this->track_scroll_ = (std::clamp)(this->track_scroll_, 0.0f, (std::max)(0.0f, rows_height - tracks.h));
    gui.fill(rect(canvas.x, canvas.y, canvas.w, canvas.h), kTrack);
    gui.beginCanvas("midgame_timeline_tracks", tracks);
    r4::ui::Rect shifted = rect(tracks.x, tracks.y - this->track_scroll_, tracks.w, rows_height);
    this->drawRows(gui, shifted, left, rows);
    for (const Clip &clip : all) {
        for (const Row &row : rows) {
            bool lane = row.kind == clip.kind && (row.kind == CLIP_MUSIC || row.lane == clip.index);
            bool shown = shifted.y + row.top + row.height >= tracks.y && shifted.y + row.top <= tracks.y + tracks.h;
            if (lane && shown) {
                this->drawClip(gui, shifted, left, row, clip);
            }
        }
    }
    float pan_dx = 0.0f;
    float pan_dy = 0.0f;
    if (gui.drag(&this->scroll_, rect(left, tracks.y, width, tracks.h), pan_dx, pan_dy)) {
        this->scroll_ -= pan_dx / this->zoom_;
        this->track_scroll_ -= pan_dy;
        this->scroll_following_ = false;
    }
    gui.endCanvas();
    this->drawRuler(gui, rect(canvas.x, canvas.y, inner_width, kRulerHeight), left);
    float playhead = left + ((float)this->globalFrame() - this->scroll_) * this->zoom_;
    if (playhead >= left && playhead <= canvas.x + inner_width) {
        gui.line(playhead, canvas.y, playhead, tracks.y + tracks.h, kPlayhead, 2.0f);
        gui.triangle(playhead - 6, canvas.y, playhead + 6, canvas.y, playhead, canvas.y + 9, kPlayhead);
    }
    this->scrollBars(gui, canvas, left, tracks.h, rows_height);
    gui.endCanvas();
    gui.endPanel();
}

void R4DebugMidgameEditor::scrollBars(r4::ui::Context &gui, r4::ui::Rect canvas, float left, float tracks_height, float rows_height) {
    float dx = 0.0f;
    float dy = 0.0f;
    float bar_width = canvas.x + canvas.w - kScrollBar - left;
    float total = (float)(std::max)(1, this->totalFrames());
    float visible = bar_width / this->zoom_;
    r4::ui::Rect horizontal = rect(left, canvas.y + canvas.h - kScrollBar, bar_width, kScrollBar);
    gui.fill(horizontal, kRuler);
    float thumb_width = (std::clamp)(bar_width * visible / total, kScrollThumb, bar_width);
    float thumb_x = left + (bar_width - thumb_width) * (std::min)(1.0f, this->scroll_ / (std::max)(1.0f, total - visible));
    r4::ui::Rect h_thumb = rect(thumb_x, horizontal.y + 2.0f, thumb_width, kScrollBar - 4.0f);
    gui.fill(h_thumb, kDim);
    if (gui.drag("midgame_hthumb", h_thumb, dx, dy)) {
        this->scroll_ += dx * (std::max)(1.0f, total - visible) / (std::max)(1.0f, bar_width - thumb_width);
        this->scroll_following_ = false;
    } else if (gui.clickable("midgame_hbar", horizontal)) {
        float ratio = (gui.mouseX() - left) / bar_width;
        this->scroll_ = ratio * total - visible * 0.5f;
        this->scroll_following_ = false;
    }
    r4::ui::Rect vertical = rect(canvas.x + canvas.w - kScrollBar, canvas.y + kRulerHeight, kScrollBar, tracks_height);
    gui.fill(vertical, kRuler);
    if (rows_height <= tracks_height) {
        return;
    }
    float thumb_height = (std::clamp)(tracks_height * tracks_height / rows_height, kScrollThumb, tracks_height);
    float thumb_y = vertical.y + (tracks_height - thumb_height) * this->track_scroll_ / (rows_height - tracks_height);
    r4::ui::Rect v_thumb = rect(vertical.x + 2.0f, thumb_y, kScrollBar - 4.0f, thumb_height);
    gui.fill(v_thumb, kDim);
    if (gui.drag("midgame_vthumb", v_thumb, dx, dy)) {
        this->track_scroll_ += dy * (rows_height - tracks_height) / (std::max)(1.0f, tracks_height - thumb_height);
    } else if (gui.clickable("midgame_vbar", vertical)) {
        float ratio = (gui.mouseY() - vertical.y) / tracks_height;
        this->track_scroll_ = ratio * rows_height - tracks_height * 0.5f;
    }
}

void R4DebugMidgameEditor::drawRuler(r4::ui::Context &gui, r4::ui::Rect area, float left) {
    gui.fill(area, kRuler);
    float right = area.x + area.w;
    int step = 1;
    const int steps[] = {
        1,
        2,
        5,
        10,
        20,
        50,
        100,
        200,
        500,
        1000
    };
    for (int candidate : steps) {
        step = candidate;
        if ((float)candidate * this->zoom_ >= 60.0f) {
            break;
        }
    }
    int first = (int)std::floor(this->scroll_ / step) * step;
    for (int g = first; g < this->totalFrames(); g += step) {
        float x = left + ((float)g - this->scroll_) * this->zoom_;
        if (x > right) {
            break;
        }
        if (x < left) {
            continue;
        }
        gui.line(x, area.y + area.h - 7, x, area.y + area.h, kDim);
        gui.text(x + 2, area.y + area.h - 13, std::to_string(g).c_str(), kDim, r4::ui::Font::SMALL);
    }
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    for (size_t s = 0; s < shots.size(); s++) {
        float x = left + ((float)this->shotStart(s) - this->scroll_) * this->zoom_;
        float end = x + (float)this->shotLength(s) * this->zoom_;
        if (end < left || x > right) {
            continue;
        }
        float label_x = (std::max)(x, left);
        gui.line(x, area.y, x, area.y + area.h, kShotLine, 2.0f);
        gui.text(label_x + 4, area.y + 1, fmt("Shot %zu", s).c_str(), kShotLine, r4::ui::Font::SMALL, end - label_x - 6);
    }
    float dx = 0.0f;
    float dy = 0.0f;
    r4::ui::Rect scrub = rect(left, area.y, area.w - (left - area.x), area.h);
    if (gui.drag(&this->frame_, scrub, dx, dy)) {
        int global = (int)std::floor(this->scroll_ + (gui.mouseX() - left) / this->zoom_);
        this->seek(global);
        this->playing_ = false;
        this->preview_->stopMusic();
    }
    gui.fill(rect(area.x, area.y, kHeaderWidth, area.h), kHeader);
    gui.text(area.x + 6, area.y + 5, fmt("%d frames", this->totalFrames()).c_str(), kInk, r4::ui::Font::SMALL);
}

void R4DebugMidgameEditor::drawRows(r4::ui::Context &gui, r4::ui::Rect area, float left, const std::vector<Row> &rows) {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    for (size_t i = 0; i < rows.size(); i++) {
        const Row &row = rows[i];
        float y = area.y + row.top;
        gui.fill(rect(area.x, y, area.w, row.height), i % 2 == 0 ? kTrack : kTrackAlt);
        gui.fill(rect(area.x, y, kHeaderWidth, row.height), kHeader);
        gui.text(area.x + 6, y + row.height * 0.5f - 7, row.label.c_str(), kInk, r4::ui::Font::SMALL, kHeaderWidth - 10);
        gui.line(area.x, y + row.height, area.x + area.w, y + row.height, kRuler);
    }
    for (size_t s = 0; s < shots.size(); s++) {
        float x = left + ((float)this->shotStart(s) - this->scroll_) * this->zoom_;
        if (x >= left && x <= area.x + area.w) {
            gui.line(x, area.y, x, area.y + area.h, kShotLine);
        }
    }
}

void R4DebugMidgameEditor::drawClip(r4::ui::Context &gui, r4::ui::Rect area, float left, const Row &row, const Clip &clip) {
    float x0 = left + ((float)(this->shotStart(clip.shot) + clip.start) - this->scroll_) * this->zoom_;
    float x1 = x0 + (float)clip.length * this->zoom_;
    float right = area.x + area.w;
    if (x1 < left || x0 > right) {
        return;
    }
    float y = area.y + row.top + 2.0f;
    float h = row.height - 4.0f;
    float shown0 = (std::max)(x0, left);
    float shown1 = (std::min)(x1, right);
    r4::ui::Rect body = rect(shown0, y, (std::max)(2.0f, shown1 - shown0), h);
    bool selected = this->selected_kind_ == clip.kind && this->selected_shot_ == clip.shot && (clip.kind == CLIP_MUSIC || this->selected_index_ == clip.index);
    gui.fill(body, this->clipColor(clip.kind, selected));
    gui.rect(body, selected ? kInk : kRuler, selected ? 2.0f : 1.0f);
    float text_x = shown0 + 4.0f;
    r4::gpu::TextureHandle thumbnail;
    if (row.height >= kVideoRow && shown1 - shown0 > h * 1.6f + 8.0f && this->thumbnailOf(clip, thumbnail)) {
        gui.image(thumbnail, rect(shown0 + 2.0f, y + 2.0f, (h - 4.0f) * 1.6f, h - 4.0f));
        text_x += (h - 4.0f) * 1.6f + 2.0f;
    }
    if (clip.kind == CLIP_SOUND) {
        const Waveform &wave = this->waveform(this->preview_->shots()[clip.shot]->sounds[clip.index]);
        float mid = y + h * 0.5f;
        for (size_t b = 0; b < wave.peaks.size(); b++) {
            float x = x0 + (x1 - x0) * (float)b / (float)wave.peaks.size();
            if (x < shown0 || x > shown1) {
                continue;
            }
            float amplitude = wave.peaks[b] * h * 0.45f;
            gui.line(x, mid - amplitude, x, mid + amplitude, kWave);
        }
    }
    gui.text(text_x, y + 2.0f, this->clipLabel(clip).c_str(), kInk, r4::ui::Font::SMALL, shown1 - text_x - 2.0f);
    bool trimmable = this->clipFrameCount(clip) != nullptr;
    r4::ui::Rect trim = rect(x1 - kTrimWidth, y, kTrimWidth, h);
    float dx = 0.0f;
    float dy = 0.0f;
    const char *trim_id = static_cast<const char *>(clip.id) + 1;
    if (trimmable && x1 <= right) {
        gui.fill(trim, selected ? kInk : kDim);
        if (gui.drag(trim_id, trim, dx, dy)) {
            if (this->drag_target_ != trim_id) {
                this->drag_target_ = trim_id;
                this->drag_rest_ = 0.0f;
                this->select(clip.kind, clip.shot, clip.index);
            }
            this->dragClip(clip, dx, true);
            return;
        }
    }
    if (gui.drag(clip.id, body, dx, dy)) {
        if (this->drag_target_ != clip.id) {
            this->drag_target_ = clip.id;
            this->drag_rest_ = 0.0f;
            this->select(clip.kind, clip.shot, clip.index);
            if (clip.kind == CLIP_MUSIC) {
                this->seekShot(clip.shot, this->shot_ == clip.shot ? this->frame_ : 0);
            }
        }
        if (clip.kind != CLIP_MUSIC) {
            this->dragClip(clip, dx, false);
        }
    } else if (this->drag_target_ == clip.id || this->drag_target_ == trim_id) {
        this->drag_target_ = nullptr;
    }
}

void R4DebugMidgameEditor::dragClip(const Clip &clip, float dx, bool trim) {
    this->drag_rest_ += dx;
    int frames = (int)(this->drag_rest_ / this->zoom_);
    if (frames == 0) {
        return;
    }
    this->drag_rest_ -= (float)frames * this->zoom_;
    int length = this->shotLength(clip.shot);
    uint16_t *start = this->clipFrameStart(clip);
    uint16_t *count = this->clipFrameCount(clip);
    if (start == nullptr) {
        return;
    }
    if (trim) {
        int wanted = (std::clamp)(clip.length + frames, 1, length - clip.start);
        *count = wanted >= length - clip.start ? 0 : (uint16_t)wanted;
        printf("MIDGAME EDITOR: plan %zu, calque %zu, %d images\n", clip.shot, clip.index, wanted);
    } else {
        int wanted = (std::clamp)((int)*start + frames, 0, length - 1);
        if (count != nullptr && *count != 0) {
            wanted = (std::min)(wanted, length - (int)*count);
        }
        *start = (uint16_t)(std::max)(0, wanted);
        printf("MIDGAME EDITOR: plan %zu, calque %zu, debut a l'image %d\n", clip.shot, clip.index, (int)*start);
    }
    this->edited();
}

void R4DebugMidgameEditor::propertiesPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    gui.beginPanel("midgame_properties", area, "Midgame");
    this->properties_width_ = area.w - 40.0f;
    std::vector<std::string> tabs;
    tabs.push_back("File");
    tabs.push_back("Shot");
    tabs.push_back("Clip");
    tabs.push_back("Add");
    gui.tabs("midgame_tabs", this->properties_tab_, tabs);
    if (!this->status_.empty()) {
        gui.label(this->status_.c_str(), kDim, r4::ui::Font::SMALL);
    }
    gui.beginBox("midgame_properties_box", gui.remainingHeight() - 4.0f);
    if (this->properties_tab_ == 0) {
        this->fileProperties(gui);
    } else if (this->properties_tab_ == 1) {
        MIDGAME_SHOT *shot = this->currentShot();
        if (shot != nullptr) {
            this->shotProperties(gui, shot);
        } else {
            gui.message("No shot.");
        }
    } else if (this->properties_tab_ == 2) {
        this->clipProperties(gui);
    } else {
        this->addProperties(gui);
    }
    gui.endBox();
    gui.endPanel();
}

void R4DebugMidgameEditor::fileProperties(r4::ui::Context &gui) {
    R4DebugGame *engine = R4DebugGame::current();
    if (engine != nullptr) {
        std::vector<std::string> games;
        for (int g = 0; g < R4DebugGame::GAME_COUNT; g++) {
            games.push_back(R4DebugGame::gameName(R4DebugGame::gameAt(g)));
        }
        int chosen = R4DebugGame::gameIndex(this->game_);
        if (gui.select("Game", chosen, games) && chosen >= 0 && R4DebugGame::gameAt(chosen) != this->game_) {
            printf("MIDGAME EDITOR: passage a %s\n", games[chosen].c_str());
            engine->request(R4DebugGame::Launch::MIDGAME_EDITOR, R4DebugGame::gameAt(chosen));
        }
    }
    gui.label("The images, sounds and fonts come from the archives of this game.", kDim, r4::ui::Font::SMALL);
    std::vector<std::string> names;
    for (const std::string &file : this->files_) {
        names.push_back(shortName(file));
    }
    int chosen = this->file_index_;
    if (gui.select("File", chosen, names) && chosen >= 0) {
        this->openFile((size_t)chosen);
    }
    if (gui.button("Reload the list of files")) {
        this->listFiles();
    }
    gui.separator();
    bool loaded = !this->preview_->shots().empty();
    if (gui.button("Save", loaded && this->file_index_ >= 0)) {
        this->saveFile(this->file_);
    }
    gui.inputText("Name", this->save_name_, loaded);
    if (gui.button("Save as ./assets/<name>.IFF", loaded && !this->save_name_.empty())) {
        this->saveFile("./assets/" + this->save_name_ + ".IFF");
    }
    gui.separator();
    if (loaded) {
        std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
        for (size_t s = 0; s < shots.size(); s++) {
            MIDGAME_SHOT *shot = shots[s];
            std::string line = fmt("Shot %zu: %d frames, %zu bg, %zu sprites, %zu chars, %zu fg, %zu texts, %zu sounds", s, shot->nbframe, shot->background.size(), shot->sprites.size(), shot->characters.size(), shot->foreground.size(), shot->textes.size(), shot->sounds.size());
            if (gui.selectable(line.c_str(), s == this->shot_)) {
                this->seekShot(s, 0);
            }
        }
    }
}

void R4DebugMidgameEditor::addProperties(r4::ui::Context &gui) {
    bool loaded = !this->preview_->shots().empty();
    gui.label(fmt("At shot %zu, frame %d", this->shot_, this->frame_).c_str());
    if (gui.button("Add a background", loaded)) {
        this->addLayer(CLIP_BACKGROUND);
    }
    if (gui.button("Add a sprite", loaded)) {
        this->addLayer(CLIP_SPRITE);
    }
    if (gui.button("Add a character", loaded)) {
        this->addLayer(CLIP_CHARACTER);
    }
    if (gui.button("Add a foreground", loaded)) {
        this->addLayer(CLIP_FOREGROUND);
    }
    if (gui.button("Add a text", loaded)) {
        this->addLayer(CLIP_TEXT);
    }
    gui.separator();
    gui.select("Sound archive", this->new_sound_archive_, this->archive_names_);
    editValue(gui, "Sound entry", this->new_sound_entry_, 0, 65535);
    if (gui.button("Add the sound", loaded && this->new_sound_archive_ >= 0)) {
        this->addSound();
    }
    gui.separator();
    if (gui.button("New shot after this one")) {
        this->newShot();
    }
    if (gui.button("Duplicate this shot", loaded)) {
        this->duplicateShot();
    }
    if (gui.button("Delete this shot", loaded)) {
        this->deleteShot();
    }
    gui.separator();
    if (gui.button("Delete the selected clip", this->selected_kind_ != CLIP_NONE && this->selected_kind_ != CLIP_MUSIC)) {
        this->deleteSelected();
    }
}

bool R4DebugMidgameEditor::editValue(r4::ui::Context &gui, const char *label, int &value, int min, int max) {
    int edited = value;
    if (!gui.inputInt(label, edited)) {
        return false;
    }
    value = (std::clamp)(edited, min, max);
    return true;
}

bool R4DebugMidgameEditor::editValue(r4::ui::Context &gui, const char *label, int16_t &value, int min, int max) {
    int edited = value;
    if (!this->editValue(gui, label, edited, min, max)) {
        return false;
    }
    value = (int16_t)edited;
    return true;
}

bool R4DebugMidgameEditor::editValue(r4::ui::Context &gui, const char *label, uint16_t &value, int min, int max) {
    int edited = value;
    if (!this->editValue(gui, label, edited, min, max)) {
        return false;
    }
    value = (uint16_t)edited;
    return true;
}

bool R4DebugMidgameEditor::editValue(r4::ui::Context &gui, const char *label, uint8_t &value, int min, int max) {
    int edited = value;
    if (!this->editValue(gui, label, edited, min, max)) {
        return false;
    }
    value = (uint8_t)edited;
    return true;
}

bool R4DebugMidgameEditor::editValue(r4::ui::Context &gui, const char *label, int8_t &value, int min, int max) {
    int edited = value;
    if (!this->editValue(gui, label, edited, min, max)) {
        return false;
    }
    value = (int8_t)edited;
    return true;
}

void R4DebugMidgameEditor::pointProperties(r4::ui::Context &gui, const char *label, Point2D &point) {
    gui.columns(2);
    int16_t x = (int16_t)point.x;
    int16_t y = (int16_t)point.y;
    if (this->editValue(gui, fmt("%s X", label).c_str(), x, -32768, 32767)) {
        point.x = x;
        this->edited();
    }
    if (this->editValue(gui, fmt("%s Y", label).c_str(), y, -32768, 32767)) {
        point.y = y;
        this->edited();
    }
    gui.columns(1);
}

bool R4DebugMidgameEditor::pickArchive(r4::ui::Context &gui, const char *label, PakArchive *&pak, bool allow_none) {
    std::vector<std::string> names;
    if (allow_none) {
        names.push_back("(none)");
    }
    int chosen = allow_none ? 0 : -1;
    for (size_t i = 0; i < this->archive_names_.size(); i++) {
        names.push_back(shortName(this->archive_names_[i]));
        if (pak != nullptr && this->archive_names_[i] == pak->GetName()) {
            chosen = (int)i + (allow_none ? 1 : 0);
        }
    }
    int own = -1;
    if (pak != nullptr && (chosen < 0 || (allow_none && chosen == 0))) {
        names.push_back(shortName(pak->GetName()));
        own = (int)names.size() - 1;
        chosen = own;
    }
    if (!gui.select(label, chosen, names) || chosen < 0 || chosen == own) {
        return false;
    }
    if (allow_none && chosen == 0) {
        pak = nullptr;
        return true;
    }
    pak = this->archive(this->archive_names_[chosen - (allow_none ? 1 : 0)]);
    return true;
}

void R4DebugMidgameEditor::shotProperties(r4::ui::Context &gui, MIDGAME_SHOT *shot) {
    gui.label(fmt("Shot %zu", this->shot_).c_str(), r4::ui::Font::BOLD);
    if (this->editValue(gui, "Frames", shot->nbframe, 0, 65535)) {
        this->edited();
    }
    if (this->editValue(gui, "Frames per second (0: old cadence)", shot->fps, 0, 60)) {
        this->edited();
    }
    int music = shot->music;
    if (this->editValue(gui, "Tune (255 keep, 254 stop)", music, -1, 255)) {
        shot->music = music;
    }
    if (gui.toggle("Wait for the end of the sounds", shot->wait_sound)) {
        this->edited();
    }
    if (gui.toggle("Keep the palette of the previous shot", shot->keep_palette)) {
        this->edited();
    }
    if (gui.toggle("Start from a black palette", shot->clear_palette)) {
        this->edited();
    }
    if (gui.toggle("Full screen (no bands)", shot->full_screen)) {
        this->edited();
    }
    if (gui.toggle("Back color (filled before the layers)", shot->has_back_color)) {
        this->edited();
    }
    if (shot->has_back_color) {
        if (this->editValue(gui, "Back color", shot->back_color, 0, 255)) {
            this->edited();
        }
        if (this->editValue(gui, "Back color left", shot->back_x1, 0, 319)) {
            this->edited();
        }
        if (this->editValue(gui, "Back color top", shot->back_y1, 0, 199)) {
            this->edited();
        }
        if (this->editValue(gui, "Back color right", shot->back_x2, 0, 319)) {
            this->edited();
        }
        if (this->editValue(gui, "Back color bottom", shot->back_y2, 0, 199)) {
            this->edited();
        }
    }
    this->editValue(gui, "Fade in (steps, 0 none)", shot->fade_in, 0, 255);
    this->editValue(gui, "End when the animation of the layer ends (-1 no)", shot->end_layer, -1, 32767);
    gui.separator();
    gui.label(fmt("Palettes (%zu), applied in order", shot->palettes.size()).c_str());
    int removed = -1;
    for (size_t i = 0; i < shot->palettes.size(); i++) {
        gui.columns(2);
        gui.label(fmt("%s : %d", shortName(shot->palettes[i].archive).c_str(), shot->palettes[i].entry).c_str(), kInk, r4::ui::Font::SMALL);
        if (gui.button(fmt("Remove##pal%zu", i).c_str())) {
            removed = (int)i;
        }
        gui.columns(1);
    }
    if (removed >= 0) {
        shot->palettes.erase(shot->palettes.begin() + removed);
        this->edited();
    }
    gui.select("Palette archive", this->palette_archive_, this->archive_names_);
    this->editValue(gui, "Palette entry", this->palette_entry_, 0, 65535);
    if (gui.button("Add the palette", this->palette_archive_ >= 0)) {
        MIDGAME_PALETTE_REF ref;
        ref.archive = this->archive_names_[this->palette_archive_];
        ref.entry = (uint16_t)this->palette_entry_;
        ref.pak = this->archive(ref.archive);
        shot->palettes.push_back(ref);
        this->edited();
    }
}

void R4DebugMidgameEditor::clipProperties(r4::ui::Context &gui) {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (this->selected_kind_ == CLIP_NONE || this->selected_shot_ >= shots.size()) {
        gui.message("Click a clip in the timeline.");
        return;
    }
    MIDGAME_SHOT *shot = shots[this->selected_shot_];
    size_t i = this->selected_index_;
    gui.label(fmt("Shot %zu", this->selected_shot_).c_str(), kDim, r4::ui::Font::SMALL);
    switch (this->selected_kind_) {
    case CLIP_BACKGROUND:
        if (i < shot->background.size()) {
            this->backgroundProperties(gui, shot->background[i]);
        }
        break;
    case CLIP_FOREGROUND:
        if (i < shot->foreground.size()) {
            this->backgroundProperties(gui, shot->foreground[i]);
        }
        break;
    case CLIP_SPRITE:
        if (i < shot->sprites.size()) {
            this->spriteProperties(gui, shot->sprites[i]);
        }
        break;
    case CLIP_CHARACTER:
        if (i < shot->characters.size()) {
            this->characterProperties(gui, shot->characters[i]);
        }
        break;
    case CLIP_TEXT:
        if (i < shot->textes.size()) {
            this->textProperties(gui, shot->textes[i]);
        }
        break;
    case CLIP_SOUND:
        if (i < shot->sounds.size()) {
            this->soundProperties(gui, shot->sounds[i]);
        }
        break;
    case CLIP_MUSIC:
        this->shotProperties(gui, shot);
        break;
    default:
        break;
    }
}

void R4DebugMidgameEditor::backgroundProperties(r4::ui::Context &gui, MIDGAME_SHOT_BG *bg) {
    gui.label(this->selected_kind_ == CLIP_BACKGROUND ? "Background" : "Foreground", r4::ui::Font::BOLD);
    if (!bg->face.empty()) {
        gui.label(fmt("Image: FACE:%s", bg->face.c_str()).c_str());
    }
    if (this->pickArchive(gui, "Image archive", bg->pak, false)) {
        this->reloadImage(bg);
    }
    int entry = bg->pak_entry_id;
    if (this->editValue(gui, "Image entry", entry, 0, 65535)) {
        bg->pak_entry_id = entry;
        this->reloadImage(bg);
    }
    if (this->openEntryAsArchive(gui, bg->pak, bg->pak_entry_id, bg->image)) {
        this->reloadImage(bg);
    }
    int images = bg->image != nullptr ? (int)bg->image->GetNumImages() : 0;
    int shape = bg->shapeid;
    if (this->editValue(gui, fmt("Image (%d in the entry)", images).c_str(), shape, 0, 65535)) {
        bg->shapeid = shape;
        this->editedImage(bg);
    }
    if (this->pickArchive(gui, "Palette archive", bg->pak_palette, true)) {
        this->edited();
    }
    if (this->editValue(gui, "Palette (255 none)", bg->palette, 0, 255)) {
        this->edited();
    }
    if (gui.toggle("Use the palette of the shot", bg->use_external_palette)) {
        this->edited();
    }
    this->pointProperties(gui, "Start", bg->position_start);
    this->pointProperties(gui, "End", bg->position_end);
    this->pointProperties(gui, "Speed", bg->velocity);
    this->commonProperties(gui, bg->common);
}

void R4DebugMidgameEditor::spriteProperties(r4::ui::Context &gui, MIDGAME_SHOT_SPRITE *sprite) {
    gui.label("Sprite", r4::ui::Font::BOLD);
    if (!sprite->face.empty()) {
        gui.label(fmt("Image: FACE:%s", sprite->face.c_str()).c_str());
    }
    if (this->pickArchive(gui, "Image archive", sprite->pak, false)) {
        this->reloadImage(sprite);
    }
    int entry = sprite->pak_entry_id;
    if (this->editValue(gui, "Image entry", entry, 0, 65535)) {
        sprite->pak_entry_id = entry;
        this->reloadImage(sprite);
    }
    if (this->openEntryAsArchive(gui, sprite->pak, sprite->pak_entry_id, sprite->image)) {
        this->reloadImage(sprite);
    }
    gui.label(fmt("%d images", sprite->image != nullptr ? (int)sprite->image->GetNumImages() : 0).c_str(), kDim, r4::ui::Font::SMALL);
    if (this->editValue(gui, "First image", sprite->start_frame, -1, 32767)) {
        this->editedImage(sprite);
    }
    if (this->editValue(gui, "Last image", sprite->end_frame, -32768, 32767)) {
        this->edited();
    }
    if (gui.toggle("Repeat the animation", sprite->repeat_animation)) {
        this->edited();
    }
    bool keep = sprite->keep_first_frame != 0;
    if (gui.toggle("Keep the first image under", keep)) {
        sprite->keep_first_frame = keep ? 1 : 0;
        this->edited();
    }
    if (this->pickArchive(gui, "Palette archive", sprite->pak_palette, true)) {
        this->edited();
    }
    if (this->editValue(gui, "Palette (255 none)", sprite->palette, 0, 255)) {
        this->edited();
    }
    if (gui.toggle("Use the palette of the shot", sprite->use_external_palette)) {
        this->edited();
    }
    this->pointProperties(gui, "Start", sprite->position_start);
    this->pointProperties(gui, "End", sprite->position_end);
    this->pointProperties(gui, "Speed", sprite->velocity);
    this->commonProperties(gui, sprite->common);
}

void R4DebugMidgameEditor::characterProperties(r4::ui::Context &gui, MIDGAME_SHOT_CHARACTER *chara) {
    gui.label("Character", r4::ui::Font::BOLD);
    ConvAssetManager &conv = ConvAssetManager::getInstance();
    std::vector<std::string> faces;
    for (auto &face : conv.faces) {
        faces.push_back(face.first);
    }
    std::sort(faces.begin(), faces.end());
    int chosen = -1;
    for (size_t i = 0; i < faces.size(); i++) {
        if (faces[i] == chara->character_name) {
            chosen = (int)i;
        }
    }
    if (gui.select("Face", chosen, faces) && chosen >= 0) {
        CharFace *face = conv.GetCharFace(faces[chosen]);
        if (face != nullptr) {
            chara->character_name = faces[chosen];
            chara->image = face->appearances;
            this->editedImage(chara);
        }
    }
    if (this->editValue(gui, "Body image", chara->cloth_id, 0, 255)) {
        this->editedImage(chara);
    }
    if (this->editValue(gui, "Head image", chara->head_id, 0, 255)) {
        this->editedImage(chara);
    }
    if (this->editValue(gui, "Expression image", chara->expression_id, 0, 255)) {
        this->editedImage(chara);
    }
    if (this->editValue(gui, "Palette (255 none)", chara->palette, 0, 255)) {
        this->edited();
    }
    if (gui.toggle("Talking", chara->talking)) {
        this->edited();
    }
    this->pointProperties(gui, "Start", chara->position_start);
    this->pointProperties(gui, "End", chara->position_end);
    this->pointProperties(gui, "Speed", chara->velocity);
    this->commonProperties(gui, chara->common);
    gui.separator();
    gui.label(fmt("Lips (%zu)", chara->lips.size()).c_str());
    int removed = -1;
    for (size_t i = 0; i < chara->lips.size(); i++) {
        if (this->editValue(gui, fmt("Lips %zu frame", i).c_str(), chara->lips[i].frame_start, 0, 65535)) {
            this->edited();
        }
        if (gui.inputText(fmt("Lips %zu text", i).c_str(), chara->lips[i].text)) {
            this->edited();
        }
        if (gui.button(fmt("Remove lips %zu", i).c_str())) {
            removed = (int)i;
        }
    }
    if (removed >= 0) {
        chara->lips.erase(chara->lips.begin() + removed);
        this->edited();
    }
    if (gui.button("Add lips at the current frame")) {
        MIDGAME_LIP_TEXT lip;
        lip.frame_start = (uint16_t)this->frame_;
        chara->lips.push_back(lip);
        this->edited();
    }
}

void R4DebugMidgameEditor::textProperties(r4::ui::Context &gui, MIDGAME_TEXT_LINE *line) {
    gui.label("Text", r4::ui::Font::BOLD);
    RSMidgame *texts = this->preview_->texts();
    std::vector<std::string> keys;
    for (auto &entry : texts->midgame_texts) {
        keys.push_back(entry.first);
    }
    std::sort(keys.begin(), keys.end());
    int chosen = -1;
    for (size_t i = 0; i < keys.size(); i++) {
        if (keys[i] == line->key) {
            chosen = (int)i;
        }
    }
    if (keys.empty()) {
        gui.label("This game has no text of midgame.", kDim, r4::ui::Font::SMALL);
    }
    if (gui.select("Key", chosen, keys) && chosen >= 0) {
        line->key = keys[chosen];
        this->edited();
    }
    auto found = texts->midgame_texts.find(line->key);
    int count = found != texts->midgame_texts.end() ? (int)found->second.DATA.size() : 0;
    if (this->editValue(gui, fmt("Text (%d in the key)", count).c_str(), line->id, -1, 127)) {
        this->edited();
    }
    if (found != texts->midgame_texts.end() && line->id >= 0 && line->id < count) {
        this->wrappedText(gui, found->second.DATA[line->id]);
    }
    if (this->editValue(gui, fmt("Font (%zu fonts)", this->preview_->textFonts().size()).c_str(), line->font_id, -1, 127)) {
        this->edited();
    }
    if (this->editValue(gui, "Color", line->color, 0, 255)) {
        this->edited();
    }
    if (this->editValue(gui, "Align (2: centered lines)", line->align, 0, 255)) {
        this->edited();
    }
    if (this->editValue(gui, "First frame", line->frame_start, 0, 65535)) {
        this->edited();
    }
    if (this->editValue(gui, "Frames (0: to the end)", line->nb_frames, 0, 65535)) {
        this->edited();
    }
    this->pointProperties(gui, "Position", line->position_start);
    if (found == texts->midgame_texts.end()) {
        return;
    }
    gui.separator();
    gui.label(fmt("Texts of %s", line->key.c_str()).c_str(), r4::ui::Font::BOLD);
    for (int i = 0; i < count; i++) {
        std::string row = fmt("%d: %s", i, found->second.DATA[i].c_str());
        std::replace(row.begin(), row.end(), '\n', ' ');
        if (gui.selectable(row.c_str(), i == line->id)) {
            line->id = (int8_t)i;
            this->edited();
        }
    }
}

void R4DebugMidgameEditor::soundProperties(r4::ui::Context &gui, MIDGAME_SHOT_SOUND *sound) {
    gui.label("Sound", r4::ui::Font::BOLD);
    bool changed = this->pickArchive(gui, "Archive", sound->pak, false);
    int entry = sound->pak_entry_id;
    if (this->editValue(gui, "Entry", entry, 0, 65535)) {
        sound->pak_entry_id = entry;
        changed = true;
    }
    if (changed && sound->pak != nullptr) {
        PakEntry *data = sound->pak->GetEntry(sound->pak_entry_id);
        if (data != nullptr && data->size > 0) {
            if (sound->sound == nullptr) {
                sound->sound = new MIDGAME_SOUND();
            }
            sound->sound->data = data->data;
            sound->sound->size = data->size;
            this->preview_->prepareSound(sound);
        } else {
            this->status_ = fmt("Entry %d is empty", sound->pak_entry_id);
        }
    }
    if (this->editValue(gui, "Frame", sound->frame_start, 0, 65535)) {
        this->edited();
    }
    const Waveform &wave = this->waveform(sound);
    gui.label(fmt("%.2f s", wave.seconds).c_str(), kDim, r4::ui::Font::SMALL);
    if (gui.button("Play", sound->sound != nullptr)) {
        Mixer.playSoundVoc(sound->sound->data, sound->sound->size);
    }
}

void R4DebugMidgameEditor::wrappedText(r4::ui::Context &gui, const std::string &text) {
    size_t paragraph_start = 0;
    while (paragraph_start <= text.size()) {
        size_t paragraph_end = text.find('\n', paragraph_start);
        if (paragraph_end == std::string::npos) {
            paragraph_end = text.size();
        }
        std::string paragraph = text.substr(paragraph_start, paragraph_end - paragraph_start);
        std::string line;
        size_t start = 0;
        while (start <= paragraph.size()) {
            size_t end = paragraph.find(' ', start);
            if (end == std::string::npos) {
                end = paragraph.size();
            }
            std::string word = paragraph.substr(start, end - start);
            std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && gui.textWidth(candidate.c_str()) > this->properties_width_) {
                gui.label(line.c_str());
                line = word;
            } else {
                line = candidate;
            }
            start = end + 1;
        }
        gui.label(line.c_str());
        paragraph_start = paragraph_end + 1;
    }
}

void R4DebugMidgameEditor::commonProperties(r4::ui::Context &gui, MIDGAME_LAYER_COMMON &common) {
    gui.separator();
    gui.label("Layer", r4::ui::Font::BOLD);
    if (this->editValue(gui, "Identifier", common.layer_id, -1, 32767)) {
        this->edited();
    }
    if (this->editValue(gui, "Parent (-1 none)", common.parent_id, -1, 32767)) {
        this->edited();
    }
    if (this->editValue(gui, "First frame", common.frame_start, 0, 65535)) {
        this->edited();
    }
    if (this->editValue(gui, "Frames (0: to the end)", common.nb_frames, 0, 65535)) {
        this->edited();
    }
    if (this->editValue(gui, "Depth", common.depth, -32768, 32767)) {
        this->edited();
    }
    if (gui.toggle("Shake", common.jitter)) {
        this->edited();
    }
    if (gui.toggle("Numbering of the game (image 0 = first)", common.game_numbering)) {
        this->edited();
    }
    if (gui.toggle("Clip", common.clip)) {
        this->edited();
    }
    if (common.clip) {
        this->pointProperties(gui, "Clip min", common.clip_min);
        this->pointProperties(gui, "Clip max", common.clip_max);
    }
    if (this->edited_common_ != &common) {
        this->edited_common_ = &common;
        this->path_text_ = pathText(common.path);
        this->sequence_text_ = sequenceText(common.sequence);
    }
    if (gui.button("New identifier")) {
        common.layer_id = (int16_t)this->preview_->nextLayerId();
        this->edited();
    }
    gui.label(fmt("Path: %zu positions, one per frame (x y x y ...)", common.path.size()).c_str(), kDim, r4::ui::Font::SMALL);
    gui.inputText("Path", this->path_text_);
    gui.columns(2);
    if (gui.button("Apply the path")) {
        std::vector<int> values = integers(this->path_text_);
        common.path.clear();
        for (size_t i = 0; i + 1 < values.size(); i += 2) {
            Point2D point;
            point.x = values[i];
            point.y = values[i + 1];
            common.path.push_back(point);
        }
        this->path_text_ = pathText(common.path);
        this->edited();
    }
    if (gui.button("Clear the path", !common.path.empty())) {
        common.path.clear();
        this->path_text_.clear();
        this->edited();
    }
    gui.columns(1);
    gui.label(fmt("Sequence: %zu images, one per frame of the shot (255: none)", common.sequence.size()).c_str(), kDim, r4::ui::Font::SMALL);
    gui.inputText("Sequence", this->sequence_text_);
    gui.columns(2);
    if (gui.button("Apply the sequence")) {
        std::vector<int> values = integers(this->sequence_text_);
        common.sequence.clear();
        for (int value : values) {
            if (value >= 0 && value <= 255) {
                common.sequence.push_back((uint8_t)value);
            }
        }
        this->sequence_text_ = sequenceText(common.sequence);
        this->edited();
    }
    if (gui.button("Clear the sequence", !common.sequence.empty())) {
        common.sequence.clear();
        this->sequence_text_.clear();
        this->edited();
    }
    gui.columns(1);
}

void R4DebugMidgameEditor::addLayer(ClipKind kind) {
    MIDGAME_SHOT *shot = this->currentShot();
    if (shot == nullptr) {
        return;
    }
    uint16_t start = (uint16_t)this->frame_;
    size_t index = 0;
    if (kind == CLIP_BACKGROUND || kind == CLIP_FOREGROUND) {
        MIDGAME_SHOT_BG *bg = new MIDGAME_SHOT_BG();
        bg->pak = nullptr;
        bg->image = nullptr;
        bg->pal = nullptr;
        bg->shapeid = 0;
        bg->pak_entry_id = 0;
        bg->position_start = {
            0,
            0
        };
        bg->position_end = {
            0,
            0
        };
        bg->velocity = {
            0,
            0
        };
        bg->common.layer_id = (int16_t)this->preview_->nextLayerId();
        bg->common.frame_start = start;
        if (kind == CLIP_BACKGROUND) {
            shot->background.push_back(bg);
            index = shot->background.size() - 1;
        } else {
            shot->foreground.push_back(bg);
            index = shot->foreground.size() - 1;
        }
    } else if (kind == CLIP_SPRITE) {
        MIDGAME_SHOT_SPRITE *sprite = new MIDGAME_SHOT_SPRITE();
        sprite->pak = nullptr;
        sprite->image = nullptr;
        sprite->pal = nullptr;
        sprite->pak_entry_id = 0;
        sprite->shapeid = 0;
        sprite->keep_first_frame = 0;
        sprite->position_start = {
            0,
            0
        };
        sprite->position_end = {
            0,
            0
        };
        sprite->velocity = {
            0,
            0
        };
        sprite->common.layer_id = (int16_t)this->preview_->nextLayerId();
        sprite->common.frame_start = start;
        shot->sprites.push_back(sprite);
        index = shot->sprites.size() - 1;
    } else if (kind == CLIP_CHARACTER) {
        ConvAssetManager &conv = ConvAssetManager::getInstance();
        if (conv.faces.empty()) {
            this->status_ = "This game has no face of conversation";
            return;
        }
        MIDGAME_SHOT_CHARACTER *chara = new MIDGAME_SHOT_CHARACTER();
        chara->character_name = conv.faces.begin()->first;
        chara->image = conv.faces.begin()->second->appearances;
        chara->pal = nullptr;
        chara->cloth_id = 0;
        chara->head_id = 0;
        chara->expression_id = 0;
        chara->position_start = {
            0,
            0
        };
        chara->position_end = {
            0,
            0
        };
        chara->velocity = {
            0,
            0
        };
        chara->common.layer_id = (int16_t)this->preview_->nextLayerId();
        chara->common.frame_start = start;
        shot->characters.push_back(chara);
        index = shot->characters.size() - 1;
    } else if (kind == CLIP_TEXT) {
        MIDGAME_TEXT_LINE *line = new MIDGAME_TEXT_LINE();
        line->frame_start = start;
        line->font_id = 0;
        line->id = 0;
        if (!this->preview_->texts()->midgame_texts.empty()) {
            line->key = this->preview_->texts()->midgame_texts.begin()->first;
        }
        shot->textes.push_back(line);
        index = shot->textes.size() - 1;
    }
    this->select(kind, this->shot_, index);
    this->edited();
    printf("MIDGAME EDITOR: plan %zu, nouveau clip de type %d a l'image %d\n", this->shot_, (int)kind, (int)start);
}

void R4DebugMidgameEditor::addSound() {
    MIDGAME_SHOT *shot = this->currentShot();
    if (shot == nullptr || this->new_sound_archive_ < 0) {
        return;
    }
    PakArchive *pak = this->archive(this->archive_names_[this->new_sound_archive_]);
    if (pak == nullptr) {
        return;
    }
    PakEntry *entry = pak->GetEntry(this->new_sound_entry_);
    if (entry == nullptr || entry->size == 0) {
        this->status_ = fmt("Entry %d is empty", this->new_sound_entry_);
        return;
    }
    MIDGAME_SHOT_SOUND *sound = new MIDGAME_SHOT_SOUND();
    sound->pak = pak;
    sound->pak_entry_id = this->new_sound_entry_;
    sound->frame_start = (uint16_t)this->frame_;
    sound->sound = new MIDGAME_SOUND();
    sound->sound->data = entry->data;
    sound->sound->size = entry->size;
    this->preview_->prepareSound(sound);
    shot->sounds.push_back(sound);
    this->select(CLIP_SOUND, this->shot_, shot->sounds.size() - 1);
    this->edited();
    printf("MIDGAME EDITOR: plan %zu, son %s %d a l'image %d\n", this->shot_, pak->GetName(), this->new_sound_entry_, this->frame_);
}

void R4DebugMidgameEditor::deleteSelected() {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (this->selected_shot_ >= shots.size()) {
        return;
    }
    MIDGAME_SHOT *shot = shots[this->selected_shot_];
    size_t i = this->selected_index_;
    const void *id = nullptr;
    if (this->selected_kind_ == CLIP_BACKGROUND && i < shot->background.size()) {
        id = shot->background[i];
        shot->background.erase(shot->background.begin() + i);
    } else if (this->selected_kind_ == CLIP_FOREGROUND && i < shot->foreground.size()) {
        id = shot->foreground[i];
        shot->foreground.erase(shot->foreground.begin() + i);
    } else if (this->selected_kind_ == CLIP_SPRITE && i < shot->sprites.size()) {
        id = shot->sprites[i];
        shot->sprites.erase(shot->sprites.begin() + i);
    } else if (this->selected_kind_ == CLIP_CHARACTER && i < shot->characters.size()) {
        id = shot->characters[i];
        shot->characters.erase(shot->characters.begin() + i);
    } else if (this->selected_kind_ == CLIP_TEXT && i < shot->textes.size()) {
        id = shot->textes[i];
        shot->textes.erase(shot->textes.begin() + i);
    } else if (this->selected_kind_ == CLIP_SOUND && i < shot->sounds.size()) {
        id = shot->sounds[i];
        shot->sounds.erase(shot->sounds.begin() + i);
    }
    if (id != nullptr) {
        this->editedImage(id);
        printf("MIDGAME EDITOR: plan %zu, clip de type %d supprime\n", this->selected_shot_, (int)this->selected_kind_);
    }
    this->selected_kind_ = CLIP_NONE;
}

void R4DebugMidgameEditor::newShot() {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    MIDGAME_SHOT *shot = new MIDGAME_SHOT();
    shot->nbframe = 60;
    shot->fps = 15;
    shot->music = MIDGAME_MUSIC_KEEP;
    size_t at = shots.empty() ? 0 : this->shot_ + 1;
    shots.insert(shots.begin() + at, shot);
    this->edited();
    this->seekShot(at, 0);
    printf("MIDGAME EDITOR: nouveau plan %zu\n", at);
}

void R4DebugMidgameEditor::duplicateShot() {
    MIDGAME_SHOT *source = this->currentShot();
    if (source == nullptr) {
        return;
    }
    MIDGAME_SHOT *shot = new MIDGAME_SHOT(*source);
    for (size_t i = 0; i < shot->background.size(); i++) {
        shot->background[i] = new MIDGAME_SHOT_BG(*source->background[i]);
    }
    for (size_t i = 0; i < shot->foreground.size(); i++) {
        shot->foreground[i] = new MIDGAME_SHOT_BG(*source->foreground[i]);
    }
    for (size_t i = 0; i < shot->sprites.size(); i++) {
        shot->sprites[i] = new MIDGAME_SHOT_SPRITE(*source->sprites[i]);
    }
    for (size_t i = 0; i < shot->characters.size(); i++) {
        shot->characters[i] = new MIDGAME_SHOT_CHARACTER(*source->characters[i]);
    }
    for (size_t i = 0; i < shot->textes.size(); i++) {
        shot->textes[i] = new MIDGAME_TEXT_LINE(*source->textes[i]);
    }
    for (size_t i = 0; i < shot->sounds.size(); i++) {
        shot->sounds[i] = new MIDGAME_SHOT_SOUND(*source->sounds[i]);
        if (source->sounds[i]->sound != nullptr) {
            shot->sounds[i]->sound = new MIDGAME_SOUND(*source->sounds[i]->sound);
        }
    }
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    shots.insert(shots.begin() + this->shot_ + 1, shot);
    this->edited();
    this->seekShot(this->shot_ + 1, 0);
    printf("MIDGAME EDITOR: plan %zu copie en %zu\n", this->shot_ - 1, this->shot_);
}

void R4DebugMidgameEditor::deleteShot() {
    std::vector<MIDGAME_SHOT *> &shots = this->preview_->shots();
    if (this->shot_ >= shots.size()) {
        return;
    }
    shots.erase(shots.begin() + this->shot_);
    if (this->device_ != nullptr) {
        this->releaseTextures();
    }
    this->preload_pending_ = true;
    this->selected_kind_ = CLIP_NONE;
    printf("MIDGAME EDITOR: plan %zu supprime, %zu plans\n", this->shot_, shots.size());
    if (this->shot_ >= shots.size() && this->shot_ > 0) {
        this->shot_--;
    }
    this->frame_ = 0;
    this->edited();
}
