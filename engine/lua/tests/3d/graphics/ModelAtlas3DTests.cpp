#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Engine.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Draws the glTF test files as pictures of a model atlas from Lua on the headless engine.
class ModelAtlas3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        // clang-format off
        fixture.runLua(R"(
            assets = require('haylen.assets')
            graphics3d = require('haylen.graphics3d')
            cube = assets.load('cube.glb')
            owner = {}
            atlas = graphics3d.newModelAtlas({unitsPerMeter = 50, pitch = 0, owner = owner})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture{test::GltfFiles::getPackageFiles()};
};

// A model hands the 2D renderer its page and one table of draw options, whose picture stays transparent until the model drew once and which the atlas keeps up to date.
TEST_F(ModelAtlas3DTest, HandsModelsToTheSpritesOf2D) {
    fixture.runLua("model = atlas:addModel(cube, {width = 80, height = 60, scale = 2}) sprite = model.sprite first = sprite.source.width");
    fixture.frames(3);
    EXPECT_EQ(lua("return tostring(model.sprite == sprite and sprite.source.width > first)"), "true");
    EXPECT_EQ(lua("return tostring(math.abs(sprite.width - 80) < 2 and math.abs(sprite.height - 60) < 2) .. ' ' .. sprite.pivotX .. ' ' .. sprite.blend"), "true 0.5 premultiplied");
    EXPECT_EQ(lua("return atlas.modelCount .. ' ' .. atlas.pageCount .. ' ' .. tostring(model.texture.width >= 1024)"), "1 1 true");
    EXPECT_EQ(lua("atlas.sun.intensity = 5 atlas.ambient.intensity = 0.5 return atlas.renderWorld.lightCount .. ' ' .. atlas.sun.intensity"), "2 5.0");
    EXPECT_EQ(lua("model.node.x = 0.1 atlas.paused = false local running = atlas.paused atlas.paused = true return tostring(running) .. ' ' .. tostring(atlas.paused)"), "false true");
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A model that left, an atlas that its owner ended and a picture that no device draws each say what happened.
TEST_F(ModelAtlas3DTest, TellsWhatAnAtlasNoLongerDraws) {
    fixture.runLua("model = atlas:addModel(cube)");
    EXPECT_NE(lua("atlas:addModel(cube, {scale = 100000})").find("this device draws at most"), std::string::npos);
    EXPECT_NE(lua("atlas:addModel(cube, {scale = 0})").find("must be finite numbers above 0."), std::string::npos);
    EXPECT_EQ(lua("model:remove() model:remove() return tostring(model.removed) .. ' ' .. atlas.modelCount"), "true 0");
    EXPECT_NE(lua("return model.sprite").find("The model was removed from its atlas."), std::string::npos);
    EXPECT_NE(lua("atlas:destroy() return atlas.sun").find("The model atlas is destroyed, so it draws no models."), std::string::npos);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics3d
