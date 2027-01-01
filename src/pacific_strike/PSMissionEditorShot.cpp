#include "PSMissionEditorShot.h"
#include "PSMenuKeys.h"
#include "PSState.h"
#include "PSStringParser.h"

PSMissionEditorShot::PSMissionEditorShot() {
    this->map_position = {
        -28,
        -14
    };
}

void PSMissionEditorShot::setInstantMission(const std::string &mission_file, PSInstantTarget target) {
    this->instant_target = target;
    this->setMission(mission_file);
}

void PSMissionEditorShot::createWideButtons(void) {
    this->addWideButton(23, 1, std::bind(&PSMissionEditorShot::cancel, this));
    this->addWideButton(53, 5, std::bind(&PSMissionEditorShot::clearPage, this));
    this->addWideButton(84, 11, std::bind(&PSMissionEditorShot::showEnemies, this));
    this->addWideButton(113, 9, std::bind(&PSMissionEditorShot::showFriends, this));
    this->addWideButton(143, 13, std::bind(&PSMissionEditorShot::accept, this));
}

void PSMissionEditorShot::preparePlan(const std::string &mission_file) {
    this->planned_mission = new PSMission();
    this->planned_mission->loadForPlanning(mission_file);
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "STRING.IFF");
    PSStringParser strings;
    strings.InitFromRam(entry->data, entry->size);
    this->instant_plan.emplace(strings, mission_file, this->instant_target);
    this->plan = &this->instant_plan->friends;
}

void PSMissionEditorShot::showPage(PSEditorPlan *page) {
    page->refreshChoices();
    this->plan = page;
    this->planChanged();
}

void PSMissionEditorShot::showFriends(void) {
    this->showPage(&this->instant_plan->friends);
}

void PSMissionEditorShot::showEnemies(void) {
    this->showPage(&this->instant_plan->enemies);
}

void PSMissionEditorShot::clearPage(void) {
    this->plan->clear();
    this->planChanged();
}

void PSMissionEditorShot::drawReserve(void) {
}

void PSMissionEditorShot::checkKeyboard(void) {
    if (this->buttons == this->warning_buttons) {
        PSMissionPlanShot::checkKeyboard();
    } else if (psMenuKeyPressed(SDL_SCANCODE_Q)) {
        this->cancel();
    }
}

void PSMissionEditorShot::cancel(void) {
    printf("PS INSTANT ACTION: editeur de mission quitte\n");
    Mouse.setMode(SCMouse::CURSOR);
    this->stop();
}

void PSMissionEditorShot::accept(void) {
    PSInstantPlan &accepted = this->instant_plan.value();
    if (!accepted.friends.has_leader) {
        printf("PS INSTANT ACTION: plan refuse, aucun avion pour le joueur\n");
        this->buttons = this->warning_buttons;
        return;
    }
    accepted.friends.trace("patrouilles du joueur");
    accepted.enemies.trace("patrouilles ennemies");
    PSState::getInstance().instant_plan = accepted;
    Mouse.setMode(SCMouse::CURSOR);
    SCStrike *strike = SCStrike::create();
    strike->init();
    strike->setMission(accepted.mission_name.c_str());
    this->stop();
    Game->addActivity(strike);
}
