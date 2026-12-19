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

class WOGEntity : public RSEntity {
public:
    void readDamagePoints(uint8_t *data, size_t size) override { this->health = data[0]; }
    static const size_t JDYN_SIZE = 98;

    WOGJDYN *wog_jdyn{ nullptr };
    float horsepower{ 0.0f };

    std::vector<WEAPS *> weaps_standard;
    std::vector<WEAPS *> weaps_ground;
    std::vector<WEAPS *> weaps_balloon;

    ~WOGEntity();
    void selectLoadout(uint8_t missionType);

protected:
    void parseREAL_OBJT_JETP_WEAP(uint8_t *data, size_t size) override;
    void parseWPNG(uint8_t *data, size_t size);
    void parseWPNB(uint8_t *data, size_t size);
    void parseREAL_OBJT_JETP_DYNM_THRS(uint8_t *data, size_t size) override;
    void parseREAL_OBJT_JETP_DYNM_JDYN(uint8_t *data, size_t size) override;
};
