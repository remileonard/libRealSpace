//
//  ByteWriter.h
//  libRealSpace
//
//  Pendant de ByteStream pour l'écriture : octets, entiers et textes de taille fixe, puis fichier.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class ByteWriter {
private:
    std::vector<uint8_t> bytes;

public:
    void WriteByte(uint8_t value);
    void WriteShort(int16_t value);
    void WriteUShort(uint16_t value);
    void WriteInt32LE(int32_t value);
    void WriteUInt32LE(uint32_t value);
    void WriteBytes(const std::vector<uint8_t> &data);
    void WriteZeros(size_t count);
    void WriteText(const std::string &text);
    void WriteFixedString(const std::string &text, size_t length);
    const std::vector<uint8_t> &GetBytes() const;
    size_t GetSize() const;
    bool SaveToFile(const std::string &filename) const;
};
