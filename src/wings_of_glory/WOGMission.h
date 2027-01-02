//
//  WOGMission.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGBrain.h"
#include "WOGIntel.h"
#include "WOGState.h"
class WOGMission : public virtual SCMission {
public:
    
    static const char *PLAYER_PLANE_MARK;
    static const char *DEFAULT_PLAYER_PLANE;

    WOGMission();
    WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache);
    void loadMission() override;
    void update() override;
    // unitEnd du jeu (0xFB50) : remet en jeu un objet inactif, même détruit, s'il y a moins de 8 avions
    void restartActor(int id);
    void orderWingmen(WOGWingOrder order);
    Vector3D activationOrigin(SCMissionActors *actor) override;
    void placeRelativeToPlayer(SCMissionActors *actor) override;
    SCPilot *createPilot() override;
    RSEntity *createEntity() override;
    // scripts de mission de Wings of Glory (WOGProg)
    SCProg *createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id) override;
    SCPlane *createPlane(MISN_PART *part) override;
    void startMusic() override;
    int hitPoints(SCMissionActors *victim, SCSimulatedObject *weapon) override;
    // épave de Zeppelin qui se brise : explosion du chunk EXPL et son
    void explodeWreck(SCMissionActors *actor);
    float minAirSpeed(SCPlane *plane) override;
    // Music_RequestTune_6769C : morceau demandé par le jeu (WOGPlane)
    void requestTune(int tune, const char *reason);
    RSProf *LoadProfile(std::string name) override;
    uint8_t loadout_type{ 0 };
    WOGIntel wog_intel;
    // Mission::landed du jeu : code de sortie du joueur posé (posé, loin de la base, capturé), EXIT_NONE en vol
    uint8_t landing_exit{ WOGState::EXIT_NONE };
    bool landing_shown{ false };
    // campaignFail du jeu : un allié abattu par le joueur, ou touché par ses balles quand il n'y a plus d'ennemi
    bool friend_attacked{ false };
    void onPlayerLanded() override;
    MissionReport buildReport(const std::string &report_name) override;
    static WOGIntel *intelOf(SCMission *mission);

protected:
    static constexpr int MAX_PLANES = 8;
    static constexpr float MIN_START_ALTITUDE = 300.0f;
    static constexpr float HOME_RADIUS = 3000.0f;
    static constexpr float VEHICLE_MAX_SPEED = 8.0f;
    static constexpr int TEAM_ENEMY = 255;
    static constexpr int TEAM_FRIEND = 1;
    static constexpr float MUSIC_ENEMY_RANGE = 10000.0f;
    static constexpr float MUSIC_HEAVY_DAMAGE = 0.3f;
    bool player_was_flying{ false };
    int countEnemies();
    void noteFriendAttacked(SCMissionActors *victim, const char *reason);
    float homeDistance();
    void applyIntel();
    int countPlanes();
    void rebuildActor(SCMissionActors *actor);
    void playExplosionSound(SCMissionActors *actor);
    void addScore(SCMissionActors *victim);
    void onMusicUpdate() override;
    void updatePlayerMusic() override;
    uint8_t musicScanEnemies(SCMissionActors *excluded) override;
    bool musicFallback() override;
    bool musicIsPunctuation(int tune) override;
    void playerVictoryMusic(SCMissionActors *victim);
    void onActorDestroyed(SCMissionActors *actor) override;
    bool usesComponentDamage() override { return false; }

public:
    static std::string playerPlaneName(const std::string &name);
    std::string cockpitFromTable(const std::string &plane) override;
};
