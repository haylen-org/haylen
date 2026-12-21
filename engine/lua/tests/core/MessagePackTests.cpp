#include <gtest/gtest.h>

#include <cstddef>
#include <string>

#include "haylen/core/MessagePack.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

TEST(MessagePackLuaTest, EncodesAndDecodesOnTheFrameThreadAndOffIt) {
    test::LuaFixture fixture;
    fixture.runLua("net = require('haylen.net') bridge = require('haylen.bridge')");
    EXPECT_EQ(fixture.lua("local value = net.decodeMessagePack(net.encodeMessagePack({o = 30, t = 12, name = 'stone', list = {1, 2, 3}, raw = bridge.bytes('\\0\\1\\2')})) return value.o .. ' ' .. value.t .. ' ' .. value.name .. ' ' .. #value.list .. ' ' .. #value.raw .. ' ' .. value.raw:byte(3)"), "30 12 stone 3 3 2");

    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            local frames = {}
            for index = 1, 2000 do
                frames[index] = {o = index, tiles = {1, 2, 3}}
            end
            local value = net.decodeMessagePackAsync(net.encodeMessagePack({o = 5, f = frames})):await()
            decoded = value.o .. ' ' .. #value.f .. ' ' .. value.f[2000].o
            local _, failure = net.decodeMessagePackAsync('\193'):await()
            refused = failure
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(refused ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return decoded"), "5 2000 2000");
    EXPECT_EQ(fixture.lua("return refused"), "The bytes are not valid MessagePack: it holds the byte 0xc1, which no value uses.");
    EXPECT_NE(fixture.lua("net.decodeMessagePack('\\147\\1')").find("The bytes are not valid MessagePack: a container claims more items than its bytes hold."), std::string::npos);
    EXPECT_NE(fixture.lua("net.encodeMessagePack(print)").find("The value cannot be encoded as MessagePack: it holds a function, which MessagePack cannot hold."), std::string::npos);
}

// Maps keep keys of any type, so an integer key stays an integer, and a key that a Lua table cannot hold is refused by name.
TEST(MessagePackLuaTest, KeepsTheKeysAndTheIntegersOfMessages) {
    test::LuaFixture fixture;
    fixture.runLua("net = require('haylen.net')");
    EXPECT_EQ(fixture.lua("local value = net.decodeMessagePack(net.encodeMessagePack({[1] = 'a', [5] = 'b', [true] = 'c'})) local kind for key, item in pairs(value) do if item == 'b' then kind = math.type(key) end end return kind .. ' ' .. value[5] .. ' ' .. value[1] .. ' ' .. value[true]"), "integer b a c");
    EXPECT_NE(fixture.lua("net.decodeMessagePack('\\129\\192\\1')").find("The bytes hold a map with a nil key, which a Lua table cannot hold."), std::string::npos);

    // An unsigned integer above the largest Lua integer is refused unless the decode asks for the signed integer of the same bits.
    fixture.runLua("large = '\\207' .. string.rep('\\255', 8)");
    EXPECT_NE(fixture.lua("net.decodeMessagePack(large)").find("The bytes hold the integer 18446744073709551615, above 9223372036854775807, the largest Lua integer."), std::string::npos);
    EXPECT_EQ(fixture.lua("return net.decodeMessagePack(large, {largeIntegers = 'signed'})"), "-1");
    EXPECT_EQ(fixture.lua("return net.decodeMessagePack(net.encodeMessagePack(math.mininteger)) == math.mininteger"), "true");
    EXPECT_NE(fixture.lua("net.decodeMessagePack(large, {large = 'signed'})").find("Unknown option \"large\"."), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            signed = net.decodeMessagePackAsync(large, {largeIntegers = 'signed'}):await()
            local _, failure = net.decodeMessagePackAsync(large):await()
            refused = failure
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(refused ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return signed"), "-1");
    EXPECT_NE(fixture.lua("return refused").find("18446744073709551615"), std::string::npos);
}

// The extensions that the app adds decode their types and encode the values of their metatables on the frame thread, on both paths of the decode, until their connection or their owner ends.
TEST(MessagePackLuaTest, DecodesAndEncodesTheExtensionsThatTheAppAdds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        Point = {}
        connection = net.addMessagePackExtension(7, {
            metatable = Point,
            encode = function(point) return string.pack('>i2i2', point.x, point.y) end,
            decode = function(bytes, type) local x, y = string.unpack('>i2i2', bytes) return setmetatable({x = x, y = y, type = type}, Point) end,
        })
        packed = net.encodeMessagePack({at = setmetatable({x = 3, y = -4}, Point)})
        local value = net.decodeMessagePack(packed)
        first = value.at.x .. ' ' .. value.at.y .. ' ' .. value.at.type .. ' ' .. tostring(getmetatable(value.at) == Point)
        require('async').spawn(function()
            local later = net.decodeMessagePackAsync(packed):await()
            awaited = later.at.x .. ' ' .. tostring(getmetatable(later.at) == Point)
        end)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return first"), "3 -4 7 true");
    EXPECT_EQ(fixture.lua("return #packed .. ' ' .. packed:byte(5)"), "10 214");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(awaited ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return awaited"), "3 true");

    EXPECT_NE(fixture.lua("net.addMessagePackExtension(7, {decode = print})").find("The MessagePack extension of type 7 already has a decoder."), std::string::npos);
    EXPECT_NE(fixture.lua("net.addMessagePackExtension(8, {metatable = Point, encode = print})").find("Another MessagePack extension already encodes the values of this metatable."), std::string::npos);
    EXPECT_NE(fixture.lua("net.addMessagePackExtension(200, {decode = print})").find("The type of a MessagePack extension is an integer from -128 to 127."), std::string::npos);
    EXPECT_NE(fixture.lua("net.addMessagePackExtension(9, {encode = print})").find("takes the \"encode\" function with the \"metatable\""), std::string::npos);
    EXPECT_NE(fixture.lua("net.addMessagePackExtension(9, {owner = {}})").find("A MessagePack extension takes a \"decode\" function"), std::string::npos);

    // Once the connection ends, the type is unknown again and the values of the metatable are plain tables.
    fixture.runLua("connection:disconnect()");
    EXPECT_NE(fixture.lua("net.decodeMessagePack(packed)").find("The bytes hold an extension of type 7, which no MessagePack extension of the app decodes."), std::string::npos);
    EXPECT_EQ(fixture.lua("return net.decodeMessagePack(net.encodeMessagePack(setmetatable({x = 1}, Point))).x"), "1");

    // An extension of an owner ends with it, and an encoder that returns no bytes fails the encode.
    fixture.runLua("owner = {} net.addMessagePackExtension(-1, {decode = function(bytes) return #bytes end, owner = owner})");
    EXPECT_EQ(fixture.lua("return net.decodeMessagePack('\\214\\255\\0\\0\\0\\1')"), "4");
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(2);
    EXPECT_NE(fixture.lua("net.decodeMessagePack('\\214\\255\\0\\0\\0\\1')").find("of type -1, which no MessagePack extension"), std::string::npos);
    fixture.runLua("Broken = {} net.addMessagePackExtension(3, {metatable = Broken, encode = function() return 5 end})");
    EXPECT_NE(fixture.lua("net.encodeMessagePack(setmetatable({}, Broken))").find("The encoder of the MessagePack extension of type 3 returned no string of bytes."), std::string::npos);
}

// A decode on the task pool gives its call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST(MessagePackLuaTest, GivesUpADecodeWhenTheOwnerOrTheCancellationEndsFirst) {
    test::LuaFixture fixture;
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        packed = net.encodeMessagePack({o = 5, list = {1, 2, 3}})
        giveUp('net.decodeMessagePackAsync', 'owner', net.decodeMessagePackAsync(packed, {owner = owner}))
        giveUp('net.decodeMessagePackAsync', 'cancel', net.decodeMessagePackAsync(packed, {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("net.decodeMessagePackAsync(packed, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

} // namespace haylen::lua::core
