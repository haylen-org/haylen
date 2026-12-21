#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

TEST(BytesLuaTest, WritesAndReadsBinaryMessagesFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local collections = require('haylen.collections')
        writer = collections.newByteWriter({order = 'big'})
        writer:writeU8(7)
        writer:writeI16(-2)
        writer:writeU32(4000000000)
        writer:writeU64(-1)
        writer:writeF32(0.5)
        writer:writeF64(-2.25)
        writer:writeVarint(300)
        writer:writeSignedVarint(-3)
        writer:writeBytes('Name')
        message = writer:toString()
        reader = collections.newByteReader(message, {order = 'big'})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return writer.size .. ' ' .. #message .. ' ' .. table.concat({message:byte(1, 3)}, ',')"), "34 34 7,255,254");
    EXPECT_EQ(fixture.lua("return reader:readU8() .. ' ' .. reader:readI16() .. ' ' .. reader:readU32() .. ' ' .. reader:readU64()"), "7 -2 4000000000 -1");
    EXPECT_EQ(fixture.lua("return reader:readF32() .. ' ' .. reader:readF64() .. ' ' .. reader:readVarint() .. ' ' .. reader:readSignedVarint()"), "0.5 -2.25 300 -3");
    EXPECT_EQ(fixture.lua("return reader:readBytes(4) .. ' ' .. reader.position .. ' ' .. reader.remaining .. ' ' .. reader.size"), "Name 34 0 34");
    EXPECT_EQ(fixture.lua("reader:seek(1) reader:skip(2) return reader:readU32()"), "4000000000");

    fixture.runLua("writer:clear() message = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(fixture.lua("reader:seek(0) return reader:readU8() .. ' ' .. writer.size"), "7 0");

    EXPECT_NE(fixture.lua("writer:writeU8(256)").find("The value 256 does not fit in an unsigned integer of 8 bits."), std::string::npos);
    EXPECT_NE(fixture.lua("writer:writeI8(-129)").find("The value -129 does not fit in a signed integer of 8 bits."), std::string::npos);
    EXPECT_NE(fixture.lua("reader:seek(33) reader:readU16()").find("The read of 2 bytes at byte 33 passes the end of the message of 34 bytes."), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.collections').newByteWriter({order = 'middle'})").find("middle"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.collections').newByteWriter({endian = 'big'})").find("Unknown option \"endian\""), std::string::npos);
}

} // namespace haylen::lua::core
