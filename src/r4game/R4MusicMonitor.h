#pragma once

#include <array>
#include <cstdint>

class R4MusicMonitor {
public:
    static const int CHANNELS = 16;
    static const int ROWS = 128;
    static const int TICKS_PER_SECOND = 120;
    static const int TICKS_PER_ROW = 12;
    static const uint32_t NO_ROW = UINT32_MAX;

    struct Cell {
        uint8_t count{ 0 };
        uint8_t note{ 0 };
        uint8_t velocity{ 0 };
        uint8_t program{ 0 };
    };
    struct Row {
        uint32_t number{ NO_ROW };
        std::array<Cell, CHANNELS> cells{};
    };
    struct Channel {
        bool used{ false };
        uint8_t program{ 0 };
        uint8_t volume{ 127 };
        uint8_t expression{ 127 };
        uint8_t velocity{ 0 };
        int held{ 0 };
        uint32_t note_tick{ 0 };
    };

    void clear();
    void message(uint32_t tick, int status, int data1, int data2);
    const Row *row(uint32_t number) const;
    float level(int channel, uint32_t tick) const;
    const Channel &channel(int index) const {
        return channels_[(size_t)index];
    }

private:
    std::array<Row, ROWS> rows_{};
    std::array<Channel, CHANNELS> channels_{};
    void noteOn(uint32_t tick, int channel, int note, int velocity);
    void control(int channel, int number, int value);
};

struct R4MusicState {
    static const int OPL_CHANNELS = 9;
    static const int SAMPLES = 4096;
    struct OplChannel {
        bool active{ false };
        bool released{ false };
        uint8_t midi_channel{ 0 };
        uint8_t note{ 0 };
    };
    R4MusicMonitor monitor;
    uint32_t tick{ 0 };
    uint32_t row{ 0 };
    bool playing{ false };
    bool has_opl{ false };
    std::array<OplChannel, OPL_CHANNELS> opl{};
    int opl_voices{ 0 };
    int opl_waiting{ 0 };
    int sample_rate{ 44100 };
    std::array<float, SAMPLES> samples{};
};
