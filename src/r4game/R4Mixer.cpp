//
//  R4Mixer.cpp
//  libRealSpace
//
#include "R4Mixer.h"

#include "engine/Config.hpp"
#include "engine/SCRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

namespace {

constexpr int kRate = 44100;
// the game's rule (SoundFX_Play3D_59902): the volume goes down to 0 at 1000 units
constexpr float kReach = 5000.0f;
// a move of the camera longer than this in a frame is a change of view, not a speed
constexpr float kJump = 300.0f;
// the channels of playSoundVoc without a channel, as the channels of SDL_mixer
constexpr int kChannels = 16;
// the effect number of playOrUpdateSoundVoc in the sources of the emitters
constexpr int kVocEffect = -1000;

r4::Vec3 vec(const Vector3D &v) {
    return {v.x, v.y, v.z};
}

bool isFinished(const std::shared_ptr<r4::audio::Source> &source) {
    return !source->isPlaying();
}

std::shared_ptr<r4::audio::Sound> kNoSound;

} // namespace

R4Mixer::R4Mixer() = default;

R4Mixer::~R4Mixer() {
    shuttingDown = true;
    music_.reset();
    oneShots_.clear();
    emitters_.clear();
    channels_.clear();
    for (auto &c : fxChannels_) {
        c.reset();
    }
    effects_.clear();
    effectPcm_.clear();
    vocs_.clear();
    context_.reset();
}

R4Mixer *R4Mixer::current() {
    R4Mixer *m = dynamic_cast<R4Mixer *>(s_instance.get());
    return m && m->context_ ? m : nullptr;
}

void R4Mixer::init() {
    if (has_been_initialized) {
        return;
    }
    Config &cfg = Config::getInstance();
    r4::audio::Settings settings;
    settings.maxVoices = std::max(1, cfg.getInt("Sound", "max_voices", 64));
    settings.hrtf = cfg.getBool("Sound", "hrtf", false);
    std::string error;
    context_ = r4::audio::Context::create(settings, &error);
    if (!context_) {
        std::printf("R4Mixer: no OpenAL (%s), SDL_mixer instead\n", error.c_str());
        RSMixer::init();
        return;
    }
    has_been_initialized = true;
    std::printf("R4Mixer: OpenAL on %s, %d voices%s\n", context_->deviceName().c_str(), context_->voices(), context_->hrtf() ? ", HRTF" : "");
    context_->setDistanceModel(r4::audio::DistanceModel::LINEAR_CLAMPED);
    context_->setSpeedOfSound((float)cfg.getInt("Sound", "speed_of_sound", 343));
    context_->setDoppler((float)cfg.getInt("Sound", "doppler", 1));
    initEngine(kRate);
    xmi.observer = std::bind(&R4Mixer::onMusicMessage, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
    const std::string synth = cfg.getString("Sound", "sfx_synth", "auto");
    if (!renderEffects(synth == "opl" ? EffectSynth::OPL : synth == "mt32" ? EffectSynth::MT32 : EffectSynth::AUTO)) {
        renderEffects(EffectSynth::OPL);
    }
    loadVolumes();
    // the music: the synthesis of RSMixer, as Mix_HookMusic did
    music_ = context_->createStream(2, kRate, std::bind(&R4Mixer::fillMusic, this, std::placeholders::_1, std::placeholders::_2));
    music_->source().group = GROUP_MUSIC;
    music_->source().play();
    lastUpdate_ = SDL_GetPerformanceCounter();
}

// the stream of the music asks for its next frames, from its own thread
void R4Mixer::fillMusic(int16_t *out, int frames) {
    std::lock_guard<std::recursive_mutex> lock(engineMutex);
    if (shuttingDown) {
        std::fill(out, out + frames * 2, (int16_t)0);
        return;
    }
    render(out, frames);
    for (int i = 0; i < frames; i++) {
        lastSamples_[lastSample_] = ((float)out[2 * i] + (float)out[2 * i + 1]) / 65536.0f;
        lastSample_ = (lastSample_ + 1) % lastSamples_.size();
    }
    for (int i = 0; i < frames * 2; i++) {
        out[i] = (int16_t)(out[i] * musicVolume / MIX_MAX_VOLUME);
    }
}

void R4Mixer::onMusicMessage(int status, int data1, int data2) {
    monitor_.message(xmi.serveTicks, status, data1, data2);
}

void R4Mixer::clearMusicMonitor() {
    std::lock_guard<std::recursive_mutex> lock(engineMutex);
    monitor_.clear();
}

R4MusicState R4Mixer::musicState() {
    std::lock_guard<std::recursive_mutex> lock(engineMutex);
    if (isplaying) {
        monitorRow_ = xmi.serveTicks / R4MusicMonitor::TICKS_PER_ROW;
    }
    R4MusicState state;
    state.monitor = monitor_;
    state.tick = xmi.serveTicks;
    state.row = monitorRow_;
    state.playing = isplaying;
    state.sample_rate = sampleRate;
    std::rotate_copy(lastSamples_.begin(), lastSamples_.begin() + (long)lastSample_, lastSamples_.end(), state.samples.begin());
    const OplDevice *opl = dynamic_cast<const OplDevice *>(device.get());
    if (opl == nullptr) {
        return state;
    }
    state.has_opl = true;
    for (int v = 0; v < AILAdlibDriver::VOICES; v++) {
        if (opl->adl.v_state[v] == 0) {
            continue;
        }
        state.opl_voices++;
        const uint8_t channel = opl->adl.v_opl[v];
        if (channel >= R4MusicState::OPL_CHANNELS) {
            state.opl_waiting++;
            continue;
        }
        R4MusicState::OplChannel &shown = state.opl[channel];
        shown.active = true;
        shown.released = opl->adl.v_state[v] == 2;
        shown.midi_channel = opl->adl.v_chan[v];
        shown.note = opl->adl.v_key[v];
    }
    return state;
}

// Each effect of SOUNDFX into PCM, on a new synthesizer for each one: an OPL (SOUNDFX.ADL, STRIKE.AD) or MT-32 emulated by munt
// (SOUNDFX.ROL, the timbres of STRIKE.MT). AUTO: the synthesizer of the music; the MT-32 of a MIDI port cannot be recorded, thus
// munt. When the files of the music are not those of the synthesizer of the effects, the effects come from a bank of their own.
bool R4Mixer::renderEffects(EffectSynth wanted) {
    if (!music || !context_) {
        return false;
    }
    const Uint64 start = SDL_GetPerformanceCounter();
    const std::string romDir = Config::getInstance().getString("Sound", "mt32_rom_dir", "./assets/mt32");
    const bool musicMt32 = dynamic_cast<Mt32EmuDevice *>(device.get()) || dynamic_cast<Mt32Device *>(device.get());
    bool mt32 = wanted == EffectSynth::MT32 || (wanted == EffectSynth::AUTO && musicMt32);
    // the ROMs are read once; each effect starts a new munt from them
    std::shared_ptr<const Mt32Roms> roms = mt32 ? Mt32Synth::readRoms(romDir) : nullptr;
    std::unique_ptr<Mt32EmuDevice> first;
    if (mt32) {
        first = std::make_unique<Mt32EmuDevice>(false);
        if (!first->open(roms, kRate)) {
            std::printf("R4Mixer: no MT-32 ROMs in %s\n", romDir.c_str());
            if (wanted == EffectSynth::MT32) {
                return false;
            }
            mt32 = false;
            first.reset();
        }
    }
    RSMusic *bank = music;
    std::unique_ptr<RSMusic> own;
    if (mt32 != musicMt32) {
        own = mt32 ? std::make_unique<RSMusic>("ROL", "RMUSIC.PAK", "STRIKE.MT", "ROL", "STRIKE.MT") : std::make_unique<RSMusic>("ADL", "AMUSIC.PAK", "STRIKE.AD", "ADL", "STRIKE.AD");
        own->init();
        bank = own.get();
    }
    auto set = bank->soundfx_musics.find(0);
    if (set == bank->soundfx_musics.end()) {
        return false;
    }
    effects_.clear();
    effectPcm_.clear();
    int loops = 0;
    for (MemMusic *fx : set->second) {
        R4SoundPcm pcm;
        bool ok = false;
        if (fx && mt32) {
            std::unique_ptr<Mt32EmuDevice> munt = std::move(first);
            if (!munt) {
                munt = std::make_unique<Mt32EmuDevice>(false);
                ok = munt->open(roms, kRate);
            } else {
                ok = true;
            }
            ok = ok && renderSoundFx(*munt, &bank->sfx_timbres, fx->data, fx->size, kRate, pcm);
        } else if (fx) {
            OplDevice opl;
            opl.init(kRate);
            ok = renderSoundFx(opl, &bank->sfx_timbres, fx->data, fx->size, kRate, pcm);
        }
        effects_.push_back(ok ? soundOf(pcm) : nullptr);
        loops += ok && pcm.loops ? 1 : 0;
        effectPcm_.push_back(std::move(pcm));
    }
    effectSynth_ = mt32 ? "MT-32" : "OPL";
    const double ms = (double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency();
    std::printf("R4Mixer: %zu effects in PCM (%s), %d loops, %.0f ms\n", effects_.size(), effectSynth_.c_str(), loops, ms);
    return true;
}

void R4Mixer::loadVolumes() {
    if (!context_) {
        return;
    }
    Config &cfg = Config::getInstance();
    context_->setGroupGain(GROUP_MUSIC, (float)std::max(0, std::min(100, cfg.getInt("Sound", "music_volume", 100))) / 100.0f);
    context_->setGroupGain(GROUP_EFFECTS, (float)std::max(0, std::min(100, cfg.getInt("Sound", "sfx_volume", 100))) / 100.0f);
    fxMinInterval_ = (float)std::max(0, cfg.getInt("Sound", "fx_min_interval", 40)) / 1000.0f;
    fxMaxInstances_ = std::max(1, cfg.getInt("Sound", "fx_max_instances", 8));
    std::printf("R4Mixer: limite des effets, intervalle %.0f ms, %d instances\n", fxMinInterval_ * 1000.0f, fxMaxInstances_);
}

std::shared_ptr<r4::audio::Sound> R4Mixer::soundOf(const R4SoundPcm &pcm) {
    if (pcm.samples.empty()) {
        return nullptr;
    }
    return r4::audio::Sound::fromPCM(pcm.samples.data(), pcm.samples.size(), 1, pcm.rate, pcm.loops ? pcm.loopStart : 0, pcm.loops ? pcm.loopEnd : 0);
}

std::shared_ptr<r4::audio::Sound> R4Mixer::decodedVoc(uint8_t *data, size_t size) {
    if (data == nullptr || !context_) {
        return nullptr;
    }
    R4SoundPcm pcm;
    std::shared_ptr<r4::audio::Sound> sound = nullptr;
    if (decodeVoc(data, size, pcm)) {
        sound = soundOf(pcm);
    }
    if (!sound) {
        std::printf("R4Mixer: a VOC of %zu bytes cannot be read\n", size);
    }
    return sound;
}

std::shared_ptr<r4::audio::Sound> R4Mixer::vocSound(uint8_t *data, size_t size) {
    if (data == nullptr || !context_) {
        return nullptr;
    }
    auto it = vocs_.find(data);
    if (it != vocs_.end()) {
        return it->second;
    }
    std::shared_ptr<r4::audio::Sound> sound = decodedVoc(data, size);
    vocs_[data] = sound;
    return sound;
}

const std::shared_ptr<r4::audio::Sound> &R4Mixer::effect(int index) const {
    if (index < 0 || index >= (int)effects_.size()) {
        return kNoSound;
    }
    return effects_[(size_t)index];
}

const R4SoundPcm &R4Mixer::effectPcm(int index) const {
    static const R4SoundPcm none;
    if (index < 0 || index >= (int)effectPcm_.size()) {
        return none;
    }
    return effectPcm_[(size_t)index];
}

int R4Mixer::effectIndex(MemMusic *fx) const {
    if (!music || fx == nullptr) {
        return -1;
    }
    auto set = music->soundfx_musics.find(0);
    if (set == music->soundfx_musics.end()) {
        return -1;
    }
    auto it = std::find(set->second.begin(), set->second.end(), fx);
    return it == set->second.end() ? -1 : (int)(it - set->second.begin());
}

std::shared_ptr<r4::audio::Source> R4Mixer::spatial(const std::shared_ptr<r4::audio::Sound> &sound, const Vector3D &position) {
    auto src = context_->createSource(sound);
    src->positional = true;
    src->position = vec(position);
    src->referenceDistance = 0;
    src->maxDistance = kReach;
    src->rolloff = 1;
    return src;
}

std::shared_ptr<r4::audio::Source> R4Mixer::flat(const std::shared_ptr<r4::audio::Sound> &sound, int volume) {
    auto src = context_->createSource(sound);
    src->gain = (float)std::max(0, std::min(100, volume)) / 100.0f;
    return src;
}

void R4Mixer::update() {
    if (!context_) {
        return;
    }
    const Uint64 now = SDL_GetPerformanceCounter();
    float dt = (float)(now - lastUpdate_) / (float)SDL_GetPerformanceFrequency();
    lastUpdate_ = now;
    dt = std::min(std::max(dt, 0.0f), 0.25f);
    r4::audio::Listener &listener = context_->listener();
    const r4::Vec3 before = listener.position();
    if (Camera *camera = SCRenderer::getInstance().getCamera()) {
        const Point3D position = camera->getPosition();
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) {
            std::printf("R4Mixer: position de la camera non numerique (%f %f %f) donnee a l'ecouteur\n", position.x, position.y, position.z);
        }
        listener.setPose(vec(camera->getPosition()), vec(camera->getForward()), vec(camera->getUp()));
    }
    // a change of view moves the camera far in one frame: no Doppler effect from it
    const bool jump = r4::length(listener.position() - before) > kJump;
    // the velocity of a held sound from its moves, as the listener: an emitter that moves with the camera has no Doppler effect
    for (auto it = emitterLast_.begin(); it != emitterLast_.end();) {
        auto emitter = emitters_.find(it->first);
        if (emitter == emitters_.end()) {
            it = emitterLast_.erase(it);
            continue;
        }
        r4::audio::Source &src = *emitter->second;
        src.velocity = dt > 0.0f && !jump ? (src.position - it->second) / dt : r4::Vec3(0.0f);
        it->second = src.position;
        ++it;
    }
    if (jump) {
        context_->setDoppler(0);
    }
    context_->update(dt);
    if (jump) {
        context_->setDoppler((float)Config::getInstance().getInt("Sound", "doppler", 1));
    }
    if (refusedInterval_ + refusedInstances_ > 0 && (float)(now - lastRefusedTrace_) / (float)SDL_GetPerformanceFrequency() >= 1.0f) {
        std::printf("R4Mixer: effets ignores, %d par intervalle, %d par instances\n", refusedInterval_, refusedInstances_);
        refusedInterval_ = 0;
        refusedInstances_ = 0;
        lastRefusedTrace_ = now;
    }
    oneShots_.erase(std::remove_if(oneShots_.begin(), oneShots_.end(), isFinished), oneShots_.end());
    for (auto it = emitters_.begin(); it != emitters_.end();) {
        if (!it->second->isPlaying()) {
            it = emitters_.erase(it);
        } else {
            ++it;
        }
    }
    for (auto &kv : channels_) {
        Channel &c = kv.second;
        if (!c.source || c.source->isPlaying()) {
            continue;
        }
        if (c.loopsLeft > 0) {
            c.loopsLeft--;
            c.source->play();
        } else {
            c.source.reset();
            std::printf("R4Mixer: voix du canal %d terminee, liberee\n", kv.first);
        }
    }
}

// ---- the effects of the game ----

void R4Mixer::playEffectAt(int effect, uint8_t *voc, size_t vocSize, const Vector3D &position, float distance) {
    if (!context_) {
        RSMixer::playEffectAt(effect, voc, vocSize, position, distance);
        return;
    }
    std::shared_ptr<r4::audio::Sound> sound = voc ? vocSound(voc, vocSize) : this->effect(effect);
    if (!sound || distance >= kReach) {
        return;
    }
    if (!effectAccepted(sound, vec(position), distance)) {
        return;
    }
    auto src = spatial(sound, position);
    src->play();
    oneShots_.push_back(src);
}

bool R4Mixer::effectAccepted(const std::shared_ptr<r4::audio::Sound> &sound, const r4::Vec3 &position, float distance) {
    const Uint64 now = SDL_GetPerformanceCounter();
    auto it = effectLimits_.find(sound.get());
    if (it != effectLimits_.end()) {
        const float elapsed = (float)(now - it->second.time) / (float)SDL_GetPerformanceFrequency();
        const float zone = std::max(30.0f, 0.1f * distance);
        const r4::Vec3 d = position - it->second.position;
        if (elapsed < fxMinInterval_ && d.x * d.x + d.y * d.y + d.z * d.z < zone * zone) {
            refusedInterval_++;
            return false;
        }
    }
    int live = 0;
    for (const auto &s : oneShots_) {
        if (s->sound() == sound && s->isPlaying()) {
            live++;
        }
    }
    if (live >= fxMaxInstances_) {
        refusedInstances_++;
        return false;
    }
    EffectLimit &limit = effectLimits_[sound.get()];
    limit.time = now;
    limit.position = position;
    return true;
}

void R4Mixer::playOrUpdateEffectAt(int effect, uint8_t *voc, size_t vocSize, const void *emitter, const Vector3D &position, float distance, bool loop, float gain) {
    if (!context_) {
        RSMixer::playOrUpdateEffectAt(effect, voc, vocSize, emitter, position, distance, loop, gain);
        return;
    }
    auto key = std::make_pair(emitter, effect);
    auto it = emitters_.find(key);
    if (it != emitters_.end()) {
        it->second->position = vec(position);
        it->second->gain = gain;
        if (!it->second->isPlaying()) {
            it->second->play();
        }
        return;
    }
    std::shared_ptr<r4::audio::Sound> sound = voc ? vocSound(voc, vocSize) : this->effect(effect);
    if (!sound || distance >= kReach) {
        return;
    }
    auto src = spatial(sound, position);
    // a held sound (the gun, an engine): its introduction one time, then its loop until stopSoundFx
    src->loop = loop || (voc == nullptr && effect >= 0 && effect < (int)effectPcm_.size() && effectPcm_[(size_t)effect].loops);
    src->gain = gain;
    src->play();
    emitters_[key] = src;
    emitterLast_[key] = src->position;
    std::printf("R4Mixer: held effect %d of %p, loop %d (%zu to %zu), gain %.2f, distance %.0f\n", effect, emitter, src->loop ? 1 : 0, sound->loopStart(), sound->loopEnd(), gain, distance);
}

void R4Mixer::setEffectPitch(int effect, const void *emitter, float pitch) {
    auto it = emitters_.find(std::make_pair(emitter, effect));
    if (it != emitters_.end()) {
        it->second->pitch = pitch;
    }
}

bool R4Mixer::isEffectPlaying(int effect, uint8_t *voc, const void *emitter) {
    if (!context_) {
        return RSMixer::isEffectPlaying(effect, voc, emitter);
    }
    auto it = emitters_.find(std::make_pair(emitter, effect));
    return it != emitters_.end() && it->second->isPlaying();
}

void R4Mixer::stopSoundVoc(uint8_t *voc, const void *emitter) {
    if (!context_) {
        RSMixer::stopSoundVoc(voc, emitter);
    }
}

bool R4Mixer::isSpatial() {
    return context_ != nullptr;
}

void R4Mixer::stopSoundFx(int effect, const void *emitter) {
    if (!context_) {
        RSMixer::stopSoundFx(effect, emitter);
        return;
    }
    auto it = emitters_.find(std::make_pair(emitter, effect));
    if (it != emitters_.end()) {
        it->second->stop();
        emitters_.erase(it);
    }
}

void R4Mixer::stopAllSoundFx() {
    if (!context_) {
        RSMixer::stopAllSoundFx();
        return;
    }
    for (auto &kv : emitters_) {
        kv.second->stop();
    }
    emitters_.clear();
    for (auto &s : oneShots_) {
        s->stop();
    }
    oneShots_.clear();
    effectLimits_.clear();
    for (auto &c : fxChannels_) {
        if (c) {
            c->stop();
        }
        c.reset();
    }
}

// the effects of the volume of the game (RSMixer's API without a position): at the listener

void R4Mixer::playOrUpdateSoundFx(int effect, const void *emitter, float distance) {
    if (!context_) {
        RSMixer::playOrUpdateSoundFx(effect, emitter, distance);
        return;
    }
    const int volume = distanceVolume(distance);
    auto key = std::make_pair(emitter, effect);
    auto it = emitters_.find(key);
    if (it != emitters_.end()) {
        it->second->gain = (float)volume / 100.0f;
        if (volume == 0) {
            it->second->stop();
            emitters_.erase(it);
        }
        return;
    }
    if (volume == 0 || !this->effect(effect)) {
        return;
    }
    auto src = flat(this->effect(effect), volume);
    src->play();
    emitters_[key] = src;
}

void R4Mixer::playSoundFxAtDistance(int effect, float distance) {
    if (!context_) {
        RSMixer::playSoundFxAtDistance(effect, distance);
        return;
    }
    const int volume = distanceVolume(distance);
    if (volume == 0 || !this->effect(effect)) {
        return;
    }
    auto src = flat(this->effect(effect), volume);
    src->play();
    oneShots_.push_back(src);
}

int R4Mixer::playSoundFx(MemMusic *fx, int volume) {
    if (!context_) {
        return RSMixer::playSoundFx(fx, volume);
    }
    const std::shared_ptr<r4::audio::Sound> &sound = this->effect(effectIndex(fx));
    if (!sound) {
        return -1;
    }
    for (int c = 0; c < 5; c++) {
        if (!fxChannels_[c] || !fxChannels_[c]->isPlaying()) {
            fxChannels_[c] = flat(sound, volume);
            fxChannels_[c]->play();
            return c;
        }
    }
    return -1;
}

void R4Mixer::setSoundFxVolume(int fxChannel, int volume) {
    if (!context_) {
        RSMixer::setSoundFxVolume(fxChannel, volume);
        return;
    }
    if (fxChannel >= 0 && fxChannel < 5 && fxChannels_[fxChannel]) {
        fxChannels_[fxChannel]->gain = (float)volume / 100.0f;
    }
}

void R4Mixer::stopSoundFx(int fxChannel) {
    if (!context_) {
        RSMixer::stopSoundFx(fxChannel);
        return;
    }
    if (fxChannel >= 0 && fxChannel < 5 && fxChannels_[fxChannel]) {
        fxChannels_[fxChannel]->stop();
        fxChannels_[fxChannel].reset();
    }
}

bool R4Mixer::isSoundFxPlaying(int fxChannel) {
    if (!context_) {
        return RSMixer::isSoundFxPlaying(fxChannel);
    }
    return fxChannel >= 0 && fxChannel < 5 && fxChannels_[fxChannel] && fxChannels_[fxChannel]->isPlaying();
}

// ---- the VOC of the channels: voices, radio, the engine of the player, at the listener ----

int R4Mixer::freeChannel() const {
    for (int c = 0; c < kChannels; c++) {
        auto it = channels_.find(c);
        if (it == channels_.end() || !it->second.source || (!it->second.source->isPlaying() && it->second.loopsLeft <= 0)) {
            return c;
        }
    }
    return -1;
}

void R4Mixer::playChannel(int channel, const std::shared_ptr<r4::audio::Sound> &sound, int loops) {
    Channel &c = channels_[channel];
    if (c.source) {
        c.source->stop();
    }
    c.source = context_->createSource(sound);
    c.source->loop = loops < 0;
    c.source->gain = (float)c.volume / (float)MIX_MAX_VOLUME;
    c.loopsLeft = std::max(0, loops);
    c.source->play();
    lastChannel_ = channel;
}

void R4Mixer::playSoundVoc(uint8_t *data, size_t vocSize) {
    if (!context_) {
        RSMixer::playSoundVoc(data, vocSize);
        return;
    }
    std::shared_ptr<r4::audio::Sound> sound = decodedVoc(data, vocSize);
    const int c = freeChannel();
    if (!sound || c < 0) {
        return;
    }
    channels_[c].volume = MIX_MAX_VOLUME;
    playChannel(c, sound, 0);
}

void R4Mixer::playSoundVoc(uint8_t *data, size_t vocSize, int channel, int loop) {
    if (!context_) {
        RSMixer::playSoundVoc(data, vocSize, channel, loop);
        return;
    }
    std::shared_ptr<r4::audio::Sound> sound = decodedVoc(data, vocSize);
    if (!sound) {
        return;
    }
    playChannel(channel < 0 ? std::max(0, freeChannel()) : channel, sound, loop);
}

void R4Mixer::playOrUpdateSoundVoc(uint8_t *data, size_t vocSize, const void *emitter, float distance) {
    if (!context_) {
        RSMixer::playOrUpdateSoundVoc(data, vocSize, emitter, distance);
        return;
    }
    const int volume = distanceVolume(distance);
    // no effect number: one digitized sound for each emitter
    auto key = std::make_pair(emitter, kVocEffect);
    auto it = emitters_.find(key);
    if (it != emitters_.end()) {
        it->second->gain = (float)volume / 100.0f;
        if (volume == 0) {
            it->second->stop();
            emitters_.erase(it);
        }
        return;
    }
    std::shared_ptr<r4::audio::Sound> sound = vocSound(data, vocSize);
    if (volume == 0 || !sound) {
        return;
    }
    auto src = flat(sound, volume);
    src->play();
    emitters_[key] = src;
}

void R4Mixer::playSoundVocAtDistance(uint8_t *data, size_t vocSize, float distance) {
    if (!context_) {
        RSMixer::playSoundVocAtDistance(data, vocSize, distance);
        return;
    }
    const int volume = distanceVolume(distance);
    std::shared_ptr<r4::audio::Sound> sound = vocSound(data, vocSize);
    if (volume == 0 || !sound) {
        return;
    }
    auto src = flat(sound, volume);
    src->play();
    oneShots_.push_back(src);
}

void R4Mixer::stopSound() {
    if (!context_) {
        RSMixer::stopSound();
        return;
    }
    for (auto &kv : channels_) {
        if (kv.second.source) {
            kv.second.source->stop();
        }
        kv.second.loopsLeft = 0;
    }
}

void R4Mixer::stopSound(int chanl) {
    if (!context_) {
        RSMixer::stopSound(chanl);
        return;
    }
    auto it = channels_.find(chanl);
    if (it != channels_.end() && it->second.source) {
        it->second.source->stop();
        it->second.loopsLeft = 0;
    }
}

bool R4Mixer::isSoundPlaying() {
    if (!context_) {
        return RSMixer::isSoundPlaying();
    }
    return isSoundPlaying(lastChannel_);
}

bool R4Mixer::isSoundPlaying(int chanl) {
    if (!context_) {
        return RSMixer::isSoundPlaying(chanl);
    }
    auto it = channels_.find(chanl);
    return it != channels_.end() && it->second.source && (it->second.source->isPlaying() || it->second.loopsLeft > 0);
}

void R4Mixer::setVolume(int volume, int channel) {
    if (!context_ || channel == -1) {
        RSMixer::setVolume(volume, channel);
        return;
    }
    Channel &c = channels_[channel];
    c.volume = std::max(0, std::min(MIX_MAX_VOLUME, volume));
    if (c.source) {
        c.source->gain = (float)c.volume / (float)MIX_MAX_VOLUME;
    }
}
