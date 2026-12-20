//
//  R4DebugSoundPlayer.h
//  libRealSpace
//
//  The sound player of r4_debugger (the former executable r4soundplayer): the sounds of Strike Commander as neosc_r4 plays them
//  with R4Mixer. The effects of SOUNDFX (XMIDI rendered into PCM with the synthesizer of [Sound] midi_music), the digitized
//  effects of DSOUNDFX.PAK (VOC) and the music. A sound plays at a direction and a distance from the listener, or passes in
//  front of it (Doppler effect). Export writes a WAV.
//
#pragma once

#include "../../strike_commander/precomp.h"
#include "../../r4game/R4Mixer.h"
#include "R4DebugView.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

class R4DebugSoundPlayer : public IActivity, public R4DebugView {
public:
    R4DebugSoundPlayer();
    ~R4DebugSoundPlayer() override;
    void init(void) override;
    void runFrame(void) override;
    void debugMenus(r4::ui::Context &gui) override;
    std::string debugStatus() override;
    void debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) override;

private:
    struct Item {
        std::string name;
        const R4SoundPcm *pcm{ nullptr };
        std::shared_ptr<r4::audio::Sound> sound;
    };

    // the effects of the mixer: again after they are rendered with another synthesizer
    void listEffects();
    void play(const Item &item);
    void useMusicSet();
    void voicesPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void drawOplChannels(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state);
    void drawChannelHeaders(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state, const std::vector<int> &channels);
    void drawNotes(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state, const std::vector<int> &channels);
    void updateSpectrum(const R4MusicState &state);
    void drawSpectrum(r4::ui::Context &gui, r4::ui::Rect area);
    void drawLevels(r4::ui::Context &gui, r4::ui::Rect area, const R4MusicState &state, const std::vector<int> &channels);
    void listPanel(r4::ui::Context &gui, r4::ui::Rect area);
    void playerPanel(r4::ui::Context &gui, r4::ui::Rect area);

    static const int SPECTRUM_BANDS = 40;
    std::array<float, SPECTRUM_BANDS> spectrum_{};
    float frame_seconds_{ 0.0f };
    R4Mixer *mixer_{ nullptr };
    std::vector<Item> xmidi_;
    std::vector<R4SoundPcm> voc_pcm_;
    std::vector<Item> vocs_;
    int tab_{ 0 };
    int selected_{ -1 };
    std::shared_ptr<r4::audio::Source> source_;
    bool loop_{ false };
    float gain_{ 1.0f };
    float azimuth_{ 0.0f };
    float distance_{ 0.0f };
    bool passing_{ false };
    float pass_x_{ 0.0f };
    float speed_{ 250.0f };
    static const int BANK_COUNT = 3;
    int bank_{ 0 };
    int sets_[BANK_COUNT]{};
    int track_{ -1 };
    float music_volume_{ 100.0f };
    float user_music_{ 100.0f };
    float user_effects_{ 100.0f };
    int synth_{ 0 };
    std::string status_;
    Uint64 last_{ 0 };
};
