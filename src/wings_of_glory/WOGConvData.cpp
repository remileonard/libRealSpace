//
//  WOGConvData.cpp
//  libRealSpace

#include "WOGConvData.h"
#include "WOGConvAssetManager.h"

static const size_t CONV_NAME_SIZE = 9;

WOGConvData::WOGConvData(uint8_t *data, size_t size, int32_t conversationID) : stream(data, size) {
    this->size = size;
    this->conversation = conversationID;
}

const std::vector<ConvRecord> &WOGConvData::records() const {
    return this->recordList;
}

size_t WOGConvData::stopOffset() {
    return this->stream.GetCurrentPosition();
}

bool WOGConvData::enough(size_t count) {
    return this->stream.GetCurrentPosition() + count <= this->size;
}

bool WOGConvData::atCommand(uint8_t op) {
    return this->stream.GetCurrentPosition() < this->size && this->stream.CurrentByte() == op;
}

// nom sur 9 octets, terminé par 0
std::string WOGConvData::readName() {
    std::vector<uint8_t> bytes = this->stream.ReadBytes(CONV_NAME_SIZE);
    std::string value;
    for (uint8_t c : bytes) {
        if (c == 0) {
            break;
        }
        value.push_back((char)c);
    }
    return value;
}

// CLOSEUP, CLOSEUP_CONTINUATION et SHOW_TEXT prennent chacun un son, dans l'ordre ; une réplique sans texte passe le sien
std::string WOGConvData::nextVoice(const std::string &text) {
    int rank = this->next_voice;
    this->next_voice++;
    if (text.empty()) {
        return "";
    }
    return std::to_string(rank);
}

// 1 GROUP_SHOT_ADD_CHARACTER : figure (9), x, y ; les figures de la scène 18 sont celles de la Grande Guerre
bool WOGConvData::readFigures(bool wwi) {
    WOGConvAssetManager &assets = static_cast<WOGConvAssetManager &>(ConvAssetManager::getInstance());
    while (this->atCommand(CONV_GROUP_SHOT_ADD_CHARACTER)) {
        ConvRecord figure;
        figure.offset = this->stream.GetCurrentPosition();
        figure.op = CONV_GROUP_SHOT_ADD_CHARACTER;
        figure.level = 1;
        this->stream.ReadByte();
        if (!this->enough(CONV_NAME_SIZE + 4)) {
            return false;
        }
        figure.name = this->readName();
        figure.x = this->stream.ReadShort();
        figure.y = this->stream.ReadShort();
        if (wwi) {
            figure.name = assets.addWWIFigure(figure.name);
        }
        this->recordList.push_back(figure);
    }
    return true;
}

// 0 et 18 GROUP_SHOT : décor (9), puis les figures et les textes qui suivent
bool WOGConvData::readGroupShot(size_t at, bool wwi) {
    ConvRecord shot;
    shot.offset = at;
    shot.op = CONV_GROUP_SHOT;
    shot.level = 0;
    if (!this->enough(CONV_NAME_SIZE)) {
        return false;
    }
    shot.background = this->readName();
    this->recordList.push_back(shot);
    if (!this->readFigures(wwi)) {
        return false;
    }
    while (this->atCommand(CONV_SHOW_TEXT)) {
        size_t sub = this->stream.GetCurrentPosition();
        this->stream.ReadByte();
        if (!this->readShowText(sub)) {
            return false;
        }
        this->recordList.back().level = 1;
    }
    return true;
}

// 3 CLOSEUP : visage (9), image, décor (9), x, y, texte, couleur ; puis les répliques 4 et 19 de la même personne
bool WOGConvData::readCloseUp(size_t at) {
    ConvRecord line;
    line.offset = at;
    line.op = CONV_CLOSEUP;
    line.level = 0;
    if (!this->enough(CONV_NAME_SIZE + 1 + CONV_NAME_SIZE + 4)) {
        return false;
    }
    line.name = this->readName();
    line.baseFrame = this->stream.ReadByte();
    line.background = this->readName();
    line.x = this->stream.ReadShort();
    line.y = this->stream.ReadShort();
    line.text = this->stream.ReadStringNoSize(this->size - this->stream.GetCurrentPosition());
    if (!this->enough(1)) {
        return false;
    }
    line.color = this->stream.ReadByte();
    line.voice = this->nextVoice(line.text);
    std::string voice = line.voice;
    this->recordList.push_back(line);
    while (this->atCommand(WOG_CONV_CLOSEUP_SAME) || this->atCommand(CONV_CLOSEUP_CONTINUATION)) {
        ConvRecord sentence;
        sentence.offset = this->stream.GetCurrentPosition();
        sentence.op = CONV_CLOSEUP_CONTINUATION;
        sentence.level = 1;
        sentence.color = line.color;
        uint8_t op = this->stream.ReadByte();
        sentence.text = this->stream.ReadStringNoSize(this->size - this->stream.GetCurrentPosition());
        // CLOSEUP_SAME : suite du texte de la réplique précédente, dite par le même son
        if (op == CONV_CLOSEUP_CONTINUATION) {
            voice = this->nextVoice(sentence.text);
        }
        sentence.voice = voice;
        this->recordList.push_back(sentence);
    }
    return true;
}

// 10 SHOW_TEXT : couleur, texte
bool WOGConvData::readShowText(size_t at) {
    ConvRecord text;
    text.offset = at;
    text.op = CONV_SHOW_TEXT;
    text.level = 0;
    if (!this->enough(1)) {
        return false;
    }
    text.color = this->stream.ReadByte();
    text.text = this->stream.ReadStringNoSize(this->size - this->stream.GetCurrentPosition());
    text.voice = this->nextVoice(text.text);
    this->recordList.push_back(text);
    return true;
}

// 12 JUMP : distance en octets
bool WOGConvData::readJump(size_t at) {
    if (!this->enough(2)) {
        return false;
    }
    uint16_t distance = this->stream.ReadUShort();
    printf("CONV %d: JUMP %d (octet %zu)\n", this->conversation, distance, at);
    if (!this->enough(distance)) {
        return false;
    }
    this->stream.MoveForward(distance);
    return true;
}

bool WOGConvData::parse() {
    this->recordList.clear();
    this->next_voice = 0;
    bool ok = true;
    while (ok && this->stream.GetCurrentPosition() < this->size) {
        size_t at = this->stream.GetCurrentPosition();
        uint8_t op = this->stream.ReadByte();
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
            printf("CONV %d: CONT or SAME out of place! (octet %zu)\n", this->conversation, at);
            ok = false;
            break;
        default:
            printf("CONV %d: Got lost while running the conversation! commande %d (octet %zu)\n", this->conversation, op, at);
            ok = false;
            break;
        }
    }
    if (!ok) {
        printf("CONV %d: lecture arretee a l'octet %zu sur %zu\n", this->conversation, this->stream.GetCurrentPosition(), this->size);
    }
    printf("CONV %d: Wings of Glory, %zu enregistrements\n", this->conversation, this->recordList.size());
    return ok;
}
