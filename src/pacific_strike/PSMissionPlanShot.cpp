#include "PSMissionPlanShot.h"
#include "PSMenuKeys.h"
#include "PSState.h"
#include "PSStringParser.h"

static const int NEXT_X = 307;
static const int PREVIOUS_X = 200;
static const int VALUE_X = 215;
static const int WIDE_BUTTON_Y = 175;
static const int WARNING_X = 70;
static const int WARNING_Y = 70;
static const int PILOT_Y[PSFlightPlan::PLANES_PER_FLIGHT] = {
    110,
    135,
    160,
    185
};

PSMissionPlanShot::~PSMissionPlanShot() {
    this->buttons.clear();
    for (std::vector<SCButton *> *group : { &this->plan_buttons, &this->warning_buttons }) {
        for (SCButton *button : *group) {
            delete button;
        }
    }
    delete this->map;
    delete this->planned_mission;
    SCShot::releaseImages(this->background);
    SCShot::releaseImages(this->arrows);
    SCShot::releaseImages(this->wide_buttons);
    SCShot::releaseImages(this->warning_board);
}

void PSMissionPlanShot::loadScreenImages(void) {
    const std::string filename = Assets.gameflow_root_path + "MEDIT.PAK";
    this->loadPalette(filename, 0);
    TreEntry *file = Assets.GetEntryByName(filename);
    PakArchive archive;
    archive.InitFromRAM("MEDIT.PAK", file->data, file->size);
    this->background = new RSImageSet();
    this->background->InitFromPakEntry(archive.GetEntry(1));
    this->arrows = new RSImageSet();
    this->arrows->InitFromPakEntry(archive.GetEntry(2));
    this->wide_buttons = new RSImageSet();
    this->wide_buttons->InitFromPakEntry(archive.GetEntry(3));
    archive.release();

    TreEntry *board = Assets.GetEntryByName("..\\..\\DATA\\FONTS\\GAMEBRD.SHP");
    PakArchive board_archive;
    board_archive.InitFromRAM("GAMEBRD.SHP", board->data, board->size);
    this->warning_board = new RSImageSet();
    this->warning_board->InitFromSubPakEntry(&board_archive);
    this->font = FontManager.GetFont("..\\..\\DATA\\FONTS\\SM-FONT.SHP");
    this->warning_font = FontManager.GetFont("..\\..\\DATA\\FONTS\\CSML.SHP");
}

std::vector<SCButton *> PSMissionPlanShot::addArrows(int y, std::function<void()> next, std::function<void()> previous) {
    SCButton *next_button = new SCButton();
    next_button->initBehavior(next, { NEXT_X, y }, { 9, 9 });
    next_button->appearance[SCButton::APR_UP] = *this->arrows->GetShape(3);
    next_button->appearance[SCButton::APR_DOWN] = *this->arrows->GetShape(4);
    SCButton *previous_button = new SCButton();
    previous_button->initBehavior(previous, { PREVIOUS_X, y }, { 9, 9 });
    previous_button->appearance[SCButton::APR_UP] = *this->arrows->GetShape(1);
    previous_button->appearance[SCButton::APR_DOWN] = *this->arrows->GetShape(2);
    std::vector<SCButton *> added;
    added.push_back(next_button);
    added.push_back(previous_button);
    this->plan_buttons.insert(this->plan_buttons.end(), added.begin(), added.end());
    return added;
}

void PSMissionPlanShot::addWideButton(int x, size_t image, std::function<void()> action) {
    SCButton *button = new SCButton();
    button->initBehavior(action, { x, WIDE_BUTTON_Y }, { 31, 19 });
    button->appearance[SCButton::APR_UP] = *this->wide_buttons->GetShape(image);
    button->appearance[SCButton::APR_DOWN] = *this->wide_buttons->GetShape(image + 1);
    this->plan_buttons.push_back(button);
}

void PSMissionPlanShot::createWideButtons(void) {
    this->addWideButton(38, 1, std::bind(&PSMissionPlanShot::accept, this));
}

void PSMissionPlanShot::createButtons(void) {
    this->createWideButtons();
    this->addArrows(18, std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::nextFlight), std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::previousFlight));
    this->aircraft_arrows = this->addArrows(34, std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::nextAircraft), std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::previousAircraft));
    this->addArrows(50, std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::addPlane), std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::removePlane));
    this->mission_arrows = this->addArrows(66, std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::nextMission), std::bind(&PSMissionPlanShot::edit, this, &PSFlightPlan::previousMission));
    for (int slot = 1; slot <= PSFlightPlan::PLANES_PER_FLIGHT; slot++) {
        std::vector<SCButton *> added = this->addArrows(PILOT_Y[slot - 1], std::bind(&PSMissionPlanShot::editPilot, this, &PSFlightPlan::nextPilot, slot), std::bind(&PSMissionPlanShot::editPilot, this, &PSFlightPlan::previousPilot, slot));
        this->pilot_arrows.insert(this->pilot_arrows.end(), added.begin(), added.end());
    }
    for (SCButton *plan_button : this->plan_buttons) {
        plan_button->appearance[SCButton::APR_UP].SetPosition(&plan_button->position);
        plan_button->appearance[SCButton::APR_DOWN].SetPosition(&plan_button->position);
    }
    SCButton *button = new SCButton();
    button->initBehavior(std::bind(&PSMissionPlanShot::closeWarning, this), { WARNING_X + 60, WARNING_Y + 45 }, { 39, 19 });
    this->warning_buttons.push_back(button);
    this->buttons = this->plan_buttons;
    psMenuKeyAction(SDL_SCANCODE_Q);
}

void PSMissionPlanShot::updateButtons(void) {
    const PSFlightPlan::Flight &flight = this->plan->currentFlight();
    for (SCButton *arrow : this->aircraft_arrows) {
        arrow->setEnable(flight.planes == 0);
    }
    for (SCButton *arrow : this->mission_arrows) {
        arrow->setEnable(flight.planes > 0);
    }
    for (size_t i = 0; i < this->pilot_arrows.size(); i++) {
        int slot = (int)i / 2 + 1;
        this->pilot_arrows[i]->setEnable(slot <= flight.planes && !flight.locked[slot]);
    }
}

void PSMissionPlanShot::preparePlan(const std::string &mission_file) {
    PSState &state = PSState::getInstance();
    if (!state.original_plan.has_value()) {
        state.setFlag(PSState::FLAG_MISSION_EDITED, 0);
    }
    this->planned_mission = new PSMission();
    this->planned_mission->loadForPlanning(mission_file);
    if (!state.original_plan.has_value()) {
        TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
        PSStringParser strings;
        strings.InitFromRam(entry->data, entry->size);
        PSFlightPlan original(strings);
        original.setup((PSMissionParser *)this->planned_mission->mission);
        original.takePlanes();
        state.original_plan = original;
        state.setFlag(PSState::FLAG_MISSION_EDITED, 1);
        original.trace("plan d'origine de la mission");
    }
    this->campaign_plan = state.flight_plan.has_value() ? state.flight_plan : state.original_plan;
    this->plan = &this->campaign_plan.value();
    this->plan->open();
}

void PSMissionPlanShot::setMission(const std::string &mission_file) {
    this->loadScreenImages();
    this->createButtons();
    this->preparePlan(mission_file);
    this->updateButtons();
    this->map = new PSPlanningMap();
    this->map->setMission(this->planned_mission);
}

void PSMissionPlanShot::checkKeyboard(void) {
    if (this->buttons == this->warning_buttons) {
        if (Game->getKeyboard()->isActionJustPressed(InputAction::KEY_ESCAPE)) {
            this->closeWarning();
        }
    } else if (psMenuKeyPressed(SDL_SCANCODE_Q)) {
        this->accept();
    }
}

void PSMissionPlanShot::accept(void) {
    if (!this->plan->has_leader) {
        printf("PS MEDIT: plan refuse, aucun avion pour le joueur\n");
        this->buttons = this->warning_buttons;
        return;
    }
    this->plan->trace("plan accepte");
    this->plan->setMissionFlags();
    PSState::getInstance().flight_plan = this->campaign_plan;
    Mouse.setMode(SCMouse::CURSOR);
    Game->stopTopActivity();
}

void PSMissionPlanShot::closeWarning(void) {
    this->buttons = this->plan_buttons;
}

void PSMissionPlanShot::edit(void (PSFlightPlan::*action)()) {
    (this->plan->*action)();
    this->planChanged();
}

void PSMissionPlanShot::editPilot(void (PSFlightPlan::*action)(int), int slot) {
    (this->plan->*action)(slot);
    this->planChanged();
}

void PSMissionPlanShot::planChanged(void) {
    this->updateButtons();
    printf("PS MEDIT: patrouille %d, %d %s, %s, reserve %d\n", this->plan->current + 1, this->plan->currentFlight().planes, this->plan->aircraftName().c_str(), this->plan->missionName().c_str(), this->plan->planesInReserve());
}

void PSMissionPlanShot::drawReserve(void) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->printText(this->font, { VALUE_X, 77 }, "Planes In Reserve: " + std::to_string(this->plan->planesInReserve()), 0);
    fb->printText(this->font, { VALUE_X, 87 }, "Planes to Allocate: " + std::to_string(PSFlightPlan::PLANES_IN_PLAN - this->plan->planesAllocated()), 0);
}

void PSMissionPlanShot::drawTexts(void) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    int planes = this->plan->currentFlight().planes;
    fb->printText(this->font, { 246, 10 }, "Sortie", 0);
    fb->printText(this->font, { VALUE_X, 18 }, std::to_string(this->plan->current + 1), 0);
    fb->printText(this->font, { 246, 26 }, "Plane", 0);
    fb->printText(this->font, { VALUE_X, 34 }, this->plan->aircraftName(), 0);
    fb->printText(this->font, { 241, 42 }, "Allocated", 0);
    fb->printText(this->font, { VALUE_X, 50 }, std::to_string(planes), 0);
    this->drawReserve();
    if (planes == 0) {
        return;
    }
    fb->printText(this->font, { 245, 58 }, "Objective", 0);
    fb->printText(this->font, { VALUE_X, 66 }, this->plan->missionName(), 0);
    for (int slot = 1; slot <= planes; slot++) {
        fb->printText(this->font, { 246, PILOT_Y[slot - 1] - 10 }, "Pilot", 0);
        fb->printText(this->font, { VALUE_X, PILOT_Y[slot - 1] }, this->plan->pilotName(slot), 0);
    }
}

void PSMissionPlanShot::drawWarning(void) {
    FrameBuffer *fb = VGA.getFrameBuffer();
    Point2D corner = { WARNING_X, WARNING_Y };
    this->warning_board->GetShape(1)->SetPosition(&corner);
    fb->drawShape(this->warning_board->GetShape(1));
    fb->printText(this->warning_font, { WARNING_X + 10, WARNING_Y + 20 }, "Player Not Allocated!", 0);
    fb->printText(this->warning_font, { WARNING_X + 55, WARNING_Y + 45 }, "Continue", 0);
}

void PSMissionPlanShot::runFrame(void) {
    this->checkButtons();
    if (this->isRunning()) {
        this->checkKeyboard();
    }
    if (!this->isRunning()) {
        return;
    }
    VGA.activate();
    VGA.setPalette(&this->palette);
    VGA.getFrameBuffer()->fillWithColor(0);
    this->map->draw(this->map_position.x, this->map_position.y);
    VGA.getFrameBuffer()->drawShape(this->background->GetShape(1));
    for (SCButton *button : this->plan_buttons) {
        if (button->isEnabled()) {
            VGA.getFrameBuffer()->drawShape(&button->appearance[button->getAppearance()]);
        }
    }
    this->drawTexts();
    if (this->buttons == this->warning_buttons) {
        this->drawWarning();
    }
    Mouse.draw();
    VGA.vSync();
}
