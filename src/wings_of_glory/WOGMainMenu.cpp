//
//  WOGMainMenu.cpp
//  libRealSpace
//
//  Menu principal de Wings of Glory (strike_commander_re/analysis/wings/IMPL_WOG_MENU.md).
//

#include "WOGMainMenu.h"
#include "WOGState.h"
#include <filesystem>

// Fenêtre du menu en (66, 35) : panneau de l'entrée 7 ; boutons à x = 37 dans la fenêtre, donc 103 à l'écran.
static const int MENU_X = 66;
static const int MENU_Y = 35;
static const int BUTTON_X = 37;
static const int BUTTON_WIDTH = 115;
static const int BUTTON_HEIGHT = 13;
// Sans choix pendant 30 secondes (horloge dword_5E7D3, 60 tops par seconde), le menu rend 6.
static const uint64_t MENU_IDLE_TICKS = 30 * 60;
// Animation d'appui : 7 images, chacune tenue 3 tops.
static const int PRESS_FRAMES = 7;
static const uint64_t PRESS_FRAME_TICKS = 3;

WOGMainMenu::WOGMainMenu() {
}

WOGMainMenu::~WOGMainMenu() {
}

uint64_t WOGMainMenu::now(void) const {
    return (uint64_t)SDL_GetTicks() * 60 / 1000;
}

// Continue Game : .\gensave.tmp (Path_Concat3_1F089 avec « .\ », « gensave », « .TMP ») ; Load Game : un fichier
// saved\*.SAV. Le jeu vérifie aussi que le fichier se lit (sub_58AD6) ; ce contrôle n'est pas porté.
void WOGMainMenu::checkSaveFiles(void) {
    std::error_code error;
    this->has_resume_file = std::filesystem::exists("gensave.tmp", error);
    this->has_save_files = false;
    for (std::filesystem::directory_iterator it("saved", error), end; !error && it != end; it.increment(error)) {
        std::string extension = it->path().extension().string();
        if (extension == ".sav" || extension == ".SAV") {
            this->has_save_files = true;
            break;
        }
    }
}

// Image k d'une entrée de MENUS.PAK, posée en (x, y).
static void loadMenuImage(RLEShape &shape, PakArchive &menus, int entry, int image, int x, int y) {
    PakEntry *pakEntry = menus.GetEntry(entry);
    PakArchive images;
    images.InitFromRAM("images", pakEntry->data, pakEntry->size);
    shape.init(images.GetEntry(image)->data, images.GetEntry(image)->size);
    Point2D position = {
        x,
        y
    };
    shape.SetPosition(&position);
}

void WOGMainMenu::addButton(PakArchive &menus, int entry, int y, Choice choice, bool shown) {
    MenuButton button;
    button.position = {
        MENU_X + BUTTON_X,
        MENU_Y + y
    };
    button.choice = choice;
    button.shown = shown;
    loadMenuImage(button.image, menus, entry, 0, button.position.x, button.position.y);
    button.pressed.resize(PRESS_FRAMES);
    for (int frame = 0; frame < PRESS_FRAMES; frame++) {
        loadMenuImage(button.pressed[frame], menus, entry + 8, frame, button.position.x, button.position.y);
    }
    this->menu_buttons.push_back(button);
}

// GAMEFLOW\MENUS.PAK : fond entrée 47, panneau entrée 7 en (66, 35), boutons entrées 0 à 5, animations d'appui
// entrées 8 à 13 ; palette entrée 48 puis entrée 6.
void WOGMainMenu::loadImages(void) {
    TreEntry *menusEntry = Assets.GetEntryByName(Assets.gameflow_root_path + "MENUS.PAK");
    if (menusEntry == nullptr) {
        printf("WOG MENU: MENUS.PAK absent\n");
        return;
    }
    PakArchive menus;
    menus.InitFromRAM("MENUS.PAK", menusEntry->data, menusEntry->size);
    loadMenuImage(this->background, menus, 47, 0, 0, 0);
    loadMenuImage(this->panel, menus, 7, 0, MENU_X, MENU_Y);
    this->menu_buttons.clear();
    this->addButton(menus, 0, 26, CHOICE_CONTINUE, this->has_resume_file);
    this->addButton(menus, 1, 45, CHOICE_LOAD_GAME, this->has_save_files);
    this->addButton(menus, 2, 63, CHOICE_NEW_GAME, true);
    this->addButton(menus, 3, 82, CHOICE_CREATE_MISSION, true);
    this->addButton(menus, 4, 100, CHOICE_FLIGHT_RECORDER, true);
    this->addButton(menus, 5, 117, CHOICE_VIEW_OBJECTS, true);

    this->palette = *VGA.getPalette();
    const int paletteEntries[2] = {
        48,
        6
    };
    for (int i = 0; i < 2; i++) {
        ByteStream paletteReader;
        paletteReader.Set(menus.GetEntry(paletteEntries[i])->data, menus.GetEntry(paletteEntries[i])->size);
        this->palette.ReadPatch(&paletteReader);
    }
}

void WOGMainMenu::init(void) {
    this->checkSaveFiles();
    this->loadImages();
    this->idle_start = this->now();
}

// Le menu est redessiné à chaque retour (Gameflow_MainLoop_B155 le rappelle) : fichiers recherchés de nouveau,
// délai remis à zéro. Morceau 17 de MIDGAMES\AMUSIC.PAK (Music_LoadTune_13AF4), banque 0 de RSMixer.
void WOGMainMenu::focus(void) {
    if (this->focused) {
        return;
    }
    this->focused = true;
    if (this->start_gameflow) {
        this->startGameFlow();
        return;
    }
    bool resume = this->has_resume_file;
    bool saves = this->has_save_files;
    this->checkSaveFiles();
    if (resume != this->has_resume_file || saves != this->has_save_files) {
        this->loadImages();
    }
    this->idle_start = this->now();
    this->animating = -1;
    if (!this->music_playing) {
        Mixer.switchBank(0);
        Mixer.playMusic(17);
        this->music_playing = true;
    }
}

void WOGMainMenu::unFocus(void) {
    this->focused = false;
    if (this->music_playing) {
        Mixer.stopMusic();
        this->music_playing = false;
    }
}

int WOGMainMenu::buttonUnderMouse(void) {
    Point2D mouse = Mouse.getPosition();
    for (size_t i = 0; i < this->menu_buttons.size(); i++) {
        MenuButton &button = this->menu_buttons[i];
        if (!button.shown) {
            continue;
        }
        if (mouse.x >= button.position.x && mouse.x < button.position.x + BUTTON_WIDTH &&
            mouse.y >= button.position.y && mouse.y < button.position.y + BUTTON_HEIGHT) {
            return (int)i;
        }
    }
    return -1;
}

// Gameflow_MainLoop_B155, suite donnée au choix.
void WOGMainMenu::choose(Choice choice) {
    switch (choice) {
    case CHOICE_NEW_GAME:
        this->OnStartNewGame();
        break;
    case CHOICE_CONTINUE:
        this->OnContinue();
        break;
    case CHOICE_LOAD_GAME:
        this->OnLoadGame();
        break;
    case CHOICE_CREATE_MISSION:
        this->OnCreateMission();
        break;
    case CHOICE_FLIGHT_RECORDER:
        this->OnFlightRecorder();
        break;
    case CHOICE_VIEW_OBJECTS:
        this->OnViewObject();
        break;
    default:
        break;
    }
}

// Choix 0 : sub_66770 (remise à zéro de la partie, WOGState::Reset), puis, si [partie+251] ≠ 1, sub_685E0 (formulaire
// d'engagement, WOGRegister ; ce qui pose [partie+251] n'est pas établi : le formulaire est toujours montré), puis le
// déroulement de la campagne (Gameflow_MainLoop_B155). Le déroulement est lancé quand le formulaire se ferme et que le
// menu reprend la main (focus), pour que son premier script ne s'exécute qu'après le formulaire.
void WOGMainMenu::OnStartNewGame() {
    Mixer.stopMusic();
    this->music_playing = false;
    GameState.Reset();
    WOGState::getInstance().Reset();
    SCRegister *enlistment = SCRegister::create();
    enlistment->init();
    this->start_gameflow = true;
    Game->addActivity(enlistment);
}

void WOGMainMenu::startGameFlow(void) {
    this->start_gameflow = false;
    SCGameFlow *gameflow = SCGameFlow::create();
    gameflow->init();
    Game->addActivity(gameflow);
}

// Choix 1 : chargement de .\gensave.tmp (sub_BFE1), puis le déroulement. Pas encore porté.
void WOGMainMenu::OnContinue(void) {
    printf("WOG MENU: Continue Game, pas encore porte\n");
}

// Choix 2 : le menu ouvre le sélecteur sub_BE70 avant de rendre la main ; un fichier choisi fait charger la partie
// (état 3). Pas encore porté.
void WOGMainMenu::OnLoadGame() {
    printf("WOG MENU: Load Game, pas encore porte\n");
}

// Choix 3 : sub_1368D (création de mission), puis vol (mission 254). Pas encore porté.
void WOGMainMenu::OnCreateMission(void) {
    printf("WOG MENU: Create Mission, pas encore porte\n");
}

// Choix 4 : le menu ouvre le sélecteur sub_C234 avant de rendre la main ; une bande choisie est rejouée (vol,
// mission 254, code de sortie 2). Pas encore porté.
void WOGMainMenu::OnFlightRecorder(void) {
    printf("WOG MENU: Flight Recorder, pas encore porte\n");
}

// Choix 5 : visionneuse sub_25873 (GAMEFLOW\OBJWORLD.IFF). Pas encore portée.
void WOGMainMenu::OnViewObject() {
    printf("WOG MENU: View Objects, pas encore porte\n");
}

void WOGMainMenu::drawMenu(void) {
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    VGA.setPalette(&this->palette);
    frameBuffer->drawShape(&this->background);
    frameBuffer->drawShape(&this->panel);
    for (size_t i = 0; i < this->menu_buttons.size(); i++) {
        MenuButton &button = this->menu_buttons[i];
        if (!button.shown) {
            continue;
        }
        if ((int)i == this->animating) {
            frameBuffer->drawShape(&button.pressed[this->animation_frame]);
        } else {
            frameBuffer->drawShape(&button.image);
        }
    }
    Mouse.draw();
    VGA.vSync();
}

// Un clic joue l'animation d'appui du bouton (7 images, 3 tops chacune), puis le choix est traité. 30 secondes sans
// choix : le jeu rend 6 et Gameflow_MainLoop_B155 rejoue l'introduction (MIDGAM01.PAK ou MIDGAM02.PAK), pas encore
// portée : ici le délai repart.
void WOGMainMenu::runFrame(void) {
    uint64_t current = this->now();
    if (this->animating >= 0) {
        if (current - this->animation_tick >= PRESS_FRAME_TICKS) {
            this->animation_tick = current;
            this->animation_frame++;
            if (this->animation_frame >= PRESS_FRAMES) {
                Choice choice = this->menu_buttons[this->animating].choice;
                this->animating = -1;
                this->idle_start = current;
                this->choose(choice);
                return;
            }
        }
        this->drawMenu();
        return;
    }
    if (current - this->idle_start >= MENU_IDLE_TICKS) {
        printf("WOG MENU: 30 s sans choix, introduction pas encore portee\n");
        this->idle_start = current;
    }
    int hovered = this->buttonUnderMouse();
    if (hovered >= 0) {
        Mouse.setMode(SCMouse::VISOR);
        if (Mouse.buttons[MouseButton::LEFT].event == MouseButton::RELEASED) {
            Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
            this->animating = hovered;
            this->animation_frame = 0;
            this->animation_tick = current;
        }
    } else {
        Mouse.setMode(SCMouse::CURSOR);
    }
    this->drawMenu();
}
