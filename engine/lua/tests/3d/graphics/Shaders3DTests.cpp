#include <gtest/gtest.h>

#include <map>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// The shader packages of 3D that a Lua app reads once it uses 3D, which a script that requires `haylen.graphics3d` starts reading while it loads. One engine runs at a time, so each test plays the one app it makes.
class Shaders3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static const haylen::graphics3d::Shaders3D& getShaders(test::LuaFixture& fixture) {
        return fixture.engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders();
    }

    // The files of an app whose `graphics3d.features` is the list.
    [[nodiscard]] static std::map<std::string, std::string> keeping(std::string_view features) {
        return {{"haylen.json", std::string(R"({"name": "Features", "identifier": "com.haylen.app.features", "graphics3d": {"features": )") + std::string(features) + "}}"}};
    }
};

TEST_F(Shaders3DTest, StartsReadingThePackagesWhenAScriptRequiresTheModule) {
    test::LuaFixture fixture;
    fixture.runLua("require('haylen.math')");
    fixture.frames(3);
    EXPECT_FALSE(getShaders(fixture).isLoaded());

    fixture.runLua("require('haylen.graphics3d')");
    EXPECT_TRUE(fixture.frameUntil([&fixture] { return getShaders(fixture).isLoaded(); }));
}

// The features of 3D that an app keeps read in the order of their names, and an app without the key keeps every feature.
TEST_F(Shaders3DTest, ListsTheFeaturesThatTheAppKeeps) {
    {
        test::LuaFixture every;
        EXPECT_EQ(every.lua("return tostring(require('haylen.graphics3d').features())"), "nil");
    }

    test::LuaFixture kept(keeping(R"(["skinning", "shadows"])"));
    EXPECT_EQ(kept.lua("return table.concat(require('haylen.graphics3d').features(), ',')"), "shadows,skinning");
}

// A material made in Lua that needs a variant the app did not keep fails at its first draw with the sentence that names the feature to declare, and never draws with another variant.
TEST_F(Shaders3DTest, RefusesAMaterialThatNeedsAFeatureTheAppDidNotKeep) {
    test::LuaFixture fixture(keeping(R"(["shadows"])"));
    // clang-format off
    fixture.runLua(R"(
        local m = require('haylen.math')
        local graphics3d = require('haylen.graphics3d')
        local mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
        world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
        world:add({mesh = mesh, materials = {graphics3d.newMaterial({clearcoat = 1})}})
        camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
    )");
    // clang-format on
    ASSERT_TRUE(fixture.readShaders3D());
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().getError() != nullptr; }));
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), haylen::graphics3d::Features3D().describeMissing("materialExtensions"));
}

// The motion of a cloth draws through a feature that the app may leave out, so such a cloth names both ways out as it is made and never fails while it draws.
TEST_F(Shaders3DTest, RefusesTheMotionOfAClothWithoutItsFeature) {
    test::LuaFixture fixture(keeping(R"(["shadows"])"));
    // clang-format off
    fixture.runLua(R"(
        local graphics3d = require('haylen.graphics3d')
        local particles3d = require('haylen.particles3d')
        local sheet = graphics3d.primitives.plane()
        made, sentence = pcall(particles3d.newCloth, sheet, {pinned = {1, 2, 3, 4}})
        still = particles3d.newCloth(sheet, {pinned = {1, 2, 3, 4}, motion = false})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(made) .. ' ' .. tostring(still ~= nil)"), "false true");
    EXPECT_NE(fixture.lua("return sentence").find("Add \"morphTargets\" to \"graphics3d.features\", or set \"motion\" to \"false\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
