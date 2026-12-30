#pragma once
#include "../strike_commander/precomp.h"
#include <string>
#include <unordered_map>
#include <vector>

class PSDamage {
public:
    typedef std::unordered_map<std::string, std::unordered_map<std::string, uint16_t>> Systems;

    static void apply(RSEntity *entity, Systems &systems_left, const std::string &hit_zone, int points);
    static std::string selectZone(const std::vector<std::string> &zones);
    static int total(const Systems &left);

private:
    static const char *armorOf(const std::string &zone);
    static const char *groupOf(const std::string &zone);
    static std::string randomPlaneZone();
    static int absorb(Systems &left, const std::string &zone, const std::string &name, int points);
};
