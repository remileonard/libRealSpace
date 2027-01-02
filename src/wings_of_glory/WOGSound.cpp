//
//  WOGSound.cpp
//  libRealSpace
//

#include "WOGSound.h"

// DigitalSfx_LoadFromPak_699F8 : 32 octets d'en-tête, puis les échantillons
static const size_t DIGITAL_HEADER_SIZE = 32;
static const uint32_t DIGITAL_RATE = 11025;
// en-tête VOC (version 1.20 pour le bloc 9) et bloc 9 : fréquence, 8 bits, mono, codec 0 (non signé)
static const size_t VOC_HEADER_SIZE = 26;
static const size_t VOC_BLOCK9_HEADER_SIZE = 12;

WOGSound::~WOGSound() {
    for (uint8_t *voc : this->vocs) {
        delete[] voc;
    }
}

MemSound *WOGSound::makeVoc(const uint8_t *entry, size_t size, size_t index) {
    ByteStream stream((uint8_t *)entry, size);
    uint32_t samples = stream.ReadUInt32LE();
    uint32_t rate = stream.ReadUShort();
    if (samples > size - DIGITAL_HEADER_SIZE) {
        samples = (uint32_t)(size - DIGITAL_HEADER_SIZE);
    }
    if (rate == 0) {
        rate = DIGITAL_RATE;
    }
    size_t blockLength = VOC_BLOCK9_HEADER_SIZE + samples;
    size_t vocSize = VOC_HEADER_SIZE + 4 + blockLength + 1;
    uint8_t *voc = new uint8_t[vocSize];
    memcpy(voc, "Creative Voice File\x1A", 20);
    voc[20] = (uint8_t)VOC_HEADER_SIZE;
    voc[21] = 0;
    voc[22] = 0x14;
    voc[23] = 0x01;
    voc[24] = 0x1F;
    voc[25] = 0x11;
    uint8_t *block = voc + VOC_HEADER_SIZE;
    block[0] = 9;
    block[1] = (uint8_t)(blockLength & 0xFF);
    block[2] = (uint8_t)((blockLength >> 8) & 0xFF);
    block[3] = (uint8_t)((blockLength >> 16) & 0xFF);
    uint8_t *format = block + 4;
    format[0] = (uint8_t)(rate & 0xFF);
    format[1] = (uint8_t)((rate >> 8) & 0xFF);
    format[2] = 0;
    format[3] = 0;
    format[4] = 8;
    format[5] = 1;
    format[6] = 0;
    format[7] = 0;
    format[8] = 0;
    format[9] = 0;
    format[10] = 0;
    format[11] = 0;
    uint8_t *pcm = format + VOC_BLOCK9_HEADER_SIZE;
    // échantillons signés du jeu, non signés en VOC
    stream.Set((uint8_t *)entry, size);
    stream.MoveForward(DIGITAL_HEADER_SIZE);
    for (uint32_t i = 0; i < samples; i++) {
        pcm[i] = stream.ReadByte() ^ 0x80;
    }
    voc[vocSize - 1] = 0;
    MemSound *sound = new MemSound();
    sound->data = voc;
    sound->size = vocSize;
    sound->id = (uint8_t)index;
    return sound;
}

void WOGSound::addLoop(const uint8_t *entry, size_t size, size_t index) {
    ByteStream stream((uint8_t *)entry, size);
    stream.MoveForward(8);
    uint32_t start = stream.ReadUInt32LE();
    uint32_t length = stream.ReadUInt32LE();
    if (length == 0 || DIGITAL_HEADER_SIZE + start + length > size) {
        return;
    }
    std::vector<uint8_t> loop(entry, entry + DIGITAL_HEADER_SIZE);
    const uint8_t *samples = entry + DIGITAL_HEADER_SIZE + start;
    loop.insert(loop.end(), samples, samples + length);
    for (size_t i = 0; i < sizeof(length); i++) {
        loop[i] = (uint8_t)((length >> (8 * i)) & 0xFF);
    }
    MemSound *sound = this->makeVoc(loop.data(), loop.size(), index);
    this->vocs.push_back(sound->data);
    this->loops[index] = sound;
    printf("WOGSound: son %zu, partie repetee %u a %u\n", index, start, start + length);
}

void WOGSound::init() {
    if (this->wog_initialized) {
        return;
    }
    this->wog_initialized = true;
    AssetManager &assets = AssetManager::getInstance();
    TreEntry *tre = assets.GetEntryByName(assets.sound_root_path + "DIGITAL.PAK");
    if (tre == nullptr) {
        printf("WOGSound: %sDIGITAL.PAK absent\n", assets.sound_root_path.c_str());
        return;
    }
    PakArchive *pak = new PakArchive();
    pak->InitFromRAM("DIGITAL.PAK", tre->data, tre->size);
    for (size_t i = 0; i < pak->GetNumEntries(); i++) {
        PakEntry *entry = pak->GetEntry(i);
        if (entry == nullptr || entry->size <= DIGITAL_HEADER_SIZE) {
            this->sounds.push_back(nullptr);
            continue;
        }
        MemSound *sound = this->makeVoc(entry->data, entry->size, i);
        this->vocs.push_back(sound->data);
        this->sounds.push_back(sound);
        this->addLoop(entry->data, entry->size, i);
        printf("WOGSound: son %zu, %zu octets\n", i, entry->size - DIGITAL_HEADER_SIZE);
    }
    delete pak;
    this->initEffects();
}

MemSound *WOGSound::digital(size_t n) {
    if (n >= this->sounds.size()) {
        return nullptr;
    }
    return this->sounds[n];
}

MemSound *WOGSound::digitalLoop(size_t n) {
    auto found = this->loops.find(n);
    if (found == this->loops.end()) {
        return nullptr;
    }
    return found->second;
}

WOGSound::DigitalEffect WOGSound::explosionEffect(int16_t size) {
    if (size >= 200) {
        return EXPLOSION_LARGE;
    }
    if (size >= 45) {
        return EXPLOSION_MEDIUM;
    }
    return EXPLOSION_SMALL;
}

// Effets de libRealSpace associés aux sons de DIGITAL.PAK (WOG_SON.md § 4). Les explosions de destruction sont jouées par
// WOGMission::onActorDestroyed (taille de l'explosion) ; l'écrasement, la Lewis, la structure et le roulage par WOGPlane ;
// aucune séquence XMIDI.
void WOGSound::initEffects() {
    this->addEffect(SoundEffectIds::GUN_FIRE, GUN_SYNCHRONIZED);
    this->addEffect(SoundEffectIds::TOUCH_DOWN, TOUCH_DOWN);
    this->addEffect(SoundEffectIds::GUN_IMPACT_1, OBJECT_HIT);
    this->addEffect(SoundEffectIds::PLAYER_HIT, PLANE_HIT);
    this->addEffect(SoundEffectIds::ENGINE_START_MIL, ENGINE_START);
    this->addEffect(SoundEffectIds::ENGINE_START_AFB, ENGINE_START);
    this->addEffect(SoundEffectIds::ENGINE_SHUT_DOWN, ENGINE_STOP);
    this->addEffect(SoundEffectIds::ENGINE_MIL_SHUT_DOWN, ENGINE_STOP);
    this->addEffect(SoundEffectIds::ENGINE_AFB_SHUT_DOWN, ENGINE_STOP);
    printf("WOGSound: %zu sons, %zu effets associes\n", this->sounds.size(), this->effects.size());
}
