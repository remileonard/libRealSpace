//
//  R4DebugGame.cpp
//  libRealSpace
//
#include "R4DebugGame.h"
#include "../../engine/gametimer.h"
#include "../../r4game/R4Renderer.h"
#include "R4DebugHome.h"
#include "R4DebugObjectViewer.h"
#include "R4DebugSoundPlayer.h"

R4DebugGame::R4DebugGame() {
}

R4DebugGame::~R4DebugGame() {
}

R4DebugGame *R4DebugGame::current() {
    return dynamic_cast<R4DebugGame *>(&GameEngine::getInstance());
}

void R4DebugGame::request(Launch launch) {
    this->pending_ = launch;
}

// GameEngine::run, with the activity asked by the menu started at the start of the frame
void R4DebugGame::run(void) {
    IActivity *currentActivity;
    while (activities.size() > 0) {
        GameTimer::getInstance().update();
        pumpEvents();
        this->launchPending();
        currentActivity = activities.top();
        if (currentActivity->isRunning()) {
            currentActivity->focus();
            currentActivity->runFrame();
        } else {
            activities.pop();
            delete currentActivity;
        }
        Screen->refresh();
        Mouse.flushEvents();
    }
}

// the activities over R4DebugHome, and the map of the renderer: a new area can take the address of the old one, that
// R4Renderer::useArea would take for the area already made
void R4DebugGame::closeActivities() {
    while (activities.size() > 1) {
        IActivity *activity = activities.top();
        activities.pop();
        delete activity;
    }
    R4Renderer *renderer = R4Renderer::current();
    if (renderer != nullptr && renderer->active()) {
        renderer->useArea(nullptr);
    }
    printf("R4DebugGame: activities closed, map of the renderer reset\n");
}

void R4DebugGame::launchPending() {
    const Launch launch = this->pending_;
    if (launch == Launch::NONE) {
        return;
    }
    this->pending_ = Launch::NONE;
    this->closeActivities();
    switch (launch) {
    case Launch::MISSION_SC: {
        SCStrike *flight = SCStrike::create();
        flight->init();
        flight->setMission("MISN-1A.IFF");
        this->addActivity(flight);
        printf("R4DebugGame: test mission SC (MISN-1A.IFF)\n");
    } break;
    case Launch::OBJECT_VIEWER: {
        R4DebugObjectViewer *viewer = new R4DebugObjectViewer();
        viewer->init();
        this->addActivity(viewer);
        printf("R4DebugGame: object viewer\n");
    } break;
    case Launch::SOUND_PLAYER: {
        R4DebugSoundPlayer *player = new R4DebugSoundPlayer();
        player->init();
        this->addActivity(player);
        printf("R4DebugGame: sound player\n");
    } break;
    default:
        printf("R4DebugGame: home\n");
        break;
    }
}
