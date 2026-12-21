#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::xr {

// The Lua face of XR: the support of a mode, the session that `requestSessionAsync` answers with its state and views, the events of its states and the refusals of the runtimes.
class XrLuaTest : public ::testing::Test {};

TEST_F(XrLuaTest, OpensAnInlineSessionAndReadsItsViewInTheFrame) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        xr, async, events = require('haylen.xr'), require('async'), require('haylen.events')
        heard, owner = {}, {}
        events.on('xrSessionStateChanged', function(changed) heard[#heard + 1] = changed.state .. ' ' .. changed.mode end, {owner = owner})
        async.spawn(function()
            local answer = xr.sessionSupportAsync('inline'):await()
            support = answer.state
            session = xr.requestSessionAsync({mode = 'inline', owner = owner}):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil and session.state == 'focused'") == "true"; }));
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return support .. ' ' .. session.mode .. ' ' .. session.space .. ' ' .. session.runtime .. ' ' .. tostring(session.running) .. ' ' .. tostring(session.shown)"), "granted inline viewer inline true true");
    EXPECT_EQ(fixture.lua("local views = session.views return #views .. ' ' .. tostring(views[1].fov.top > 0) .. ' ' .. tostring(views[1].width > 0) .. ' ' .. views[1].scale"), "1 true true 1.0");
    EXPECT_EQ(fixture.lua("local location = session:locate('local') return tostring(location.tracked) .. ' ' .. tostring(location.position)"), "true Vec3(0.0, 0.0, 0.0)");
    EXPECT_EQ(fixture.lua("return #xr.sessions() .. ' ' .. tostring(xr.sessions()[1] == session) .. ' ' .. #session.frameRates"), "1 true 0");
    EXPECT_NE(fixture.lua("session:locate('stage')").find("The runtime \"inline\" tracks nothing"), std::string::npos);
    EXPECT_EQ(fixture.lua("local stats = session:stats() return tostring(stats.frames > 0) .. ' ' .. stats.missedFrames .. ' ' .. session.foveation"), "true 0 0.0");
    EXPECT_NE(fixture.lua("session:requestViewScale(0.5)").find("The runtime \"inline\" draws its view at the size of the window."), std::string::npos);
    EXPECT_NE(fixture.lua("session.foveation = 0.5").find("so it has no foveation."), std::string::npos);
    EXPECT_NE(fixture.lua("session:locate('orbit')").find("unknown value 'orbit'"), std::string::npos);
    EXPECT_NE(fixture.lua("xr.sessionSupportAsync('holographic')").find("unknown value 'holographic'"), std::string::npos);

    fixture.runLua("session:close()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return session.state .. ' ' .. #session.views .. ' ' .. #xr.sessions()"), "ended 0 0");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "ready inline, focused inline, stopping inline, ended inline");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A mode that no runtime runs resolves its support as `unsupported` and rejects its request with the code, and the owner of a session ends it.
TEST_F(XrLuaTest, RefusesAnImmersiveModeAndEndsASessionWithItsOwner) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        xr, async = require('haylen.xr'), require('async')
        owner = {}
        async.spawn(function()
            local answer = xr.sessionSupportAsync('immersiveVr'):await()
            support = answer.state
            local _, message, failure = xr.requestSessionAsync({mode = 'immersiveVr'}):await()
            refusal = failure.code .. ': ' .. message
            session = xr.requestSessionAsync({owner = owner}):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return session ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return support"), "unsupported");
    EXPECT_NE(fixture.lua("return refusal").find("unsupported: No runtime of XR of this platform or of a plugin of the app runs \"immersiveVr\" sessions."), std::string::npos);

    fixture.runLua("owner = nil collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #xr.sessions()") == "0"; }));
    EXPECT_EQ(fixture.lua("return session.state"), "ended");
    EXPECT_NE(fixture.lua("xr.requestSessionAsync({mode = 'mixed'})").find("mixed"), std::string::npos);
    EXPECT_NE(fixture.lua("xr.requestSessionAsync({timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::xr
