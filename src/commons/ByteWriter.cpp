#include "ByteWriter.h"
#include <fstream>

void ByteWriter::WriteByte(uint8_t value) {
    this->bytes.push_back(value);
}

void ByteWriter::WriteUShort(uint16_t value) {
    this->WriteByte((uint8_t)(value & 0xFF));
    this->WriteByte((uint8_t)(value >> 8));
}

void ByteWriter::WriteShort(int16_t value) {
    this->WriteUShort((uint16_t)value);
}

void ByteWriter::WriteUInt32LE(uint32_t value) {
    this->WriteUShort((uint16_t)(value & 0xFFFF));
    this->WriteUShort((uint16_t)(value >> 16));
}

void ByteWriter::WriteInt32LE(int32_t value) {
    this->WriteUInt32LE((uint32_t)value);
}

void ByteWriter::WriteBytes(const std::vector<uint8_t> &data) {
    this->bytes.insert(this->bytes.end(), data.begin(), data.end());
}

void ByteWriter::WriteZeros(size_t count) {
    this->bytes.insert(this->bytes.end(), count, 0);
}

void ByteWriter::WriteText(const std::string &text) {
    this->bytes.insert(this->bytes.end(), text.begin(), text.end());
}

void ByteWriter::WriteFixedString(const std::string &text, size_t length) {
    std::string written = text.substr(0, length - 1);
    this->WriteText(written);
    this->WriteZeros(length - written.size());
}

const std::vector<uint8_t> &ByteWriter::GetBytes() const {
    return this->bytes;
}

size_t ByteWriter::GetSize() const {
    return this->bytes.size();
}

bool ByteWriter::SaveToFile(const std::string &filename) const {
    std::ofstream file(filename, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char *>(this->bytes.data()), (std::streamsize)this->bytes.size());
    file.close();
    return !file.fail();
}
