//
//  WOGKillBoardScene.cpp
//  libRealSpace

#include "WOGKillBoardScene.h"

static const int BOARD_SHAPE = 54;
static const int TENT_BOARD_SHAPE = 55;
static const int HEADLINES_ENTRY = 56;
static const int DATES_ENTRY = 57;
static const int BOARD_PALETTE = 9;
static const int FIRST_LINE_Y = 9;
static const int LINE_HEIGHT = 26;
static const int NAME_X = 105;
static const int VICTORIES_X = 270;
static const int NAME_WIDTH = 160;
static const int LETTER_GAP = 1;
static const int SPACE_WIDTH = 6;
static const int EXIT_TOP_Y = 150;
static const int FIRST_ACE = 7;
static const int ROOM_ACES = 2;
static const int TENT_ACES = 3;

static const int PILOT_ORDER[WOGState::SLOT_COUNT] = {
    2,
    5,
    4,
    3,
    0,
    6,
    1,
    7
};

static const std::string ACE_NAMES[WOGState::ACE_COUNT] = {
    "Kenneth Hall",
    "Thomas Madison",
    "Peter MacKenzie",
    "Sam Mitchell",
    "Tony Campbell",
    "Dan Naylor",
    "Louis Rasmussen",
    "Robert Saxon",
    "Roger Smith",
    "Wade Sterling",
    "Hollis Thorpe",
    "Kent Walker",
    "Greg Wallace"
};

WOGKillBoardScene::~WOGKillBoardScene() {
    this->date.releaseShapes();
    this->headline.releaseShapes();
    this->dates.release();
    this->headlines.release();
}

void WOGKillBoardScene::setPage(uint8_t mission, uint8_t date, uint8_t headline) {
    this->mission = mission;
    this->date_page = date;
    this->headline_page = headline;
}

std::vector<SCZone *> *WOGKillBoardScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    this->gameflow_scene = gf;
    this->sceneOpts = sc_opts;
    bool tent = WOGGameState.getVariable(WOGState::FLAG_TENT) != 0;
    this->board.InitFromPakEntry(this->optShps->GetEntry(tent ? TENT_BOARD_SHAPE : BOARD_SHAPE));
    PakEntry *entry = this->optShps->GetEntry(HEADLINES_ENTRY);
    this->headlines.InitFromRAM("HEADLINES", entry->data, entry->size);
    this->headline.InitFromPakEntry(this->headlines.GetEntry(this->headline_page));
    entry = this->optShps->GetEntry(DATES_ENTRY);
    this->dates.InitFromRAM("DATES", entry->data, entry->size);
    this->date.InitFromPakEntry(this->dates.GetEntry(this->date_page));
    this->palette = *VGA.getPalette();
    entry = this->optPals->GetEntry(BOARD_PALETTE);
    ByteStream reader(entry->data, entry->size);
    this->palette.ReadPatch(&reader);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\BOARDFNT.SHP");

    SCZone *zone = new SCZone();
    zone->id = 0;
    zone->active = true;
    zone->onclick = onclick;
    zone->label = new std::string(tent ? "Return to tent" : "Return to common room");
    zone->position.x = 0;
    zone->position.y = EXIT_TOP_Y;
    zone->dimension.x = 320;
    zone->dimension.y = 200 - EXIT_TOP_Y;
    this->zones.push_back(zone);

    this->player_name = this->fitPlayerName();
    printf("WOG KILLBOARD: mission %d, date %d, journal %d, %s\n", this->mission, this->date_page, this->headline_page, tent ? "tente" : "salle commune");
    this->chooseAces();
    for (int slot : PILOT_ORDER) {
        printf("WOG KILLBOARD: %s, %d victoires, %s\n", this->pilotName(slot).c_str(), WOGGameState.slots[slot].value, WOGGameState.slots[slot].flag != 0 ? "affiche" : "absent");
    }
    return &this->zones;
}

// Les as du tableau gagnent au hasard une victoire (4 chances sur 10) à chaque ouverture, sauf au début de la campagne.
void WOGKillBoardScene::chooseAces() {
    bool tent = WOGGameState.getVariable(WOGState::FLAG_TENT) != 0;
    int stage = this->mission / 2 * 10 / (tent ? 36 : 44);
    this->first_ace = FIRST_ACE + stage / 10;
    this->ace_count = tent ? TENT_ACES : ROOM_ACES;
    for (int i = this->first_ace; i < this->first_ace + this->ace_count; i++) {
        bool victory = stage != 0 && std::rand() % 10 > 5;
        if (victory) {
            WOGGameState.ace_victories[i]++;
        }
        printf("WOG KILLBOARD: as %s, %d victoires%s\n", ACE_NAMES[i].c_str(), WOGGameState.ace_victories[i], victory ? ", une de plus" : "");
    }
}

std::string WOGKillBoardScene::fitPlayerName() {
    std::string name = GameState.player_firstname + " " + GameState.player_name;
    if (this->textWidth(name) <= NAME_WIDTH) {
        return name;
    }
    name = GameState.player_firstname.substr(0, 1) + ". " + GameState.player_name;
    while (!name.empty() && this->textWidth(name) > NAME_WIDTH) {
        name.pop_back();
    }
    return name;
}

std::string WOGKillBoardScene::pilotName(int slot) {
    if (slot == 0) {
        return this->player_name;
    }
    return WOGGameState.slots[slot].name;
}

int WOGKillBoardScene::textWidth(const std::string &text) {
    int width = 0;
    for (char letter : text) {
        if (letter == ' ') {
            width += SPACE_WIDTH + LETTER_GAP;
        } else {
            width += VGA.getFrameBuffer()->getJustifiedTextWidth(this->font, std::string(1, letter), 0) + LETTER_GAP;
        }
    }
    return width - LETTER_GAP;
}

void WOGKillBoardScene::printText(int x, int y, const std::string &text) {
    Point2D position = {
        x,
        y
    };
    for (char letter : text) {
        if (letter == ' ') {
            position.x += SPACE_WIDTH + LETTER_GAP;
        } else {
            VGA.getFrameBuffer()->printText(this->font, &position, &letter, 0, 0, 1, LETTER_GAP, 0);
        }
    }
}

void WOGKillBoardScene::printLine(int y, const std::string &name, int victories) {
    this->printText(NAME_X, y, name);
    this->printText(VICTORIES_X, y, std::to_string(victories));
}

void WOGKillBoardScene::checkEscape() {
    Keyboard *keyboard = GameEngine::getInstance().getKeyboard();
    if (keyboard != nullptr && keyboard->isActionJustPressed(InputAction::KEY_ESCAPE)) {
        this->zones[0]->onAction();
    }
}

void WOGKillBoardScene::Render() {
    VGA.setPalette(&this->palette);
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    frameBuffer->drawShape(&this->board);
    int y = FIRST_LINE_Y;
    for (int slot : PILOT_ORDER) {
        if (WOGGameState.slots[slot].flag == 0) {
            continue;
        }
        this->printLine(y, this->pilotName(slot), WOGGameState.slots[slot].value);
        y += LINE_HEIGHT;
    }
    for (int i = this->first_ace; i < this->first_ace + this->ace_count; i++) {
        this->printLine(y, ACE_NAMES[i], WOGGameState.ace_victories[i]);
        y += LINE_HEIGHT;
    }
    frameBuffer->drawShape(this->date.GetShape(1));
    frameBuffer->drawShape(this->headline.GetShape(1));
    this->checkEscape();
}
