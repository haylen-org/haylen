#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::particles3d {

// Runs the emitters and trails of `haylen.particles3d` from Lua on the headless engine.
class Particles3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            particles3d = require('haylen.particles3d')
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            sparks = world:add({mesh = particles3d.newQuadMesh(), materials = {graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend'})}})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Particles3DTest, EmitsMovesAndDrawsParticlesAsABatch) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local emitter = particles3d.newEmitter({rate = 20, shape = 'cone', angle = 0.3, speed = {1, 2}, lifetime = 2, gravity = m.vec3(0, -9.81, 0), bursts = {{time = 0, count = 5}}}, 42)
        emitter.position = m.vec3(0, 1, 0)
        for step = 1, 10 do emitter:update(0.05) end
        emitter:writeTo(sparks, m.vec3(0, 2, 8))
        return emitter.count .. ' ' .. sparks.batchSize .. ' ' .. tostring(emitter.alive)
    )"), "15 15 true");
    // clang-format on
}

// The steps that the snapshots play again hold the bursts of emitters, which showed when the steps first ran.
TEST_F(Particles3DTest, HoldsBurstsWhileTheSnapshotsPlayStepsAgain) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local snapshots = require('haylen.snapshots')
        local emitter = particles3d.newEmitter({rate = 0})
        snapshots.setResimulating(true)
        emitter:burst(10)
        local held = emitter.count
        snapshots.setResimulating(false)
        emitter:burst(10)
        return held .. ' ' .. emitter.count
    )"), "0 10");
    // clang-format on
}

TEST_F(Particles3DTest, KeepsTheOptionsThatAChangeLeavesOut) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local emitter = particles3d.newEmitter({maxParticles = 3, rate = 0, lifetime = 5})
        emitter:setOptions({rate = 100})
        emitter:update(0.1)
        return emitter.count
    )"), "3");
    // clang-format on
}

TEST_F(Particles3DTest, RefusesUnknownOptionsAndShapes) {
    EXPECT_NE(lua("local ok, message = pcall(particles3d.newEmitter, {speeds = 1}) return message").find("Unknown option \"speeds\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(particles3d.newEmitter, {shape = 'torus'}) return message").find("torus"), std::string::npos);
}

TEST_F(Particles3DTest, LeavesATrailBehindAMovingPoint) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local trail = particles3d.newTrail({maxPoints = 32, lifetime = 5, minDistance = 0.5, startWidth = 0.4, textureMode = 'tile', facing = 'camera'})
        for step = 0, 10 do trail:update(0.1, m.vec3(step * 0.5, 0, 0)) end
        local instance = world:add({mesh = trail.mesh, materials = {graphics3d.newMaterial({shader = graphics3d.surfaceShader('trail'), doubleSided = true})}})
        return trail.pointCount .. ' ' .. tostring(trail.mesh.dynamic) .. ' ' .. trail.mesh.drawRange.indexCount
    )"), "11 true 60");
    // clang-format on
}

} // namespace haylen::lua::particles3d
