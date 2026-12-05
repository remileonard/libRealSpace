//
//  WOGMissionParser.cpp
//  libRealSpace
//
//  Fichier de mission de Wings of Glory (strike_commander_re/analysis/wings/README.md § 8.7 et 8.8, IMPL_WOG_VOL.md).
//
#include "../strike_commander/precomp.h"
#include "WOGMissionParser.h"
#include <cmath>

// Test de la forme P (méthode +8 de la zone, 10B2Ch) : la boîte de la forme B, puis le point dans le polygone par
// comptage des côtés croisés (impair = dedans).
bool WOGPolygonArea::contains(const Vector3D &point) const {
    if (point.y < this->position.y || point.y > this->position.y + this->height) {
        return false;
    }
    if (point.x < this->position.x - this->west || point.x > this->position.x + this->east) {
        return false;
    }
    if (point.z < this->position.z - this->north || point.z > this->position.z + this->south) {
        return false;
    }
    bool inside = false;
    size_t count = this->points.size();
    for (size_t i = 0, j = count - 1; i < count; j = i++) {
        const Vector3D &a = this->points[i];
        const Vector3D &b = this->points[j];
        if ((a.z > point.z) != (b.z > point.z)) {
            float crossing = a.x + (point.z - a.z) * (b.x - a.x) / (b.z - a.z);
            if (point.x < crossing) {
                inside = !inside;
            }
        }
    }
    return inside;
}

// Mission_ReadAreas (14208h) et Area_ReadCommon (13FE4h) de GLORY.EXE : forme (1 octet), nom de 32 octets, point de
// référence (3 int32 24.8), puis selon la forme : S 1 int32 (49 octets), C 2 int32 (53), B 5 int32 (65), P 5 int32,
// un mot n et n × 2 int32 (67 + 8 × n). Une autre lettre arrête le jeu (erreur 900Fh) ; ici la lecture s'arrête.
// Le jeu français lit FARE avant AREA ; les deux chunks ne diffèrent que par les noms des zones.
void WOGMissionParser::parseMISN_AREA(uint8_t *data, size_t size) {
    size_t offset = 0;
    int cpt = 0;
    while (offset < size) {
        unsigned char shape = data[offset];
        size_t length = 0;
        if (shape == 'S') {
            length = 49;
        } else if (shape == 'C') {
            length = 53;
        } else if (shape == 'B') {
            length = 65;
        } else if (shape == 'P' && offset + 67 <= size) {
            uint16_t count = (uint16_t)(data[offset + 65] | (data[offset + 66] << 8));
            length = 67 + 8 * (size_t)count;
        }
        if (length == 0 || offset + length > size) {
            printf("WOGMission: zone de forme %c illisible a l'octet %zu\n", shape, offset);
            break;
        }
        ByteStream stream(data + offset, length);
        AREA *area = nullptr;
        WOGPolygonArea *polygon = nullptr;
        if (shape == 'P') {
            polygon = new WOGPolygonArea();
            area = polygon;
        } else {
            area = new AREA();
        }
        area->id = ++cpt;
        area->AreaType = stream.ReadByte();
        for (int k = 0; k < 32; k++) {
            area->AreaName[k] = stream.ReadByte();
        }
        area->AreaName[32] = '\0';
        for (int k = 0; k < 32 && area->AreaName[k] != '\0'; k++) {
            area->AreaName[k] = (char)toupper((unsigned char)area->AreaName[k]);
        }
        float c0 = stream.ReadFixedFloatLE();
        float c1 = stream.ReadFixedFloatLE();
        float c2 = stream.ReadFixedFloatLE();
        area->position.x = c0 * BLOCK_COORD_SCALE;
        area->position.z = -c1 * BLOCK_COORD_SCALE;
        area->position.y = c2 * HEIGH_MAP_SCALE;
        if (shape == 'S') {
            area->radius = stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            area->AreaWidth = (unsigned int)area->radius;
            area->AreaHeight = area->AreaWidth;
        } else if (shape == 'C') {
            area->height = stream.ReadFixedFloatLE() * HEIGH_MAP_SCALE;
            area->radius = stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            area->AreaWidth = (unsigned int)area->height;
            area->AreaHeight = (unsigned int)area->radius;
        } else {
            area->east = stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            area->west = stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            area->north = stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            area->south = stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            area->height = stream.ReadFixedFloatLE() * HEIGH_MAP_SCALE;
            area->AreaWidth = (unsigned int)area->east;
            area->AreaHeight = (unsigned int)area->south;
        }
        if (polygon != nullptr) {
            uint16_t count = stream.ReadUShort();
            for (uint16_t k = 0; k < count; k++) {
                float p0 = stream.ReadFixedFloatLE();
                float p1 = stream.ReadFixedFloatLE();
                Vector3D point = {
                    p0 * BLOCK_COORD_SCALE,
                    0.0f,
                    -p1 * BLOCK_COORD_SCALE
                };
                polygon->points.push_back(point);
            }
        }
        this->mission_data.areas.push_back(area);
        offset += length;
    }
}

namespace {
// lecteur du chunk TYPE ; une seule mission est lue à la fois
uint8_t loadout_type_read = 0;
const uint8_t LOADOUT_TYPE_MAX = 2;

void readTYPE(uint8_t *data, size_t size) {
    if (data != nullptr && size >= 1) {
        loadout_type_read = data[0];
    }
}

void readMISN(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["TYPE"] = std::bind(&readTYPE, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
} // namespace

uint8_t WOGMissionParser::readLoadoutType(uint8_t *data, size_t size) {
    loadout_type_read = 0;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["MISN"] = std::bind(&readMISN, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    // chargeur de mission : cmp al, 2 / jbe → sinon 0
    if (loadout_type_read > LOADOUT_TYPE_MAX) {
        return 0;
    }
    return loadout_type_read;
}
