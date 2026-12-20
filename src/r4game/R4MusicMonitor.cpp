#include "R4MusicMonitor.h"

#include <algorithm>

namespace {

enum MidiStatus {
    MIDI_NOTE_OFF = 0x80,
    MIDI_NOTE_ON = 0x90,
    MIDI_CONTROL = 0xB0,
    MIDI_PROGRAM = 0xC0
};

enum MidiControl {
    CONTROL_VOLUME = 7,
    CONTROL_EXPRESSION = 11,
    CONTROL_ALL_NOTES_OFF = 123
};

} // namespace

void R4MusicMonitor::clear() {
    for (Row &row : rows_) {
        row = Row();
    }
    for (Channel &channel : channels_) {
        channel.used = channel.held > 0;
    }
}

const R4MusicMonitor::Row *R4MusicMonitor::row(uint32_t number) const {
    const Row &found = rows_[number % ROWS];
    return found.number == number ? &found : nullptr;
}

float R4MusicMonitor::level(int channel, uint32_t tick) const {
    const float fall_seconds = 0.8f;
    const Channel &c = channels_[(size_t)channel];
    float seconds = (float)(tick - c.note_tick) / (float)TICKS_PER_SECOND;
    float fall = (std::max)(0.0f, 1.0f - seconds / fall_seconds);
    return fall * ((float)c.velocity / 127.0f) * ((float)c.volume / 127.0f) * ((float)c.expression / 127.0f);
}

void R4MusicMonitor::noteOn(uint32_t tick, int channel, int note, int velocity) {
    Channel &c = channels_[(size_t)channel];
    c.used = true;
    c.held++;
    c.velocity = (uint8_t)velocity;
    c.note_tick = tick;
    const uint32_t number = tick / TICKS_PER_ROW;
    Row &row = rows_[number % ROWS];
    if (row.number != number) {
        row = Row();
        row.number = number;
    }
    Cell &cell = row.cells[(size_t)channel];
    if (cell.count == 0) {
        cell.note = (uint8_t)note;
        cell.velocity = (uint8_t)velocity;
        cell.program = c.program;
    }
    cell.count++;
}

void R4MusicMonitor::control(int channel, int number, int value) {
    Channel &c = channels_[(size_t)channel];
    switch (number) {
    case CONTROL_VOLUME:
        c.volume = (uint8_t)value;
        break;
    case CONTROL_EXPRESSION:
        c.expression = (uint8_t)value;
        break;
    case CONTROL_ALL_NOTES_OFF:
        c.held = 0;
        break;
    default:
        break;
    }
}

void R4MusicMonitor::message(uint32_t tick, int status, int data1, int data2) {
    const int channel = status & 0x0F;
    Channel &c = channels_[(size_t)channel];
    switch (status & 0xF0) {
    case MIDI_NOTE_ON:
        if (data2 > 0) {
            this->noteOn(tick, channel, data1, data2);
        } else {
            c.held = (std::max)(0, c.held - 1);
        }
        break;
    case MIDI_NOTE_OFF:
        c.held = (std::max)(0, c.held - 1);
        break;
    case MIDI_CONTROL:
        this->control(channel, data1, data2);
        break;
    case MIDI_PROGRAM:
        c.program = (uint8_t)data1;
        break;
    default:
        break;
    }
}
