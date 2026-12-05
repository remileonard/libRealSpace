//
//  WOGPlane.h
//  libRealSpace
//
//  Modèle de vol de Wings of Glory, lu dans EGLORY.EXE (strike_commander_re/analysis/wings/IMPL_WOG_PHYSIQUE.md).
//
#pragma once
#include "../strike_commander/precomp.h"
#include "../strike_commander/SCJetpPlane.h"
#include "WOGEntity.h"

// SCJetpPlane avec les forces, les commandes, le contact avec le sol, la casse de structure, le carburant et l'huile
// de Wings of Glory. L'intégration (position, matrice d'orientation, vitesse) et la gravité sont celles de
// SCJetpPlane, comme le servo d'attitude, que les deux jeux partagent.
class WOGPlane : public SCJetpPlane {
public:
    // options de réalisme de GLORY.EXE : octets globaux du programme, pas encore reliés au menu ni à la configuration
    // octet BCC60h : décrochage réaliste (portance nulle au-delà du décrochage, avion du joueur)
    bool option_realistic_stall{ true };
    // octet BCC61h : atterrissage facile (limites du contact avec le sol doublées)
    bool option_easy_landing{ false };
    // octet BCC67h : puissance augmentée de l'avion du joueur (+ 1/2 pour 70 ch, + 1/8 sinon)
    bool option_power_bonus{ false };
    // octet BCC68h : casse de structure (vitesse à ne pas dépasser, facteur de charge)
    bool option_structural_damage{ true };
    // octet BFDD4h : effet gyroscopique sur le tangage
    bool option_gyroscopic{ true };
    // octet BFDD8h : dièdre, lacet induit par le roulis, vrille
    bool option_coupling{ true };
    // octet BFDF4h : couple moteur sur le roulis
    bool option_engine_torque{ true };
    // drapeau 765 du jeu : carburant illimité
    bool option_unlimited_fuel{ false };

    // octet BCC66h : enrayage des mitrailleuses (avion du joueur) ; les munitions illimitées (octet BCC63h) sont
    // SCPlane::infinite_ammo
    bool option_gun_jam{ true };

    WOGPlane(float LmaxDEF, float LminDEF, float Fmax, float Smax, float ELEVF_CSTE, float ROLLFF_CSTE, float s, float W, float fuel_weight, float Mthrust, float b, float ie_pi_AR, int MIN_LIFT_SPEED, RSArea *area, float x, float y, float z);
    void Simulate() override;
    // WeaponSystem_LoadStations_41DF0 et la pose des postes (421BC, 41B2C) d'EGLORY.EXE
    void InitLoadout() override;
    void Shoot(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;
    void ShootDirect(int weapon_hard_point_id, SCMissionActors *target, SCMission *mission) override;

protected:
    // Aero_AoAWithIncidence_75E38 : calage fixe ajouté à l'incidence (add 240h)
    static constexpr float FIXED_INCIDENCE_DEG = 2.25f;

    WOGJDYN *wog_jdyn{ nullptr };
    bool wog_loaded{ false };
    // puissance du moteur (W)
    float power_w{ 0.0f };
    // chunk THRS (chevaux), pour l'option de puissance augmentée
    float horsepower{ 0.0f };
    // huile restante (pleine = champ 3)
    float oil{ 0.0f };

    // gains de dégâts (JDYN_UpdateDamageGains_7714C)
    float wog_gain_engine{ 1.0f };
    float wog_gain_wing{ 1.0f };
    float wog_gain_elevator{ 1.0f };
    float wog_gain_rudder{ 1.0f };
    float wog_gain_aileron{ 1.0f };
    // fuites (par seconde) : carburant en kg, huile en part de la quantité pleine
    float fuel_leak_kg_s{ 0.0f };
    float oil_leak{ 0.0f };

    // ailes et gouvernes cassées (bit 10h de [avion+104h])
    bool structure_broken{ false };
    // décrochage en cours (bit 8 de [avion+104h], posé par Aero_ComputeLiftAndSideForce_75E7C)
    bool stalled{ false };
    // durée de la vrille au décrochage (BEE9Ch), bornée à 1 s
    float spin_timer{ 0.0f };

    void loadFromWOGEntity();
    bool isPlayer();
    float throttleFraction();
    float componentHealth(const char *const *names, size_t count, bool &found);
    bool componentDamaged(const char *name);
    bool componentDestroyed(const char *name);
    void updateWOGDamageGains();
    void breakStructure();
    void checkStructure();
    bool groundContactAllowed();
    bool landableGround();
    void burnFuelAndOil(float dt);
    void limitAIStick();

    // mitrailleuses : 0 = canons synchronisés (masque 2048), 1 = Lewis (masque 8192)
    static const int GUN_KINDS = 2;
    // WeaponSystem_Tick_43058 : chaleur ([système+90h], [système+94h]), enrayage ([système+98h], [système+99h])
    float gun_heat[GUN_KINDS];
    bool gun_jammed[GUN_KINDS];
    // détente tenue pendant ce tic (sinon les mitrailleuses refroidissent)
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
};
