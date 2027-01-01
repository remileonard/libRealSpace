#pragma once
#include "../strike_commander/precomp.h"

class PSStringParser {
public:
    std::vector<std::string> months;
    std::vector<std::string> places;
    std::vector<std::string> planes;
    std::vector<std::string> weapons;
    std::vector<std::string> aircraft_names;
    std::vector<std::string> mission_types;
    std::vector<std::string> pilot_names;
    std::vector<std::string> load_names;
    std::vector<std::string> japanese_planes;
    std::vector<std::string> japanese_names;
    std::vector<std::string> japanese_loads;
    std::vector<std::string> enemy_jobs;
    std::vector<std::string> enemy_ranks;
    void InitFromRam(uint8_t *data, size_t size);

private:
    static const size_t TEXT_LENGTH = 20;
    static const size_t SHORT_NAME_LENGTH = 8;
    void parseSTRN(uint8_t *data, size_t size);
    void parseSTRN_DATE(uint8_t *data, size_t size);
    void parseSTRN_PLAC(uint8_t *data, size_t size);
    void parseSTRN_FPLN(uint8_t *data, size_t size);
    void parseSTRN_WPID(uint8_t *data, size_t size);
    void parseSTRN_PLAN(uint8_t *data, size_t size);
    void parseSTRN_MISN(uint8_t *data, size_t size);
    void parseSTRN_PILT(uint8_t *data, size_t size);
    void parseSTRN_WEAP(uint8_t *data, size_t size);
    void parseSTRN_JPFN(uint8_t *data, size_t size);
    void parseSTRN_JPLN(uint8_t *data, size_t size);
    void parseSTRN_JWPN(uint8_t *data, size_t size);
    void parseSTRN_JOBJ(uint8_t *data, size_t size);
    void parseSTRN_JPIL(uint8_t *data, size_t size);
    static void readTexts(uint8_t *data, size_t size, size_t length, std::vector<std::string> &texts);
};
