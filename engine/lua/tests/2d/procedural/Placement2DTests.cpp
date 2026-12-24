#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::procedural2d {

// Lua places kinds counted from 1 with shape tables, returns the entities and what each kind left out, and does the same work on a worker thread.
TEST(Placement2DTest, PlacesKindsFromLua) {
    test::LuaFixture fixture;
    fixture.runLua("procedural2d = require('haylen.procedural2d')");
    // clang-format off
    fixture.runLua(R"(
        options = {
            area = {0, 0, 400, 300}, seed = 4, order = 'listed',
            kinds = {
                {count = 12, shape = {kind = 'circle', radius = 14, center = {0, 8}}, spacing = 6},
                {count = 200, shape = {kind = 'rectangle', width = 30, height = 12}, rotate = true, margin = 10},
                {count = 2, shape = {kind = 'polygon', points = {{0, -10}, {10, 10}, {-10, 10}}}},
            },
            forbidden = {{kind = 'circle', center = {200, 150}, radius = 60}},
        }

        result = procedural2d.place(options)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return #result.missing .. ' ' .. result.missing[1] .. ' ' .. tostring(result.missing[2] > 0) .. ' ' .. result.entities[1].kind"), "3 0 true 1");
    EXPECT_EQ(fixture.lua("local e = result.entities[1] return tostring(e.x >= 0 and e.x <= 400 and e.rotation == 0)"), "true");
    EXPECT_EQ(fixture.lua("return #result.entities + result.missing[1] + result.missing[2] + result.missing[3]"), "214");
    EXPECT_EQ(fixture.lua("return #procedural2d.place(options).entities == #result.entities"), "true");

    fixture.runLua("done = nil require('async').spawn(function() done = procedural2d.placeAsync(options):await() end)");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done ~= nil") == "true"; }, std::chrono::seconds(10)));
    EXPECT_EQ(fixture.lua("return #done.entities == #result.entities and done.entities[5].x == result.entities[5].x"), "true");

    EXPECT_NE(fixture.lua("procedural2d.place({area = {0, 0, 10, 10}, kinds = {}, size = 3})").find("Unknown option \"size\""), std::string::npos);
    EXPECT_NE(fixture.lua("procedural2d.place({area = {0, 0, 10, 10}, kinds = {{count = 1, shape = {kind = 'star'}}}})").find("The option \"kind\" of \"place\" is invalid: unknown value 'star'."), std::string::npos);
    EXPECT_NE(fixture.lua("procedural2d.place({area = {0, 0, 10, 10}, kinds = {{count = 1, shape = {radius = -1}}}})").find("A placement shape needs finite values and a size"), std::string::npos);
}

// A placement on a worker thread gives its call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST(Placement2DTest, GivesUpAPlacementWhenTheOwnerOrTheCancellationEndsFirst) {
    test::LuaFixture fixture;
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        procedural2d = require('haylen.procedural2d')
        kinds = {{count = 12, shape = {radius = 4}}}
        giveUp('procedural2d.placeAsync', 'owner', procedural2d.placeAsync({area = {0, 0, 100, 100}, kinds = kinds, owner = owner}))
        giveUp('procedural2d.placeAsync', 'cancel', procedural2d.placeAsync({area = {0, 0, 100, 100}, kinds = kinds, cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("procedural2d.placeAsync({area = {0, 0, 10, 10}, kinds = kinds, owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

} // namespace haylen::lua::procedural2d
