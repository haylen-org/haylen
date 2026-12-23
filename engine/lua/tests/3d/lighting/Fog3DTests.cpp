#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::lighting3d {

// Makes fogs of 3D from Lua on the headless engine and gives them to worlds and cameras.
class Fog3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("graphics3d = require('haylen.graphics3d') lighting3d = require('haylen.lighting3d')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Fog3DTest, TakesItsOptionsAsPropertiesAndRefusesAnUnknownOne) {
    fixture.runLua("fog = lighting3d.newFog({falloff = 'linear', color = '#ff0000', startDistance = 5, endDistance = 50, maxOpacity = 0.5})");
    EXPECT_EQ(lua("return fog.falloff .. ' ' .. fog.color.r .. ' ' .. fog.startDistance .. ' ' .. fog.endDistance .. ' ' .. fog.maxOpacity"), "linear 1.0 5.0 50.0 0.5");
    EXPECT_EQ(lua("local same = fog same.falloff = 'exponentialSquared' same.density = 0.25 return fog.falloff .. ' ' .. fog.density"), "exponentialSquared 0.25");
    EXPECT_NE(lua("lighting3d.newFog({near = 1})").find("Unknown option \"near\"."), std::string::npos);
    EXPECT_NE(lua("fog.anisotropy = 2").find("The anisotropy of a fog must be a number from -0.95 to 0.95."), std::string::npos);
}

TEST_F(Fog3DTest, FillsAWorldOrTheViewOfOneCameraUntilNilTakesItAway) {
    fixture.runLua("fog = lighting3d.newFog() world = graphics3d.renderWorld(require('haylen.nodes').newWorld()) camera = graphics3d.newCamera({fog = fog}) world.fog = fog");
    EXPECT_EQ(lua("return tostring(world.fog == fog) .. ' ' .. tostring(camera.fog == fog)"), "true true");
    EXPECT_EQ(lua("world.fog = nil camera.fog = nil return tostring(world.fog) .. ' ' .. tostring(camera.fog)"), "nil nil");
}

} // namespace haylen::lua::lighting3d
