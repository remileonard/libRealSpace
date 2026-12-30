#pragma once
#include "../realspace/RSMission.h"
#include <array>

class PSMissionParser : public RSMission {
protected:
    void paseMissionScript(uint8_t *data, size_t size) override;
    static bool isFlagInstruction(uint8_t opcode);
    void parseMISN(uint8_t *data, size_t size) override;
    void parseMISN_CAMP(uint8_t *data, size_t size);

public:
    static const size_t WINGMAN_COUNT = 11;
    static const size_t PLANE_TYPE_COUNT = 9;
    static const size_t VARIABLES_150_COUNT = 3;
    struct Campaign {
        bool present{ false };
        bool sets_plane_stock{ false };
        std::array<uint8_t, PLANE_TYPE_COUNT> plane_stock{};
        std::array<uint8_t, PLANE_TYPE_COUNT> unknown_10{};
        std::array<uint8_t, WINGMAN_COUNT> wingmen{};
        uint8_t variable_71{ 0 };
        std::array<uint8_t, VARIABLES_150_COUNT> variables_150{};
        uint8_t flag_6975{ 0 };
    };
    Campaign campaign;
    PSMissionParser();
    ~PSMissionParser();
};