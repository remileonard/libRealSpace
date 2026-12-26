#pragma once
#include "../strike_commander/precomp.h"
#include <cstdint>
#include <string>
#include <vector>

class TOState {
public:
    static TOState &getInstance() {
        static TOState instance;
        return instance;
    }

    bool load(const std::string &filename);
    bool save(const std::string &filename);
    bool checkVersion(const std::string &filename);
    void Reset();

private:
    static const size_t FILE_SIZE = 598;
    static const int FLAG_COUNT = 256;
    static const int MISSION_COUNT = 100;
    static const int PILOT_COUNT = 8;
    static const int HARDPOINT_COUNT = 4;
    static const int NAME_SIZE = 20;
    static const int WING_SIZE = 61;
    static const int CHARACTER_COUNT = 8;

    SCState &GameState = SCState::getInstance();
    std::vector<uint8_t> wing;
    std::vector<uint8_t> characters;

    TOState();
    bool checkFormat(const std::string &filename, const std::vector<uint8_t> &content);
    std::string readText(ByteStream &stream, int size);
    void writeWord(std::vector<uint8_t> &content, int value);
    void writeDword(std::vector<uint8_t> &content, int32_t value);
    void writeText(std::vector<uint8_t> &content, const std::string &text, int size);
};
