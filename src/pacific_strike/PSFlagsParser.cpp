#include "PSFlagsParser.h"

void PSFlagsParser::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["FLAG"] = std::bind(&PSFlagsParser::parseFLAG, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSFlagsParser::parseFLAG(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["FLAG"] = std::bind(&PSFlagsParser::parseFLAG_FLAG, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSFlagsParser::parseFLAG_FLAG(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->values = stream.ReadBytes(size);
}
