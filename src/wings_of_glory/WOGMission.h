//
//  WOGMission.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGIntel.h"
class WOGMission : public virtual SCMission {
public:
    
    static const char *PLAYER_PLANE_MARK;
    static const char *DEFAULT_PLAYER_PLANE;

    WOGMission();
    WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache);
    void loadMission() override;
    void createAiPlane(SCMissionActors *actor) override;
    RSEntity *createEntity() override;
    SCPlane *createPlane(MISN_PART *part);
    void startMusic() override;
    float minAirSpeed(SCPlane *plane) override;
    RSProf *LoadProfile(std::string name) override;
    uint8_t loadout_type{ 0 };
    WOGIntel wog_intel;
    static WOGIntel *intelOf(SCMission *mission);

protected:
    void applyIntel();
    void onMusicUpdate() override;

public:
    static std::string playerPlaneName(const std::string &name);
    static std::string cockpitName(const std::string &plane);
};
