//
//  WOGEntity.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

struct WOGJDYN {
    float fuel_kg{ 0.0f };
    float fuel_burn_kg_s{ 0.0f };
    float oil{ 0.0f };
    int32_t field4{ 0 };
    float ground_friction_n{ 0.0f };
    float roll_rate_step_dps{ 0.0f };
    float max_roll_rate_dps{ 0.0f };
    uint8_t stall_alpha_deg{ 0 };
    uint8_t wing_incidence_deg{ 0 };
    float ground_max_sink_ms{ 0.0f };
    float ground_max_speed_ms{ 0.0f };
    uint8_t ground_max_bank_deg{ 0 };
    uint8_t ground_max_nose_up_deg{ 0 };
    uint8_t ground_max_nose_down_deg{ 0 };
    float roll_reference_speed_ms{ 0.0f };
    float incidence_drag_k{ 0.0f };
    float lift_at_zero{ 0.0f };
    float lift_slope{ 0.0f };
    uint8_t max_alpha_command_deg{ 0 };
    uint8_t max_beta_command_deg{ 0 };
    uint8_t max_g{ 0 };
    float torque_roll_margin{ 0.0f };
    float torque_roll{ 0.0f };
    float gyroscopic{ 0.0f };
    float roll_yaw_coupling{ 0.0f };
    float dihedral{ 0.0f };
    float ground_attitude_deg{ 0.0f };
    float ground_attitude_speed_ms{ 0.0f };
    float field29{ 0.0f };
    float never_exceed_speed_ms{ 0.0f };
    uint16_t ai_speed_ms{ 0 };
};

// Chunk ZEPD : modèle de vol d'un Zeppelin (m/s, m/s², degrés par seconde)
struct WOGZEPD {
    float acceleration{ 0.0f };
    float max_speed{ 0.0f };
    float turn_rate{ 0.0f };
    float lift{ 0.0f };
    float damping{ 0.0f };
    float lift_loss{ 0.0f };
    float sink_rate{ 0.0f };
};

// Chunk BLND : modèle de vol d'un ballon (m/s)
struct WOGBLND {
    float speed{ 0.0f };
    float lift{ 0.0f };
    float sink{ 0.0f };
};

// Chunk DZPD : chute de l'épave d'un Zeppelin
struct WOGDZPD {
    float acceleration{ 0.0f };
    float max_speed{ 0.0f };
    float pitch_rate{ 0.0f };
};

class WOGEntity : public RSEntity {
public:
    enum AirshipKind {
        AIRSHIP_NONE,
        AIRSHIP_ZEPPELIN,
        AIRSHIP_BALLOON,
        AIRSHIP_WRECK
    };
    AirshipKind airship{ AIRSHIP_NONE };
    WOGZEPD zepd;
    WOGBLND blnd;
    WOGDZPD dzpd;
    void readDamagePoints(uint8_t *data, size_t size) override { this->health = data[0]; }
    static const size_t JDYN_SIZE = 98;

    WOGJDYN *wog_jdyn{ nullptr };
    float horsepower{ 0.0f };

    std::vector<WEAPS *> weaps_standard;
    std::vector<WEAPS *> weaps_ground;
    std::vector<WEAPS *> weaps_balloon;

    ~WOGEntity();
    void selectLoadout(uint8_t missionType);

    bool flies();
    bool isAircraft() override;

protected:
    void parseREAL_OBJT(uint8_t *data, size_t size) override;
    void parseREAL_OBJT_ZEPP(uint8_t *data, size_t size);
    void parseREAL_OBJT_BLLN(uint8_t *data, size_t size);
    void parseREAL_OBJT_DZEP(uint8_t *data, size_t size);
    void parseAirship(uint8_t *data, size_t size);
    void parseAirship_DEST(uint8_t *data, size_t size);
    void parseAirship_DYNM(uint8_t *data, size_t size);
    void parseAirship_DYNM_ZEPD(uint8_t *data, size_t size);
    void parseAirship_DYNM_BLND(uint8_t *data, size_t size);
    void parseAirship_DYNM_DZPD(uint8_t *data, size_t size);
    void parseREAL_OBJT_JETP_WEAP(uint8_t *data, size_t size) override;
    void parseWPNG(uint8_t *data, size_t size);
    void parseWPNB(uint8_t *data, size_t size);
    void parseREAL_OBJT_JETP_DYNM_THRS(uint8_t *data, size_t size) override;
    void parseREAL_OBJT_JETP_DYNM_JDYN(uint8_t *data, size_t size) override;
};
