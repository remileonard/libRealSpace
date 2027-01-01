#pragma once
//
//  PSMissionEditorShot.h
//  libRealSpace
//
//  Éditeur de mission d'Instant Action de Pacific Strike (sub_DB462) : l'écran de préparation de mission, avec une page
//  pour les patrouilles du joueur (USA) et une pour les patrouilles ennemies (JAPAN).
//

#include "PSInstantPlan.h"
#include "PSMissionPlanShot.h"

class PSMissionEditorShot : public PSMissionPlanShot, public Creatable<PSMissionEditorShot> {
public:
    using Creatable<PSMissionEditorShot>::create;
    using Creatable<PSMissionEditorShot>::registerType;

    PSMissionEditorShot();
    void setInstantMission(const std::string &mission_file, PSInstantTarget target);

protected:
    std::optional<PSInstantPlan> instant_plan;
    PSInstantTarget instant_target{ INSTANT_LAND_ATTACK };

    void createWideButtons(void) override;
    void preparePlan(const std::string &mission_file) override;
    void checkKeyboard(void) override;
    void accept(void) override;
    void drawReserve(void) override;
    void showPage(PSEditorPlan *page);
    void showFriends(void);
    void showEnemies(void);
    void clearPage(void);
    void cancel(void);
};
