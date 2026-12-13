//
//  PSRegister.cpp
//  libRealSpace
//
//  NewGame_EnterPilotName_CCC2F de PACIFIC.EXE (strike_commander_re/analysis/pacific/PACIFIC_MENU.md § 6).
//

#include "PSRegister.h"

// Coin haut gauche de chaque champ de la plaque (Widget_ComputeAndStoreBounds_D0EE2 : x = 67, y = 55, 64, 74, 84).
static const int FIELD_X = 67;
static const int FIELD_Y[4] = {
    55,
    64,
    74,
    84
};
// Un champ garde au plus 19 lettres et 50 pixels de large.
static const size_t FIELD_MAX_LETTERS = 19;
static const int FIELD_MAX_WIDTH = 50;

PSRegister::PSRegister() {
}

PSRegister::~PSRegister() {
    InputActionSystem::getInstance().setTextInputCallback(nullptr);
    InputActionSystem::getInstance().setSpecialKeyCallback(nullptr);
    Keyboard *keyboard = Game->getKeyboard();
    if (keyboard != nullptr) {
        keyboard->stopTextInput();
    }
}

// Plaque OPTSHPS.PAK entrée 47, palette OPTPALS.PAK entrée 7, police FONTS\TAGFONT.SHP.
void PSRegister::init() {
    TreEntry *shapesEntry = Assets.GetEntryByName(Assets.optshps_filename);
    PakArchive shapes;
    shapes.InitFromRAM("OPTSHPS.PAK", shapesEntry->data, shapesEntry->size);
    this->tag.InitFromPakEntry(shapes.GetEntry(47));

    this->palette = *VGA.getPalette();
    TreEntry *palettesEntry = Assets.GetEntryByName(Assets.optpals_filename);
    PakArchive palettes;
    palettes.InitFromRAM("OPTPALS.PAK", palettesEntry->data, palettesEntry->size);
    ByteStream paletteReader;
    paletteReader.Set(palettes.GetEntry(7)->data, palettes.GetEntry(7)->size);
    this->palette.ReadPatch(&paletteReader);

    this->tag_font = FontManager.GetFont("..\\..\\DATA\\FONTS\\TAGFONT.SHP");
    for (int i = 0; i < FIELD_COUNT; i++) {
        this->fields[i].clear();
    }
    this->current = FIELD_LAST_NAME;
    this->finished = false;

    InputActionSystem::getInstance().setTextInputCallback(
        std::bind(&PSRegister::onTextInput, this, std::placeholders::_1));
    InputActionSystem::getInstance().setSpecialKeyCallback(
        std::bind(&PSRegister::onSpecialKey, this, std::placeholders::_1));
    Keyboard *keyboard = Game->getKeyboard();
    if (keyboard != nullptr) {
        keyboard->startTextInput(nullptr);
    }
}

int PSRegister::textWidth(const std::string &text) {
    if (this->tag_font == nullptr) {
        return 0;
    }
    return VGA.getFrameBuffer()->getJustifiedTextWidth(this->tag_font, text, 1);
}

void PSRegister::onTextInput(const char *text) {
    if (this->finished || text == nullptr) {
        return;
    }
    for (const char *c = text; *c != '\0'; c++) {
        this->addLetter(*c);
    }
}

// Retour arrière (code 14), Tab (15) et Entrée (28). Dans le jeu, Tab et Entrée agissent au relâchement de la touche ;
// ici à l'appui.
void PSRegister::onSpecialKey(SDL_Keycode key) {
    if (this->finished) {
        return;
    }
    if (key == SDLK_BACKSPACE) {
        this->removeLetter();
    } else if (key == SDLK_TAB) {
        this->nextField(false);
    } else if (key == SDLK_RETURN) {
        this->nextField(true);
    }
}

// Lettre mise en majuscule ; seules A à Z sont prises, tant que le champ a moins de 19 lettres et que le texte
// allongé tient dans 50 pixels.
void PSRegister::addLetter(char letter) {
    char upper = (char)toupper((unsigned char)letter);
    if (upper < 'A' || upper > 'Z') {
        return;
    }
    std::string &text = this->fields[this->current];
    if (text.size() >= FIELD_MAX_LETTERS) {
        return;
    }
    std::string longer = text + upper;
    if (this->textWidth(longer) > FIELD_MAX_WIDTH) {
        return;
    }
    text = longer;
}

// Champ non vide : la dernière lettre est retirée. Champ vide : retour au champ précédent, dont le texte redevient
// modifiable.
void PSRegister::removeLetter(void) {
    std::string &text = this->fields[this->current];
    if (!text.empty()) {
        text.pop_back();
        return;
    }
    if (this->current > FIELD_LAST_NAME) {
        this->current--;
    }
}

// Champ non vide : passage au champ suivant. Sur l'indicatif, Tab ne fait rien de plus (le jeu remet le rang du champ
// à 2) ; Entrée termine la saisie.
void PSRegister::nextField(bool enter) {
    if (this->fields[this->current].empty()) {
        return;
    }
    if (this->current < FIELD_CALLSIGN) {
        this->current++;
        return;
    }
    if (enter) {
        this->finish();
    }
}

// Fin de saisie : grade LIEUTENANT_JG dans le quatrième champ, noms rangés dans l'état de la partie (le jeu les copie
// en dseg 3988, 4008 et 4028).
void PSRegister::finish(void) {
    this->finished = true;
    this->fields[FIELD_RANK] = "LIEUTENANT_JG";
    GameState.player_name = this->fields[FIELD_LAST_NAME];
    GameState.player_firstname = this->fields[FIELD_FIRST_NAME];
    GameState.player_callsign = this->fields[FIELD_CALLSIGN];
    Keyboard *keyboard = Game->getKeyboard();
    if (keyboard != nullptr) {
        keyboard->stopTextInput();
    }
    InputActionSystem::getInstance().setTextInputCallback(nullptr);
    InputActionSystem::getInstance().setSpecialKeyCallback(nullptr);
    this->stop();
}

// Champs validés, puis le champ en cours suivi du curseur « _ » (format %X%Y%S_).
void PSRegister::runFrame() {
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    VGA.setPalette(&this->palette);
    frameBuffer->drawShape(&this->tag);
    if (this->tag_font != nullptr) {
        for (int i = 0; i < FIELD_COUNT; i++) {
            std::string text = this->fields[i];
            if (i > this->current && !this->finished) {
                continue;
            }
            if (i == this->current && !this->finished) {
                text += "_";
            }
            if (text.empty()) {
                continue;
            }
            Point2D position = {
                FIELD_X,
                FIELD_Y[i]
            };
            frameBuffer->printText(this->tag_font, &position, (char *)text.c_str(), 0, 0, (uint32_t)text.size(), 1, 0);
        }
    }
    Mouse.draw();
    VGA.vSync();
}
