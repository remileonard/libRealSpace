//
//  WOGMissionParser.cpp
//  libRealSpace
#include "../strike_commander/precomp.h"
#include "WOGMissionParser.h"
#include <cmath>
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
}
uint8_t WOGMissionParser::readLoadoutType(uint8_t *data, size_t size) {
    loadout_type_read = 0;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["MISN"] = std::bind(&readMISN, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    if (loadout_type_read > LOADOUT_TYPE_MAX) {
        return 0;
    }
    return loadout_type_read;
}

// Un programme : instructions de 2 mots signés (opcode, argument) ; si le mot suivant vaut 9, le mot d'après est un argument
// supplémentaire (rangé en OP_SPOT_DATA, comme Strike Commander) ; un opcode nul termine le programme (programmes numérotés
// à partir de 0, 24 au plus).
void WOGMissionParser::paseMissionScript(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    size_t words = size / 2;
    size_t index = 0;
    size_t extras = 0;
    std::vector<PROG> *prog = new std::vector<PROG>();
    while (index + 1 < words) {
        int16_t opcode = stream.ReadShort();
        int16_t arg = stream.ReadShort();
        index += 2;
        if (opcode == OP_NOOP) {
            this->mission_data.prog.push_back(prog);
            prog = new std::vector<PROG>();
            continue;
        }
        PROG instruction;
        instruction.opcode = (uint8_t)opcode;
        instruction.arg = (uint16_t)arg;
        prog->push_back(instruction);
        if (index + 1 < words && stream.PeekUShort() == OP_SPOT_DATA) {
            stream.ReadShort();
            PROG extra;
            extra.opcode = OP_SPOT_DATA;
            extra.arg = (uint16_t)stream.ReadShort();
            index += 2;
            extras++;
            prog->push_back(extra);
        }
    }
    if (prog->size() > 0) {
        printf("WOGMissionParser: %zu instructions apres le dernier opcode nul\n", prog->size());
    }
    delete prog;
    printf("WOGMissionParser: PROG de %zu octets, %zu programmes, %zu arguments supplementaires\n", size, this->mission_data.prog.size(), extras);
    for (size_t k = 0; k < this->mission_data.prog.size(); k++) {
        printf("WOGMissionParser: programme %zu :", k);
        for (const PROG &instruction : *this->mission_data.prog[k]) {
            printf(" %d(%d)", (int)instruction.opcode, (int)(int16_t)instruction.arg);
        }
        printf("\n");
    }
}

void WOGMissionParser::parseMISN(uint8_t *data, size_t size) {
    RSMission::parseMISN(data, size);
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["OBJM"] = std::bind(&WOGMissionParser::parseMISN_OBJM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HOME"] = std::bind(&WOGMissionParser::parseMISN_HOME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGMissionParser::parseMISN_HOME(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->home_area = stream.ReadUShort();
    float c0 = stream.ReadFixedFloatLE();
    float c1 = stream.ReadFixedFloatLE();
    float c2 = stream.ReadFixedFloatLE();
    this->home_offset = Vector3D(c0 * BLOCK_COORD_SCALE, c2 * HEIGH_MAP_SCALE, -c1 * BLOCK_COORD_SCALE);
    this->has_home = true;
}

// placePos du jeu : la position est relative à la zone quand son numéro existe dans la mission
Vector3D WOGMissionParser::homePosition() const {
    Vector3D home = this->home_offset;
    if (this->home_area < this->mission_data.areas.size()) {
        home = home + this->mission_data.areas[this->home_area]->position;
    }
    return home;
}

void WOGMissionParser::parseMISN_OBJM(uint8_t *data, size_t size) {
    this->objective.assign((const char *) data, strnlen((const char *) data, size));
}
