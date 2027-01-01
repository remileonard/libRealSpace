//
//  PSConvData.cpp
//  libRealSpace

#include "PSConvData.h"

static const size_t CONV_NAME_SIZE = 9;

PSConvData::PSConvData(uint8_t *data, size_t size, int32_t conversationID) : stream(data, size) {
    this->size = size;
    this->conversation = conversationID;
}

const std::vector<ConvRecord> &PSConvData::records() const {
    return this->recordList;
}

const std::unordered_map<size_t, PSConvData::Commander> &PSConvData::commanders() const {
    return this->commanderList;
}

const std::unordered_map<size_t, PSConvData::Voice> &PSConvData::voices() const {
    return this->voiceList;
}

bool PSConvData::enough(size_t count) {
    return this->stream.GetCurrentPosition() + count <= this->size;
}

bool PSConvData::atCommand(uint8_t op) {
    return this->stream.GetCurrentPosition() < this->size && this->stream.CurrentByte() == op;
}

// nom sur 9 octets, terminé par 0
std::string PSConvData::readName() {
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

// un enregistrement d'un bloc IF_FLAG non retenu est lu sans être gardé
void PSConvData::keep(const ConvRecord &record) {
    if (!this->skipping) {
        this->recordList.push_back(record);
    }
}

// voix (2 mots) : banque (65 535 = aucune) et rang dans la banque
void PSConvData::readVoice(size_t at) {
    Voice voice;
    voice.bank = this->stream.ReadUShort();
    voice.rank = this->stream.ReadUShort();
    if (voice.bank != NO_VOICE) {
        this->voiceList[at] = voice;
    }
}

// 1 GROUP_SHOT_ADD_CHARACTER : figure (9), x, y
bool PSConvData::readFigure(size_t at, int level) {
    ConvRecord figure;
    figure.offset = at;
    figure.op = CONV_GROUP_SHOT_ADD_CHARACTER;
    figure.level = level;
    if (!this->enough(CONV_NAME_SIZE + 4)) {
        return false;
    }
    figure.name = this->readName();
    figure.x = this->stream.ReadShort();
    figure.y = this->stream.ReadShort();
    this->keep(figure);
    return true;
}

// 10 SHOW_TEXT : couleur, texte, voix (2 mots) ; après un CLOSEUP, la même personne continue de parler
bool PSConvData::readShowText(size_t at, uint8_t op, int level) {
    ConvRecord text;
    text.offset = at;
    text.op = op;
    text.level = level;
    if (!this->enough(1)) {
        return false;
    }
    text.color = this->stream.ReadByte();
    text.text = this->stream.ReadStringNoSize(this->size - this->stream.GetCurrentPosition());
    if (!this->enough(4)) {
        return false;
    }
    this->readVoice(at);
    this->keep(text);
    return true;
}

// 17 GROUP_SHOT_COMMANDER : n, n numéros d'image, x, y de la cible ; gardé pour les plans de son GROUP_SHOT (le plan
// sans texte et chaque réplique)
bool PSConvData::readCommander(size_t at) {
    Commander commander;
    if (!this->enough(2)) {
        return false;
    }
    uint16_t count = this->stream.ReadUShort();
    if (!this->enough((size_t)count * 2 + 4)) {
        return false;
    }
    for (uint16_t k = 0; k < count; k++) {
        commander.images.push_back(this->stream.ReadUShort());
    }
    commander.x = this->stream.ReadShort();
    commander.y = this->stream.ReadShort();
    if (!this->skipping && !commander.images.empty()) {
        this->commanderList[this->group_offset] = commander;
        this->open_commander = commander;
        this->commander_open = true;
    }
    printf("CONV %d: GROUP_SHOT_COMMANDER (octet %zu), %d images, cible (%d, %d)\n", this->conversation, at, count, commander.x, commander.y);
    return true;
}

// 0 GROUP_SHOT : décor (9), puis les commandes 1, 10 et 17 qui suivent
bool PSConvData::readGroupShot(size_t at) {
    ConvRecord shot;
    shot.offset = at;
    shot.op = CONV_GROUP_SHOT;
    shot.level = 0;
    if (!this->enough(CONV_NAME_SIZE)) {
        return false;
    }
    shot.background = this->readName();
    this->keep(shot);
    this->group_offset = at;
    this->commander_open = false;
    while (this->stream.GetCurrentPosition() < this->size) {
        size_t sub = this->stream.GetCurrentPosition();
        uint8_t op = this->stream.CurrentByte();
        bool ok = true;
        if (op == CONV_GROUP_SHOT_ADD_CHARACTER) {
            this->stream.ReadByte();
            ok = this->readFigure(sub, 1);
        } else if (op == CONV_SHOW_TEXT) {
            this->stream.ReadByte();
            ok = this->readShowText(sub, CONV_SHOW_TEXT, 1);
            if (ok && this->commander_open && !this->skipping) {
                this->commanderList[sub] = this->open_commander;
            }
        } else if (op == PS_CONV_GROUP_SHOT_COMMANDER) {
            this->stream.ReadByte();
            ok = this->readCommander(sub);
        } else {
            break;
        }
        if (!ok) {
            return false;
        }
    }
    this->commander_open = false;
    return true;
}

// 3 CLOSEUP : visage (9), image, décor (9), x, y, texte, couleur, voix (2 mots) ; puis les commandes 10 qui suivent
bool PSConvData::readCloseUp(size_t at) {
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
    if (!this->enough(5)) {
        return false;
    }
    line.color = this->stream.ReadByte();
    this->readVoice(at);
    this->keep(line);
    while (this->atCommand(CONV_SHOW_TEXT)) {
        size_t sub = this->stream.GetCurrentPosition();
        this->stream.ReadByte();
        if (!this->readShowText(sub, CONV_CLOSEUP_CONTINUATION, 1)) {
            return false;
        }
    }
    return true;
}

bool PSConvData::parse() {
    this->recordList.clear();
    this->commanderList.clear();
    this->voiceList.clear();
    this->skipping = false;
    bool ok = true;
    while (ok && this->stream.GetCurrentPosition() < this->size) {
        size_t at = this->stream.GetCurrentPosition();
        uint8_t op = this->stream.ReadByte();
        switch (op) {
        case CONV_GROUP_SHOT:
            ok = this->readGroupShot(at);
            break;
        case CONV_GROUP_SHOT_ADD_CHARACTER:
            ok = this->readFigure(at, 0);
            break;
        case CONV_CLOSEUP:
            ok = this->readCloseUp(at);
            break;
        case PS_CONV_IF_FLAG: {
            ok = this->enough(2);
            if (ok) {
                uint16_t number = this->stream.ReadUShort();
                this->skipping = this->PSGameState.getFlag(number) == 0;
                printf("CONV %d: IF_FLAG %d (octet %zu), valeur %d, %s\n", this->conversation, number, at, this->PSGameState.getFlag(number), this->skipping ? "bloc saute" : "bloc joue");
            }
        } break;
        case CONV_SHOW_TEXT:
            ok = this->readShowText(at, CONV_SHOW_TEXT, 0);
            break;
        case PS_CONV_ELSE:
            this->skipping = !this->skipping;
            printf("CONV %d: ELSE (octet %zu), %s\n", this->conversation, at, this->skipping ? "bloc saute" : "bloc joue");
            break;
        case PS_CONV_ENDIF:
            this->skipping = false;
            break;
        case CONV_NOP_16:
            break;
        case PS_CONV_GROUP_SHOT_COMMANDER:
            ok = this->readCommander(at);
            break;
        default:
            printf("CONV %d: commande %d inconnue (octet %zu)\n", this->conversation, op, at);
            ok = false;
            break;
        }
    }
    if (!ok) {
        printf("CONV %d: lecture arretee a l'octet %zu sur %zu\n", this->conversation, this->stream.GetCurrentPosition(), this->size);
    }
    printf("CONV %d: Pacific Strike, %zu enregistrements gardes\n", this->conversation, this->recordList.size());
    return ok;
}
