#pragma once
#include "precomp.h"

class SCMission;
class SCAIBrain;


class SCMissionActors {
public:
    bool talkative{true};
    int score{0};
    int plane_down{0};
    int ground_down{0};
    int ship_down{0};
    // la destruction de cet objet a déjà été comptée
    bool kill_counted{false};
    std::string actor_name;
    uint8_t actor_id{0};
    RSProf *profile{nullptr};
    std::vector<PROG> prog;
    std::vector<PROG> on_mission_start;
    std::vector<PROG> on_is_activated;
    std::vector<PROG> on_is_destroyed;
    std::vector<PROG> on_update;
    std::vector<PROG> override_progs;
    std::vector<SCSimulatedObject *> weapons_shooted;
    MISN_PART *object{nullptr};
    SCPlane *plane{nullptr};
    SCPilot *pilot{nullptr};
    SCAIBrain *brain{nullptr};
    SCMission *mission{nullptr};
    SCMissionActors *target{nullptr};
    SCMissionActors *attacker{nullptr};
    SCMissionActors *last_hit_by{nullptr};
    SCSimulatedObject *weapon_shooted_at_me{nullptr};
    prog_op current_objective;
    bool is_active{false};
    bool is_hidden{true};
    bool on_nav_map{false};   // bit 4 de +0x39 (opcodes 0xB6 / 0xB7) : trace sur la carte de navigation
    bool taken_off{false};
    bool is_destroyed{false};
    bool prog_executed{false};
    int health{0};
    int team_id{0};
    static constexpr int NO_TARGET = -1;
    int current_target{NO_TARGET};
    bool current_command_executed{false};
    prog_op current_command{prog_op::OP_NOOP};
    uint8_t current_command_arg;
    uint8_t current_command_arg2{0xFF};
    Vector3D follow_slot{0.0f, 0.0f, 0.0f};   // poste en formation (cote, avant, haut), entite+0x14A
    bool follow_slot_set{false};
    Vector3D aiming_vector{0.0f, 0.0f, 0.0f};
    std::vector<uint8_t> executed_opcodes;
    float wait_timer{0.0f};   // objet de mission +0x3A (opcode WAIT)
    SCSmokeSet *smoke{ nullptr }; // générateur SMKG de l'épave posée à la destruction
    void startSmokeGenerator();
    void updateSmoke(float dt);
    virtual bool deactivate(uint8_t arg);
    virtual bool setMessage(uint8_t arg);
    bool say(uint8_t arg, bool urgent);
    virtual bool ifTargetInSameArea(uint8_t arg);
    virtual bool respondToRadioMessage(int message_id, SCMission *mission, SCMissionActors *sender=nullptr);
    virtual bool activateTarget(uint8_t arg);
    virtual bool setObjective(prog_op command, uint8_t arg);
    // faux pour un objet sans avion qui garde son altitude de mission (Zeppelin, ballon)
    virtual bool restsOnGround();
    virtual int getDistanceToTarget(uint8_t arg);
    virtual int getDistanceToSpot(uint8_t arg);
    virtual void hasBeenHit(SCSimulatedObject *weapon, SCMissionActors *attacker);
    int weaponDamage(SCSimulatedObject *weapon);
    void damageZone(std::string zone, int points);
    bool takeDamage(SCSimulatedObject *weapon);
    int explosion_points{-1};
    std::string explosion_zone;
    bool damagePlane(int points, std::string zone, std::string source);
    void collideWith(SCMissionActors *other, std::string zone, int points);
    SCMissionActors();
    virtual ~SCMissionActors();
private:
    
    AssetManager &Assets = AssetManager::getInstance();
    MessageBus &messageBus = MessageBus::getInstance();
    void onEvent(const EventMessage &event);
    void onGettingHit(const MissionEventActorHit &event);
    void onAIRefresh(const AIRefreshEvent &event);
    void onActorDestroyed(const MissionEventActorDestroyed &event);
    MessageBus::SubscriptionId subscription_id{-1};

protected:
    virtual void onMissionUpdate(const MissionUpdateEvent &event);
};

class SCMissionActorsPlayer : public SCMissionActors {
public:
    bool takeOff(uint8_t arg);
    bool land(uint8_t arg);
    bool flyToWaypoint(uint8_t arg);
    bool flyToArea(uint8_t arg);
    bool setMessage(uint8_t arg) override;
    void hasBeenHit(SCSimulatedObject *weapon, SCMissionActors *attacker) override;
    bool setObjective(prog_op command, uint8_t arg) override;
};

class SCMissionActorsSwpn : public SCMissionActors {
    float target_search_delay{0.0f};
    float fire_delay{0.0f};
    void fireMissile();
    void fireGun();

protected:
    SCMissionActors *findTarget();
    virtual void updateFire();
    virtual bool inFiringArc(const Vector3D &to_target);

public:
    void onMissionUpdate(const MissionUpdateEvent &event) override;
};

// Objet au sol (classe GRND) : roule vers son point sur OP_SET_OBJ_FLY_TO_WP, freine sur tout autre ordre.
class SCMissionActorsGround : public SCMissionActors {
public:
    explicit SCMissionActorsGround(float max_speed = MAX_SPEED);
    bool setObjective(prog_op command, uint8_t arg) override;

protected:
    void onMissionUpdate(const MissionUpdateEvent &event) override;

private:
    static constexpr float MAX_SPEED = 12.5f;
    static constexpr float ACCELERATION = 6.25f;
    static constexpr float TURN_RATE = 25.0f;
    static constexpr float ARRIVAL_DISTANCE = 100.0f;
    static constexpr float SLOPE_PROBE = 5.0f;
    static constexpr float SMOKE_INTERVAL = 0.3f;
    static constexpr float SMOKE_RISE = 5.0f;
    float max_speed;
    float speed{0.0f};
    float heading{0.0f};
    float smoke_wait{SMOKE_INTERVAL};
    bool driving{false};
    bool has_destination{false};
    Vector3D destination;
    // part du déplacement trop petite pour la précision de la position, reportée à l'image suivante
    Vector3D pending_travel;
    void start();
    void steer(float dt);
    void move(float dt);
    void followSlope();
    void emitSmoke(float dt);
};

class SCMissionActorsStrikeBase : public SCMissionActors {
public:
    bool setMessage(uint8_t arg) override;
};