//
//  WOGPlane.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"
#include "../strike_commander/SCJetpPlane.h"
#include "WOGEntity.h"
#include "WOGSound.h"

class WOGPlane : public SCJetpPlane {
public:
    static float bulletSpeed(RSEntity *gun);
    bool option_realistic_stall{ true };
    bool option_easy_landing{ true };
    bool option_power_bonus{ true };
    bool option_structural_damage{ true };
    bool option_gyroscopic{ false };
    bool option_coupling{ false };
    bool option_engine_torque{ false };
    bool option_unlimited_fuel{ false };

    bool option_gun_jam{ true };

    WOGPlane(RSArea *area, MISN_PART *part);
    void Simulate() override;
    void InitLoadout() override;
    void Shoot(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;
    void ShootDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;
    float stallSpeed();
    // carburant restant / capacité (aiguille FUEL du cockpit)
    float fuelFraction();
    bool outOfOil();
    void updateEngineSound() override;
    void stopEngineSound();
    // avion présent et entier dont le mixeur joue le moteur
    bool isEngineHeard();
    // compte-tours du joueur (aiguille TACH du cockpit, hauteur et volume du moteur)
    float engineRpm();
    // coups restants de la première arme emportée, sur tous ses postes
    int mainRounds();

protected:
    static constexpr float FIXED_INCIDENCE_DEG = 2.25f;

    WOGJDYN *wog_jdyn{ nullptr };
    bool wog_loaded{ false };
    float power_w{ 0.0f };
    float horsepower{ 0.0f };
    float oil{ 0.0f };
    float wog_gain_engine{ 1.0f };
    float wog_gain_wing{ 1.0f };
    float wog_gain_elevator{ 1.0f };
    float wog_gain_rudder{ 1.0f };
    float wog_gain_aileron{ 1.0f };
    float fuel_leak_kg_s{ 0.0f };
    float oil_leak{ 0.0f };
    float engine_temperature{ 0.0f };
    float fire_timer{ 0.0f };
    bool burning{ false };
    bool structure_broken{ false };
    bool stalled{ false };
    // arrêté au sol (checkStatus : moins de 5 m/s et moins de 20 % de gaz), tenu immobile jusqu'à la fin de l'image
    bool held_on_ground{ false };
    float spin_timer{ 0.0f };

    void loadFromWOGEntity();
    bool isPlayer();
    void readFlightOptions();
    float throttleFraction();
    float componentHealth(const char *const *names, size_t count, bool &found);
    bool componentDamaged(const char *name);
    bool componentDestroyed(const char *name);
    void updateWOGDamageGains();
    void damageComponent(const char *name, float fraction);
    void breakStructure();
    void checkStructure();
    bool groundContactAllowed();
    bool landableGround();
    void burnFuelAndOil(float dt);
    void heatEngine(float dt);
    void igniteEngine();
    void burnStructure(float dt);
    int smokeDamagePercent();
    void updateDamageSmoke() override;
    void limitAIStick();
    // sons de DIGITAL.PAK joués par l'avion (WOG_SON.md § 4)
    float last_load{ 0.0f };
    float structure_sound_timer{ 0.0f };
    float rolling_sound_timer{ 0.0f };
    void playDigital(WOGSound::DigitalEffect effect, const char *reason);
    void playDigitalHeld(WOGSound::DigitalEffect effect);
    // compte-tours (fonction 789ECh) : valeur de départ 65, cible = cran x 15 + 50, 40 unités par seconde
    static constexpr float ENGINE_RPM_START = 65.0f;
    static constexpr float ENGINE_RPM_IDLE = 50.0f;
    static constexpr float ENGINE_RPM_PER_NOTCH = 15.0f;
    static constexpr float ENGINE_RPM_PER_S = 40.0f;
    float engine_rpm{ ENGINE_RPM_START };
    bool engine_running{ false };
    int runningNotch();
    void updateEngineRpm(float dt);
    void updateEngineStartSound();
    float engineSoundPitch(float speed);
    float engineSoundGain(float speed, float distance);
    void requestTune(int tune, const char *reason);
    void checkStructureSound(float load, float maxG);
    void checkRollingSound();
    static const int GUN_KINDS = 2;
    float gun_heat[GUN_KINDS];
    bool gun_jammed[GUN_KINDS];
    bool gun_trigger_held{ false };

    int loadStation(size_t hardpoint, RSEntity::WEAPS *weapon);
    void fireWOG(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission);
    void launchWOG(int hardpoint, SCMissionActors *target, SCMission *mission);
    int fullestStation(uint8_t weaponId);
    int countProjectiles(SCMission *mission, int launchClass, int shooterFilter);
    void testGunJam(int kind);
    void coolGuns(float dt);
    float signedTenths(float tenths);

    void computeLift() override;
    void computeDrag() override;
    void computeThrust() override;
    void processInput() override;
    void checkStatus() override;
    void updateVelocity() override;
    void rotateAttitude(float pitch_rad, float yaw_rad, float roll_rad, float dt) override;
};
