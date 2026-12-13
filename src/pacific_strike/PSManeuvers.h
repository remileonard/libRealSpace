//
//  PSManeuvers.h
//  libRealSpace
//
//  Les manœuvres de Pacific Strike, une classe par numéro (Pilot::makeControl de PACIFIC.EXE, OV7310) : 19, 22, 14, 15 et 7
//  ont une place fixe au tirage, 3 à 6 viennent du MVRS. Le code est celui des fonctions de PSBrain qu'elles remplacent.
//
#pragma once
#include "../strike_commander/SCManeuver.h"

class PSBrain;

// une manœuvre de Pacific Strike : son cerveau est un PSBrain
class PSManeuver : public SCManeuver {
public:
    PSManeuver(PSBrain *brain, int id);

protected:
    PSBrain *ps;
};

// 7 : vers le chef ou la cible (MVRS_ID7_ApplyFollowLeader_108DD, MVRS_ID7_TickFollowLeader_109A4)
class PSManeuverFollow : public PSManeuver {
public:
    PSManeuverFollow(PSBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
};

// 22 : attaque au canon (MVRS_ID22_ScoreGunAttack_10C89, MVRS_ID22_ApplyGunAttack_10D3C, MVRS_ID22_TickGunAttack_10D82)
class PSManeuverGunAttack : public PSManeuver {
public:
    PSManeuverGunAttack(PSBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    std::string describe() override;
    int gunAimQuality(SCMissionActors *target, float error);
    int gun_bursts{ 0 };
    const char *last_gun_refusal{ nullptr };
};

// 14 et 15 : le tick commun (sub_10B52 / sub_10C09) ; le minuteur est posé par PSBrain::startRecovery
class PSManeuverRecovery : public PSManeuver {
public:
    PSManeuverRecovery(PSBrain *brain, int id);
    bool update() override;
};

// 14 : évitement du sol (sub_A1BA)
class PSManeuverGroundAvoid : public PSManeuverRecovery {
public:
    PSManeuverGroundAvoid(PSBrain *brain);
    int check(SCMissionActors *target) override;
};

// 15 : sortie de décrochage (sub_A215)
class PSManeuverStallRecovery : public PSManeuverRecovery {
public:
    PSManeuverStallRecovery(PSBrain *brain);
    int check(SCMissionActors *target) override;
};

// 3 à 6 : le démarrage et le tick communs (sub_1047B, sub_114E1, sub_105C1, sub_1157B ; sub_10503, sub_1151D, sub_105FE,
// sub_115B7)
class PSManeuverCombat : public PSManeuver {
public:
    PSManeuverCombat(PSBrain *brain, int id);
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
};

// 3 : esquive (sub_A03C)
class PSManeuverJink : public PSManeuverCombat {
public:
    PSManeuverJink(PSBrain *brain);
    int check(SCMissionActors *target) override;
};

// 4 : dégagement en montée (sub_A277)
class PSManeuverClimbAway : public PSManeuverCombat {
public:
    PSManeuverClimbAway(PSBrain *brain);
    int check(SCMissionActors *target) override;
};

// 5 : Immelmann (sub_A0BD)
class PSManeuverImmelmann : public PSManeuverCombat {
public:
    PSManeuverImmelmann(PSBrain *brain);
    int check(SCMissionActors *target) override;
};

// 6 : split-S (sub_A333)
class PSManeuverSplitS : public PSManeuverCombat {
public:
    PSManeuverSplitS(PSBrain *brain);
    int check(SCMissionActors *target) override;
};

// 19 : attaque au sol (GroundAttack_CanEngage_137A1, GroundAttack_Start_13956, GroundAttack_PhaseDispatch_13C9B) ; sa
// cible est PSBrain::groundAttackTarget, pas la cible aérienne du tirage
class PSManeuverGroundAttack : public PSManeuver {
public:
    PSManeuverGroundAttack(PSBrain *brain);
    int check(SCMissionActors *target) override;
    void start(SCMissionActors *target, uint8_t level) override;
    bool update() override;
    std::string describe() override;
    void setGroundPhase(int phase, float timer);
    int ground_hardpoint{ -1 };
    float approach_altitude{ 0.0f };
};
