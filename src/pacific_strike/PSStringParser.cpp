#include "PSStringParser.h"

void PSStringParser::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["STRN"] = std::bind(&PSStringParser::parseSTRN, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSStringParser::parseSTRN(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["DATE"] = std::bind(&PSStringParser::parseSTRN_DATE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["PLAC"] = std::bind(&PSStringParser::parseSTRN_PLAC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FPLN"] = std::bind(&PSStringParser::parseSTRN_FPLN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WPID"] = std::bind(&PSStringParser::parseSTRN_WPID, this, std::placeholders::_1, std::placeholders::_2);
    handlers["PLAN"] = std::bind(&PSStringParser::parseSTRN_PLAN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MISN"] = std::bind(&PSStringParser::parseSTRN_MISN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["PILT"] = std::bind(&PSStringParser::parseSTRN_PILT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WEAP"] = std::bind(&PSStringParser::parseSTRN_WEAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSStringParser::readTexts(uint8_t *data, size_t size, size_t length, std::vector<std::string> &texts) {
    for (size_t offset = 0; offset < size; offset += length) {
        ByteStream stream(data + offset, length);
        texts.push_back(stream.ReadStringNoSize(length));
    }
}

void PSStringParser::parseSTRN_DATE(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, TEXT_LENGTH, this->months);
}

void PSStringParser::parseSTRN_PLAC(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, TEXT_LENGTH, this->places);
}

void PSStringParser::parseSTRN_FPLN(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, SHORT_NAME_LENGTH, this->planes);
}

void PSStringParser::parseSTRN_WPID(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, SHORT_NAME_LENGTH, this->weapons);
}

void PSStringParser::parseSTRN_PLAN(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, TEXT_LENGTH, this->aircraft_names);
}

void PSStringParser::parseSTRN_MISN(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, TEXT_LENGTH, this->mission_types);
}

void PSStringParser::parseSTRN_PILT(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, TEXT_LENGTH, this->pilot_names);
}

void PSStringParser::parseSTRN_WEAP(uint8_t *data, size_t size) {
    PSStringParser::readTexts(data, size, SHORT_NAME_LENGTH, this->load_names);
}
