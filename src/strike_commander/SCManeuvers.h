//
//  SCManeuvers.h
//  libRealSpace
//
//  Les manœuvres de Strike Commander, une classe par numéro (Pilot::makeControl du jeu). Leur état (minuteur, phase,
//  segments, bits, point visé) est encore ManeuverState de SCAIBrain, que lisent PSBrain et les débogueurs.
//
#pragma once
#include "SCManeuver.h"

// 1 : virage de réacquisition par segments (MVRS_ID1_ScoreAngularGuarded_3E90, MVRS_ID1_ApplyReacquireTurn_EEA0,
// MVRS_ID1_TickReacquireSegments_F0C3)
class SCManeuverReacquire : public SCManeuver {
public:
    SCManeuverReacquire(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    int segments{ 0 };
    Vector3D segment{
        0.0f,
        0.0f,
        0.0f
    };
    float segment_timer{ 0.0f };
    std::string describe() override;
};

// 2 : rupture (MVRS_ID2_Score_3FCB, MVRS_ID2_ApplyBreakDirection_F2C8, MVRS_ID2_TickBreak_F3B6)
class SCManeuverBreak : public SCManeuver {
public:
    SCManeuverBreak(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    int side{ 0 };
    std::string describe() override;
};

// 3 : manœuvre d'énergie, crochets (MVRS_ID3_ScoreAngularSimple_4128, MVRS_ID3_ApplyGenericTimer_F6C2,
// MVRS_ID3_TickEnergyManeuver_F72B)
class SCManeuverJink : public SCManeuver {
public:
    SCManeuverJink(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    Vector3D segment{
        0.0f,
        0.0f,
        0.0f
    };
    float segment_timer{ 0.0f };
    bool jink_flip{ false };
    std::string describe() override;
};

// 4 : virage défensif (MVRS_ID4_ScoreAngularExtended_41DD, MVRS_ID4_ApplyInterceptSolution_FCE1,
// MVRS_ID4_TickDefensiveBreakTurn_FE39)
class SCManeuverDefensiveTurn : public SCManeuver {
public:
    SCManeuverDefensiveTurn(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    int side{ 0 };
    float start_heading{ 0.0f };
    std::string describe() override;
};

// 5 : renversement vertical (MVRS_ID5_ScoreSubmodeManeuver_434E, MVRS_ID5_ApplySetTimer_100B6,
// MVRS_ID5_TickVerticalReversal_1011F)
class SCManeuverVerticalReversal : public SCManeuver {
public:
    SCManeuverVerticalReversal(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    // phase de départ choisie par la note
    int phase_hint{ 0 };
    std::string describe() override;
};

// 6 : split S (MVRS_ID6_ScoreSensorGatedSubmode_45BE, MVRS_ID6_ApplySetTimer_1060A, MVRS_ID6_TickSplitS_10673)
class SCManeuverSplitS : public SCManeuver {
public:
    SCManeuverSplitS(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    // phase de départ choisie par la note
    int phase_hint{ 0 };
    std::string describe() override;
};

// 7 : poursuite (MVRS_ID7_ScoreManeuverFuelGated_47D4, MVRS_ID7_ApplyFuelGatedTimer_10AF2, MVRS_ID7_TickPursuit_10BD9)
class SCManeuverPursuit : public SCManeuver {
public:
    SCManeuverPursuit(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    uint8_t bits{ 0 };
    Vector3D point{
        0.0f,
        0.0f,
        0.0f
    };
    // word_72097, angle (D, vitesse de la cible) mémorisé
    float pursuit_aspect{ 0.0f };
    std::string describe() override;
};

// 13 : montée en chandelle (MVRS_ID13_ScoreZoomClimb_4A99, MVRS_ID13_ApplySetTimer_1138F, MVRS_ID13_TickZoomClimb_113FD)
class SCManeuverZoomClimb : public SCManeuver {
public:
    SCManeuverZoomClimb(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
};

// 14 : évitement du sol (MVRS_ID14_ScoreGroundAvoid_4CD1, MVRS_ID14_ApplyGroundAvoid_11763, MVRS_ID14_TickGroundAvoid_117B4)
class SCManeuverGroundAvoid : public SCManeuver {
public:
    SCManeuverGroundAvoid(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    bool update() override;
};

// 15 : sortie de décrochage (MVRS_ID15_ScoreStallRecovery_4E2A, MVRS_ID15_ApplyStallRecovery_11809,
// MVRS_ID15_TickStallRecovery_1186E)
class SCManeuverStallRecovery : public SCManeuver {
public:
    SCManeuverStallRecovery(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    bool update() override;
};

// 16 : reprise de vitesse (MVRS_ID16_ScoreLowSpeed_4ECD, MVRS_ID16_ApplyRegainSpeed_118C3, MVRS_ID16_TickRegainSpeed_1191D)
class SCManeuverRegainSpeed : public SCManeuver {
public:
    SCManeuverRegainSpeed(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
};

// 19 : attaque au sol (updateGroundAttack)
class SCManeuverGroundAttack : public SCManeuver {
public:
    SCManeuverGroundAttack(SCAIBrain *brain);
    int check(SCMissionActors *target) override;
    bool update() override;
};

// 20 : direction mémorisée, plein gaz, pendant le minuteur du segment (MVRS_ID20_ApplyStoreNavCommand_1195A,
// MVRS_ID20_TickApplyGuidance_11A04) ; note 0 (MVRS_ID20_ScoreAlwaysZero_4F54), lancée par l'évitement de collision
class SCManeuverSteer : public SCManeuver {
public:
    SCManeuverSteer(SCAIBrain *brain);
    bool update() override;
    // direction et durée posées par l'évitement de collision
    Vector3D segment{
        0.0f,
        0.0f,
        0.0f
    };
    float segment_timer{ 0.0f };
    std::string describe() override;
};
