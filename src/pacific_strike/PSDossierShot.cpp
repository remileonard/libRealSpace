#include "PSDossierShot.h"

static const int PAGE_SHAPE = 76;
static const int DOSSIER_PALETTE = 16;
static const int HEADER_X = 171;
static const int HEADER_Y[3] = {
    48,
    59,
    70
};

PSDossierShot::~PSDossierShot() {
    delete this->body;
}

uint32_t PSDossierShot::currentTick(void) {
    return (uint32_t)((uint64_t)SDL_GetTicks() * 60 / 1000);
}

void PSDossierShot::drawPicture(PakArchive &shapes, int entry) {
    RSImageSet *picture = new RSImageSet();
    picture->InitFromPakEntry(shapes.GetEntry(entry));
    this->screen->drawShape(picture->GetShape(1));
    SCShot::releaseImages(picture);
}

std::string PSDossierShot::readLine(ByteStream &stream) {
    std::string line;
    char letter = (char)stream.ReadByte();
    while (letter != '\n') {
        if (letter != '\r') {
            line += letter;
        }
        letter = (char)stream.ReadByte();
    }
    return line;
}

void PSDossierShot::printHeader(int y, const std::string &line) {
    Point2D position = {
        HEADER_X,
        y
    };
    this->screen->printText(this->font, &position, (char *)line.c_str(), 0, 0, (uint32_t)line.size(), 1, 0);
}

void PSDossierShot::setPage(int page) {
    this->loadPalette(Assets.optpals_filename, DOSSIER_PALETTE);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\FOPTIONS.SHP");

    TreEntry *shapesEntry = Assets.GetEntryByName(Assets.optshps_filename);
    PakArchive shapes;
    shapes.InitFromRAM("OPTSHPS.PAK", shapesEntry->data, shapesEntry->size);
    this->drawPicture(shapes, PAGE_SHAPE);
    this->drawPicture(shapes, PAGE_SHAPE + page);
    shapes.release();

    TreEntry *textsEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "DOSSIER.PAK");
    PakArchive texts;
    texts.InitFromRAM("DOSSIER.PAK", textsEntry->data, textsEntry->size);
    PakEntry *entry = texts.GetEntry(page - 1);
    ByteStream stream(entry->data, entry->size);
    std::string name = this->readLine(stream);
    std::string rank = this->readLine(stream);
    std::string callsign = this->readLine(stream);
    this->printHeader(HEADER_Y[0], name);
    this->printHeader(HEADER_Y[1], rank);
    this->printHeader(HEADER_Y[2], callsign);
    char letter = (char)stream.ReadByte();
    while (letter != '~') {
        this->text += letter;
        letter = (char)stream.ReadByte();
    }
    texts.release();

    this->body = new FrameBuffer(TEXT_WIDTH, TEXT_HEIGHT);
    for (int y = 0; y < TEXT_HEIGHT; y++) {
        memcpy(this->body->framebuffer + y * TEXT_WIDTH, this->screen->framebuffer + (TEXT_Y + y) * 320 + TEXT_X, TEXT_WIDTH);
    }
    this->setTicksPerImage(1);
    printf("PS DOSSIER: page %d, %s, %s, %s, %zu lettres\n", page, name.c_str(), rank.c_str(), callsign.c_str(), this->text.size());
}

bool PSDossierShot::typing(void) {
    return this->letters_typed < this->text.size();
}

void PSDossierShot::typeLetters(size_t count) {
    for (size_t i = 0; i < count && this->typing(); i++) {
        char letter = this->text[this->letters_typed];
        if (letter == '\r' || letter == '\n') {
            this->cursor.x = 0;
            this->cursor.y += LINE_HEIGHT;
        } else {
            this->body->printText(this->font, &this->cursor, &letter, 0, 0, 1, 1, 0);
        }
        this->letters_typed++;
    }
    this->screen->blit(this->body->framebuffer, TEXT_X, TEXT_Y, TEXT_WIDTH, TEXT_HEIGHT);
    if (!this->typing()) {
        this->reading_since = PSDossierShot::currentTick();
    }
}

bool PSDossierShot::drawNextImage(void) {
    uint32_t tick = PSDossierShot::currentTick();
    if (this->typing()) {
        this->typeLetters(this->images_shown == 0 ? 1 : tick - this->last_tick);
        return true;
    }
    return tick - this->reading_since < READING_TICKS;
}

bool PSDossierShot::anyKeyHeld(void) {
    Keyboard *keyboard = Game->getKeyboard();
    for (int code = SDL_SCANCODE_A; code < SDL_NUM_SCANCODES; code++) {
        if (keyboard->isKeyPressed((SDL_Scancode)code)) {
            return true;
        }
    }
    return false;
}

void PSDossierShot::checkKeyboard(void) {
    bool held = this->anyKeyHeld();
    bool key_event = held != this->key_held;
    bool pressed = Mouse.buttons[MouseButton::LEFT].event == MouseButton::PRESSED;
    bool released = Mouse.buttons[MouseButton::LEFT].event == MouseButton::RELEASED;
    this->key_held = held;
    Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
    if (this->typing()) {
        if (pressed || key_event) {
            printf("PS DOSSIER: texte complet affiche\n");
            this->typeLetters(this->text.size());
            this->ignore_release = pressed || held;
        }
        return;
    }
    if (this->ignore_release && (released || (key_event && !held))) {
        this->ignore_release = false;
        return;
    }
    if (released || key_event) {
        printf("PS DOSSIER: page fermee\n");
        Game->stopTopActivity();
    }
}
