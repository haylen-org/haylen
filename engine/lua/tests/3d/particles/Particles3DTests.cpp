#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::particles3d {

// Runs the emitters, trails, fluids and cloths of `haylen.particles3d` from Lua on the headless engine.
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
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // clang-format off
    test::LuaFixture fixture{{
        {"content/effects/smoke.particles3d", R"({"rate": 0, "bursts": [{"time": 0, "count": 3}], "lifetime": 9})"},
        {"content/effects/fire.particles3d", R"({"emitters": [{"name": "flame", "effect": "smoke.particles3d"}, {"name": "smoke", "effect": "smoke.particles3d", "delay": 9}]})"},
    }};
    // clang-format on
};

TEST_F(Particles3DTest, PlaysAnEmitterFromItsOptionsToWhatItsObserversSee) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        ground = particles3d.newHeightField({0, 0, 0, 0, 0, 0, 0, 0, 0}, 3, {scale = m.vec3(10, 1, 10), offset = m.vec3(-10, -1, -10)})
        emitter = particles3d.newEmitter({
            seed = 42, rate = 0, bursts = {{time = 0, count = 5}}, lifetime = 5, speed = 0, startSize = 0, endSize = 0,
            gravity = m.vec3(0, -9.81, 0), turbulence = {strength = 0, frequency = 2},
            collision = {type = 'heights', result = 'stick'},
            observers = {{name = 'landed', condition = 'collision', action = 'event'}, {condition = 'age', above = 0.1, action = 'emit', effect = {maxParticles = 8, lifetime = 5}}},
        })
        emitter:setCollisionHeights(ground)
        emitter.position = m.vec3(2, 0, 1)
        batches, landed = 0, {}
        emitter:on('observed', function(list)
            batches = batches + 1
            for _, seen in ipairs(list) do landed[#landed + 1] = seen.name .. ' ' .. seen.position.x end
        end)
        assert(world:add(emitter) == emitter)
        for step = 1, 40 do emitter:update(0.025) end

        emitter:configure({rate = 40, turbulence = {strength = 1}})
        local config = emitter.config
        assert(config.turbulence.frequency == 2 and config.rate == 40 and config.bursts[1].count[1] == 5)
        return #landed .. ' ' .. landed[1] .. ' ' .. batches .. ' ' .. emitter:particle(1).position.y .. ' ' .. ground:ground(0, 0)
    )"), "5 landed 2.0 1 -1.0 -1.0");
    EXPECT_NE(lua("local ok, message = pcall(particles3d.newEmitter, {speeds = 1}) return message").find("Unknown option \"speeds\"."), std::string::npos);
    EXPECT_NE(lua("local ok, message = pcall(emitter.configure, emitter, {shape = 'torus'}) return message").find("torus"), std::string::npos);
    EXPECT_EQ(lua("world:remove(emitter) return emitter.config.shape"), "point");
    // clang-format on
}

TEST_F(Particles3DTest, MovesParticlesByTheFieldsOfTheApp) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local solid = require('haylen.procedural3d').newDistanceField({width = 9, height = 9, depth = 9, spacing = 0.5, origin = {-2, -2, -2}, edits = {{shape = 'box', size = {9, 2, 9}}}})
        local wind = particles3d.newVectorField({width = 2, height = 2, depth = 2, area = m.box3d({-4, -4, -4}, {4, 4, 4}), sample = function(x, y, z) return 0, y, 1 end})
        local rain = particles3d.newEmitter({rate = 0, bursts = {{time = 0, count = 1}}, lifetime = 5, speed = 0, startSize = 0, endSize = 0, gravity = {0, -9, 0}, collision = {type = 'field', result = 'stick'}})
        rain:setCollisionField(solid, {position = {0, -2, 0}})
        rain:setVectorField(wind, {strength = 2, grip = 1, space = 'emitter'})
        for step = 1, 40 do rain:update(0.025) end
        local resting = rain:particle(1).position
        rain:setCollisionField(nil)
        local unknown = select(2, pcall(rain.update, rain, 0.1))
        local empty = select(2, pcall(particles3d.newVectorField, {width = 2, height = 2, depth = 2, area = wind.area}))
        return string.format('%.2f %s %s %s %s %s', resting.y, resting.z > 0, wind:valueAt({0, 1, 0}).y, wind:valueAt({0, 9, 0}), unknown:find('setCollisionField') ~= nil, empty:find('one of the two') ~= nil)
    )"), "-1.00 true 1.0 nil true true");
    // clang-format on
}

TEST_F(Particles3DTest, PlaysTheEmittersOfAFileAndOfAComponent) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local fire = require('haylen.assets').load('effects/fire.particles3d', 'particles3d')
        local system = world:add(particles3d.newSystem(fire, {seed = 3}))
        system.position = m.vec3(0, 4, 0)
        system:emitter('smoke'):burst(1)
        assert(system:emitter('smoke'):particle(1).position.y == 4)
        system:update(0.1)

        local shape = particles3d.newMeshShape(graphics3d.newMeshData({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}}))
        local ember = particles3d.newEmitter({shape = 'mesh', shapeMesh = shape, speed = 0, rate = 0, bursts = {{time = 0, count = 1}}})
        ember:update(0.1)
        local place = ember:particle(1).position
        assert(place.x >= 0 and place.y >= 0 and place.x + place.y <= 1.0001 and place.z == 0)
        return tostring(fire.composite) .. ' ' .. system.count .. ' ' .. system:emitter('flame').count .. ' ' .. #system:emitters() .. ' ' .. tostring(shape.hasVolume)
    )"), "true 4 3 2 false");

    fixture.runLua(R"(
        node = require('haylen.nodes3d').tree(nodesWorld):add({name = 'sparks', position = m.vec3(0, 7, 0)})
        component = node:addComponent('particles3d')
        particles3d.setEmitter(component, {rate = 0, bursts = {{time = 0, count = 4}}, lifetime = 9})
        particles3d.emitter(component):burst(1)
        assert(particles3d.emitter(component):particle(1).position.y == 7)
    )");
    fixture.frames(3);
    EXPECT_EQ(lua("return particles3d.emitter(component).count .. ' ' .. tostring(particles3d.system(component))"), "5 nil");

    // The ground that an emitter of the component collides with stays with the component when its emitter changes and with its clones.
    fixture.runLua(R"(
        local landing = {rate = 0, bursts = {{time = 0, count = 4}}, lifetime = 9, collision = {type = 'heights'}}
        particles3d.setEmitter(component, landing)
        particles3d.emitter(component):setCollisionHeights(particles3d.newHeightField({0, 0, 0, 0, 0, 0, 0, 0, 0}, 3))
        particles3d.setEmitter(component, landing)
        node:clone()
    )");
    fixture.frames(3);
    EXPECT_EQ(lua("return particles3d.emitter(component).count"), "4");

    // The particles of a component move with the origin of its tree, and a ground of heights with its offset.
    EXPECT_EQ(lua(R"(
        local emitter = particles3d.emitter(component)
        local before = emitter:particle(1).position
        require('haylen.nodes3d').tree(nodesWorld):shiftOrigin(m.dvec3(64, 0, 0))
        local ground = particles3d.newHeightField({0, 0, 0, 0, 0, 0, 0, 0, 0}, 3)
        ground.offset = m.vec3(0, 5, 0)
        return string.format('%.2f %.1f', before.x - emitter:particle(1).position.x, (ground:ground(1, 1)))
    )"), "64.00 5.0");
    // clang-format on
}

// An emitter that asks for the GPU simulates there on a device with compute programs, keeps its particles away from scripts and tells where it simulates.
TEST_F(Particles3DTest, SimulatesTheEmittersThatAskForTheGpuOnTheGpu) {
    ASSERT_TRUE(fixture.readShaders3D());
    // clang-format off
    fixture.runLua(R"(
        sparks = particles3d.newEmitter({simulation = 'gpu', maxParticles = 1000000, rate = 100})
        dust = particles3d.newEmitter({})
        sparks:update(0.1)
    )");
    // clang-format on

    EXPECT_EQ(lua("local support = particles3d.support() return support.state .. ' ' .. math.min(support.maxParticles, 1000) .. ' ' .. sparks.simulation .. ' ' .. dust.simulation .. ' ' .. sparks.config.simulation .. ' ' .. tostring(sparks.alive)"), "supported 1000 gpu cpu gpu true");
    EXPECT_NE(lua("sparks:positions()").find("keeps its particles on the GPU"), std::string::npos);
    EXPECT_NE(lua("sparks:configure({collision = {type = 'world'}})").find("not with the bodies of a physics world"), std::string::npos);
    EXPECT_NE(lua("dust:configure({collision = {type = 'depth'}})").find("Give the emitter the simulation \"gpu\"."), std::string::npos);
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

TEST_F(Particles3DTest, LeavesATrailBehindAMovingPoint) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local trail = world:add(particles3d.newTrail({maxPoints = 32, lifetime = 5, minDistance = 0.5, widthStart = 0.4, textureMode = 'tile', tileLength = 2}))
        for step = 0, 10 do
            trail.x = step * 0.5
            trail:update(0.1)
        end

        trail:configure({widthEnd = 0.1})
        local told = trail.count .. ' ' .. trail:point(1).x .. ' ' .. trail:point(trail.count).x .. ' ' .. trail.config.textureMode .. ' ' .. tostring(trail.alive)
        trail:teleport({20, 0, 0})
        trail:update(0)
        return told .. ' ' .. trail:point(2).x .. ' ' .. trail:point(3).x
    )"), "12 5.0 0.0 tile true 20.0 5.0");
    // clang-format on
}

TEST_F(Particles3DTest, RefusesATrailWhoseTextureOrColorTimesDoNotFit) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local graphics = require('haylen.graphics')
        local trail = particles3d.newTrail({colors = {'#FFFF0000', '#FF0000FF'}, colorTimes = {0.25, 0.5}, texture = graphics.newTexture(4, 4)})
        local _, clamped = pcall(trail.configure, trail, {textureMode = 'tile'})
        local _, uneven = pcall(trail.configure, trail, {colorTimes = {0.5}})
        assert(clamped:find('The texture does not repeat, so a trail of 3D cannot tile it.', 1, true), clamped)
        assert(uneven:find('Particle color times need one time from 0 to 1 for each color', 1, true), uneven)
        trail:configure({textureMode = 'tile', texture = graphics.newTexture(4, 4, {wrap = 'repeat'})})
        return trail.config.textureMode .. ' ' .. trail.config.colorTimes[1] .. ' ' .. trail.config.colorTimes[2]
    )"), "tile 0.25 0.5");
    // clang-format on
}

TEST_F(Particles3DTest, PoursAFluidThatDrawsAsAMesh) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local fluid = particles3d.newFluid({box = m.box3d({0, 0, 0}, {1, 1, 1}), radius = 0.1, method = 'mpm', simulation = 'cpu', maxParticles = 30})
        local poured = fluid:fill(m.box3d({0, 0, 0}, {0.6, 0.6, 0.6}), {0, -1, 0})
        fluid:setObstacles({{position = {0.8, 0, 0.5}, radius = 0.2, velocity = {0, 1, 0}}})
        fluid.gravity, fluid.viscosity = {0, -4, 0}, 0.5
        fluid:update(1 / 60)
        world:add({mesh = fluid.mesh, materials = {graphics3d.newMaterial()}})

        local spawned = {fluid:spawn({0.5, 0.9, 0.5}), fluid:spawn({0.5, 0.9, 0.5}), fluid:spawn({0.5, 0.9, 0.5}), fluid:spawn({0.5, 0.9, 0.5})}
        local kept = fluid.count
        fluid:update(0)
        local read = fluid:readPositions(require('haylen.collections').newFloatBuffer(100))
        fluid:clear()
        return read .. ' ' .. poured .. ' ' .. tostring(spawned[3]) .. ' ' .. tostring(spawned[4]) .. ' ' .. kept .. ' ' .. fluid.count .. ' ' .. fluid.method .. ' ' .. fluid.simulation .. ' ' .. fluid.gravity.y .. ' ' .. fluid.viscosity
    )"), "30 27 true false 30 0 mpm cpu -4.0 0.5");
    // clang-format on

    EXPECT_NE(lua("particles3d.newFluid({box = m.box3d({0, 0, 0}, {1, 0.05, 1})})").find("at least four times as long as the radius"), std::string::npos);
    EXPECT_NE(lua("particles3d.newFluid():setObstacles({{radius = 0}})").find("The radius of an obstacle of a fluid is above 0."), std::string::npos);
}

TEST_F(Particles3DTest, HangsAClothThatDrawsAsAMesh) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local sheet = graphics3d.primitives.plane({widthSegments = 2, depthSegments = 2})
        local cloth = particles3d.newCloth(sheet, {pinned = {1, 3}, pinnedBox = m.box3d({-0.1, -0.1, 0.4}, {0.1, 0.1, 0.6}), rotation = m.fromAxisAngle(m.right(), m.halfPi), simulation = 'cpu', selfCollision = false, box = m.box3d({-2, -2, -2}, {2, 2, 2})})
        cloth:setObstacles({{position = {-1, 0, 0}, tip = {1, 0, 0}, radius = 0.1, velocity = {0, 0, 1}}})
        cloth.wind, cloth.gusts, cloth.gravity = {0, 0, 5}, 0.5, {0, -4, 0}
        cloth:setPose({0, 1, 0})
        cloth:update(1 / 60)
        world:add({mesh = cloth.mesh, materials = {graphics3d.newMaterial()}})

        local held = cloth.held
        cloth:release()
        local released = cloth.held
        cloth:restart()
        cloth:update(0)
        local places = require('haylen.collections').newFloatBuffer(30)
        local read = cloth:readPositions(places, 4)
        return read .. ' ' .. string.format('%.2f', places[5]) .. ' ' .. tostring(held) .. ' ' .. tostring(released) .. ' ' .. tostring(cloth.held) .. ' ' .. cloth.pointCount .. ' ' .. cloth.simulation .. ' ' .. cloth.position.y .. ' ' .. cloth.wind.z .. ' ' .. cloth.gusts .. ' ' .. cloth.gravity.y
    )"), "9 0.50 true false true 9 cpu 1.0 5.0 0.5 -4.0");
    // clang-format on

    EXPECT_NE(lua("particles3d.newCloth(graphics3d.primitives.plane())").find("needs a \"box\" to fall in"), std::string::npos);
    EXPECT_NE(lua("particles3d.newCloth(graphics3d.primitives.plane(), {pinned = {9}})").find("past the last one of its mesh"), std::string::npos);
}

} // namespace haylen::lua::particles3d
