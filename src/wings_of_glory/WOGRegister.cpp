//
//  WOGRegister.cpp
//  libRealSpace
//
//  sub_685E0 de WINGS_OF.EXE (IMPL_WOG_DEROULEMENT.md).
//
#include "WOGRegister.h"
#include "WOGState.h"

// Texte de chaque champ (format %X%Y%S, dseg 0BD7h et 0BDEh ; %X%Y%S_ avec le curseur, dseg 0BCFh et 0BE5h) :
// nom en (127, 102), prénom en (127, 116).
static const int FIELD_X = 127;
static const int FIELD_Y[2] = {
    102,
    116
};
// Un champ garde au plus 14 caractères (cmp ax, 0Eh) et 110 pixels de large (sub_4926B comparé à 6Eh).
static const size_t FIELD_MAX_LETTERS = 14;
static const int FIELD_MAX_WIDTH = 110;
// Valeur 4 donnée à la zone de texte ([bp+var_100]) ; son rôle de couleur n'est pas établi.
static const uint8_t FIELD_COLOR = 4;
// Grade écrit en [partie+965] à la fin (dseg 0BEDh).
static const char *START_RANK = "2nd Lt.";

WOGRegister::WOGRegister() {
}

WOGRegister::~WOGRegister() {
    InputActionSystem::getInstance().setTextInputCallback(nullptr);
    InputActionSystem::getInstance().setSpecialKeyCallback(nullptr);
    Keyboard *keyboard = Game->getKeyboard();
    if (keyboard != nullptr) {
        keyboard->stopTextInput();
    }
}

// Formulaire : WWISHPS.PAK entrée 70, palette WWIPALS.PAK entrée 10, police FONTS\FORMFONT.SHP ; morceau 6 de
// MIDGAMES\AMUSIC.PAK (Music_LoadTune_13AF4, banque 0 de RSMixer).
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
    }
    this->current = FIELD_LAST_NAME;
    this->finished = false;

    Mixer.switchBank(0);
    Mixer.playMusic(6);

    InputActionSystem::getInstance().setTextInputCallback(std::bind(&WOGRegister::onTextInput, this, std::placeholders::_1));
    InputActionSystem::getInstance().setSpecialKeyCallback(std::bind(&WOGRegister::onSpecialKey, this, std::placeholders::_1));
    Keyboard *keyboard = Game->getKeyboard();
    if (keyboard != nullptr) {
        keyboard->startTextInput(nullptr);
    }
}

// Largeur du texte dans la police du formulaire ; l'espacement entre lettres de sub_4926B n'a pas été lu (1 ici).
int WOGRegister::textWidth(const std::string &text) {
    if (this->form_font == nullptr) {
        return 0;
    }
    return VGA.getFrameBuffer()->getJustifiedTextWidth(this->form_font, text, 1);
}

void WOGRegister::onTextInput(const char *text) {
    if (this->finished || text == nullptr) {
        return;
    }
    for (const char *c = text; *c != '\0'; c++) {
        this->addLetter(*c);
    }
}

// Retour arrière (code 14), Tab (15) et Entrée (28). Dans le jeu, Tab et Entrée agissent au relâchement de la touche
// (état 2) ; ici à l'appui.
void WOGRegister::onSpecialKey(SDL_Keycode key) {
    if (this->finished) {
        return;
    }
    if (key == SDLK_BACKSPACE) {
        this->removeLetter();
    } else if (key == SDLK_TAB || key == SDLK_RETURN) {
        this->nextField();
    }
}

// Lettres a à z, A à Z et espace (table de dseg 4AEAh, codes clavier 16 à 25, 30 à 38, 44 à 50 et 57) ; le jeu fait la
// majuscule avec la touche Maj, ici le caractère reçu de SDL la porte déjà. Pas d'espace en tête ; 14 caractères au
// plus, et le texte allongé doit tenir dans 110 pixels.
void WOGRegister::addLetter(char letter) {
    bool lower = letter >= 'a' && letter <= 'z';
    bool upper = letter >= 'A' && letter <= 'Z';
    if (!lower && !upper && letter != ' ') {
        return;
    }
    std::string &text = this->fields[this->current];
    if (text.size() >= FIELD_MAX_LETTERS) {
        return;
    }
    if (text.empty() && letter == ' ') {
        return;
    }
    std::string longer = text + letter;
    if (this->textWidth(longer) > FIELD_MAX_WIDTH) {
        return;
    }
    text = longer;
}

// Champ non vide : le dernier caractère est retiré. Prénom vide : retour au nom (di = 0).
void WOGRegister::removeLetter(void) {
    std::string &text = this->fields[this->current];
    if (!text.empty()) {
        text.pop_back();
        return;
    }
    if (this->current > FIELD_LAST_NAME) {
        this->current--;
    }
}

// Champ non vide : passage au prénom ; prénom non vide : fin de la saisie (di = 2).
void WOGRegister::nextField(void) {
    if (this->fields[this->current].empty()) {
        return;
    }
    if (this->current == FIELD_LAST_NAME) {
        this->current = FIELD_FIRST_NAME;
        return;
    }
    this->finish();
}

// Fin de saisie : espaces de fin retirés ; nom en [partie+935], prénom en [partie+950], grade « 2nd Lt. » en
// [partie+965] ; arrêt de la musique (sub_13C38). Ici : SCState (lu par les codes $ des conversations) et WOGState.
void WOGRegister::finish(void) {
    this->finished = true;
    for (int i = 0; i < FIELD_COUNT; i++) {
        while (!this->fields[i].empty() && this->fields[i].back() == ' ') {
            this->fields[i].pop_back();
        }
    }
    GameState.player_name = this->fields[FIELD_LAST_NAME];
    GameState.player_firstname = this->fields[FIELD_FIRST_NAME];
    WOGState::getInstance().rank = START_RANK;
    Mixer.stopMusic();
    Keyboard *keyboard = Game->getKeyboard();
    if (keyboard != nullptr) {
        keyboard->stopTextInput();
    }
    InputActionSystem::getInstance().setTextInputCallback(nullptr);
    InputActionSystem::getInstance().setSpecialKeyCallback(nullptr);
    printf("WOG REGISTER: %s %s, %s\n", GameState.player_firstname.c_str(), GameState.player_name.c_str(), START_RANK);
    this->stop();
}

// Les deux champs sont dessinés à chaque image ; celui en saisie est suivi du curseur « _ ».
void WOGRegister::runFrame() {
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    VGA.setPalette(&this->palette);
    frameBuffer->drawShape(&this->form);
    if (this->form_font != nullptr) {
        for (int i = 0; i < FIELD_COUNT; i++) {
            std::string text = this->fields[i];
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
            frameBuffer->printText(this->form_font, &position, (char *)text.c_str(), FIELD_COLOR, 0, (uint32_t)text.size(), 1, 0);
        }
    }
    Mouse.draw();
    VGA.vSync();
}
