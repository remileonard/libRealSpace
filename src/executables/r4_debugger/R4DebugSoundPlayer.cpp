//
//  R4DebugSoundPlayer.cpp
//  libRealSpace
//
#include "R4DebugSoundPlayer.h"
#include "R4DebugGame.h"

#include <cmath>
#include <complex>
#include <cstdio>

namespace {

const char *const kEffectNames[] = {
    "MK82_DROP",
    "MK20_DROP",
    "EXPLOSION_1",
    "EXPLOSION_2",
    "EXPLOSION_3",
    "EXPLOSION_4",
    "AIM9_SHOOT",
    "AIM120_SHOOT",
    "POD_SHOOT",
    "MAVERICK_SHOOT",
    "GUN_IMPACT_1",
    "GUN_IMPACT_2",
    "GUN_IMPACT_3",
    "GUN_IMPACT_4",
    "GUN_IMPACT_5",
    "GUN_IMPACT_6",
    "PLANE_PASS_BY_1",
    "PLANE_PASS_BY_2",
    "PLANE_PASS_BY_3",
    "GEARS_UP",
    "GEARS_DOWN",
    "TOUCH_DOWN",
    "",
    "ENGINE_MIL",
    "ENGINE_AFB",
    "ENGINE_START_MIL",
    "ENGINE_START_AFB",
    "ENGINE_SHUT_DOWN",
    "ENGINE_MIL_SHUT_DOWN",
    "ENGINE_AFB_SHUT_DOWN",
    "ENGINE_AFB_TO_MIL",
    "GUN_HIT",
    "PLAYER_HIT",
    "WATER_SPLASH",
    "GUN_FIRE",
    "TURRET_FIRE",
};
constexpr int kEffectIds = (int)(sizeof kEffectNames / sizeof kEffectNames[0]);

r4::ui::Rect rect(float x, float y, float w, float h) {
    r4::ui::Rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

// the introduction and two passes of the loop, as the game plays it
bool writeWav(const std::string &path, const R4SoundPcm &pcm) {
    std::vector<int16_t> heard(pcm.samples);
    if (pcm.loops) {
        for (int k = 0; k < 2; k++) {
            heard.insert(heard.end(), pcm.samples.begin() + (long)pcm.loopStart, pcm.samples.begin() + (long)pcm.loopEnd);
        }
    }
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) {
        return false;
    }
    const uint32_t data = (uint32_t)heard.size() * 2;
    const uint32_t rate = (uint32_t)pcm.rate;
    uint32_t header[11];
    header[0] = 0x46464952u;
    header[1] = 36 + data;
    header[2] = 0x45564157u;
    header[3] = 0x20746d66u;
    header[4] = 16;
    header[5] = 0x00010001u;
    header[6] = rate;
    header[7] = rate * 2;
    header[8] = 0x00100002u;
    header[9] = 0x61746164u;
    header[10] = data;
    std::fwrite(header, sizeof header, 1, f);
    std::fwrite(heard.data(), 2, heard.size(), f);
    std::fclose(f);
    return true;
}

// the peaks of the sound, 0 to 1, in count columns
std::vector<float> envelope(const R4SoundPcm &pcm, int count) {
    std::vector<float> peaks((size_t)count, 0.0f);
    if (pcm.samples.empty()) {
        return peaks;
    }
    for (size_t i = 0; i < pcm.samples.size(); i++) {
        float &p = peaks[i * (size_t)count / pcm.samples.size()];
        p = std::max(p, std::abs((float)pcm.samples[i]) / 32768.0f);
    }
    return peaks;
}

const float kRowNumberWidth = 30.0f;
const float kRowHeight = 18.0f;

std::string noteName(int note) {
    static const char *const names[12] = {
        "C-",
        "C#",
        "D-",
        "D#",
        "E-",
        "F-",
        "F#",
        "G-",
        "G#",
        "A-",
        "A#",
        "B-"
    };
    return names[note % 12] + std::to_string(note / 12 - 1);
}

void drawBar(r4::ui::Context &gui, float x, float bottom, float width, float height, float full) {
    const float segment = 3.0f;
    for (float y = 0.0f; y < height; y += segment) {
        const float part = y / full;
        const float red = std::min(1.0f, part * 2.0f);
        const float green = std::min(1.0f, 2.0f - part * 2.0f);
        gui.fill(rect(x, bottom - y - segment, width, segment), r4::ui::Color::rgb(red, green, 0.05f));
    }
}

const float kLowestFrequency = 50.0f;
const float kHighestFrequency = 16000.0f;

void fourier(std::vector<std::complex<float>> &values) {
    const size_t count = values.size();
    size_t swapped = 0;
    for (size_t i = 1; i < count; i++) {
        size_t bit = count >> 1;
        while ((swapped & bit) != 0) {
            swapped ^= bit;
            bit >>= 1;
        }
        swapped ^= bit;
        if (i < swapped) {
            std::swap(values[i], values[swapped]);
        }
    }
    for (size_t size = 2; size <= count; size *= 2) {
        const std::complex<float> step = std::polar(1.0f, -2.0f * 3.14159265f / (float)size);
        for (size_t start = 0; start < count; start += size) {
            std::complex<float> turn(1.0f, 0.0f);
            for (size_t k = 0; k < size / 2; k++) {
                const std::complex<float> even = values[start + k];
                const std::complex<float> odd = values[start + k + size / 2] * turn;
                values[start + k] = even + odd;
                values[start + k + size / 2] = even - odd;
                turn *= step;
            }
        }
    }
}

} // namespace

R4DebugSoundPlayer::R4DebugSoundPlayer() {
}

R4DebugSoundPlayer::~R4DebugSoundPlayer() {
    if (this->source_) {
        this->source_->stop();
    }
    this->source_.reset();
}

void R4DebugSoundPlayer::init(void) {
    this->mixer_ = R4Mixer::current();
    if (this->mixer_ == nullptr || this->mixer_->context() == nullptr) {
        printf("R4DebugSoundPlayer: no R4Mixer (OpenAL)\n");
        this->mixer_ = nullptr;
        return;
    }
    r4::audio::Context &audio = *this->mixer_->context();
    this->user_music_ = 100.0f * audio.groupGain(R4Mixer::GROUP_MUSIC);
    this->user_effects_ = 100.0f * audio.groupGain(R4Mixer::GROUP_EFFECTS);
    this->synth_ = this->mixer_->effectSynth() == "MT-32" ? 1 : 0;
    this->listEffects();
    if (this->mixer_->music != nullptr) {
        this->useMusicSet();
    }
    RSSound &sounds = RSSound::getInstance();
    this->voc_pcm_.resize(sounds.sounds.size());
    for (size_t i = 0; i < sounds.sounds.size(); i++) {
        if (!decodeVoc(sounds.sounds[i]->data, sounds.sounds[i]->size, this->voc_pcm_[i])) {
            continue;
        }
        Item item;
        item.name = "DSOUNDFX " + std::to_string(i) + (i < (size_t)kEffectIds ? std::string(" ") + kEffectNames[i] : std::string());
        item.pcm = &this->voc_pcm_[i];
        item.sound = r4::audio::Sound::fromPCM(this->voc_pcm_[i].samples.data(), this->voc_pcm_[i].samples.size(), 1, this->voc_pcm_[i].rate);
        this->vocs_.push_back(item);
    }
    this->last_ = SDL_GetPerformanceCounter();
    printf("R4DebugSoundPlayer: %zu XMIDI effects (%s), %zu VOC\n", this->xmidi_.size(), this->mixer_->effectSynth().c_str(), this->vocs_.size());
}

void R4DebugSoundPlayer::listEffects() {
    RSSound &sounds = RSSound::getInstance();
    this->xmidi_.clear();
    for (size_t i = 0; i < this->mixer_->effectCount(); i++) {
        Item item;
        item.name = "SOUNDFX " + std::to_string(i);
        for (int id = 0; id < kEffectIds; id++) {
            if (kEffectNames[id][0] != 0 && sounds.fxEffect((SoundEffectIds)id) == (int)i) {
                item.name += std::string(" ") + kEffectNames[id];
            }
        }
        item.pcm = &this->mixer_->effectPcm((int)i);
        item.sound = this->mixer_->effect((int)i);
        this->xmidi_.push_back(item);
    }
}

void R4DebugSoundPlayer::play(const Item &item) {
    if (this->source_) {
        this->source_->stop();
    }
    this->source_ = this->mixer_->context()->createSource(item.sound);
    this->source_->referenceDistance = 0;
    this->source_->maxDistance = 1000;
    this->pass_x_ = -800;
    this->source_->play();
    printf("R4DebugSoundPlayer: %s\n", item.name.c_str());
}

// the source in space; R4Screen::refresh updates the mixer (R4Mixer::update)
void R4DebugSoundPlayer::runFrame(void) {
    VGA.activate();
    VGA.getFrameBuffer()->fillWithColor(0);
    VGA.vSync();
    const Uint64 now = SDL_GetPerformanceCounter();
    const float dt = std::min(0.1f, (float)(now - this->last_) / (float)SDL_GetPerformanceFrequency());
    this->last_ = now;
    this->frame_seconds_ = dt;
    if (!this->source_) {
        return;
    }
    this->source_->loop = this->loop_;
    this->source_->gain = this->gain_;
    // the listener follows the camera of the game (R4Mixer::update): the source is placed in its frame, as r4soundplayer did
    // with the listener at the origin, looking ahead (+Y), up +Z
    const r4::audio::Listener &listener = this->mixer_->context()->listener();
    const r4::Vec3 ahead = listener.forward();
    const r4::Vec3 up = listener.up();
    const r4::Vec3 right = r4::cross(ahead, up);
    if (this->passing_) {
        this->pass_x_ += this->speed_ * dt;
        if (this->pass_x_ > 800) {
            this->pass_x_ = -800;
        }
        this->source_->positional = true;
        this->source_->position = listener.position() + right * this->pass_x_ + ahead * 100.0f;
        this->source_->velocity = right * this->speed_;
    } else {
        const float a = this->azimuth_ * 3.14159265f / 180.0f;
        this->source_->positional = this->distance_ > 0;
        this->source_->position = listener.position() + right * (std::sin(a) * this->distance_) + ahead * (std::cos(a) * this->distance_);
        this->source_->velocity = r4::Vec3(0, 0, 0);
    }
}

void R4DebugSoundPlayer::debugMenus(r4::ui::Context &gui) {
}

std::string R4DebugSoundPlayer::debugStatus() {
    if (this->mixer_ == nullptr) {
        return "Sound Player: no OpenAL";
    }
    return "Sound Player: " + std::to_string(this->xmidi_.size()) + " XMIDI effects, " + std::to_string(this->vocs_.size()) + " VOC";
}

void R4DebugSoundPlayer::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    if (this->mixer_ == nullptr) {
        gui.beginPanel("sounds", rect(windows.x, windows.y, 420, 80), "Sounds");
        gui.message("No R4Mixer: OpenAL is not open.");
        gui.endPanel();
        return;
    }
    const float list_width = std::min(420.0f, windows.w * 0.6f);
    this->listPanel(gui, rect(windows.x, windows.y, list_width, windows.h));
    this->voicesPanel(gui, rect(windows.x + list_width, windows.y, windows.w - list_width, windows.h));
    this->playerPanel(gui, side);
}

void R4DebugSoundPlayer::listPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    std::vector<Item> &items = this->tab_ == 0 ? this->xmidi_ : this->vocs_;
    gui.beginPanel("sounds", area, "Sounds");
    R4DebugGame *engine = R4DebugGame::current();
    if (engine != nullptr) {
        std::vector<std::string> games;
        for (int g = 0; g < R4DebugGame::GAME_COUNT; g++) {
            games.push_back(R4DebugGame::gameName(R4DebugGame::gameAt(g)));
        }
        int chosen = R4DebugGame::gameIndex(engine->game());
        if (gui.select("Game", chosen, games) && chosen >= 0) {
            engine->request(R4DebugGame::Launch::SOUND_PLAYER, R4DebugGame::gameAt(chosen));
        }
    }
    std::vector<std::string> tabs;
    tabs.push_back("XMIDI");
    tabs.push_back("VOC");
    tabs.push_back("Music");
    if (gui.tabs("kind", this->tab_, tabs)) {
        this->selected_ = -1;
    }
    gui.beginBox("list");
    if (this->tab_ < 2) {
        for (size_t i = 0; i < items.size(); i++) {
            const R4SoundPcm &p = *items[i].pcm;
            char label[160];
            std::snprintf(label, sizeof label, "%s%s  %.2f s%s##sound%zu", (int)i == this->selected_ ? "> " : "", items[i].name.c_str(), p.rate ? (double)p.samples.size() / p.rate : 0.0, p.loops ? "  loop" : "", i);
            if (gui.button(label, items[i].sound != nullptr)) {
                this->selected_ = (int)i;
                this->status_.clear();
                this->loop_ = p.loops;
                this->play(items[i]);
            }
        }
    } else {
        const std::vector<MemMusic *> &tracks = this->mixer_->music->musics[(uint8_t)this->bank_];
        for (size_t i = 0; i < tracks.size(); i++) {
            std::string label = ((int)i == this->track_ ? "> track " : "track ") + std::to_string(i);
            if (gui.button(label.c_str())) {
                this->track_ = (int)i;
                this->mixer_->playMusic((uint32_t)i, -1);
                printf("R4DebugSoundPlayer: music %d of the bank %d\n", this->track_, this->bank_);
            }
        }
    }
    gui.endBox();
    gui.endPanel();
}

void R4DebugSoundPlayer::voicesPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    const float opl_height = 76.0f;
    const float header_height = 40.0f;
    const R4MusicState state = this->mixer_->musicState();
    gui.beginPanel("voices", area, "Voices");
    if (state.has_opl) {
        this->drawOplChannels(gui, gui.next(opl_height), state);
    }
    std::vector<int> channels;
    for (int c = 0; c < R4MusicMonitor::CHANNELS; c++) {
        if (state.monitor.channel(c).used) {
            channels.push_back(c);
        }
    }
    if (channels.empty()) {
        gui.message("Play a music to see its channels.");
        gui.endPanel();
        return;
    }
    this->drawChannelHeaders(gui, gui.next(header_height), state, channels);
    const int rows = std::max(4, (int)(gui.remainingHeight() / 2.0f / kRowHeight));
    const r4::ui::Rect grid = gui.next((float)rows * kRowHeight);
    gui.beginCanvas("notes", grid);
    this->drawNotes(gui, grid, state, channels);
    this->drawLevels(gui, grid, state, channels);
    gui.endCanvas();
    this->updateSpectrum(state);
    const r4::ui::Rect analyzer = gui.next(std::max(100.0f, gui.remainingHeight() - 8.0f));
    gui.beginCanvas("spectrum", analyzer);
    this->drawSpectrum(gui, analyzer);
    gui.endCanvas();
    gui.endPanel();
}

void R4DebugSoundPlayer::drawOplChannels(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state) {
    const r4::ui::Color text = r4::ui::Color::rgb(0.05f, 0.05f, 0.08f);
    const r4::ui::Color lit = r4::ui::Color::rgb(0.25f, 0.85f, 0.35f);
    const r4::ui::Color released = r4::ui::Color::rgb(0.85f, 0.75f, 0.25f);
    const r4::ui::Color dark = r4::ui::Color::rgb(0.2f, 0.2f, 0.25f);
    char label[96];
    std::snprintf(label, sizeof label, "AdLib: %d voices, %d waiting for an OPL channel", state.opl_voices, state.opl_waiting);
    gui.text(area.x + 4, area.y + 2, label, text, r4::ui::Font::BOLD);
    const float width = area.w / (float)R4MusicState::OPL_CHANNELS;
    for (int i = 0; i < R4MusicState::OPL_CHANNELS; i++) {
        const R4MusicState::OplChannel &channel = state.opl[(size_t)i];
        const r4::ui::Rect box = rect(area.x + width * (float)i + 1, area.y + 20, width - 2, area.h - 22);
        gui.bevel(box, true);
        std::snprintf(label, sizeof label, "OPL %d", i + 1);
        gui.text(box.x + 5, box.y + 3, label, text, r4::ui::Font::SMALL);
        r4::ui::Color light = dark;
        if (channel.active) {
            light = channel.released ? released : lit;
            gui.text(box.x + 5, box.y + 18, noteName(channel.note).c_str(), text, r4::ui::Font::BOLD);
            std::snprintf(label, sizeof label, "ch %d", channel.midi_channel + 1);
            gui.text(box.x + 5, box.y + 36, label, text, r4::ui::Font::SMALL);
        }
        gui.fill(rect(box.x + box.w - 12, box.y + 5, 7, 7), light);
    }
}

void R4DebugSoundPlayer::drawChannelHeaders(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state, const std::vector<int> &channels) {
    const r4::ui::Color text = r4::ui::Color::rgb(0.05f, 0.05f, 0.08f);
    const r4::ui::Color playing = r4::ui::Color::rgb(0.25f, 0.85f, 0.35f);
    const float width = (area.w - kRowNumberWidth) / (float)channels.size();
    char label[64];
    for (size_t i = 0; i < channels.size(); i++) {
        const R4MusicMonitor::Channel &channel = state.monitor.channel(channels[i]);
        const r4::ui::Rect box = rect(area.x + kRowNumberWidth + width * (float)i, area.y, width, area.h);
        gui.bevel(box, false);
        std::snprintf(label, sizeof label, "Ch %d", channels[i] + 1);
        gui.text(box.x + 5, box.y + 3, label, text, r4::ui::Font::BOLD, width - 10);
        std::snprintf(label, sizeof label, "prog %d", channel.program);
        gui.text(box.x + 5, box.y + 21, label, text, r4::ui::Font::SMALL, width - 10);
        if (channel.held > 0) {
            gui.fill(rect(box.x + box.w - 12, box.y + 6, 7, 7), playing);
        }
    }
}

void R4DebugSoundPlayer::drawNotes(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state, const std::vector<int> &channels) {
    const r4::ui::Color black = r4::ui::Color::rgb(0.0f, 0.0f, 0.0f);
    const r4::ui::Color blue = r4::ui::Color::rgb(0.2f, 0.4f, 1.0f);
    const r4::ui::Color faint = r4::ui::Color::rgb(0.1f, 0.18f, 0.45f);
    const r4::ui::Color bar = r4::ui::Color::rgb(0.6f, 0.6f, 0.65f);
    const r4::ui::Color separator = r4::ui::Color::rgb(0.4f, 0.4f, 0.45f);
    const float width = (area.w - kRowNumberWidth) / (float)channels.size();
    const int above = std::min((int)std::lround(area.h / kRowHeight) - 1, R4MusicMonitor::ROWS - 1);
    const float current = area.y + (float)above * kRowHeight;
    gui.fill(area, black);
    gui.fill(rect(area.x, current, area.w, kRowHeight), bar);
    char label[64];
    for (int line = 0; line <= above && (uint32_t)line <= state.row; line++) {
        const uint32_t number = state.row - (uint32_t)line;
        const R4MusicMonitor::Row *row = state.monitor.row(number);
        const float y = current - (float)line * kRowHeight;
        const r4::ui::Color color = line == 0 ? black : blue;
        const r4::ui::Color empty = line == 0 ? black : faint;
        std::snprintf(label, sizeof label, "%02u", number % 100);
        gui.text(area.x + 5, y + 2, label, color);
        for (size_t i = 0; i < channels.size(); i++) {
            const float x = area.x + kRowNumberWidth + width * (float)i + 5;
            if (row == nullptr || row->cells[(size_t)channels[i]].count == 0) {
                gui.text(x, y + 2, "---", empty);
                continue;
            }
            const R4MusicMonitor::Cell &cell = row->cells[(size_t)channels[i]];
            std::string note = noteName(cell.note) + " " + std::to_string(cell.program);
            if (cell.count > 1) {
                note += " +" + std::to_string(cell.count - 1);
            }
            gui.text(x, y + 2, note.c_str(), color, r4::ui::Font::REGULAR, width - 8);
        }
    }
    for (size_t i = 0; i < channels.size(); i++) {
        const float x = area.x + kRowNumberWidth + width * (float)i;
        gui.line(x, area.y, x, area.y + area.h, separator);
    }
}

void R4DebugSoundPlayer::drawLevels(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state, const std::vector<int> &channels) {
    const float bar_width = 12.0f;
    const float width = (area.w - kRowNumberWidth) / (float)channels.size();
    const int above = std::min((int)std::lround(area.h / kRowHeight) - 1, R4MusicMonitor::ROWS - 1);
    const float current = area.y + (float)above * kRowHeight;
    const float full = (current - area.y) * 0.8f;
    for (size_t i = 0; i < channels.size(); i++) {
        const float height = full * state.monitor.level(channels[i], state.tick);
        const float x = area.x + kRowNumberWidth + width * (float)(i + 1) - bar_width - 4;
        drawBar(gui, x, current, bar_width, height, full);
    }
}

void R4DebugSoundPlayer::updateSpectrum(const R4MusicState &state) {
    const float floor_db = -72.0f;
    const float top_db = -12.0f;
    const float fall_per_second = 1.5f;
    const size_t count = state.samples.size();
    std::vector<std::complex<float>> values(count);
    for (size_t i = 0; i < count; i++) {
        const float window = 0.5f - 0.5f * std::cos(2.0f * 3.14159265f * (float)i / (float)count);
        values[i] = state.samples[i] * window;
    }
    fourier(values);
    const float bin_width = (float)state.sample_rate / (float)count;
    const float ratio = std::pow(kHighestFrequency / kLowestFrequency, 1.0f / (float)SPECTRUM_BANDS);
    float low = kLowestFrequency;
    for (float &band : this->spectrum_) {
        const float high = low * ratio;
        const size_t first = (size_t)(low / bin_width);
        const size_t last = std::max(first + 1, (size_t)(high / bin_width));
        float strongest = 0.0f;
        for (size_t bin = first; bin < last; bin++) {
            strongest = std::max(strongest, std::abs(values[bin]) * 4.0f / (float)count);
        }
        const float db = 20.0f * std::log10(strongest + 0.000001f);
        const float level = std::clamp((db - floor_db) / (top_db - floor_db), 0.0f, 1.0f);
        band = std::max(level, band - fall_per_second * this->frame_seconds_);
        low = high;
    }
}

void R4DebugSoundPlayer::drawSpectrum(r4::ui::Context &gui, r4::ui::Rect area) {
    const r4::ui::Color black = r4::ui::Color::rgb(0.0f, 0.0f, 0.0f);
    const r4::ui::Color grid = r4::ui::Color::rgb(0.18f, 0.18f, 0.22f);
    const r4::ui::Color text = r4::ui::Color::rgb(0.6f, 0.6f, 0.65f);
    const float label_height = 18.0f;
    const float title_height = 20.0f;
    const float bottom = area.y + area.h - label_height;
    const float full = bottom - area.y - title_height;
    const float width = area.w / (float)SPECTRUM_BANDS;
    gui.fill(area, black);
    for (int i = 1; i <= 4; i++) {
        const float y = bottom - full * (float)i / 4.0f;
        gui.line(area.x, y, area.x + area.w, y, grid);
    }
    for (int i = 0; i < SPECTRUM_BANDS; i++) {
        drawBar(gui, area.x + width * (float)i + 1, bottom, width - 2, full * this->spectrum_[(size_t)i], full);
    }
    gui.text(area.x + 5, area.y + 2, "Spectrum analyzer", text, r4::ui::Font::BOLD);
    const std::vector<std::pair<float, const char *>> marks = {
        {
            100.0f,
            "100 Hz"
        },
        {
            1000.0f,
            "1 kHz"
        },
        {
            10000.0f,
            "10 kHz"
        }
    };
    for (const auto &mark : marks) {
        const float x = area.x + area.w * std::log(mark.first / kLowestFrequency) / std::log(kHighestFrequency / kLowestFrequency);
        gui.line(x, bottom, x, bottom + 4, text);
        gui.text(x + 4, bottom + 2, mark.second, text, r4::ui::Font::SMALL);
    }
}

void R4DebugSoundPlayer::useMusicSet() {
    RSMusic &music = *this->mixer_->music;
    const uint8_t bank = (uint8_t)this->bank_;
    const size_t set = (size_t)this->sets_[this->bank_];
    this->mixer_->stopMusic();
    this->mixer_->switchBank(bank);
    this->mixer_->clearMusicMonitor();
    if (set < music.bank_files[bank].size()) {
        music.SelectSet(bank, set);
    }
    this->track_ = -1;
    printf("R4DebugSoundPlayer: bank %d, set %zu of %zu, %zu tracks\n", this->bank_, set, music.bank_files[bank].size(), music.musics[bank].size());
}

void R4DebugSoundPlayer::playerPanel(r4::ui::Context &gui, r4::ui::Rect area) {
    std::vector<Item> &items = this->tab_ == 0 ? this->xmidi_ : this->vocs_;
    r4::audio::Context &audio = *this->mixer_->context();
    gui.beginPanel("player", area, "Player");
    if (this->tab_ < 2 && this->selected_ >= 0 && this->selected_ < (int)items.size()) {
        const Item &item = items[(size_t)this->selected_];
        const R4SoundPcm &p = *item.pcm;
        gui.label(item.name.c_str(), r4::ui::Font::BOLD);
        char info[200];
        if (p.loops) {
            std::snprintf(info, sizeof info, "%d Hz, %.2f s: introduction %.2f s, loop %.2f s", p.rate, (double)p.samples.size() / p.rate, (double)p.loopStart / p.rate, (double)(p.loopEnd - p.loopStart) / p.rate);
        } else {
            std::snprintf(info, sizeof info, "%d Hz, %.2f s, no loop", p.rate, (double)p.samples.size() / p.rate);
        }
        gui.message(info);
        std::vector<float> peaks = envelope(p, 300);
        float peak = 1.0f / 32768.0f;
        for (float v : peaks) {
            peak = std::max(peak, v);
        }
        char scale[64];
        std::snprintf(scale, sizeof scale, "%s, peak %.0f %%", this->tab_ == 0 ? this->mixer_->effectSynth().c_str() : "VOC", peak * 100.0f);
        gui.plot(peaks.data(), (int)peaks.size(), peak, r4::ui::Color::rgb(0.4f, 0.8f, 0.5f), scale, 80);
        gui.columns(3);
        if (gui.button("Play") && item.sound) {
            this->play(item);
        }
        if (gui.button("Stop") && this->source_) {
            this->source_->stop();
        }
        if (gui.button("Export WAV")) {
            std::string path = "r4sound_" + std::string(this->tab_ == 0 ? "xmidi_" : "voc_") + std::to_string(this->selected_) + ".wav";
            this->status_ = writeWav(path, p) ? "written: " + path : "cannot write " + path;
            printf("R4DebugSoundPlayer: %s\n", this->status_.c_str());
        }
        gui.columns(1);
        gui.toggle("Loop", this->loop_);
        gui.slider("Gain", this->gain_, 0, 2, "%.2f");
        gui.space();
        gui.label("In space (the listener looks ahead)");
        gui.toggle("Pass in front (Doppler)", this->passing_);
        if (this->passing_) {
            gui.slider("Speed (units/s)", this->speed_, 50, 1000, "%.0f");
            gui.message("the source goes from left to right, 100 units ahead");
        } else {
            gui.slider("Direction (degrees)", this->azimuth_, -180, 180, "%.0f");
            gui.slider("Distance (0: at the listener)", this->distance_, 0, 1000, "%.0f");
        }
        if (!this->status_.empty()) {
            gui.message(this->status_.c_str());
        }
    } else if (this->tab_ == 2) {
        std::vector<std::string> banks;
        banks.push_back("0: midgames");
        banks.push_back("1: gameflow");
        banks.push_back("2: combat");
        int bank = this->bank_;
        gui.radio("Bank", bank, banks);
        if (bank != this->bank_) {
            this->bank_ = bank;
            this->useMusicSet();
        }
        const std::vector<RSMusicSet *> &files = this->mixer_->music->bank_files[(uint8_t)this->bank_];
        if (files.size() > 1) {
            std::vector<std::string> sets;
            for (size_t i = 0; i < files.size(); i++) {
                sets.push_back("set " + std::to_string(i) + ": " + std::to_string(files[i]->tracks.size()) + " tracks in the file");
            }
            int chosen = this->sets_[this->bank_];
            if (gui.select("Set", chosen, sets) && chosen >= 0) {
                this->sets_[this->bank_] = chosen;
                this->useMusicSet();
            }
        }
        if (gui.button("Stop the music")) {
            this->mixer_->stopMusic();
            this->track_ = -1;
        }
        if (gui.slider("Volume", this->music_volume_, 0, 100, "%.0f")) {
            this->mixer_->setVolume((int)(this->music_volume_ * MIX_MAX_VOLUME / 100));
        }
        gui.message("Select a bank and its set, then a track in the list.");
    } else {
        gui.message("Select a sound in the list.");
    }
    gui.space();
    char voices[96];
    std::snprintf(voices, sizeof voices, "OpenAL: %s, %d voices in use%s", audio.deviceName().c_str(), audio.voicesInUse(), audio.hrtf() ? ", HRTF" : "");
    gui.message(voices);
    gui.label("Volumes of the user ([Sound] music_volume, sfx_volume)");
    if (gui.slider("Music", this->user_music_, 0, 100, "%.0f")) {
        audio.setGroupGain(R4Mixer::GROUP_MUSIC, this->user_music_ / 100.0f);
    }
    if (gui.slider("Effects", this->user_effects_, 0, 100, "%.0f")) {
        audio.setGroupGain(R4Mixer::GROUP_EFFECTS, this->user_effects_ / 100.0f);
    }
    if (this->tab_ == 0) {
        std::vector<std::string> synths;
        synths.push_back("AdLib (OPL)");
        synths.push_back("MT-32 (munt)");
        gui.radio("Synthesizer of the effects", this->synth_, synths);
        if (gui.button("Render the effects again")) {
            if (this->source_) {
                this->source_->stop();
                this->source_.reset();
            }
            this->selected_ = -1;
            const bool done = this->mixer_->renderEffects(this->synth_ == 1 ? R4Mixer::EffectSynth::MT32 : R4Mixer::EffectSynth::OPL);
            this->listEffects();
            this->status_ = done ? "rendered with " + this->mixer_->effectSynth() : "no MT-32 ROMs in [Sound] mt32_rom_dir";
            this->synth_ = this->mixer_->effectSynth() == "MT-32" ? 1 : 0;
            printf("R4DebugSoundPlayer: %s\n", this->status_.c_str());
        }
        if (this->selected_ < 0 && !this->status_.empty()) {
            gui.message(this->status_.c_str());
        }
    }
    gui.endPanel();
}
