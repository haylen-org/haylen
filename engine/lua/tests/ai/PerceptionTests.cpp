#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::ai {

// Reports stimuli into perceptions from Lua and checks their records, their events with owners and their options.
class PerceptionTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("ai = require('haylen.ai') m = require('haylen.math')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(PerceptionTest, RemembersStimuliAndTellsTheirChangesToItsListeners) {
    // clang-format off
    fixture.runLua(R"(
        perception = ai.newPerception({forgetAfter = 1})
        heard = {}
        owner = {}
        perception:on('perceived', function(record) heard[#heard + 1] = 'perceived ' .. record.target .. ' ' .. record.sense end, {owner = owner})
        perception:on('forgotten', function(record) heard[#heard + 1] = 'forgotten ' .. record.target end, {owner = owner})
        perception:report({target = 4, sense = 'hearing', team = 2, position = m.vec3(1, 2, 3), strength = 0.5})
        perception:report({target = 9, position = m.vec2(5, 6)})
        perception:update(0.5)
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "perceived 4 hearing, perceived 9 touch");
    EXPECT_EQ(lua("local record = perception:find(4) return record.team .. ' ' .. tostring(record.position) .. ' ' .. record.strength .. ' ' .. record.age .. ' ' .. tostring(record.sensed)"), "2 Vec3(1.0, 2.0, 3.0) 0.5 0.5 false");
    EXPECT_EQ(lua("return perception:strongest().target .. ' ' .. perception:strongest('hearing').target .. ' ' .. tostring(perception:strongest('sight')) .. ' ' .. perception.count .. ' ' .. #perception:records()"), "9 4 nil 2 2");

    EXPECT_EQ(lua("perception:update(0.6) return table.concat(heard, ', ')"), "perceived 4 hearing, perceived 9 touch, forgotten 4, forgotten 9");
    EXPECT_EQ(lua("return perception.count .. ' ' .. string.format('%.1f', perception.time)"), "0 1.1");

    // The listeners end with their owner.
    EXPECT_EQ(lua("owner = nil collectgarbage() collectgarbage() perception:report({target = 1}) perception:update(0) return #heard"), "4");
}

TEST_F(PerceptionTest, ForgetsOnRequestAndChangesItsOptions) {
    fixture.runLua("perception = ai.newPerception() perception:report({target = 3}) perception:update(0)");

    EXPECT_EQ(lua("return tostring(perception:forget(3)) .. ' ' .. tostring(perception:forget(3))"), "true false");
    EXPECT_EQ(lua("perception:report({target = 5, position = {100, 0, 8}}) perception:update(0) perception:shiftOrigin({96, 0, 0}) local place = perception:find(5).position perception:clear() return place.x .. ' ' .. place.z"), "4.0 8.0");
    EXPECT_EQ(lua("perception.forgetAfter = 2 perception.maxRecords = 4 return perception.forgetAfter .. ' ' .. perception.maxRecords"), "2.0 4");
    EXPECT_NE(lua("perception.maxRecords = 0").find("The option \"maxRecords\" of a perception must be a whole number from 1 to 4096."), std::string::npos);
    EXPECT_NE(lua("ai.newPerception({memory = 3})").find("Unknown option \"memory\"."), std::string::npos);
    EXPECT_NE(lua("perception:report({target = 1, strength = 2})").find("The strength of a stimulus of a perception must be a number from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("perception:report({target = 'guard'})").find("The target of a stimulus is a whole number, or a body of the physics world whose senses publish into the perception."), std::string::npos);
    EXPECT_NE(lua("perception:on('seen', function() end)").find("The perception has no event \"seen\"."), std::string::npos);
}

} // namespace haylen::lua::ai
