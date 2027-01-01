#include "PSConvplayer.h"
#include "PSConvAssetManager.h"
#include "PSStringParser.h"

PSConvPlayer::PSConvPlayer() {
}

PSConvPlayer::~PSConvPlayer() {
    if (!this->speech_banks.empty()) {
        Mixer.stopSound(VOICE_CHANNEL);
    }
    for (auto &bank : this->speech_banks) {
        bank.second->release();
        delete bank.second;
    }
    this->speech.release();
}

void PSConvPlayer::SetArchive(PakEntry *convPakEntry) {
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
    PSConvData script(convPakEntry->data, convPakEntry->size, this->conversationID);
    script.parse();
    this->commanders = script.commanders();
    this->frame_commanders.clear();
    this->voices = script.voices();
    this->frame_voices.clear();
    this->prepareDate();
    std::vector<ConvRecord> records = script.records();
    for (ConvRecord &record : records) {
        if (record.op == CONV_CLOSEUP) {
            record.background = this->briefingBackground(record.background);
        }
    }
    this->buildFrames(records, ConvFormat::Floppy);
    initialized = true;
}

// date de la campagne : « mois jour, 19xx » (STRING.IFF, chunk DATE)
void PSConvPlayer::prepareDate(void) {
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
    PSStringParser strings;
    strings.InitFromRam(entry->data, entry->size);
    this->date = strings.months[PSGameState.getFlag(VAR_MONTH)] + " " + std::to_string(PSGameState.getFlag(VAR_DAY)) + ", 19" + std::to_string(PSGameState.getFlag(VAR_YEAR));
}

bool PSConvPlayer::pilotPresent(int pilot) {
    return PSGameState.getFlag(PSState::pilotStatusVariable(pilot)) == PSState::PILOT_AVAILABLE;
}

// Décors du briefing vus avec les pilotes présents : rang derrière le joueur (br_rpov) et voisin d'un pilote.
std::string PSConvPlayer::briefingBackground(const std::string &name) {
    std::string background = name;
    if (name == "br_rpov") {
        std::string seated;
        if (this->pilotPresent(PSState::PILOT_JOCKO)) {
            seated += "j";
        }
        if (this->pilotPresent(PSState::PILOT_SQUINTS)) {
            seated += "sq";
        }
        if (this->pilotPresent(PSState::PILOT_SLICK)) {
            seated += "s";
        }
        if (!seated.empty()) {
            background = "br_" + seated;
        }
    } else if (name == "br_jest" && this->pilotPresent(PSState::PILOT_PANCAKE)) {
        background = "br_jnp";
    } else if (name == "br_noodl" && this->pilotPresent(PSState::PILOT_REG)) {
        background = "br_nnr";
    } else if (name == "br_slick" && this->pilotPresent(PSState::PILOT_SQUINTS)) {
        background = "br_snsq";
    }
    if (background != name) {
        printf("CONV %d: decor %s remplace par %s (pilotes presents)\n", this->conversationID, name.c_str(), background.c_str());
    }
    return background;
}

void PSConvPlayer::applyGroupPalette(void) {
    if (this->current_frame->figure_palette >= 0) {
        PakEntry *figure = convPals.GetEntry(this->current_frame->figure_palette);
        ByteStream reader(figure->data, figure->size);
        this->palette.ReadPatch(&reader);
    }
    VGA.setPalette(&this->palette);
}

void PSConvPlayer::pushFrame(ConvFrame *frame, const std::vector<ConvRecord> &records, const ConvRecord &record) {
    if (record.op == CONV_CLOSEUP) {
        frame->duration = frame->lip_text.empty() ? CLOSEUP_HOLD : frame->duration - SC_CLOSEUP_HOLD + CLOSEUP_HOLD;
    }
    if (frame->group_scene && frame->figure_palette >= 0) {
        frame->textColor = FUNERAL_TEXT_COLOR;
    }
    SCConvPlayer::pushFrame(frame, records, record);
    auto voice = this->voices.find(record.offset);
    if (voice != this->voices.end()) {
        this->frame_voices[frame] = voice->second;
    }
    auto found = this->commanders.find(record.offset);
    if (found != this->commanders.end()) {
        this->frame_commanders[frame] = found->second;
    }
}

// image placée dans la scène, comme un élément de décor
void PSConvPlayer::drawSceneImage(RLEShape *shape, Point2D anchor) {
    if (shape == nullptr) {
        return;
    }
    Point2D saved = shape->position;
    Point2D position;
    position.x = anchor.x - shape->GetLeft();
    position.y = anchor.y + CONV_TOP_BAR_HEIGHT + 1 - shape->GetTop();
    shape->SetPosition(&position);
    VGA.getFrameBuffer()->drawShape(shape);
    shape->SetPosition(&saved);
}

// PointerLayer_Draw_62EF2 : la baguette (PointerLayer_DrawStick_630DA), l'image 0, puis l'image courante. Scène à 10
// images par seconde (LayerGroup_Construct_66650) : l'image courante avance d'une étape toutes les 6 tics
// (PointerLayer_Advance_62F57) et reste sur la dernière.
void PSConvPlayer::drawCommander(const PSConvData::Commander &commander) {
    std::vector<Point2D> &hand_points = static_cast<PSConvAssetManager &>(ConvAssetManager::getInstance()).pointer.hand_points;
    CharFigure *figure = ConvAssetManager::getInstance().GetFigure(PSGameState.getFlag(2128) != 0 ? "yucmndr" : "commndr");
    if (figure == nullptr || figure->appearances == nullptr) {
        return;
    }
    uint32_t ticks = (SDL_GetTicks() - this->current_frame->creationTime) * 60 / 1000;
    size_t last = commander.images.size() - 1;
    size_t step = (std::min)((size_t)(ticks / 6), last);
    uint16_t image = commander.images[step];
    int top = CONV_TOP_BAR_HEIGHT + 1;
    if (image < hand_points.size() && commander.images[last] < hand_points.size()) {
        Point2D hand = hand_points[image];
        Point2D last_hand = hand_points[commander.images[last]];
        int end_x = commander.x;
        int end_y = commander.y;
        if (step != last) {
            end_x = hand.x - std::abs(last_hand.x - commander.x);
            end_y = hand.y - std::abs(last_hand.y - commander.y);
        }
        VGA.getFrameBuffer()->line(hand.x, hand.y + top, end_x, end_y + top, 15);
    }
    // image n du jeu = entrée n + image_offset du jeu d'images (entrée 0 vide quand il porte une palette)
    Point2D origin = {
        0,
        0
    };
    this->drawSceneImage(figure->appearances->GetShape(figure->image_offset), origin);
    this->drawSceneImage(figure->appearances->GetShape(image + figure->image_offset), origin);
}

// BackedLoop : par-dessus l'image 0 du figurant, ses images suivantes en boucle, 10 par seconde
void PSConvPlayer::drawFigures(void) {
    ConvFrame *frame = this->current_frame;
    uint32_t step = (SDL_GetTicks() - frame->creationTime) / 100;
    for (size_t i = 0; i < frame->participants.size(); i++) {
        CharFigure *figure = frame->participants[i];
        int images = (int)figure->appearances->GetNumImages() - figure->image_offset;
        if (images > 1) {
            int image = 1 + (int)(step % (uint32_t)(images - 1));
            this->drawSceneImage(figure->appearances->GetShape(image + figure->image_offset), frame->participant_positions[i]);
        }
    }
}

void PSConvPlayer::drawBlackBars(void) {
    for (size_t i = 0; i < CONV_TOP_BAR_HEIGHT + 1; i++) {
        VGA.getFrameBuffer()->fillLineColor(i, 0x00);
    }
    for (size_t i = 0; i < CONV_BOTTOM_BAR_HEIGHT; i++) {
        VGA.getFrameBuffer()->fillLineColor(199 - i, 0x00);
    }
}

bool PSConvPlayer::showsDate(void) {
    static const std::vector<std::string> dated_backgrounds = {
        "m_brief",
        "m_brief3",
        "co_room"
    };
    for (const std::string &name : dated_backgrounds) {
        if (this->current_frame->bgLayers == &ConvAssetManager::getInstance().GetBackGround(name)->layers) {
            return true;
        }
    }
    return false;
}

// TextActor en (0, 10) : à gauche dans la bande noire du haut, de la couleur de la réplique
void PSConvPlayer::drawDate(void) {
    Point2D origin = {
        0,
        10
    };
    VGA.getFrameBuffer()->printText(this->font, &origin, (char *)this->date.c_str(), this->current_frame->textColor, 0, (uint32_t)this->date.size(), 2, 0);
}

void PSConvPlayer::drawGroupScene(void) {
    SCConvPlayer::drawGroupScene();
    this->drawFigures();
    auto found = this->frame_commanders.find(this->current_frame);
    if (found != this->frame_commanders.end()) {
        this->drawCommander(found->second);
    }
    this->drawBlackBars();
    if (this->showsDate()) {
        this->drawDate();
    }
}

// Face::paint : image ajoutée après les habits quand le joueur est promu
void PSConvPlayer::drawCloseUpFace(int mouth) {
    SCConvPlayer::drawCloseUpFace(mouth);
    ConvFrame *frame = this->current_frame;
    if (frame->face->name == "air" && PSGameState.getFlag(PSState::FLAG_PLAYER_PROMOTED) != 0) {
        this->drawSceneImage(frame->face->appearances->GetShape(PROMOTED_IMAGE), frame->face_position);
    }
}

// checkEscape : la touche Espace passe à la réplique suivante, comme le clic
void PSConvPlayer::CheckFrameExpired(void) {
    if (Game->getKeyboard()->isActionJustPressed(InputAction::KEY_SPACE)) {
        this->current_frame->SetExpired(true);
        Mixer.stopSound(VOICE_CHANNEL);
        return;
    }
    SCConvPlayer::CheckFrameExpired();
}

// Voix de STRTSPCH.PAK ; le texte reste affiché. Un gros plan dure le temps de sa voix (sound_file_name posé), une
// scène de groupe garde ses 4 secondes.
void PSConvPlayer::startVoice(void) {
    auto found = this->frame_voices.find(this->current_frame);
    if (found == this->frame_voices.end()) {
        return;
    }
    const PSConvData::Voice &voice = found->second;
    if (this->speech.GetNumEntries() == 0) {
        TreEntry *file = Assets.GetEntryByName(Assets.gameflow_root_path + "STRTSPCH.PAK");
        this->speech.InitFromRAM("STRTSPCH.PAK", file->data, file->size);
    }
    if (this->speech_banks.count(voice.bank) == 0) {
        PakEntry *bank = this->speech.GetEntry(voice.bank);
        PakArchive *archive = new PakArchive();
        archive->InitFromRAM("", bank->data, bank->size);
        this->speech_banks[voice.bank] = archive;
    }
    PakEntry *sound = this->speech_banks[voice.bank]->GetEntry(voice.rank);
    Mixer.playSoundVoc(sound->data, sound->size, VOICE_CHANNEL);
    if (this->current_frame->mode == ConvFrame::CONV_CLOSEUP) {
        this->current_frame->sound_file_name = new std::string("STRTSPCH " + std::to_string(voice.bank) + "/" + std::to_string(voice.rank));
    }
    printf("CONV %d: voix, banque %d, rang %d, %zu octets\n", this->conversationID, voice.bank, voice.rank, sound->size);
}

// $Y : année de la campagne
std::string PSConvPlayer::expandTextCodes(const std::string &raw) {
    std::string text = raw;
    size_t found = text.find("$Y");
    while (found != std::string::npos) {
        text.replace(found, 2, std::to_string(1900 + PSGameState.getFlag(VAR_YEAR)));
        found = text.find("$Y", found);
    }
    return SCConvPlayer::expandTextCodes(text);
}
