#include "PSDamage.h"

struct ZoneLink {
    const char *zone;
    const char *linked;
};

static const ZoneLink ZONE_ARMORS[] = {
    {
        "FFUSE",
        "FARMOR"
    },
    {
        "WWINGL",
        "WLARMOR"
    },
    {
        "WWINGR",
        "WRARMOR"
    },
    {
        "TRUDDER",
        "TRARMOR"
    },
    {
        "TELEV",
        "TEARMOR"
    },
    {
        "FCOCKPIT",
        "FCARMOR"
    },
    {
        "FENGINE",
        "FEARMOR"
    },
    {
        "SBRIDGE",
        "SBARMOR"
    },
    {
        "HRUDDER",
        "HRARMOR"
    },
    {
        "HENGINE",
        "HEARMOR"
    },
    {
        "HLSID1",
        "HLARMOR1"
    },
    {
        "HLSID2",
        "HLARMOR2"
    },
    {
        "HLSID3",
        "HLARMOR3"
    },
    {
        "HRSID1",
        "HRARMOR1"
    },
    {
        "HRSID2",
        "HRARMOR2"
    },
    {
        "HRSID3",
        "HRARMOR3"
    },
    {
        "BOX",
        "BARMOR"
    }
};

static const ZoneLink ZONE_GROUPS[] = {
    {
        "WWINGL",
        "*WING"
    },
    {
        "WWINGR",
        "*WING"
    },
    {
        "FCOCKPIT",
        "*FUSE"
    },
    {
        "FFUSE",
        "*FUSE"
    },
    {
        "FENGINE",
        "*FUSE"
    },
    {
        "TELEV",
        "*TAIL"
    },
    {
        "TRUDDER",
        "*TAIL"
    },
    {
        "SBRIDGE",
        "*SUPER"
    },
    {
        "SGFLAK1",
        "*SUPER"
    },
    {
        "SGFLAK2",
        "*SUPER"
    },
    {
        "SGAA1",
        "*SUPER"
    },
    {
        "SGAA2",
        "*SUPER"
    },
    {
        "SGAA3",
        "*SUPER"
    },
    {
        "SGAA4",
        "*SUPER"
    },
    {
        "HRUDDER",
        "*HULL"
    },
    {
        "HENGINE",
        "*HULL"
    },
    {
        "HAMMO",
        "*HULL"
    },
    {
        "HLSID1",
        "*HULL"
    },
    {
        "HLSID2",
        "*HULL"
    },
    {
        "HLSID3",
        "*HULL"
    },
    {
        "HRSID1",
        "*HULL"
    },
    {
        "HRSID2",
        "*HULL"
    },
    {
        "HRSID3",
        "*HULL"
    },
    {
        "DDECK",
        "*DECK"
    },
    {
        "DARREST",
        "*DECK"
    },
    {
        "BOX",
        "*BOX"
    },
    {
        "BOMB",
        "*BOMB"
    }
};

const char *PSDamage::armorOf(const std::string &zone) {
    for (const ZoneLink &entry : ZONE_ARMORS) {
        if (zone == entry.zone) {
            return entry.linked;
        }
    }
    return nullptr;
}

const char *PSDamage::groupOf(const std::string &zone) {
    for (const ZoneLink &entry : ZONE_GROUPS) {
        if (zone == entry.zone) {
            return entry.linked;
        }
    }
    return "";
}

std::string PSDamage::selectZone(const std::vector<std::string> &zones) {
    for (const std::string &group : zones) {
        if (group.empty() || group[0] != '*') {
            continue;
        }
        for (const std::string &zone : zones) {
            if (group == PSDamage::groupOf(zone)) {
                return zone;
            }
        }
    }
    return "";
}

std::string PSDamage::randomPlaneZone() {
    switch (std::rand() % 4) {
    case 2:
        return "WWINGL";
    case 3:
        return "WWINGR";
    default:
        return "FFUSE";
    }
}

int PSDamage::total(const Systems &left) {
    int sum = 0;
    for (auto &zone : left) {
        for (auto &system : zone.second) {
            sum += system.second;
        }
    }
    return sum;
}

int PSDamage::absorb(Systems &left, const std::string &zone, const std::string &name, int points) {
    uint16_t &health = left[zone][name];
    int absorbed = (std::min)(points, (int)health);
    health -= absorbed;
    if (absorbed > 0) {
        printf("DEGATS:   %s %s perd %d, reste %d\n", zone.c_str(), name.c_str(), absorbed, (int)health);
    }
    return points - absorbed;
}

void PSDamage::apply(RSEntity *entity, Systems &systems_left, const std::string &hit_zone, int points) {
    const int small_hit = 6;
    std::vector<std::string> zones;
    for (auto &box : entity->hit_boxes) {
        zones.push_back(box.zone);
    }
    size_t position = zones.empty() ? 0 : zones.size() - 1;
    for (size_t i = 0; i < zones.size(); i++) {
        if (zones[i] == hit_zone) {
            position = i;
            break;
        }
    }
    std::string zone = hit_zone;
    int left = points;
    for (size_t pass = 0; pass <= zones.size() && left > 0; pass++) {
        if (pass > 0) {
            position = (position + 1) % zones.size();
            zone = zones[position];
            if (zone == hit_zone) {
                return;
            }
        }
        if (zone == "BIGSPHER" && entity->entity_type == EntityType::jet) {
            zone = PSDamage::randomPlaneZone();
        }
        auto found = entity->sysm.find(zone);
        if (found != entity->sysm.end()) {
            const char *armor = PSDamage::armorOf(zone);
            int armor_left = armor != nullptr && found->second.count(armor) > 0 ? (int)systems_left[zone][armor] : 0;
            if (armor_left >= 150 && left <= small_hit) {
                return;
            }
            if (armor_left >= 100 && left <= small_hit) {
                left /= 4;
            } else if (armor_left >= 50 && left <= small_hit) {
                left /= 2;
            }
            if (armor_left > 0) {
                left = PSDamage::absorb(systems_left, zone, armor, left);
            }
            std::vector<std::string> systems;
            for (auto &system : found->second) {
                systems.push_back(system.first);
            }
            size_t index = std::rand() % systems.size();
            for (size_t i = 0; i < systems.size() && left > 0; i++) {
                left = PSDamage::absorb(systems_left, zone, systems[index], left);
                index = (index + 1) % systems.size();
            }
        }
        if (left < small_hit) {
            left = 0;
        }
    }
}
