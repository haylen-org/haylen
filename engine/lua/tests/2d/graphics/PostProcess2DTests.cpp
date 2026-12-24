#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

class PostProcess2DTest : public ::testing::Test {};

TEST_F(PostProcess2DTest, ReadsTheColorVisionOptionsFromLua) {
    test::LuaFixture fixture;
    fixture.runLua("graphics2d = require('haylen.graphics2d') camera = graphics2d.newCamera()");

    for (const char* vision : {"normal", "protanopia", "deuteranopia", "tritanopia"}) {
        EXPECT_EQ(fixture.lua(std::string("graphics2d.beginWorld(camera, {postProcess = {colorVision = '") + vision + "', correctColorVision = true}}) graphics2d.drawRect({0, 0, 10, 10}, '#FF0000') return 'ok'"), "ok");
    }

    fixture.frames(1);
    EXPECT_NE(fixture.lua("graphics2d.beginWorld(camera, {postProcess = {colorVision = 'gray'}})").find("The color vision \"gray\" is unknown. It is \"normal\", \"protanopia\", \"deuteranopia\" or \"tritanopia\"."), std::string::npos);
}

} // namespace haylen::lua::graphics2d
