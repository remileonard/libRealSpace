#include "PSMiscParser.h"

void PSMiscParser::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["MISC"] = std::bind(&PSMiscParser::parseMISC, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSMiscParser::parseMISC(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["KILL"] = std::bind(&PSMiscParser::parseMISC_KILL, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSMiscParser::parseMISC_KILL(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    for (int i = 0; i < PILOT_COUNT; i++) {
        Kills pilot;
        pilot.name = stream.ReadStringNoSize(NAME_MAX_LENGTH);
        pilot.air = stream.ReadInt32LE();
        pilot.ground = stream.ReadInt32LE();
        pilot.ships = stream.ReadInt32LE();
        this->kills.push_back(pilot);
    }
}
