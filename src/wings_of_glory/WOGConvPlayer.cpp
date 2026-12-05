//
//  WOGConvPlayer.cpp
//  libRealSpace
//
//  Conversations de Wings of Glory (Conv_PlayScript_14F62, README.md § 5, IMPL_WOG_DEROULEMENT.md).
//
#include "WOGConvPlayer.h"
#include "WOGConvAssetManager.h"

WOGConvPlayer::WOGConvPlayer() {
}

WOGConvPlayer::~WOGConvPlayer() {
}

bool WOGConvPlayer::readByte(uint8_t &value) {
    if (this->pos + 1 > this->script_size) {
        return false;
    }
    value = this->script[this->pos];
    this->pos += 1;
    return true;
}

bool WOGConvPlayer::readWord(uint16_t &value) {
    if (this->pos + 2 > this->script_size) {
        return false;
    }
    value = (uint16_t)(this->script[this->pos] | (this->script[this->pos + 1] << 8));
    this->pos += 2;
    return true;
}

bool WOGConvPlayer::readSignedWord(int16_t &value) {
    uint16_t word = 0;
    if (!this->readWord(word)) {
        return false;
    }
    value = (int16_t)word;
    return true;
}

// ConvRec_ReadName_18AAF : nom sur 9 octets, terminé par 0.
bool WOGConvPlayer::readName(std::string &value) {
    if (this->pos + 9 > this->script_size) {
        return false;
    }
    value.clear();
    for (size_t i = 0; i < 9 && this->script[this->pos + i] != 0; i++) {
        value.push_back((char)this->script[this->pos + i]);
    }
    this->pos += 9;
    return true;
}

// Texte terminé par 0 (CP437), sans numéro de voix après lui.
bool WOGConvPlayer::readText(ConvRecord &record) {
    record.text.clear();
    while (this->pos < this->script_size) {
        uint8_t c = this->script[this->pos];
        this->pos++;
        if (c == 0) {
            return true;
        }
        record.text.push_back((char)c);
    }
    return false;
}

// GROUP_SHOT_ADD_CHARACTER (1) qui suivent un plan de groupe (cmp byte ptr es:[bx], 1) : figure (9), x, y
// (ConvRec_ReadFigure_18C04). Derrière GROUP_SHOT_WWI, la figure est une entrée de WWISHPS.PAK.
bool WOGConvPlayer::readFigures(bool wwi) {
    WOGConvAssetManager &assets = static_cast<WOGConvAssetManager &>(ConvAssetManager::getInstance());
    while (this->pos < this->script_size && this->script[this->pos] == CONV_GROUP_SHOT_ADD_CHARACTER) {
        ConvRecord figure;
        figure.offset = this->pos;
        figure.op = CONV_GROUP_SHOT_ADD_CHARACTER;
        figure.level = 1;
        this->pos++;
        if (!this->readName(figure.name) || !this->readSignedWord(figure.x) || !this->readSignedWord(figure.y)) {
            return false;
        }
        if (wwi) {
            figure.name = assets.addWWIFigure(figure.name);
        }
        this->records.push_back(figure);
    }
    return true;
}

// GROUP_SHOT (0) et GROUP_SHOT_WWI (18) : décor (9), puis les GROUP_SHOT_ADD_CHARACTER qui suivent. Les SHOW_TEXT qui
// viennent ensuite sont, dans le jeu, des commandes de premier niveau dessinées sur ce plan ; ils sont rattachés ici au
// plan (niveau 1), comme le fait PSConvPlayer, pour que SCConvPlayer::buildGroupShot garde le décor et leur couleur
// (un SHOW_TEXT de premier niveau prend la couleur du plan précédent, ConvFrame::copyCloseUp).
bool WOGConvPlayer::readGroupShot(size_t at, bool wwi) {
    ConvRecord shot;
    shot.offset = at;
    shot.op = CONV_GROUP_SHOT;
    shot.level = 0;
    if (!this->readName(shot.background)) {
        return false;
    }
    this->records.push_back(shot);
    if (!this->readFigures(wwi)) {
        return false;
    }
    while (this->pos < this->script_size && this->script[this->pos] == CONV_SHOW_TEXT) {
        size_t sub = this->pos;
        this->pos++;
        if (!this->readShowText(sub)) {
            return false;
        }
        this->records.back().level = 1;
    }
    return true;
}

// CLOSEUP (3) : visage (9), image (1), décor (9), x, y, texte, couleur (1) (ConvRec_ReadCloseup_18AD6) ; puis les
// CLOSEUP_SAME (19) et CLOSEUP_CONTINUATION (4) qui suivent, texte seul.
bool WOGConvPlayer::readCloseUp(size_t at) {
    ConvRecord line;
    line.offset = at;
    line.op = CONV_CLOSEUP;
    line.level = 0;
    if (!this->readName(line.name) || !this->readByte(line.baseFrame) || !this->readName(line.background) || !this->readSignedWord(line.x) || !this->readSignedWord(line.y) || !this->readText(line) || !this->readByte(line.color)) {
        return false;
    }
    this->records.push_back(line);
    while (this->pos < this->script_size && (this->script[this->pos] == WOG_CONV_CLOSEUP_SAME || this->script[this->pos] == CONV_CLOSEUP_CONTINUATION)) {
        ConvRecord sentence;
        sentence.offset = this->pos;
        sentence.op = CONV_CLOSEUP_CONTINUATION;
        sentence.level = 1;
        sentence.color = line.color;
        this->pos++;
        if (!this->readText(sentence)) {
            return false;
        }
        this->records.push_back(sentence);
    }
    return true;
}

// SHOW_TEXT (10) : couleur (1), texte (ConvRec_ReadText_18D3D).
bool WOGConvPlayer::readShowText(size_t at) {
    ConvRecord text;
    text.offset = at;
    text.op = CONV_SHOW_TEXT;
    text.level = 0;
    if (!this->readByte(text.color) || !this->readText(text)) {
        return false;
    }
    this->records.push_back(text);
    return true;
}

// JUMP (12) : n (mot, ConvRec_ReadNumber_18DDA) ; le pointeur du script avance de n octets (add [di+4], ax).
bool WOGConvPlayer::readJump(size_t at) {
    uint16_t distance = 0;
    if (!this->readWord(distance)) {
        return false;
    }
    printf("CONV %d: JUMP %d (octet %zu)\n", this->conversationID, distance, at);
    this->pos += distance;
    return true;
}

// Conv_PlayScript_14F62 : la boucle s'arrête quand le pointeur atteint la fin de l'entrée de CONV.PAK. CLOSEUP_SAME (19)
// ou CLOSEUP_CONTINUATION (4) seuls : « CONT or SAME out of place! » ; autre commande : « Got lost while running the
// conversation! ».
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
    this->script = convPakEntry->data;
    this->script_size = convPakEntry->size;
    this->pos = 0;
    this->records.clear();
    bool ok = true;
    while (ok && this->pos < this->script_size) {
        size_t at = this->pos;
        uint8_t op = this->script[this->pos];
        this->pos++;
        switch (op) {
        case CONV_GROUP_SHOT:
            ok = this->readGroupShot(at, false);
            break;
        case WOG_CONV_GROUP_SHOT_WWI:
            ok = this->readGroupShot(at, true);
            break;
        case CONV_CLOSEUP:
            ok = this->readCloseUp(at);
            break;
        case CONV_SHOW_TEXT:
            ok = this->readShowText(at);
            break;
        case WOG_CONV_JUMP:
            ok = this->readJump(at);
            break;
        case CONV_NOP_16:
            break;
        case CONV_CLOSEUP_CONTINUATION:
        case WOG_CONV_CLOSEUP_SAME:
            printf("CONV %d: CONT or SAME out of place! (octet %zu)\n", this->conversationID, at);
            ok = false;
            break;
        default:
            printf("CONV %d: Got lost while running the conversation! commande %d (octet %zu)\n", this->conversationID, op, at);
            ok = false;
            break;
        }
    }
    if (!ok) {
        printf("CONV %d: lecture arretee a l'octet %zu sur %zu\n", this->conversationID, this->pos, this->script_size);
    }
    printf("CONV %d: Wings of Glory, %zu enregistrements\n", this->conversationID, this->records.size());
    this->buildFrames(this->records, ConvFormat::Floppy);
    initialized = true;
}

void WOGConvPlayer::applyGroupPalette(void) {
    VGA.setPalette(&this->palette);
}

// image k du jeu = image k + 1 de l'ensemble de libRealSpace (comme SCConvPlayer : kFaceHead = 1 pour l'image 0)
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

// TalkingHead_Draw_1C860 : image 0 ; puis l'image [+27h] (l'octet « image » du CLOSEUP, TalkingHead_SetBaseFrame_1C84D)
// si elle n'est ni 0 ni -1 ; puis la bouche [+25h] si elle n'est ni 0 ni -1. Pas de coiffure (image 1) ni d'habits
// (image 34), que Strike Commander dessine. Bouche : numéro d'image de la synchronisation des lèvres de SCConvPlayer.
void WOGConvPlayer::drawCloseUpFace(int mouth) {
    ConvFrame *frame = this->current_frame;
    this->drawFaceImage(0);
    if (frame->face_expression != 0 && frame->face_expression != 255) {
        this->drawFaceImage(frame->face_expression);
    }
    if (mouth > 0) {
        this->drawFaceImage(mouth);
    }
}
