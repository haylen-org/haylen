#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Makes the effects of the lens of a camera from Lua on the headless engine: the lens, the depth of field, the motion blur and the radial blur, with their options, their checks and the names a camera takes them under.
class CameraEffects3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') graphics3d = require('haylen.graphics3d')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(CameraEffects3DLuaTest, MakesTheEffectsWithTheirOptions) {
    fixture.runLua("lens = graphics3d.newLens({vignette = 0.4, grain = 0.1, chromaticAberration = 0.01})");
    fixture.runLua("focus = graphics3d.newDepthOfField({mode = 'tiltShift', bandCenter = 0.3, blades = 6})");
    fixture.runLua("trail = graphics3d.newMotionBlur({intensity = 0.8, samples = 16}) spin = graphics3d.newRadialBlur({mode = 'spin', center = m.vec2(0.25, 0.75)})");

    EXPECT_EQ(lua("return string.format('%.2f %.2f %.2f', lens.vignette, lens.grain, lens.vignetteSmoothness)"), "0.40 0.10 0.50");
    EXPECT_EQ(lua("return focus.mode .. ' ' .. focus.blades .. ' ' .. string.format('%.2f', focus.bandCenter)"), "tiltShift 6 0.30");
    EXPECT_EQ(lua("return trail.samples .. ' ' .. spin.mode .. ' ' .. spin.center.x"), "16 spin 0.25");

    fixture.runLua("lens.distortion = -0.2 focus.mode = 'distance'");
    EXPECT_EQ(lua("return string.format('%.2f', lens.distortion) .. ' ' .. focus.mode"), "-0.20 distance");
}

TEST_F(CameraEffects3DLuaTest, JoinsTheCameraUnderANameOfItsOwn) {
    fixture.runLua("owner = {} lens = graphics3d.newLens({vignette = 0.5}) connection = graphics3d.addPostEffect('film', lens, {owner = owner})");
    fixture.runLua("camera = graphics3d.newCamera({post = {effects = {'depthOfField', 'film', 'lens'}}})");

    EXPECT_EQ(lua("return table.concat(camera.post.effects, ',') .. ' ' .. lens:support().state"), "depthOfField,film,lens supported");
}

TEST_F(CameraEffects3DLuaTest, AnswersWithClearSentencesForWrongOptions) {
    EXPECT_NE(lua("graphics3d.newLens({distortion = 2})").find("The distortion of a lens must be from -0.9 to 0.9."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newLens({blur = 1})").find("Unknown option \"blur\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newDepthOfField({mode = 'soft'})").find("soft"), std::string::npos);
}

} // namespace haylen::lua::graphics3d
