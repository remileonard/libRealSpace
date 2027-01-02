//
//  WOGCreditsParser.cpp
//  libRealSpace

#include "WOGCreditsParser.h"

#include <functional>
#include <unordered_map>

void WOGCreditsParser::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["CRED"] = std::bind(&WOGCreditsParser::parseCRED, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    printf("WOG CREDITS: %zu polices, %zu actions\n", this->fonts.size(), this->actions.size());
}

void WOGCreditsParser::parseCRED(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["FONT"] = std::bind(&WOGCreditsParser::parseCRED_FONT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ACTS"] = std::bind(&WOGCreditsParser::parseCRED_ACTS, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGCreditsParser::parseCRED_FONT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["FNAM"] = std::bind(&WOGCreditsParser::parseCRED_FONT_FNAM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGCreditsParser::parseCRED_FONT_FNAM(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->fonts.push_back(stream.ReadString(size));
}

void WOGCreditsParser::parseCRED_ACTS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&WOGCreditsParser::parseCRED_ACTS_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGCreditsParser::parseCRED_ACTS_INFO(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    while (stream.GetCurrentPosition() < size) {
        WOGCreditsAction action;
        action.kind = (WOGCreditsAction::Kind)stream.ReadByte();
        switch (action.kind) {
        case WOGCreditsAction::SHOW_PAGE:
        case WOGCreditsAction::WAIT:
            action.ticks = stream.ReadUInt32LE();
            break;
        case WOGCreditsAction::DRAW_PICTURE:
            this->readPicture(stream, action);
            break;
        case WOGCreditsAction::PRINT_ON_PAGE:
        case WOGCreditsAction::PRINT_ON_SCREEN:
            this->readText(stream, action);
            break;
        }
        this->actions.push_back(action);
    }
}

void WOGCreditsParser::readPicture(ByteStream &stream, WOGCreditsAction &action) {
    action.clip_left = stream.ReadShort();
    action.clip_top = stream.ReadShort();
    action.clip_right = stream.ReadShort();
    action.clip_bottom = stream.ReadShort();
    action.x = stream.ReadShort();
    action.y = stream.ReadShort();
    action.archive = stream.ReadShort();
    action.shape = stream.ReadShort();
    action.palette = stream.ReadShort();
    action.image = stream.ReadShort();
}

void WOGCreditsParser::readText(ByteStream &stream, WOGCreditsAction &action) {
    action.font = stream.ReadByte();
    action.centered = stream.ReadByte() == 1;
    stream.MoveForward(1);
    action.x = stream.ReadShort();
    action.y = stream.ReadShort();
    uint8_t letter = stream.ReadByte();
    while (letter != 0) {
        action.text.push_back((char)letter);
        letter = stream.ReadByte();
    }
}
