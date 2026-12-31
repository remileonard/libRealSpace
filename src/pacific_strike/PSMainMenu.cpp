//
//  PSMainMenu.cpp
//  libRealSpace
//
//  Menu principal de Pacific Strike (strike_commander_re/analysis/pacific/PACIFIC_MENU.md).
//

#include "PSMainMenu.h"
#include "PSAnimationPlayer.h"
#include "PSFileRequester.h"
#include "PSGameFlow.h"
#include "PSInstantAction.h"
#include "PSMenuKeys.h"
#include "PSState.h"

// Fenêtre du menu (60, 30)-(259, 169) : textes, boutons et ligne sont placés par rapport à son coin.
static const int MENU_X = 60;
static const int MENU_Y = 30;
// Délai sans choix avant le retour à l'introduction : 2 000 tops de l'horloge du jeu (dword_7B29D, 60 par seconde).
static const uint64_t MENU_IDLE_TICKS = 2000;

PSMainMenu::PSMainMenu() {
}

PSMainMenu::~PSMainMenu() {
}

// Horloge du jeu : 60 tops par seconde.
uint64_t PSMainMenu::now(void) const {
    return (uint64_t)SDL_GetTicks() * 60 / 1000;
}

void PSMainMenu::init(void) {
    this->loadImages();
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\MMSML.SHP");
    this->checkSaveFiles();
    this->buildEntries();
    this->idle_start = this->now();
}

// Fond OPTSHPS.PAK entrée 85, panneau entrée 86 posé en (60, 30), palette OPTPALS.PAK entrée 17.
void PSMainMenu::loadImages(void) {
    TreEntry *shapesEntry = Assets.GetEntryByName(Assets.optshps_filename);
    PakArchive shapes;
    shapes.InitFromRAM("OPTSHPS.PAK", shapesEntry->data, shapesEntry->size);
    this->background.InitFromPakEntry(shapes.GetEntry(85));
    this->panel.InitFromPakEntry(shapes.GetEntry(86));
    Point2D panelPosition = {
        MENU_X,
        MENU_Y
    };
    this->panel.SetPosition(&panelPosition);

    this->palette = *VGA.getPalette();
    TreEntry *palettesEntry = Assets.GetEntryByName(Assets.optpals_filename);
    PakArchive palettes;
    palettes.InitFromRAM("OPTPALS.PAK", palettesEntry->data, palettesEntry->size);
    ByteStream paletteReader;
    paletteReader.Set(palettes.GetEntry(17)->data, palettes.GetEntry(17)->size);
    this->palette.ReadPatch(&paletteReader);
}

// Continue Game : fichier de reprise .\gensave.tmp (table des chemins de STRING.IFF : entrées 0, 51 et 88).
// Load Game : au moins un fichier *.sav valide dans le dossier courant. Un fichier est valide si sa signature est bonne
// (sub_757F9).
void PSMainMenu::checkSaveFiles(void) {
    this->has_resume_file = PSState::checkVersion(PSState::RESUME_FILE);
    this->has_save_files = !PSState::listSaves().empty();
}

// Textes (coordonnées dans la fenêtre), boutons (x = 11, 210 × 15) et touches de MainMenu_Run_C9750.
void PSMainMenu::buildEntries(void) {
    this->entries.clear();
    for (SCButton *button : this->buttons) {
        delete button;
    }
    this->buttons.clear();

    MenuEntry startNewGame;
    startNewGame.label = "Start New Game";
    startNewGame.text = {
        47,
        30
    };
    startNewGame.button_y = 23;
    startNewGame.choice = CHOICE_START_NEW_GAME;
    startNewGame.key = SDL_SCANCODE_S;
    this->entries.push_back(startNewGame);

    MenuEntry instantAction;
    instantAction.label = "Instant Action";
    instantAction.text = {
        50,
        47
    };
    instantAction.button_y = 43;
    instantAction.choice = CHOICE_INSTANT_ACTION;
    instantAction.key = SDL_SCANCODE_I;
    this->entries.push_back(instantAction);

    MenuEntry viewObjects;
    viewObjects.label = "View Objects";
    viewObjects.text = {
        56,
        64
    };
    viewObjects.button_y = 59;
    viewObjects.choice = CHOICE_VIEW_OBJECTS;
    viewObjects.key = SDL_SCANCODE_V;
    this->entries.push_back(viewObjects);

    MenuEntry credits;
    credits.label = "Display Credits";
    credits.text = {
        50,
        81
    };
    credits.button_y = 75;
    credits.choice = CHOICE_CREDITS;
    credits.key = SDL_SCANCODE_D;
    this->entries.push_back(credits);

    MenuEntry continueGame;
    continueGame.label = "Continue Game";
    continueGame.text = {
        47,
        98
    };
    continueGame.button_y = 91;
    continueGame.choice = CHOICE_CONTINUE;
    continueGame.key = SDL_SCANCODE_C;
    continueGame.shown = this->has_resume_file;
    this->entries.push_back(continueGame);

    MenuEntry loadGame;
    loadGame.label = "Load Game";
    loadGame.text = {
        50,
        115
    };
    loadGame.button_y = 107;
    loadGame.choice = CHOICE_LOAD_GAME;
    loadGame.key = SDL_SCANCODE_L;
    loadGame.shown = this->has_save_files;
    this->entries.push_back(loadGame);

    for (MenuEntry &entry : this->entries) {
        if (entry.shown) {
            this->addButton(entry);
        }
    }
}

void PSMainMenu::addButton(MenuEntry &entry) {
    SCButton *button = new SCButton();
    Point2D position = {
        MENU_X + 11,
        MENU_Y + entry.button_y
    };
    Point2D dimension = {
        210,
        15
    };
    button->initBehavior(std::bind(&PSMainMenu::choose, this, entry.choice), position, dimension);
    this->buttons.push_back(button);
    psMenuKeyAction(entry.key);
}

// Le menu est redessiné à chaque retour (MainMenu_DispatchChoice_6140D le rappelle) : les fichiers de sauvegarde sont
// recherchés de nouveau et le délai repart. Morceau 6 demandé par le menu, banque 1 comme SET_MUSIC du déroulement.
void PSMainMenu::focus(void) {
    this->focused = true;
    this->checkSaveFiles();
    this->buildEntries();
    this->idle_start = this->now();
    if (this->pending_activities.empty() && this->intro_played) {
        Mixer.switchBank(1);
        Mixer.playMusic(6);
        this->music_playing = true;
    }
}

// La musique n'est pas arrêtée ici : le générique garde le morceau 5 demandé par le menu.
void PSMainMenu::unFocus(void) {
    this->focused = false;
    this->music_playing = false;
}

// Intro_Play_D6C6E : titres, panorama et scènes 2 à 5 (PS_INTRO_1.IFF), conversation 182, dernière scène
// (PS_INTRO_2.IFF), conversation 183. Les conversations passent par le lecteur de conversations.
void PSMainMenu::playIntro(void) {
    const char *parts[2] = {
        "./assets/PS_INTRO_1.IFF",
        "./assets/PS_INTRO_2.IFF"
    };
    const uint8_t conversations[2] = {
        182,
        183
    };
    Mixer.stopMusic();
    for (int i = 0; i < 2; i++) {
        PSAnimationPlayer *intro = PSAnimationPlayer::create();
        intro->init();
        if (intro->loadFile(parts[i])) {
            this->pending_activities.push(intro);
        } else {
            delete intro;
        }
        SCConvPlayer *conv = SCConvPlayer::create();
        conv->init();
        conv->SetID(conversations[i]);
        this->pending_activities.push(conv);
    }
}

// MainMenu_DispatchChoice_6140D.
void PSMainMenu::choose(Choice choice) {
    switch (choice) {
    case CHOICE_START_NEW_GAME:
        this->OnStartNewGame();
        break;
    case CHOICE_CONTINUE:
        this->OnContinue();
        break;
    case CHOICE_LOAD_GAME:
        this->OnLoadGame();
        break;
    case CHOICE_INSTANT_ACTION:
        this->OnInstantAction();
        break;
    case CHOICE_VIEW_OBJECTS:
        this->OnViewObject();
        break;
    case CHOICE_CREDITS:
        this->OnCredits();
        break;
    default:
        break;
    }
}

// Choix 0 : NewGame_ResetFlags_C84D5 (drapeaux de partie remis à zéro), puis NewGame_EnterPilotName_CCC2F (plaque
// d'identité), puis le déroulement de la campagne.
void PSMainMenu::OnStartNewGame() {
    Mixer.stopMusic();
    GameState.Reset();
    PSState::getInstance().Reset();
    SCGameFlow *gameflow = SCGameFlow::create();
    gameflow->init();
    SCRegister *registerActivity = SCRegister::create();
    registerActivity->init();
    Game->addActivity(gameflow);
    Game->addActivity(registerActivity);
}

// Choix 1 : le jeu copie le chemin du fichier de reprise dans [partie+1168] et charge la partie (état 5, puis 3).
void PSMainMenu::OnContinue(void) {
    this->openSavedGame(PSState::RESUME_FILE);
}

// Choix 2 : sélecteur de fichier SaveLoad_ChooseFile_DEEAD, puis chargement (état 3).
void PSMainMenu::OnLoadGame() {
    this->drawPanel();
    PSFileRequester *requester = PSFileRequester::create();
    requester->init();
    requester->open(false, std::bind(&PSMainMenu::openSavedGame, this, std::placeholders::_1));
    Game->addActivity(requester);
}

void PSMainMenu::openSavedGame(std::string filename) {
    printf("PS MENU: chargement de %s\n", filename.c_str());
    if (!PSState::getInstance().load(filename)) {
        return;
    }
    Mixer.stopMusic();
    PSGameFlow *gameflow = dynamic_cast<PSGameFlow *>(SCGameFlow::create());
    gameflow->openSavedGame();
    Game->addActivity(gameflow);
}

// Choix 3 : InstantAction_Setup_E10EB.
void PSMainMenu::OnInstantAction(void) {
    PSInstantAction *instantAction = PSInstantAction::create();
    instantAction->init();
    Game->addActivity(instantAction);
}

// Choix 4 : ObjectViewer_Run_CFD84, morceau 7.
void PSMainMenu::OnViewObject() {
    SCObjectViewer *viewer = SCObjectViewer::create();
    viewer->music_bank = 1;
    viewer->music_track = 7;
    viewer->init();
    Game->addActivity(viewer);
}

// Choix 5 : morceau 5 demandé par le menu, puis Credits_Run_C4440 (MIDGAMES\CREDITS.IFF), sans écran de score.
// Le fond gris (Screen_GrayBackdrop_60DA5) n'est pas porté.
void PSMainMenu::OnCredits(void) {
    Mixer.switchBank(1);
    Mixer.playMusic(5);
    SCCredit *credits = SCCredit::create();
    credits->play_music = false;
    credits->show_score = false;
    credits->init();
    Game->addActivity(credits);
}

void PSMainMenu::checkHotkeys(void) {
    for (MenuEntry &entry : this->entries) {
        if (entry.shown && psMenuKeyPressed(entry.key)) {
            this->choose(entry.choice);
            return;
        }
    }
}

// Titre « Pacific Strike » en (55, 10), ligne (10, 20)-(189, 20) couleur 15, puis un texte par bouton affiché.
void PSMainMenu::drawPanel(void) {
    VGA.activate();
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    VGA.setPalette(&this->palette);
    frameBuffer->drawShape(&this->background);
    frameBuffer->drawShape(&this->panel);
    frameBuffer->line(MENU_X + 10, MENU_Y + 20, MENU_X + 189, MENU_Y + 20, 15);
    if (this->font != nullptr) {
        std::string title = "Pacific Strike";
        Point2D titlePosition = {
            MENU_X + 55,
            MENU_Y + 10
        };
        frameBuffer->printText(this->font, &titlePosition, (char *)title.c_str(), 0, 0, (uint32_t)title.size(), 1, 0);
        for (MenuEntry &entry : this->entries) {
            if (!entry.shown) {
                continue;
            }
            Point2D position = {
                MENU_X + entry.text.x,
                MENU_Y + entry.text.y
            };
            frameBuffer->printText(this->font, &position, (char *)entry.label.c_str(), 0, 0,
                                   (uint32_t)entry.label.size(), 1, 0);
        }
    }
}

void PSMainMenu::drawMenu(void) {
    this->drawPanel();
    Mouse.draw();
    VGA.vSync();
}

void PSMainMenu::runFrame(void) {
    if (!this->pending_activities.empty()) {
        IActivity *next = this->pending_activities.front();
        this->pending_activities.pop();
        Game->addActivity(next);
        return;
    }
    // byte_7D13E et byte_7A178 à 0 : introduction avant le menu, une seule fois.
    if (!this->skip_intro && !this->intro_played) {
        this->intro_played = true;
        this->playIntro();
        return;
    }
    // 2 000 tops sans choix : le menu rend 6 et remet les deux octets à 0 ; le dispatcher le rappelle et
    // l'introduction repasse.
    if (this->now() - this->idle_start >= MENU_IDLE_TICKS) {
        this->skip_intro = false;
        this->intro_played = false;
        this->idle_start = this->now();
        return;
    }
    this->checkButtons();
    if (this->focused) {
        this->checkHotkeys();
    }
    this->drawMenu();
}
