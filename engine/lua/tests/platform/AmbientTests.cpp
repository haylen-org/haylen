#include <gtest/gtest.h>

#include "haylen/platform/Ambient.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::platform {

// The ambient mode of a watch reaches scripts as it is, and a frame announces each change once.
TEST(AmbientTest, PublishesEveryChangeOfTheAmbientModeOnce) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window') changes = {} require('haylen.events').on('ambientChanged', function(change) changes[#changes + 1] = change end)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local ambient = window.ambient() return #changes .. ' ' .. tostring(ambient.active) .. ' ' .. tostring(ambient.lowBit) .. ' ' .. tostring(ambient.burnInProtection)"), "0 false false false");

    fixture.device().setAmbient({.active = true, .lowBit = true, .burnInProtection = true});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local change = changes[1] return #changes .. ' ' .. tostring(change.active) .. ' ' .. tostring(change.lowBit) .. ' ' .. tostring(change.burnInProtection) .. ' ' .. tostring(window.ambient().active)"), "1 true true true true");

    fixture.device().setAmbient({});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return #changes .. ' ' .. tostring(changes[2].active)"), "2 false");
}

} // namespace haylen::lua::platform
