//
//  WOGStrike.cpp
//  libRealSpace

#include "WOGStrike.h"
#include "WOGVirtualCockpit.h"
#include "WOGFlightOptions.h"

WOGStrike::WOGStrike() {
}

WOGStrike::~WOGStrike() {
}

SCMission *WOGStrike::createMission(char const *missionName) {
    return new WOGMission(missionName, &object_cache);
}

SCCockpit *WOGStrike::createCockpit() {
    return new WOGCockpit();
}

// WOGStrike::createCockpit rend toujours un WOGCockpit
SCVirtualCockpit *WOGStrike::createVirtualCockpit(SCCockpit *cockpit) {
    return new WOGVirtualCockpit(static_cast<WOGCockpit *>(cockpit));
}

// panneau d'options du vol de Wings of Glory (OPTMENU.PAK) et son écran de sortie (RESTART.SHP)
SCFlightOptions *WOGStrike::createFlightOptions() {
    return new WOGFlightOptions();
}

void WOGStrike::afterInput() {
    WOGMission *mission = dynamic_cast<WOGMission *>(this->current_mission);
    if (mission->landing_shown || mission->landing_exit == WOGState::EXIT_NONE) {
        return;
    }
    if (this->flight_options != nullptr && this->flight_options->is_open) {
        return;
    }
    mission->landing_shown = true;
    bool captured = mission->landing_exit == WOGState::EXIT_CAPTURED;
    this->openFlightOptions();
    this->flight_options->openExitGame(captured ? SCFlightOptions::EXIT_MODE_CAPTURED : SCFlightOptions::EXIT_MODE_LANDED);
}

void WOGStrike::applyExitChoice(SCFlightOptions::ExitChoice choice) {
    if (choice == SCFlightOptions::EXIT_CHOICE_ABORT) {
        this->current_mission->setExitCode(WOGState::EXIT_ABORTED, "ABORT");
        this->stopAllSounds("mission abandonnee");
    } else if (choice == SCFlightOptions::EXIT_CHOICE_CONTINUE) {
        this->endMission();
    } else {
        SCStrike::applyExitChoice(choice);
    }
}

// CONTINUE de l'écran de sortie (Options::restartMenu) : joueur tué, posé, ou mission terminée en vol
void WOGStrike::endMission() {
    WOGMission *mission = dynamic_cast<WOGMission *>(this->current_mission);
    if (mission->exit_code == WOGState::EXIT_NONE) {
        bool lost = this->isPlayerKilled() || this->player_plane->ejected || !mission->player->object->alive;
        uint8_t code = WOGState::EXIT_LANDED;
        const char *reason = "CONTINUE";
        if (lost) {
            code = WOGState::EXIT_KILLED;
            reason = "CONTINUE, avion du joueur perdu";
        } else if (mission->landing_exit != WOGState::EXIT_NONE) {
            code = mission->landing_exit;
            reason = "CONTINUE, joueur pose";
        }
        mission->setExitCode(code, reason);
    }
    this->stopAllSounds("fin de mission demandee");
}
