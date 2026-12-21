#include <gtest/gtest.h>

#include <string>

#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Loads the glTF test files as models of `haylen.graphics3d` from Lua on the headless engine and places them in a tree of 3D nodes.
class Model3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            assets = require('haylen.assets')
            async = require('async')
            graphics3d = require('haylen.graphics3d')
            m = require('haylen.math')
            nodes3d = require('haylen.nodes3d')
            tree = nodes3d.tree(require('haylen.nodes').newWorld())
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture{test::GltfFiles::getPackageFiles()};
};

// The asset of a glTF file is a model with its meshes, materials, skeleton and clips, which every load of the file shares.
TEST_F(Model3DLuaTest, LoadsAModelAsAnAsset) {
    fixture.runLua("character = assets.load('character.glb') modes = assets.load('primitive-modes.gltf')");
    EXPECT_EQ(lua("return character.file .. ' ' .. #character.meshes .. ' ' .. #character.materials .. ' ' .. character.skeleton.boneCount .. ' ' .. character.clips[1].name"), "character.glb 1 0 5 Wave");
    EXPECT_EQ(lua("return tostring(assets.load('character.glb') == character) .. ' ' .. modes.skippedPrimitives .. ' ' .. tostring(modes.skeleton)"), "true 4 nil");
}

// A model places itself at the root of a tree or under a node, with the properties of its root node, and its nodes keep their names.
TEST_F(Model3DLuaTest, PlacesAModelInATree) {
    fixture.runLua("family = assets.load('hierarchy.glb') holder = tree:add({name = 'Holder'}) root = family:instantiate(holder, {name = 'Family', position = m.vec3(0, 2, 0)})");
    EXPECT_EQ(lua("return root.name .. ' ' .. root.parent.name .. ' ' .. root.y .. ' ' .. root:find('Root/Turned/Leaf').name"), "Family Holder 2.0 Leaf");
    EXPECT_EQ(lua("return assets.load('character.glb'):instantiate(tree).name .. ' ' .. #family:instantiate(tree):children()"), "character.glb 2");
    EXPECT_NE(lua("family:instantiate(tree, {colour = 1})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(lua("family:instantiate('tree')").find("haylen.Node3D"), std::string::npos);
}

// A model made from the bytes of a file reads them on the workers and makes its meshes on the frame thread, and a file that is no glTF rejects the promise.
TEST_F(Model3DLuaTest, MakesAModelFromBytesOnTheWorkers) {
    // clang-format off
    fixture.runLua(R"(
        assets.addType({name = 'raw', load = function(bytes) return bytes end})
        done = false
        async.spawn(function()
            local bytes = assets.load('character.glb', 'raw').value
            local model = graphics3d.newModelAsync(bytes, {name = 'hero.glb'}):await()
            local _, failure = graphics3d.newModelAsync('not a model'):await()
            result = model.file .. ' ' .. #model.meshes .. ' ' .. tostring(failure ~= nil)
            done = true
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done") == "true"; }));
    EXPECT_EQ(lua("return result"), "hero.glb 1 true");
    EXPECT_NE(lua("graphics3d.newModelAsync('', {file = 'x.glb'})").find("Unknown option \"file\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
