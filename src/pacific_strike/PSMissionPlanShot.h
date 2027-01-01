#pragma once
//
//  PSMissionPlanShot.h
//  libRealSpace
//
//  Préparation d'une mission de Pacific Strike (MEDIT_SCREEN, Gameflow_MeditScreen_E3D9D) : la carte, les trois
//  patrouilles et leurs boutons, et la fenêtre « Player Not Allocated! ».
//

#include "PSFlightPlan.h"
#include "PSMission.h"
#include "PSPlanningMap.h"
#include "PSShot.h"
#include <functional>
#include <optional>
#include <vector>

class PSMissionPlanShot : public PSShot, public Creatable<PSMissionPlanShot> {
public:
    using Creatable<PSMissionPlanShot>::create;
    using Creatable<PSMissionPlanShot>::registerType;

    ~PSMissionPlanShot() override;
    void setMission(const std::string &mission_file);
    void runFrame(void) override;

protected:
    PSMission *planned_mission{ nullptr };
    PSPlanningMap *map{ nullptr };
    std::optional<PSFlightPlan> campaign_plan;
    PSFlightPlan *plan{ nullptr };
    Point2D map_position{
        -50,
        -14
    };
    std::vector<SCButton *> plan_buttons;
    std::vector<SCButton *> warning_buttons;
    std::vector<SCButton *> aircraft_arrows;
    std::vector<SCButton *> mission_arrows;
    std::vector<SCButton *> pilot_arrows;

    RSImageSet *background{ nullptr };
    RSImageSet *arrows{ nullptr };
    RSImageSet *wide_buttons{ nullptr };
    RSImageSet *warning_board{ nullptr };
    RSFont *font{ nullptr };
    RSFont *warning_font{ nullptr };

    void loadScreenImages(void);
    void createButtons(void);
    virtual void createWideButtons(void);
    void addWideButton(int x, size_t image, std::function<void()> action);
    std::vector<SCButton *> addArrows(int y, std::function<void()> next, std::function<void()> previous);
    void updateButtons(void);
    virtual void preparePlan(const std::string &mission_file);
    void checkKeyboard(void) override;
    void edit(void (PSFlightPlan::*action)());
    void editPilot(void (PSFlightPlan::*action)(int), int slot);
    void planChanged(void);
    virtual void accept(void);
    void closeWarning(void);
    void drawTexts(void);
    virtual void drawReserve(void);
    void drawWarning(void);
};
