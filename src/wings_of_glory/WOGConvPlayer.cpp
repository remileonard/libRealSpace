//
//  WOGConvPlayer.cpp
//  libRealSpace

#include "WOGConvPlayer.h"
#include "WOGConvAssetManager.h"
#include "WOGConvData.h"
#include "WOGState.h"

WOGConvPlayer::WOGConvPlayer() {
}

WOGConvPlayer::~WOGConvPlayer() {
}

void WOGConvPlayer::SetArchive(PakEntry *convPakEntry) {
    if (convPakEntry->size == 0) {
        Game->log("Conversation entry is empty: Unable to load it.\n");
        stop();
        return;
    }
    if (this->conversation_frames.size() > 0) {
        for (auto frame : this->conversation_frames) {
            delete frame;
        }
        this->conversation_frames.clear();
        this->conversation_frames.shrink_to_fit();
    }
    this->closing = false;
    this->shortest_times.clear();
    WOGConvData script(convPakEntry->data, convPakEntry->size, this->conversationID);
    script.parse();
    this->buildFrames(script.records(), ConvFormat::Floppy);
    this->loadSpeech();
    initialized = true;
}

uint32_t WOGConvPlayer::ticksToMs(uint32_t ticks) {
    return ticks * 1000 / TICKS_PER_SECOND;
}

// Conv::play, réplique sans voix : une bouche par image, une durée minimale, puis quelques images bouche fermée sauf si le
// texte continue
uint32_t WOGConvPlayer::closeUpTicks(const ConvRecord &record, const std::string &lip_text) {
    uint32_t shortest = record.op == CONV_CLOSEUP ? CLOSEUP_TICKS : CONTINUATION_TICKS;
    uint32_t ticks = (std::max)(countMouths(lip_text) * FACE_IMAGE_TICKS, shortest);
    if (record.value == WOGConvData::TEXT_CONTINUES) {
        return ticks;
    }
    return ticks + (lip_text.empty() ? AFTER_EMPTY_TICKS : AFTER_TEXT_TICKS);
}

uint32_t WOGConvPlayer::showTextTicks(const ConvRecord &record) {
    if (record.text.empty() || record.color == COLOR_OF_FONT) {
        return SHOW_NOISE_TICKS;
    }
    return SHOW_TEXT_TICKS;
}

// durées de Conv::play ; un SHOW_TEXT derrière un gros plan garde sa propre couleur
void WOGConvPlayer::pushFrame(ConvFrame *frame, const std::vector<ConvRecord> &records, const ConvRecord &record) {
    if (record.op == CONV_GROUP_SHOT) {
        frame->duration = record.value;
    } else if (record.op == CONV_SHOW_TEXT) {
        frame->textColor = record.color;
        frame->duration = ticksToMs(showTextTicks(record));
    } else {
        frame->duration = ticksToMs(closeUpTicks(record, frame->lip_text));
        this->shortest_times[frame] = ticksToMs(record.op == CONV_CLOSEUP ? CLOSEUP_TICKS : CONTINUATION_TICKS);
    }
    SCConvPlayer::pushFrame(frame, records, record);
}

// son fini avant la durée minimale de la réplique : le texte reste jusque-là
void WOGConvPlayer::keepShortVoice(void) {
    ConvFrame *frame = this->current_frame;
    auto shortest = this->shortest_times.find(frame);
    if (frame->sound_file_name == nullptr || shortest == this->shortest_times.end() || !WOGState::getInstance().isTextOn()) {
        return;
    }
    if (Mixer.isSoundPlaying(VOICE_CHANNEL)) {
        return;
    }
    this->removeVoice();
    frame->lip_text.clear();
    frame->duration = shortest->second;
}

void WOGConvPlayer::holdLastImage(void) {
    this->closing = true;
    this->closing_start = SDL_GetTicks();
    this->current_frame->lip_text.clear();
    this->current_frame->SetExpired(false);
    printf("CONV %d: derniere image gardee %u ms\n", this->conversationID, ticksToMs(END_TICKS));
}

void WOGConvPlayer::CheckFrameExpired(void) {
    if (this->closing) {
        this->current_frame->SetExpired(SDL_GetTicks() - this->closing_start >= ticksToMs(END_TICKS));
        return;
    }
    this->keepShortVoice();
    SCConvPlayer::CheckFrameExpired();
    if (this->current_frame->IsExpired() && this->conversation_frames.size() == 1) {
        this->holdLastImage();
    }
}

void WOGConvPlayer::loadSpeech(void) {
    this->speech.release();
    this->played_voice = -1;
    TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\NOISE\\CDCONVNS.PAK");
    if (file == nullptr) {
        printf("CONV %d: CDCONVNS.PAK absent, conversation sans voix\n", this->conversationID);
        return;
    }
    PakArchive noises;
    noises.InitFromRAM("CDCONVNS.PAK", file->data, file->size);
    PakEntry *bank = noises.GetEntry(this->conversationID);
    this->speech.InitFromRAM("", bank->data, bank->size);
    noises.release();
    printf("CONV %d: %zu sons dans CDCONVNS.PAK\n", this->conversationID, this->speech.GetNumEntries());
}

void WOGConvPlayer::removeVoice(void) {
    delete this->current_frame->sound_file_name;
    this->current_frame->sound_file_name = nullptr;
}

// Conv::play : le son de la réplique, dont sound_file_name porte le rang ; la réplique dure le temps du son
void WOGConvPlayer::startVoice(void) {
    ConvFrame *frame = this->current_frame;
    if (frame->sound_file_name == nullptr) {
        return;
    }
    if (!WOGState::getInstance().isSpeechOn()) {
        this->removeVoice();
        return;
    }
    int rank = std::stoi(*frame->sound_file_name);
    if (rank == this->played_voice) {
        printf("CONV %d: suite du texte de la voix %d\n", this->conversationID, rank);
        this->removeVoice();
        frame->lip_text.clear();
        frame->duration = SAME_VOICE_DURATION;
        frame->SetExpired(!WOGState::getInstance().isTextOn());
        return;
    }
    if (rank >= (int)this->speech.GetNumEntries() || this->speech.GetEntry(rank)->size <= SOUND_HEADER_SIZE) {
        printf("CONV %d: pas de son %d, replique sans voix\n", this->conversationID, rank);
        this->removeVoice();
        return;
    }
    PakEntry *entry = this->speech.GetEntry(rank);
    bool noise = frame->mode == ConvFrame::CONV_SHOW_TEXT && frame->textColor == COLOR_OF_FONT;
    MemSound *sound = RSSound::instance().makeVoc(entry->data, entry->size, 0);
    Mixer.playSoundVoc(sound->data, sound->size, noise ? NOISE_CHANNEL : VOICE_CHANNEL);
    delete[] sound->data;
    delete sound;
    this->played_voice = rank;
    printf("CONV %d: voix %d, %zu octets%s\n", this->conversationID, rank, entry->size, noise ? ", bruit de fond" : "");
    if (noise) {
        frame->SetExpired(true);
        return;
    }
    // la bouche suit une phrase fixe, redite jusqu'à la fin du son
    std::string lips;
    while (lips.size() < entry->size / SOUND_BYTES_PER_LETTER) {
        lips += SPEECH_LIPS;
    }
    frame->lip_text = lips;
}

void WOGConvPlayer::DrawText(void) {
    if (!WOGState::getInstance().isTextOn() && this->current_frame->sound_file_name != nullptr) {
        return;
    }
    SCConvPlayer::DrawText();
}

// ShapeFont::draw : toute la lettre prend la couleur du script
void WOGConvPlayer::drawTextLine(const std::string &line, int y) {
    uint8_t color = this->current_frame->textColor == COLOR_OF_FONT ? 0 : this->current_frame->textColor;
    for (char c : line) {
        RLEShape *shape = this->font->GetShapeForChar(c);
        if (shape != nullptr) {
            shape->SetColorReplacement(color);
        }
    }
    Point2D origin;
    origin.x = 0;
    origin.y = y;
    VGA.getFrameBuffer()->printText(this->font, &origin, (char *)line.c_str(), 0, 0, static_cast<uint32_t>(line.size()), 2, 0, TEXT_JUSTIFY_CENTER, 320);
    for (char c : line) {
        RLEShape *shape = this->font->GetShapeForChar(c);
        if (shape != nullptr) {
            shape->SetColorReplacement(0);
        }
    }
}

uint32_t WOGConvPlayer::faceImages(uint32_t elapsed) {
    return static_cast<uint32_t>(static_cast<uint64_t>(elapsed) * FACE_IMAGES_PER_SECOND / 1000);
}

// Un plan d'ensemble avec texte (GROUP_SHOT, lieu et date) ajoute la palette « normal » des figures ; les plans
// GROUP_SHOT_WWI, sans texte dans CONV.PAK, gardent celle du décor.
void WOGConvPlayer::applyGroupPalette(void) {
    if (this->current_frame->mode == ConvFrame::CONV_SHOW_TEXT) {
        PakEntry *normal = this->convPals.GetEntry(ConvAssetManager::getInstance().GetFigurePaletteID("normal"));
        ByteStream reader;
        reader.Set(normal->data, normal->size);
        this->palette.ReadPatch(&reader);
    }
    VGA.setPalette(&this->palette);
}

void WOGConvPlayer::drawFaceImage(int image) {
    ConvFrame *frame = this->current_frame;
    RLEShape *shape = frame->face->appearances->GetShape(image + 1);
    if (shape == nullptr) {
        return;
    }
    Point2D saved = shape->position;
    Point2D position;
    position.x = frame->face_position.x - shape->GetLeft();
    position.y = frame->face_position.y + CONV_TOP_BAR_HEIGHT + 1 - shape->GetTop();
    shape->SetPosition(&position);
    VGA.getFrameBuffer()->drawShape(shape);
    shape->SetPosition(&saved);
}

// Face::render : tête, expression ou yeux fermés, bouche. La bouche reçue est numérotée pour les visages de Strike
// Commander, une image plus loin que dans Wings of Glory.
void WOGConvPlayer::drawCloseUpFace(int mouth) {
    ConvFrame *frame = this->current_frame;
    this->drawFaceImage(0);
    int expression = frame->face_expression;
    if (this->blinking && expression <= FACE_LAST_BLINKING_EXPRESSION) {
        expression = FACE_BLINK_IMAGE;
    }
    if (expression != 0 && expression != 255) {
        this->drawFaceImage(expression);
    }
    if (mouth > 0) {
        this->drawFaceImage(mouth - 1);
    }
}
