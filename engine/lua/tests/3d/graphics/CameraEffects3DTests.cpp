#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Makes the effects of the lens of a camera from Lua on the headless engine: the lens, the depth of field, the motion blur, the radial blur, the color vision and the flash reduction, with their options, their checks and the names a camera takes them under.
class CameraEffects3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') graphics3d = require('haylen.graphics3d')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(CameraEffects3DTest, MakesTheEffectsWithTheirOptions) {
    fixture.runLua("lens = graphics3d.newLens({vignette = 0.4, grain = 0.1, chromaticAberration = 0.01})");
    fixture.runLua("focus = graphics3d.newDepthOfField({mode = 'tiltShift', bandCenter = 0.3, blades = 6})");
    fixture.runLua("trail = graphics3d.newMotionBlur({intensity = 0.8, samples = 16}) spin = graphics3d.newRadialBlur({mode = 'spin', center = m.vec2(0.25, 0.75)})");

    EXPECT_EQ(lua("return string.format('%.2f %.2f %.2f', lens.vignette, lens.grain, lens.vignetteSmoothness)"), "0.40 0.10 0.50");
    EXPECT_EQ(lua("return focus.mode .. ' ' .. focus.blades .. ' ' .. string.format('%.2f', focus.bandCenter)"), "tiltShift 6 0.30");
    EXPECT_EQ(lua("return trail.samples .. ' ' .. spin.mode .. ' ' .. spin.center.x"), "16 spin 0.25");

    fixture.runLua("lens.distortion = -0.2 focus.mode = 'distance'");
    EXPECT_EQ(lua("return string.format('%.2f', lens.distortion) .. ' ' .. focus.mode"), "-0.20 distance");
}

TEST_F(CameraEffects3DTest, MakesTheEffectsOfAccessibility) {
    fixture.runLua("vision = graphics3d.newColorVision({vision = 'protanopia', correct = true}) flashes = graphics3d.newFlashReduction({maxRise = 0.5})");
    EXPECT_EQ(lua("return vision.vision .. ' ' .. tostring(vision.correct) .. ' ' .. vision:support().state"), "protanopia true supported");
    EXPECT_EQ(lua("return flashes.maxRise .. ' ' .. tostring(flashes.always)"), "0.5 false");

    fixture.runLua("vision.vision = 'normal' flashes.always = true");
    EXPECT_EQ(lua("return vision.vision .. ' ' .. tostring(flashes.always)"), "normal true");
    fixture.runLua("camera = graphics3d.newCamera({post = {effects = {'flashReduction', 'colorVision'}, colorVision = {vision = 'tritanopia'}}})");
    EXPECT_EQ(lua("return camera.post.colorVision.vision .. ' ' .. tostring(camera.post.flashReduction)"), "tritanopia nil");
    EXPECT_NE(lua("flashes.maxRise = 0").find("The most that a flash reduction lets a part of the view brighten in a second must be a finite number above 0."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newColorVision({vision = 'blurred'})").find("blurred"), std::string::npos);
}

TEST_F(CameraEffects3DTest, JoinsTheCameraUnderANameOfItsOwn) {
    fixture.runLua("owner = {} lens = graphics3d.newLens({vignette = 0.5}) connection = graphics3d.addPostEffect('film', lens, {owner = owner})");
    fixture.runLua("camera = graphics3d.newCamera({post = {effects = {'depthOfField', 'film', 'lens'}}})");

    EXPECT_EQ(lua("return table.concat(camera.post.effects, ',') .. ' ' .. lens:support().state"), "depthOfField,film,lens supported");
}

TEST_F(CameraEffects3DTest, AnswersWithClearSentencesForWrongOptions) {
    EXPECT_NE(lua("graphics3d.newLens({distortion = 2})").find("The distortion of a lens must be from -0.9 to 0.9."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newLens({blur = 1})").find("Unknown option \"blur\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newDepthOfField({mode = 'soft'})").find("soft"), std::string::npos);
}

} // namespace haylen::lua::graphics3d
