#include <gtest/gtest.h>
#include "commons/ByteStream.h"
#include "commons/ByteWriter.h"

TEST(ByteWriterTest, WritesLittleEndianIntegers) {
    ByteWriter writer;
    writer.WriteByte(0x12);
    writer.WriteUShort(0x3456);
    writer.WriteUInt32LE(0x789ABCDE);
    std::vector<uint8_t> expected = {0x12, 0x56, 0x34, 0xDE, 0xBC, 0x9A, 0x78};
    EXPECT_EQ(expected, writer.GetBytes());
}

TEST(ByteWriterTest, WrittenValues_AreReadBackByByteStream) {
    ByteWriter writer;
    writer.WriteShort(-300);
    writer.WriteInt32LE(-123456);
    writer.WriteFixedString("Ace", 20);
    writer.WriteZeros(2);
    writer.WriteByte(7);
    std::vector<uint8_t> bytes = writer.GetBytes();
    ByteStream stream(bytes.data(), bytes.size());
    EXPECT_EQ(-300, stream.ReadShort());
    EXPECT_EQ(-123456, stream.ReadInt32LE());
    EXPECT_EQ("Ace", stream.ReadFixedString(20));
    EXPECT_EQ(0, stream.ReadUShort());
    EXPECT_EQ(7, stream.ReadByte());
    EXPECT_TRUE(stream.IsEndOfStream());
}

TEST(ByteWriterTest, WriteFixedString_TooLong_IsCutAndKeepsFinalZero) {
    ByteWriter writer;
    writer.WriteFixedString("ABCDEF", 4);
    std::vector<uint8_t> expected = {'A', 'B', 'C', 0};
    EXPECT_EQ(expected, writer.GetBytes());
}

TEST(ByteWriterTest, ReadFixedString_StopsAtFirstZero_AndAdvancesFullLength) {
    uint8_t data[] = {'A', 'B', 0, 'C', 'D', 9};
    ByteStream stream(data, 6);
    EXPECT_EQ("AB", stream.ReadFixedString(5));
    EXPECT_EQ(9, stream.ReadByte());
}
