//
//  SCPlane.h
//  libRealSpace
//
//  Created by Rémi LEONARD on 31/08/2024.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//
#pragma once
#ifndef __libRealSpace__SCPlane__
#define __libRealSpace__SCPlane__

#define NAME_LENGTH 8
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#define MEXPLODE 0
#define TPS 20
#define MAX_TURNRATE (600 / TPS)
#define DELAY_FACTOR 4
#define DDELAY TPS / 4
#define DDELAYF TPS / 4.0f

#define G_ACC 32.17f

#define COORD_SCALE 1.0f

class SCMissionActors;
class SCMission;
class SCWeaponPredictor;
class PlaneControlEvent;
class PlaneKinematicEvent;
class PlaneFireEvent;
class PlaneWreckEvent;

struct SCWeaponLoadoutHardPoint {
    RSEntity *objct;
    int nb_weap;
    int rounds{-1};   // munitions encore tirables depuis les objets portes, -1 = pas encore compte (SCPlane::loadoutRounds)
    int hpts_type;
    Point2D hud_pos;
    Vector3D position;
    std::string name;
};

class SCPlane {
    friend class DebugStrike;
    friend class R4DebugFlight;

protected:
    int thrust{0};
    /* maximum flap deflection	*/
    float Fmax{40.0f};
    float Smax{60.0f};

    /* fuel (0 - 12800)		*/

    short climbspeed{0};

    /* fps to knots conversion factor */
    float fps_knots{0.0f};

    int IN_BOX(int llx, int urx, int llz, int urz);

    uint32_t tick_counter{0};

    /* TRUE if the wheels are down	*/
    short wheels{0};
    /* flap and spoiler settings	*/
    int flaps{0};
    int spoilers{0};
    int wheel_index{0};
    int wheel_anim{10};
    
    SCSmokeSet *smoke_set{nullptr};
    bool smoke_falling{ false };
    // traînée de l'avion endommagé (80 % du seuil de perte du JINF), temps cumulé de la fumée de l'épave au sol
    bool smoke_damaged{ false };
    float crash_smoke_time{ 0.0f };
    void updateSmoke();
    // choix de la fumée d'un avion endommagé encore en vol
    virtual void updateDamageSmoke();
    void emitSmokeTrail(float dt);
    // son du moteur en cours (rang de DSOUNDFX.PAK, -1 = aucun), cran de l'image précédente, temps écoulé depuis le début du son
    int engine_sound{ -1 };
    int engine_previous_notch{ 0 };
    float engine_sound_time{ 0.0f };
    virtual void updateEngineSound();
    void playTouchDown();
    // au sol en mode cinématique à l'image précédente : -1 inconnu, 0 en l'air, 1 au sol
    int kinematic_ground{ -1 };

    Vector3D thrust_vector {0.0f, 0.0f, 0.0f};
    Vector3D lift_vector {0.0f, 0.0f, 0.0f};
    Vector3D gravity_vector {0.0f, 0.0f, 0.0f};
    Vector3D drag_vector {0.0f, 0.0f, 0.0f};

    Vector3D acceleration {0.0f, 0.0f, 0.0f};

    float airspeed_in_ms {0.0f};
    virtual void updatePosition() {}
    virtual void updateAcceleration() {}
    virtual void updateVelocity() {}
    virtual void updateForces() {}
    virtual void updateSpeedOfSound() {}
    virtual void checkStatus() {}
    virtual void computeLift() {}
    virtual void computeDrag() {}
    virtual void computeGravity() {}
    virtual void computeThrust() {}
    virtual void processInput() {}
    virtual void updatePlaneStatus() {}
    bool stick_normalized{false};
    float stick_norm_x{0.0f};
    float stick_norm_y{0.0f};
    bool kinematic_mode{false};
    Vector3D kinematic_velocity{0.0f, 0.0f, 0.0f};
    float kinematic_yaw{0.0f};
    float kinematic_pitch{0.0f};
    float kinematic_roll{0.0f};
    void simulateKinematic(float dt);
    virtual void syncKinematicVelocity(float dt);
    void onPlaneKinematic(const PlaneKinematicEvent &event);
    void onPlaneFire(const PlaneFireEvent &event);
    virtual void onPlaneWreck(const PlaneWreckEvent &event);
    SCRenderer &Renderer = SCRenderer::getInstance();
    RSMixer &Mixer = RSMixer::getInstance();
     // Stocke le prédicteur de trajectoire
    SCWeaponPredictor* weapon_predictor = nullptr;
    Vector3D applyGunSpread(Vector3D velocity, float spreadDeg);
    virtual Vector3D gunInitialVelocity(int weapon_hard_point_id);
    // Trajectoire actuellement affichée
    bool is_showing_trajectory{false};
    int trajectory_display_counter{0};

    MessageBus &messageBus = MessageBus::getInstance();
    void onEvent(const EventMessage &event);
    void onPlaneControl(const PlaneControlEvent &event);
    MessageBus::SubscriptionId subscription_id{-1};
    bool gun_firing{false};
public:
    std::unordered_map<std::string, std::unordered_map<std::string, uint16_t>> system_health;
    short alive;
    unsigned int status;
    float flare_timer{0.0f};
    float chaff_timer{0.0f};
    int chaffs{30};
    int flares{30};
    int fuel{0};
    void DeployCountermeasure(bool chaff);
    // WeaponSystem_FrameUpdate_3F8C0 : minuteurs +0x24 missiles, +0x28 bombes, +0x30 paniers, +0x2C canons
    float weapon_timers[4]{0.0f, 0.0f, 0.0f, 0.0f};
    int loadoutRounds(SCWeaponLoadoutHardPoint *hardpoint);
    Vector3D hardpointOffset(int weapon_hard_point_id);
    int weaponTimerSlot(RSEntity *weapon);
    void alignVelocityToNose();
    static int SeekerSignature(RSEntity *weapon, SCMissionActors *candidate, Vector3D reference_velocity);
    bool seekerSees(RSEntity *weapon, SCMissionActors *candidate);
    SCMissionActors *seekerSelect(RSEntity *weapon, SCMissionActors *desired, SCMission *mission);
    static SCMissionActors *SeekerChoose(RSEntity *weapon, SCMissionActors *current, SCSimulatedObject *current_decoy,
                                         SCMission *mission, Vector3D reference_position, Vector3D reference_nose,
                                         Vector3D reference_velocity, SCSimulatedObject **chosen_decoy);
    bool seekerAspectAllows(RSEntity *weapon, SCMissionActors *target);
    bool seekerLocks(RSEntity *weapon, SCMissionActors *target);
    virtual void updateWeaponTimers(float dt);
    float mach{0.0f};
    float g_load{0.0f};
    float Lmax{0.0f};
    float Lmin{0.0f};
    float groundlevel{0.0f};
    // Hauteur de l'origine de l'avion au-dessus du bas de ses roues sorties : groundlevel = sol + ground_clearance (0 : l'origine au sol).
    float ground_clearance{0.0f};
    float inverse_mass{0.0f};
    float elevation_speedf{0.0f};
    float azimuth_speedf{0.0f};

    float m_old_yaw{0.0f};
    float m_old_pitch{0.0f};

    float m_yaw_var{0.0f};
    float m_pitch_var{0.0f};

    float lift_force {0.0f};
    float drag_force {0.0f};
    float gravity_force {0.0f};

    int tps{0};
    int fps{0};
    /* plane velocity */
    float vx{0.0f};
    float vy{0.0f};
    float vz{0.0f};

        /* angle of attack for wing		*/
    float ae{0.0f};

    /* last plane position	*/
    float last_px{0.0f};
    float last_py{0.0f};
    float last_pz{0.0f};

    float x{0.0f};
    float y{0.0f};
    float z{0.0f};

    /* plane acceleration	*/
    float ax{0.0f};
    float ay{0.0f};
    float az{0.0f};

    /* the effect of gravity realtive to tps */
    float gravity{0.0f};
    float thrust_force{0.0f};
    
    /* coefficient of drag	*/
    float Cd{0.0f};
    /* TRUE if wing is stalling	*/
    short wing_stall{0};
    /* speed of sound	*/
    float sos{0.0f};

    int control_stick_x{0};
    int control_stick_y{0};

    float pitch_speed{0.0f};
    float yaw_speed{0.0f};
    float roll_speed{0.0f};

    short on_ground{1};

    int airspeed{0};
    float twist{0.0f};
    float azimuthf{0.0f};
    float elevationf{0.0f};

    float rollers{0.0f};
    float rudder{0.0f};
    float elevator{0.0f};
    RSArea *area{nullptr};
    bool infinite_ammo{false};
    std::vector <SCWeaponLoadoutHardPoint *> weaps_load;
    std::vector <SCSimulatedObject *> weaps_object;
    int selected_weapon{0};
    MISN_PART *object{nullptr};
    SCMissionActors *pilot {nullptr};
    bool takeoff{false};
    bool landed{false};
    bool crached{false};
    bool ejected{false};
    float pitch{0.0f};
    float roll{0.0f};
    float yaw{0.0f};
    Vector3D velocity {0.0f, 0.0f, 0.0f};
    Vector3D position {0.0f, 0.0f, 0.0f};
    Vector3D forward = {0, 0, -1};
    Vector3D angular_velocity {0.0f, 0.0f, 0.0f};
    bool simple_simulation{true};
    /* my ptw matrix, temp matrix	*/
    Matrix ptw;
    Matrix incremental;
    bool disable_azimuth{false};
    int getThrust() const { return thrust; }
    int getWheelIndex() const { return wheel_index; }
    SCPlane(RSArea *area, MISN_PART *part);
    virtual ~SCPlane();
    virtual void init();
    virtual Vector3D worldVelocity();
    float indicatedAirspeed();
    virtual int isOnRunWay();
    void SetThrottle(int throttle);
    int GetThrottle();
    int damagePercent();
    void makeCrashCrater();
    void updateWreck();
    // fait avancer les tirs en vol ; ceux qui sont terminés passent à la mission et quittent la liste
    void updateWeapons();
    void spawnDebris();
    bool isPilotKilled();
    void playMissileLaunch(int weapon_id);
    void SetFlaps();
    void SetSpoilers();
    void SetWheel();
    short GetWheel();
    int GetFlaps();
    int GetSpoilers();

    void SetControlStick(int x, int y);
    // Le manche en -1..1 (axes de vol), sans dependre de la taille de l'ecran ; on = false rend la main au manche en pixels.
    void SetNormalizedStick(bool on, float x, float y) {
        this->stick_normalized = on;
        this->stick_norm_x = x;
        this->stick_norm_y = y;
    }
    virtual void Simulate() {}
    virtual void getPosition(Point3D *position);
    virtual void Render();
    virtual void RenderSimulatedObject();
    virtual void RenderSmoke(); 
    virtual void Shoot(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission);
    virtual void ShootDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission);
    virtual void InitLoadout();
    void clearLoadout();
    void renderPlaneLined();
    // Nouvelle méthode pour simuler un tir
    Vector3D PredictShot(int weapon_hard_point_id, SCMissionActors *target);
    
    // Méthode pour tirer avec ajustement basé sur la prédiction
    void ShootWithPrediction(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission);
    void fireStation(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission, bool allow_prediction);
    void launchOne(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission, bool allow_prediction);
    void launchDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission);
    int fullestHardpoint(uint8_t weapon_id);
    
    // Visualisation de la trajectoire projetée
    void RenderWeaponTrajectories();
    Vector3D getWeaponIntialVector(float speedFactor);
    bool kinematicMode() const { return kinematic_mode; }
    int GetFuel() const { return fuel; }
    virtual float forwardSpeedPerTick() { return vz; }
    virtual float maxRollRate() { return object->entity->jdyn->max_turn_rate_dps; }
};

#endif