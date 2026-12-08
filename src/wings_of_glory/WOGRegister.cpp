//
//  WOGRegister.cpp
//  libRealSpace

#include "WOGRegister.h"
#include "WOGState.h"


static const int FIELD_X = 127;
static const int FIELD_Y[2] = {
    102,
    116
};
static const size_t FIELD_MAX_LETTERS = 14;
static const int FIELD_MAX_WIDTH = 110;
static const int FIELD_HEIGHT = 12;
static const uint8_t FIELD_COLOR = 4;
static const char *START_RANK = "2nd Lt.";

WOGRegister::WOGRegister() {
    this->keyboard = Game->getKeyboard();
    for (int i = 0; i < FIELD_COUNT; i++) {
        this->editors[i] = this->keyboard->createTextEditor();
    }
}

WOGRegister::~WOGRegister() {
    for (int i = 0; i < FIELD_COUNT; i++) {
        if (this->editors[i] != nullptr) {
            this->editors[i]->setActive(false);
        }
        delete this->field_zones[i];
        this->field_zones[i] = nullptr;
    }
}

void WOGRegister::init() {
    TreEntry *shapesEntry = Assets.GetEntryByName(Assets.optshps_filename);
    PakArchive shapes;
    shapes.InitFromRAM("WWISHPS.PAK", shapesEntry->data, shapesEntry->size);
    this->form.InitFromPakEntry(shapes.GetEntry(70));

    this->palette = *VGA.getPalette();
    TreEntry *palettesEntry = Assets.GetEntryByName(Assets.optpals_filename);
    PakArchive palettes;
    palettes.InitFromRAM("WWIPALS.PAK", palettesEntry->data, palettesEntry->size);
    ByteStream paletteReader;
    paletteReader.Set(palettes.GetEntry(10)->data, palettes.GetEntry(10)->size);
    this->palette.ReadPatch(&paletteReader);

    this->form_font = FontManager.GetFont("..\\..\\DATA\\FONTS\\FORMFONT.SHP");
    for (int i = 0; i < FIELD_COUNT; i++) {
        this->fields[i].clear();
        this->editors[i]->setText("");
        SCZone *zone = new SCZone();
        zone->id = (uint8_t)i;
        zone->position.x = FIELD_X;
        zone->position.y = FIELD_Y[i] - 2;
        zone->dimension.x = FIELD_MAX_WIDTH;
        zone->dimension.y = FIELD_HEIGHT;
        zone->active = true;
        zone->onclick = std::bind(&WOGRegister::onFieldClick, this, std::placeholders::_1, std::placeholders::_2);
        this->field_zones[i] = zone;
    }
    this->finished = false;

    Mixer.switchBank(0);
    Mixer.playMusic(6);

    this->current = FIELD_LAST_NAME;
    this->activateEditor(FIELD_LAST_NAME);
}

int WOGRegister::textWidth(const std::string &text) {
    if (this->form_font == nullptr) {
        return 0;
    }
    return VGA.getFrameBuffer()->getJustifiedTextWidth(this->form_font, text, 1);
}

void WOGRegister::onFieldClick(std::vector<EFCT *> *script, uint8_t id) {
    this->activateEditor((int)id);
}

void WOGRegister::activateEditor(int index) {
    if (index < 0 || index >= FIELD_COUNT) {
        return;
    }
    this->commitActiveEditor();
    this->current = index;
    for (int i = 0; i < FIELD_COUNT; i++) {
        this->editors[i]->setActive(false);
    }
    SCZone *zone = this->field_zones[index];
    SDL_Rect rect;
    rect.x = zone->position.x;
    rect.y = zone->position.y;
    rect.w = zone->dimension.x;
    rect.h = zone->dimension.y;
    this->editors[index]->setText(this->fields[index]);
    this->editors[index]->setActive(true, &rect);
}

// les règles du formulaire : lettres et espaces, pas d'espace en tête, 14 lettres et 110 pixels au plus
std::string WOGRegister::filterText(const std::string &text) {
    std::string filtered;
    for (char letter : text) {
        bool lower = letter >= 'a' && letter <= 'z';
        bool upper = letter >= 'A' && letter <= 'Z';
        if (!lower && !upper && letter != ' ') {
            continue;
        }
        if (filtered.empty() && letter == ' ') {
            continue;
        }
        if (filtered.size() >= FIELD_MAX_LETTERS) {
            break;
        }
        filtered += letter;
    }
    while (!filtered.empty() && this->textWidth(filtered) > FIELD_MAX_WIDTH) {
        filtered.pop_back();
    }
    return filtered;
}

void WOGRegister::commitActiveEditor(void) {
    std::shared_ptr<Keyboard::TextEditor> &editor = this->editors[this->current];
    std::string text = editor->getText();
    std::string filtered = this->filterText(text);
    if (filtered != text) {
        editor->setText(filtered);
    }
    this->fields[this->current] = filtered;
}

void WOGRegister::checkFieldKeyboard(void) {
    if (this->tab_suppress_frames > 0) {
        this->tab_suppress_frames--;
    }
    this->commitActiveEditor();
    if (this->tab_suppress_frames == 0 && this->keyboard->isActionJustPressed(InputAction::KEY_TAB)) {
        this->activateEditor((this->current + 1) % FIELD_COUNT);
        this->tab_suppress_frames = 1;
    }
    if (this->keyboard->isActionJustPressed(InputAction::KEY_RETURN)) {
        if (!this->fields[FIELD_LAST_NAME].empty() && !this->fields[FIELD_FIRST_NAME].empty()) {
            this->finish();
        } else if (this->fields[FIELD_LAST_NAME].empty()) {
            this->activateEditor(FIELD_LAST_NAME);
        } else {
            this->activateEditor(FIELD_FIRST_NAME);
        }
    }
}

void WOGRegister::checkFieldZones(void) {
    for (int i = 0; i < FIELD_COUNT; i++) {
        SCZone *zone = this->field_zones[i];
        if (zone == nullptr || !zone->active) {
            continue;
        }
        Point2D mouse = Mouse.getPosition();
        if (mouse.x > zone->position.x && mouse.x < zone->position.x + zone->dimension.x && mouse.y > zone->position.y && mouse.y < zone->position.y + zone->dimension.y) {
            Mouse.setMode(SCMouse::VISOR);
            if (Mouse.buttons[MouseButton::LEFT].event == MouseButton::PRESSED) {
                Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
                zone->onclick(nullptr, zone->id);
            }
            return;
        }
    }
    Mouse.setMode(SCMouse::CURSOR);
}

void WOGRegister::finish(void) {
    this->finished = true;
    for (int i = 0; i < FIELD_COUNT; i++) {
        while (!this->fields[i].empty() && this->fields[i].back() == ' ') {
            this->fields[i].pop_back();
        }
        this->editors[i]->setActive(false);
    }
    GameState.player_name = this->fields[FIELD_LAST_NAME];
    GameState.player_firstname = this->fields[FIELD_FIRST_NAME];
    WOGState::getInstance().rank = START_RANK;
    Mixer.stopMusic();
    printf("WOG REGISTER: %s %s, %s\n", GameState.player_firstname.c_str(), GameState.player_name.c_str(), START_RANK);
    this->stop();
}

void WOGRegister::runFrame() {
    if (!this->finished) {
        this->checkFieldZones();
        this->checkFieldKeyboard();
    }
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    VGA.setPalette(&this->palette);
    frameBuffer->drawShape(&this->form);
    if (this->form_font != nullptr) {
        for (int i = 0; i < FIELD_COUNT; i++) {
            std::string text = this->fields[i];
            if (i == this->current && !this->finished) {
                text = this->editors[i]->getDisplayText();
            }
            if (text.empty()) {
                continue;
            }
            Point2D position = {
                FIELD_X,
                FIELD_Y[i]
            };
            frameBuffer->printText(this->form_font, &position, (char *)text.c_str(), FIELD_COLOR, 0, (uint32_t)text.size(), 1, 0);
        }
    }
    Mouse.draw();
    VGA.vSync();
}
