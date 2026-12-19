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
    // scripts de mission de Wings of Glory (WOGProg)
    SCProg *createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id) override;
    SCPlane *createPlane(MISN_PART *part);
    void startMusic() override;
    float minAirSpeed(SCPlane *plane) override;
    // Music_RequestTune_6769C : morceau demandé par le jeu (WOGPlane)
    void requestTune(int tune, const char *reason);
    RSProf *LoadProfile(std::string name) override;
    uint8_t loadout_type{ 0 };
    WOGIntel wog_intel;
    static WOGIntel *intelOf(SCMission *mission);

protected:
    void applyIntel();
    void onMusicUpdate() override;
    void onActorDestroyed(SCMissionActors *actor) override;
    bool usesComponentDamage() override { return false; }

public:
    static std::string playerPlaneName(const std::string &name);
    static std::string cockpitName(const std::string &plane);
};
