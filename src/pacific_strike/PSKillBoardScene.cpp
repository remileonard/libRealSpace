#include "PSKillBoardScene.h"

static const int BOARD_SHAPE = 59;
static const int BOARD_PALETTE = 10;
static const int FIRST_LINE_Y = 57;
static const int LINE_HEIGHT = 12;
static const int NAME_X = 27;
static const int AIR_RIGHT_X = 203;
static const int SHIPS_RIGHT_X = 247;
static const int GROUND_RIGHT_X = 287;
static const int EXIT_TOP_Y = 150;

std::vector<SCZone *> *PSKillBoardScene::init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) {
    this->gameflow_scene = gf;
    this->sceneOpts = sc_opts;
    this->board.InitFromPakEntry(this->optShps->GetEntry(BOARD_SHAPE));
    this->palette = *VGA.getPalette();
    ByteStream paletteReader;
    paletteReader.Set(this->optPals->GetEntry(BOARD_PALETTE)->data, this->optPals->GetEntry(BOARD_PALETTE)->size);
    this->palette.ReadPatch(&paletteReader);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\BOARDFNT.SHP");

    SCZone *zone = new SCZone();
    zone->id = 0;
    zone->active = true;
    zone->onclick = onclick;
    zone->label = new std::string("Return to Mess Hall");
    zone->position.x = 0;
    zone->position.y = EXIT_TOP_Y;
    zone->dimension.x = 320;
    zone->dimension.y = 200 - EXIT_TOP_Y;
    this->zones.push_back(zone);

    this->player_name = GameState.player_callsign;
    while (!this->player_name.empty() && this->textWidth(this->player_name) > PLAYER_NAME_WIDTH) {
        this->player_name.pop_back();
    }
    this->sortPilots();
    for (int pilot : this->order) {
        const PSState::PilotRecord &record = PSGameState.pilots[pilot];
        const std::string &name = pilot == PSState::PILOT_PLAYER ? this->player_name : record.name;
        printf("PS KILLBOARD: %s, %d avions, %d navires, %d au sol, %s\n", name.c_str(), record.air, record.ships, record.ground, this->pilotShown(pilot) ? "affiche" : "absent");
    }
    return &this->zones;
}

int PSKillBoardScene::pilotTotal(int pilot) {
    const PSState::PilotRecord &record = PSGameState.pilots[pilot];
    return record.air + record.ships + record.ground;
}

bool PSKillBoardScene::pilotShown(int pilot) {
    if (pilot == PSState::PILOT_PLAYER) {
        return true;
    }
    return PSGameState.getFlag(PSState::pilotStatusVariable(pilot)) == PSState::PILOT_AVAILABLE;
}

void PSKillBoardScene::sortPilots() {
    this->order.clear();
    for (int pilot = 0; pilot < PSState::PILOT_COUNT; pilot++) {
        size_t rank = this->order.size();
        while (rank > 0 && this->pilotTotal(pilot) > this->pilotTotal(this->order[rank - 1])) {
            rank--;
        }
        this->order.insert(this->order.begin() + rank, pilot);
    }
}

int PSKillBoardScene::textWidth(const std::string &text) {
    return VGA.getFrameBuffer()->getJustifiedTextWidth(this->font, text, 0);
}

void PSKillBoardScene::printLeft(int x, int y, const std::string &text) {
    Point2D position = {
        x,
        y
    };
    VGA.getFrameBuffer()->printText(this->font, &position, (char *)text.c_str(), 0, 0, (uint32_t)text.size(), 0, 0);
}

void PSKillBoardScene::printRight(int x, int y, const std::string &text) {
    this->printLeft(x - this->textWidth(text), y, text);
}

void PSKillBoardScene::checkEscape() {
    Keyboard *keyboard = GameEngine::getInstance().getKeyboard();
    if (keyboard != nullptr && keyboard->isActionJustPressed(InputAction::KEY_ESCAPE)) {
        this->zones[0]->onAction();
    }
}

void PSKillBoardScene::Render() {
    VGA.setPalette(&this->palette);
    FrameBuffer *frameBuffer = VGA.getFrameBuffer();
    frameBuffer->clear();
    frameBuffer->drawShape(&this->board);
    int y = FIRST_LINE_Y;
    for (int pilot : this->order) {
        if (!this->pilotShown(pilot)) {
            continue;
        }
        const PSState::PilotRecord &record = PSGameState.pilots[pilot];
        this->printLeft(NAME_X, y, pilot == PSState::PILOT_PLAYER ? this->player_name : record.name);
        this->printRight(AIR_RIGHT_X, y, std::to_string(record.air));
        this->printRight(SHIPS_RIGHT_X, y, std::to_string(record.ships));
        this->printRight(GROUND_RIGHT_X, y, std::to_string(record.ground));
        y += LINE_HEIGHT;
    }
    this->checkEscape();
}
