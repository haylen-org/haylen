#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics3d {

// Runs the gaussian splats of 3D from Lua on the headless engine: clouds made from lists and from bytes, the instances and components that draw them, the clouds of a glTF file of `KHR_gaussian_splatting` and the sentences of what a cloud refuses.
class Splats3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            assets = require('haylen.assets')
            graphics3d = require('haylen.graphics3d')
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            tree = require('haylen.nodes3d').tree(nodesWorld)
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
            cloud = graphics3d.newSplats({
                positions = {m.vec3(0, 0, 0), m.vec3(0.3, 0, -1)},
                rotations = {m.quat(0, 0, 0, 1), m.quat(0, 0, 0, 1)},
                scales = {m.vec3(0.1, 0.1, 0.1), m.vec3(0.2, 0.1, 0.1)},
                opacities = {1, 0.5},
                harmonics = {m.vec3(1, 0, 0), m.vec3(0, 1, 0)},
            })
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // The package holds the three splats of `test::GltfFiles::splats` as `splats.glb`.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(test::GltfFiles::splats());
        return {{"content/splats.glb", test::TestFiles::toText(glb)}};
    }

    test::LuaFixture fixture{getFiles()};
};

// A cloud keeps its count, degree, color space and bounds, an instance draws it as its property `splats`, and an instance of a cloud takes no materials.
TEST_F(Splats3DTest, DrawsACloudThroughAnInstance) {
    EXPECT_EQ(lua("return cloud.count .. ' ' .. cloud.degree .. ' ' .. cloud.colorSpace .. ' ' .. string.format('%.2f', cloud.bounds.max.x)"), "2 0 srgb 0.90");
    // clang-format off
    fixture.runLua(R"(
        instance = world:add({mesh = cloud.mesh, materials = {cloud.material}})
        instance.splats = cloud
        require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
    )");
    // clang-format on
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(lua("return tostring(instance.splats == cloud)"), "true");
    EXPECT_NE(lua("local ok, message = pcall(function() instance.materials = {cloud.material} end) return message").find("A mesh instance that draws a cloud of splats takes no materials"), std::string::npos);
    EXPECT_EQ(lua("instance.mesh = cloud.mesh return tostring(instance.splats)"), "nil");
}

// A cloud reads its lists as the bytes of their floats, and a mesh component draws it until a mesh replaces it.
TEST_F(Splats3DTest, ReadsBytesAndDrawsThroughAComponent) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local packed = graphics3d.newSplats({positions = string.pack('fff', 0, 0, 0), rotations = string.pack('ffff', 0, 0, 0, 1), scales = string.pack('fff', 0.1, 0.1, 0.1), opacities = string.pack('f', 1), harmonics = string.pack('fff', 0.5, 0.5, 0.5), colorSpace = 'linear'}, {label = 'Packed'})
        local component = tree:add({name = 'Cloud'}):addComponent('mesh3d')
        graphics3d.setSplats(component, packed)
        return packed.count .. ' ' .. packed.colorSpace .. ' ' .. tostring(graphics3d.splats(component) == packed)
    )"), "1 linear true");
    // clang-format on
}

// The clouds of a glTF file come in the `splats` of its model, and a mesh of splats alone draws no triangles.
TEST_F(Splats3DTest, LoadsTheCloudsOfAGltfFile) {
    EXPECT_EQ(lua("local scan = assets.load('splats.glb') return #scan.splats .. ' ' .. scan.splats[1].count .. ' ' .. tostring(scan.meshes[1]) .. ' ' .. scan.skippedPrimitives"), "1 3 false 0");
}

// A cloud refuses unknown options, bytes that hold no whole number of splats and splats that a gaussian cannot take, with clear sentences.
TEST_F(Splats3DTest, AnswersWithClearSentencesForWhatACloudRefuses) {
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newSplats, {positions = {m.vec3(0, 0, 0)}}, {colour = 1}) return message").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newSplats, {positions = string.pack('ff', 0, 0)}) return message").find("The bytes of \"positions\" hold 3 floats for each splat"), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newSplats, {positions = {}}) return message").find("A cloud of splats holds no splats. Give it at least one position."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(graphics3d.newSplats, {positions = {m.vec3(0, 0, 0)}, rotations = {m.quat(0, 0, 0, 1)}, scales = {m.vec3(0.1, 0.1, 0.1)}, opacities = {2}, harmonics = {m.vec3(0, 0, 0)}}) return message").find("The opacity of the splat 1 of 1 of a cloud lies outside 0 to 1."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
