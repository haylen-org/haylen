#include <gtest/gtest.h>

#include <map>
#include <string>

#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

class PhysicsGltf3DLuaTest : public ::testing::Test {
  protected:
    // The glTF test files with the collision categories that the filters of `physics.gltf` name.
    [[nodiscard]] static std::map<std::string, std::string> files() {
        std::map<std::string, std::string> package = test::GltfFiles::getPackageFiles();
        package["haylen.json"] = R"({"name": "Physics", "identifier": "com.haylen.app.physics", "physics3d": {"categories": ["props", "ghosts"]}})";
        return package;
    }
};

TEST_F(PhysicsGltf3DLuaTest, AddsTheBodiesTriggersAndJointsOfADocument) {
    test::LuaFixture fixture(files());
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        gltf = require('haylen.gltf')
        document = gltf.read('physics.gltf')
        place = nodes.newWorld()
        world = physics3d.world(place)
        physics = world:addGltf(document, {position = {0, 10, 0}})
        ball = physics:body(document.nodes[2])
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%d %s %s %.1f %.1f', #physics.bodies, physics.bodies[2].node.name, ball.type, ball.mass, ball.position.y)"), "10 Ball dynamic 2.0 13.0");
    EXPECT_EQ(fixture.lua("return string.format('%d %s %s %s', #physics.joints, physics.joints[1].node.name, physics.joints[1].joint.type, tostring(physics:joint(document.nodes[1])))"), "1 Hinge sixDof nil");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %s', tostring(physics:body(document.nodes[4])), tostring(physics:body(document.nodes[5]).sensor), tostring(physics.valid))"), "nil true true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addGltf, world, document, {scene = 3}) return message:match('a scene table.*')"), "a scene table of the glTF document expected)");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addGltf, world, document, {gravity = 3}) return message:match('Unknown.*')"), "Unknown option \"gravity\".");
    EXPECT_EQ(fixture.lua("physics:destroy() local ok, message = pcall(function() return physics.bodies end) return string.format('%s %d %s', tostring(physics.valid), world.bodyCount, message:match('The glTF.*'))"), "false 0 The glTF physics was destroyed.");
}

} // namespace haylen::lua::physics3d
