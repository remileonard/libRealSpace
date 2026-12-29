#pragma once
#include "precomp.h"
#include "../realspace/RSAirdens.h"

class SCMissionActors;
class SCMission;
class SCSimulatedObject {

protected:

    float last_px{0.0f};
    float last_py{0.0f};
    float last_pz{0.0f};

    int tps{30};
    SCSmokeSet smoke_set;
    int run_iterations{0};
    // temps de vol en secondes, cumulé à chaque pas de ComputeTrajectory
    float elapsed{0.0f};
    // première mise à jour du chercheur à la 5e image de l'original, comme (run_iterations + 1) % 5 == 0
    float seeker_delay{4.0f * ORIGINAL_FRAME_SECONDS};
    bool seekerDue(int tps);
    bool crater_made{false};
    void makeCrater(Vector3D position);
    void craterOnGroundTarget(SCMissionActors *entity, Vector3D position);
    SCRenderer &Renderer = SCRenderer::getInstance();
    RSMixer &Mixer = RSMixer::getInstance();
    float missile_roll{0.0f};
public:
    SCSmokeSet &smokeSet() { return smoke_set; }
    bool is_simulated{false};
    bool guidance{true};
    bool no_gravity{true};
    bool no_thrust{false};
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float vx{0.0f};
    float vy{0.0f};
    float vz{0.0f};

    float azimuthf{0.0f};
    float elevationf{0.0f};

    float weight{1.0f};
    float distance{0.0f};
    bool alive{true};
    RSEntity *obj;
    SCMissionActors *target{nullptr};
    SCSimulatedObject *decoy_target{nullptr};
    SCMissionActors *shooter{nullptr};
    SCMission *mission{nullptr};
    SCSimulatedObject();
    virtual ~SCSimulatedObject();

    void GetPosition(Vector3D *position);
    virtual void Simulate(int tps);
    virtual void Render();
    virtual std::tuple<Vector3D, Vector3D> ComputeTrajectory(int tps);
    bool CheckCollision(SCMissionActors *entity);
    std::string hit_zone{"BIGSPHER"};
    float flightTime() { return this->elapsed; }
    bool usesHitBoxes(SCMissionActors *entity);
    bool touchesHitBoxes(SCMissionActors *entity);
    std::vector<std::string> zonesOnPath(RSEntity *target_entity, const float from[3], const float step[3]);
    bool isBlastWeapon();
    virtual void timeScaleChanged(float ratio);
    void blast(SCMissionActors *touched = nullptr);
    void explode(Vector3D position);
    std::string explosionZone(SCMissionActors *entity, Vector3D position);
    int hit_points{-1};
    static void modelFrame(SCMissionActors *entity, Vector3D &position, Vector3D &right, Vector3D &up, Vector3D &back);
};

class GunSimulatedObject : public SCSimulatedObject {

public:
    void timeScaleChanged(float ratio) override;
    void Simulate(int tps) override;
    void Render() override;
    void renderTracer(void);
    void renderTracerGlow(Vector3D center, Vector3D camera_position, Vector3D color);
    EffectVertex glowVertex(Vector3D position, Vector3D color, float alpha);
    std::tuple<Vector3D, Vector3D> ComputeTrajectory(int tps) override;
    std::tuple<Vector3D, Vector3D> ComputeTrajectoryUntilGround(int tps);
};

class DumbSimulatedObject : public SCSimulatedObject {
    int fps{0};
    int current_frame{0};
public:
    void Simulate(int tps);
    void Render();
};

class AgravSimulatedObject : public DumbSimulatedObject {
    RSAirdens airdens;

public:
    float lifetime_left{0.0f};
    void Simulate(int tps);
    int seekerSignature(int aspec);
};

class GuidedBombSimulatedObject : public SCSimulatedObject {
    Vector3D nose{0.0f, 0.0f, -1.0f};
    Vector3D up{0.0f, 1.0f, 0.0f};
    bool launch_speed_set{false};
    float guided_speed{0.0f};
    RSAirdens airdens;

public:
    void Simulate(int tps);
    std::tuple<Vector3D, Vector3D> ComputeTrajectory(int tps);
};

// AGM-65D : instance MISS (Missile_UpdateSeekerAndFuse_42458) et corps MISS (MissileBody_GuidanceTick_42A4E).
class AgmSimulatedObject : public SCSimulatedObject {
    void dropTarget(const char *reason);
    void explode(Vector3D position);

public:
    void Simulate(int tps);
    std::tuple<Vector3D, Vector3D> ComputeTrajectory(int tps);
};

class EjectionSeatSimulatedObject : public SCSimulatedObject {
    RSEntity *ejection_seat_obj{nullptr};
    RSEntity *pilot_obj{nullptr};
    float ejection_seat_velocity{50.0f};
public:
    EjectionSeatSimulatedObject();
    ~EjectionSeatSimulatedObject();
    void timeScaleChanged(float ratio) override;
    void Simulate(int tps) override;
    void Render() override;
};

class AIEjectedPilotSimulatedObject : public SCSimulatedObject {
    RSAirdens airdens;
    bool released{false};

public:
    RSEntity *released_obj{nullptr};
    void timeScaleChanged(float ratio) override;
    void Simulate(int tps) override;
};

class EjectedPilotSimulatedObject : public SCSimulatedObject {
    RSEntity *ejected_pilot_obj{nullptr};
public:
    EjectedPilotSimulatedObject();
    ~EjectedPilotSimulatedObject();
    void timeScaleChanged(float ratio) override;
    void Simulate(int tps) override;
    void Render() override;
};