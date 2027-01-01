#pragma once
#include "../strike_commander/SCAIBrain.h"

// Valeurs GOAL du profil dans Pacific Strike (PilotProfile_GoalHandlerFromValue_84AA0).
enum PSGoalSelector : uint8_t {
    PS_GOAL_EMPTY = 1,
    // Goal_ExecuteObjective_C9E4
    PS_GOAL_EXECUTE_OBJECTIVE = 2,
    // Goal_WanderRandom_D001
    PS_GOAL_WANDER_RANDOM = 3,
    // AI_BehaviorStateMachine_B968
    PS_GOAL_BEHAVIOR_STATE_MACHINE = 4,
    // Goal_MoraleReaction_B712
    PS_GOAL_MORALE_REACTION = 5,
    // Goal_FollowLeaderInFormation_C91C
    PS_GOAL_FOLLOW_LEADER_IN_FORMATION = 7,
    // Goal_FollowLeader_C93E
    PS_GOAL_FOLLOW_LEADER = 8,
    // pas de gestionnaire : règle de recherche de cible ([entité+359], Targeting_MayAcquireTarget_FF05)
    PS_GOAL_FORMATION_TARGETING = 9
};

// État de vitesse de sub_9C3D (écart vitesse voulue − vitesse, en m/s), gardé d'un tick à l'autre ([entité+250]).
enum PSSpeedState : uint8_t {
    PS_SPEED_NONE = 0,
    // écart <= −21
    PS_SPEED_MUCH_TOO_FAST = 1,
    // écart > 20
    PS_SPEED_MUCH_TOO_SLOW = 2,
    // −21 < écart <= −2
    PS_SPEED_TOO_FAST = 3,
    // 1 < écart <= 20
    PS_SPEED_TOO_SLOW = 4,
    // −2 < écart < 0
    PS_SPEED_SLIGHTLY_FAST = 5,
    // 0 <= écart <= 1
    PS_SPEED_ON_TARGET = 6
};

// le guidage de Pacific Strike (steer, STR0955.CPP) n'a ni plancher ni limite d'assiette : levés dans le piqué final d'un suicide
class PSPilot : public SCPilot {
protected:
    bool limitElevation(float &e, float p) override;
};

class PSBrain : public SCAIBrain {
    friend class PSManeuver;
    friend class PSManeuverFollow;
    friend class PSManeuverGunAttack;
    friend class PSManeuverRecovery;
    friend class PSManeuverGroundAvoid;
    friend class PSManeuverStallRecovery;
    friend class PSManeuverCombat;
    friend class PSManeuverJink;
    friend class PSManeuverClimbAway;
    friend class PSManeuverImmelmann;
    friend class PSManeuverSplitS;
    friend class PSManeuverGroundAttack;
public:
    PSBrain(SCMissionActors *owner);
    void topLevelThink() override;
    bool runGoalSelectors() override;
    bool acquireBestThreat(bool allow_new_target) override;
    bool say(uint8_t message, bool urgent) override;
    void planeDestroyed() override {}
    void abandonPlane(float damage) override;
    void noteHit(SCSimulatedObject *weapon, SCMissionActors *shooter) override;
    void radioEvents() override;
    bool in_formation{ true };
    bool isFleeing();
    uint8_t statusReply();
    bool lowFuel();
    bool seriouslyDamaged();
    bool enemiesActive();
    bool unarmed();
    void fleeHome();
    bool orderInProgress();
    void joinFormation();
    void leaveFormation();
    SCMissionActors *designated_target{ nullptr };
    // cible de OP_DIVE_ON_RANDOM_ENEMY_OF_TYPE, attaquée en suicide
    SCMissionActors *dive_target{ nullptr };
    bool suicideAttack(SCMissionActors *target);
    bool inFinalDive();

protected:
    bool formation_targeting{ false };
    bool moraleReaction() override;
    bool canTargetAircraft() override;
    bool engageAttackerReaction() override;
    bool followLeaderInFormation();
    bool followLeader();
    void formationFlight(SCMissionActors *leader);
    bool isFighter();
    int systemDamagePercent(const std::string &name);
    PSSpeedState speed_state{ PS_SPEED_NONE };
    void speedThrottle(float wanted) override;
    PSSpeedState nextSpeedState(PSSpeedState measured, PSSpeedState previous);
    int pilotLevel();
    bool groundAhead();
    bool runReflexes() override;
    SCManeuver *makeManeuver(int id) override;
    void loadManeuvers() override;
    bool tickOnTournamentStart() override;
    bool pacificReflexes();
    float levelFloor();
    bool stallCondition();
    void startRecovery(int id);
    void ejectPilot();
    float headingBetween(Vector3D a, Vector3D b);
    int combatStick();
    bool collisionCourse(SCMissionActors *other) override;
    void tickNavigation() override;
    SCMissionActors *groundAttackTarget();
    void fireHardpoint(int hardpoint, SCMissionActors *target);
    bool behaviorStateMachine();
    SCMissionActors *chooseTarget();
    int scoreGroundTarget(SCMissionActors *candidate);
    int scoreAircraftTarget(SCMissionActors *candidate);
    bool groundOrderHolds();
    void setCombatTarget(SCMissionActors *target);
    bool combatStep(bool ground_allowed) override;
};
