#pragma once
#include "PSEntity.h"
#include "PSMissionParser.h"
#include "../strike_commander/precomp.h"
#include "PSState.h"

class PSMissionActorsTurret;

class PSMission : public virtual SCMission {
public:
    static const size_t FLAG_COUNT = 65536;
    PSMission();
    PSMission(std::string mission_name, std::unordered_map<std::string, RSEntity *> *objCache);
    ~PSMission();
    void loadMission() override;
    void loadForPlanning(const std::string &name);
    void update() override;
    void createAiPlane(SCMissionActors *actor) override;
    float groundUnder(SCMissionActors *actor) override;
    SCPlane *createPlane(MISN_PART *part) override;
    void finishScenes() override;
    MissionReport buildReport(const std::string &report_name) override;
    void setGameFlag(uint16_t number, int16_t value);
    void playerEjected(int wound);
    RSEntity *createEntity() override;
    SCPilot *createPilot() override;
    bool applyFlightOptions();
    void addSmoke(Vector3D position, uint16_t azymuth);
    static bool isRunwayName(const std::string &name);
    RSEntity *createRunwayEntity(MISN_PART *part);
    void applyCampaign(const PSMissionParser::Campaign &campaign);
    void loadLaunchWeapons(const PSLaunchPlan &plan);
    SCProg *createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id) override;
    std::unordered_map<SCMissionActors *, SCMissionActors *> random_targets;
    std::unordered_map<SCMissionActors *, size_t> landing_spots;
    std::vector<PSMissionActorsTurret *> turrets;
    bool pilot_seat_view{ false };
    void stopInactiveEngines();
    RSEntity *loadListEntity(uint16_t rank);
    RSEntity *scriptEntity(const std::string &name);
    void planeStrikesShip(SCMissionActors *pilot, SCMissionActors *ship);

protected:
    void createTurrets(SCMissionActors *actor);
    void onMusicUpdate() override;
    void onActorDestroyed(SCMissionActors *actor) override;
    bool usesComponentDamage() override { return false; }
    bool usesHitBoxes(SCSimulatedObject *weapon, SCMissionActors *victim) override;
    bool usesBlast(SCSimulatedObject *weapon) override;
    bool detonate(SCSimulatedObject *weapon, SCMissionActors *touched) override;
    bool blastZone(SCSimulatedObject *weapon, SCMissionActors *victim, float radius, std::string &zone);
    static bool isShip(SCMissionActors *actor);
    std::string selectHitZone(const std::vector<std::string> &zones) override;
    bool usesZoneDamage(SCMissionActors *victim) override;
    bool damageByZone(SCMissionActors *victim, SCSimulatedObject *weapon, int points) override;
    int hitPoints(SCMissionActors *victim, SCSimulatedObject *weapon) override;
    void checkMidairCollisions(float seconds) override;
    bool canCollide(SCMissionActors *actor);
    bool collisionZones(SCMissionActors *first, SCMissionActors *second, float seconds, std::string &first_zone, std::string &second_zone);
    void collidePlane(SCMissionActors *victim, SCMissionActors *other, const std::string &zone);
    static int shellPointsOnPlane(int points, int flight_model);
    static int shellPointsOnShip(int points, int flight_model);
    static int blastPoints(int points, int flight_model);
    uint8_t musicScanEnemies(SCMissionActors *excluded) override;
    bool musicFallback() override;
    bool musicIsPunctuation(int tune) override;

private:
    struct PendingSmoke {
        Vector3D position;
        uint16_t azymuth{ 0 };
    };
    struct PlacedSmoke {
        MISN_PART *part{ nullptr };
        float height{ 0.0f };
    };
    std::vector<PendingSmoke> pending_smokes;
    float flight_score{ 50.0f };
    std::unordered_map<SCMissionActors *, PSState::FlightKills> flight_kills;
    void countDestroyed(SCMissionActors *actor);
    void markKilledPilot(SCMissionActors *actor);
    static bool countsAsKill(EntityType type);
    static int killPoints(SCMissionActors *actor);
    static float optionsFactor();
    std::vector<PlacedSmoke> placed_smokes;
    static const uint8_t SMOKE_ACTOR_ID = 254;
    RSEntity *smoke_entity{ nullptr };
    std::unordered_map<std::string, RSEntity *> script_entities;
    std::unordered_map<RSEntity *, std::unique_ptr<PSEntity>> impact_entities;
    PSEntity *impactEntity(RSEntity *plane);
    static constexpr int CONTACT_POINTS = 100;
    void createSmokes();
    bool musicTuneLocked();
    bool musicTargetWithinRange();
};