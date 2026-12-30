#include "PSMapDataParser.h"

void PSMapDataParser::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["WRLD"] = std::bind(&PSMapDataParser::parseWRLD, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

const PSMapDataParser::RouteMap *PSMapDataParser::getMap(int id) const {
    for (const RouteMap &map : this->maps) {
        if (map.id == id) {
            return &map;
        }
    }
    return nullptr;
}

void PSMapDataParser::parseWRLD(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["MAPS"] = std::bind(&PSMapDataParser::parseWRLD_MAPS, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSMapDataParser::parseWRLD_MAPS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&PSMapDataParser::parseWRLD_MAPS_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LABL"] = std::bind(&PSMapDataParser::parseWRLD_MAPS_LABL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LINE"] = std::bind(&PSMapDataParser::parseWRLD_MAPS_LINE, this, std::placeholders::_1, std::placeholders::_2);
    this->maps.push_back(RouteMap());
    lexer.InitFromRAM(data, size, handlers);
}

void PSMapDataParser::parseWRLD_MAPS_INFO(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->maps.back().id = stream.ReadByte();
}

void PSMapDataParser::parseWRLD_MAPS_LABL(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    Point label;
    label.x = stream.ReadUShort();
    label.y = stream.ReadUShort();
    label.text = stream.ReadStringNoSize(size);
    label.align = (TextAlign)stream.ReadByte();
    label.marker = stream.ReadByte() != 0;
    label.color = stream.ReadByte();
    this->maps.back().labels.push_back(label);
}

void PSMapDataParser::parseWRLD_MAPS_LINE(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    Point point;
    point.x = stream.ReadUShort();
    point.y = stream.ReadUShort();
    point.text = stream.ReadStringNoSize(size);
    point.align = (TextAlign)stream.ReadByte();
    point.marker = stream.ReadByte() != 0;
    point.next_label = stream.ReadByte() != 0;
    point.length = stream.ReadUShort();
    point.color = stream.ReadByte();
    point.speed = stream.ReadUShort();
    this->maps.back().points.push_back(point);
}
