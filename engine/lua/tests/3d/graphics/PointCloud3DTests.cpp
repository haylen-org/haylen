#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics3d {

// Makes large point clouds from Lua, shows them in render worlds and nodes and sends rays at them on the headless engine.
class PointCloud3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            nodesWorld = require('haylen.nodes').newWorld()
            tree = require('haylen.nodes3d').tree(nodesWorld)
            world = graphics3d.renderWorld(nodesWorld)
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
            points, normals = {}, {}
            for index = 0, 2499 do
                points[#points + 1] = m.vec3(index % 50 * 0.02, index // 50 * 0.02, 0)
                normals[#normals + 1] = m.vec3(0, 0, 1)
            end
            require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
            function shoot(x, y) return world:raycast(m.ray3d(m.vec3(x, y, 5), m.vec3(0, 0, -1))) end
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> glb = test::GltfFiles::glb(test::GltfFiles::pointOctree());
        return {{"content/scan.glb", test::TestFiles::toText(glb)}};
    }

    test::LuaFixture fixture{makeFiles()};
};

// A cloud builds at once or on a worker, draws in a world with every option as a property, and a ray names the cloud that it met.
TEST_F(PointCloud3DTest, ShowsTheDataOfACloud) {
    fixture.runLua("data = graphics3d.newPointCloudData({points = points, normals = normals}) cloud = world:addPointCloud({data = data, pixelSpacing = 0.5, shape = 'square', pickable = true, color = m.color(1, 0, 0, 1)})");
    EXPECT_EQ(lua("return data.pointCount .. ' ' .. tostring(data.hasNormals) .. ' ' .. data.nodeCount .. ' ' .. tostring(data.bounds:contains(m.vec3(0.5, 0.5, 0)))"), "2500 true 1 true");
    EXPECT_EQ(lua("return cloud.pixelSpacing .. ' ' .. cloud.shape .. ' ' .. tostring(cloud.size) .. ' ' .. tostring(cloud.lit) .. ' ' .. tostring(cloud.castsShadows) .. ' ' .. cloud.color.g .. ' ' .. tostring(cloud.data == data)"), "0.5 square nil true true 0.0 true");
    fixture.frames(3);
    EXPECT_EQ(lua("local hit = shoot(0.5, 0.5) return tostring(hit.part == cloud) .. ' ' .. tostring(shoot(-0.5, 0.5))"), "true nil");

    fixture.runLua("cloud.size = 0.25 cloud.shape = 'circle' cloud.transform = m.compose({-1, 0, 0}) require('async').spawn(function() small = graphics3d.newPointCloudDataAsync({points = {m.vec3(0, 0, 0)}}):await() cloud.data = small end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return tostring(small ~= nil)") == "true"; }));
    fixture.frames(3);
    EXPECT_EQ(lua("return cloud.size .. ' ' .. cloud.shape .. ' ' .. tostring(cloud.data == small) .. ' ' .. tostring(shoot(-1.1, 0) ~= nil) .. ' ' .. tostring(shoot(-1.2, 0))"), "0.25 circle true true nil");
}

// A model lists the clouds of its file by its meshes, and a component of a node shows one at the place of the node.
TEST_F(PointCloud3DTest, ShowsTheCloudOfAModelInANode) {
    fixture.runLua("model = require('haylen.assets').load('scan.glb') node = tree:add({name = 'Scan', position = m.vec3(0, 1, 0)}) component = node:addComponent('pointCloud3d', {pickable = true, pixelSpacing = 1}) graphics3d.setPointCloudData(component, model.pointClouds[1])");
    EXPECT_EQ(lua("return #model.pointClouds .. ' ' .. model.pointClouds[1].pointCount .. ' ' .. tostring(model.meshes[1])"), "1 3 false");
    fixture.frames(3);
    EXPECT_EQ(lua("return tostring(shoot(1, 1) ~= nil) .. ' ' .. tostring(shoot(1, 0))"), "true nil");
}

TEST_F(PointCloud3DTest, RefusesCloudsThatNothingCanDraw) {
    EXPECT_NE(lua("world:addPointCloud({})").find("needs its points in \"data\""), std::string::npos);
    EXPECT_NE(lua("graphics3d.newPointCloudData({})").find("point"), std::string::npos);
    EXPECT_NE(lua("graphics3d.newPointCloudData({points = points, colors = {m.color(1, 1, 1, 1)}})").find("color"), std::string::npos);
    EXPECT_NE(lua("graphics3d.setMaxPoints(10)").find("10000"), std::string::npos);
    EXPECT_EQ(lua("graphics3d.setMaxPoints(250000) return graphics3d.maxPoints()"), "250000");
}

} // namespace haylen::lua::graphics3d
