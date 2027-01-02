//
//  WOGBrain.h
//  libRealSpace

#pragma once
#include "../strike_commander/SCAIBrain.h"

class WOGIntel;
class WOGPilot;

// ordres du joueur à ses ailiers, numérotés comme les lignes de la fenêtre du cockpit
enum WOGWingOrder {
    WING_ORDER_FORM = 1,
    WING_ORDER_ATTACK = 2
};

class WOGBrain : public SCAIBrain {
public:
    WOGBrain(SCMissionActors *owner);
    bool say(uint8_t message, bool urgent) override;
    void noteHit(SCSimulatedObject *weapon, SCMissionActors *shooter) override;
    void planeDestroyed() override {}
    void abandonPlane(float damage) override;
    void radioEvents() override;
    void topLevelThink() override;
    bool runGoalSelectors() override;
    // ordre du chef ; vrai si l'ailier le suit
    bool receiveWingOrder(WOGWingOrder order, SCMissionActors *from);

protected:
    WOGIntel *intel();
    int skillClass();
    float floorAltitude() override;
    bool tooLow() override;
    bool behaviorSelector() override;

private:
    static constexpr float ATTACK_RANGE = 350.0f;
    static constexpr float ATTACK_ANGLE_DEG = 30.0f;
    static constexpr float ATTACK_DURATION = 2.0f;
    static constexpr float NOVICE_EXTRA_SPEED = 20.0f;
    static constexpr int EXPERT_FLYING = 16;
    static constexpr float EXPERT_TURN_RATE_DPS = 75.0f;
    static constexpr float WINGS_LEVEL_ANGLE_DEG = 4.0f;
    static constexpr float WINGS_LEVEL_DEADZONE_DEG = 5.0f;
    static constexpr float ON_TARGET_TURN_DIVISOR = 8.0f;
    // recherche autour du chef après l'ordre d'attaquer
    static constexpr float SEARCH_RADIUS = 1500.0f;
    static constexpr float SEARCH_ALTITUDE = 1500.0f;
    static constexpr float SEARCH_SPEED = 50.0f;
    bool attack_ordered{false};
    NavigationState nav_before_order;
    void breakAndAttack(SCMissionActors *leader);
    void formUp();
    void endAttackOrder();
    bool searchAndDestroy();
    bool gun_attack{false};
    float attack_time{0.0f};
    float burst_time{0.0f};
    WOGPilot *wogPilot();
    bool canStartGunAttack(float range, float angle);
    void startGunAttack(float range, float angle);
    void endGunAttack(const char *reason);
};
