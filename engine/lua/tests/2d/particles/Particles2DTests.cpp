#include <gtest/gtest.h>

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/particles/ImageShape2D.hpp"
#include "haylen/2d/particles/Module2DProvider.hpp"
#include "haylen/2d/particles/Modules2DClient.hpp"
#include "haylen/2d/particles/ParticleEffect2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::particles2d {

TEST(Particles2DTest, CreatesAndConfiguresEmittersFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        particles2d = require('haylen.particles2d')
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        fire = particles2d.newEmitter({
            texture = graphics.whiteTexture(), frames = {{0, 0, 1, 1}}, rate = 20, maxParticles = 50,
            lifetime = {0.5, 1}, speed = 40, direction = -1.57, spread = 0.4, gravity = {0, -10}, damping = 0.5,
            startSize = {8, 12}, endSize = 0, spin = {-1, 1}, colors = {'#FFFFAA00', '#00FF0000'},
            shape = 'circle', shapeSize = {6, 6}, localSpace = false, layer = 3, blend = 'additive', seed = 11,
        })
        fire.x = 10 fire.y = 20
        fire:update(0.5)
        blast = particles2d.newEmitter({
            texture = graphics.whiteTexture(), rate = 0, bursts = {{time = 0, count = 4}, {time = 0.2, count = 2}}, cycle = 'once', duration = 0.3,
            prewarm = 0, radialAcceleration = {5, 10}, tangentialAcceleration = 3, shape = 'cone', shapeSize = {4, 0},
        })
        blast:update(0.4)
        require('haylen.scene').push({render = function() graphics2d.beginWorld(graphics2d.newCamera()) fire:draw() end})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return fire.count .. ' ' .. tostring(fire.alive) .. ' ' .. fire.position.x"), "10 true 10.0");
    EXPECT_EQ(fixture.lua("return blast.count .. ' ' .. tostring(blast.emitting)"), "6 false");
    EXPECT_NE(fixture.lua("particles2d.newEmitter({texture = graphics.whiteTexture(), bursts = {{time = 0, amount = 1}}})").find("Unknown option \"amount\""), std::string::npos);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return graphics2d.stats().sprites"), "10");
    fixture.runLua("fire:configure({rate = 0}) fire.emitting = false fire:burst(2) fire:update(0)");
    EXPECT_EQ(fixture.lua("return fire.count .. ' ' .. tostring(fire.emitting)"), "12 false");

    // The seed only feeds the random numbers of a new emitter, so reconfiguring an emitter rejects it.
    EXPECT_NE(fixture.lua("fire:configure({rate = 5, seed = 3})").find("Unknown option \"seed\""), std::string::npos);
    EXPECT_EQ(fixture.lua("local c = fire.config return c.rate .. ' ' .. c.maxParticles .. ' ' .. c.lifetime[1] .. ',' .. c.lifetime[2] .. ' ' .. c.shape .. ' ' .. c.blend .. ' ' .. c.layer .. ' ' .. #c.colors .. ' ' .. #c.bursts .. ' ' .. tostring(c.texture == graphics.whiteTexture())"), "0.0 50 0.5,1.0 circle additive 3 2 0 true");
    EXPECT_EQ(fixture.lua("local copy = particles2d.newEmitter(fire.config) return copy.config.spread == fire.config.spread and copy.config.damping == fire.config.damping and copy.config.colors[2] == fire.config.colors[2]"), "true");

    // Positions are in world space unless the emitter keeps its particles local.
    EXPECT_EQ(fixture.lua("local positions = fire:positions() return #positions == fire.count and math.abs(positions[1].x - 10) < 40"), "true");
    fixture.runLua("fire:clear()");
    EXPECT_EQ(fixture.lua("return fire.count"), "0");
    EXPECT_EQ(fixture.lua("fire:burst(1e12) return fire.count"), "50");

    EXPECT_NE(fixture.lua("particles2d.newEmitter({texture = graphics.whiteTexture(), sped = 3})").find("Unknown option \"sped\""), std::string::npos);
    EXPECT_NE(fixture.lua("particles2d.newEmitter({texture = graphics.whiteTexture(), shape = 'fan'})").find("unknown value 'fan'"), std::string::npos);
    EXPECT_NE(fixture.lua("particles2d.newEmitter({})").find("needs a texture"), std::string::npos);
    EXPECT_NE(fixture.lua("fire:configure({lifetime = 0})").find("positive lifetime"), std::string::npos);
}

// A module of particles that a plugin adds in C++ changes the emitters whose options name it in a script.
TEST(Particles2DTest, NamesTheModulesOfPluginsInTheOptionsOfAnEmitter) {
    class Counter final : public haylen::particles2d::Module2DProvider {
      public:
        void update(const haylen::particles2d::Module2DClient::Step& step) override {
            particles += step.count;
            weight = step.options[0].x;
        }

        void listOptions(HaylenSink options) noexcept override {
            const HaylenParticles2DModule2DOption option{.header = {.type = HAYLEN_PARTICLES2D_MODULE2D_OPTION_TYPE, .flags = 0, .next = nullptr}, .name = {.data = "weight", .size = 6}, .value = {.x = 2.0F, .y = 0.0F, .z = 0.0F, .w = 0.0F}, .size = 1};
            options.write(options.user, &option);
        }

        unsigned particles = 0;
        float weight = 0.0F;
    };

    // The engine keeps the entry until it stops, so the module outlives the fixture.
    Counter counter;
    test::LuaFixture fixture;
    fixture.engine().getClient<haylen::particles2d::Modules2DClient>().add("test.counter", counter.getClient(), test::Owners::make(fixture.engine()));

    // clang-format off
    fixture.runLua(R"(
        particles2d = require('haylen.particles2d')
        graphics = require('haylen.graphics')
        counted = particles2d.newEmitter({texture = graphics.whiteTexture(), rate = 0, bursts = {{time = 0, count = 5}}, lifetime = 1, modules = {'test.counter'}})
        counted:update(0.1)
        counted:update(0.1)
    )");
    // clang-format on

    // The modules run before the births of an update, so the module meets the particles of the first update in the second one.
    EXPECT_EQ(counter.particles, 5U);
    EXPECT_EQ(fixture.lua("local names = counted.config.modules return #names .. ' ' .. names[1]"), "1 test.counter");
    EXPECT_FLOAT_EQ(counter.weight, 2.0F);
    fixture.runLua("counted:configure({modules = {{name = 'test.counter', options = {weight = 7}}}}) counted:update(0.1)");
    EXPECT_FLOAT_EQ(counter.weight, 7.0F);
    EXPECT_EQ(fixture.lua("local module = counted.config.modules[1] return module.name .. ' ' .. module.options.weight"), "test.counter 7.0");
    EXPECT_NE(fixture.lua("counted:configure({modules = {{name = 'test.counter', options = {wieght = 7}}}})").find("The particle module \"test.counter\" has no option \"wieght\"."), std::string::npos);
    EXPECT_NE(fixture.lua("counted:configure({modules = {{name = 'test.counter', option = {}}}})").find("Unknown option \"option\""), std::string::npos);
    EXPECT_NE(fixture.lua("particles2d.newEmitter({texture = graphics.whiteTexture(), modules = {'test.lost'}})").find("No particle module is named \"test.lost\""), std::string::npos);
    EXPECT_NE(fixture.lua("particles2d.newEmitter({texture = graphics.whiteTexture(), simulation = 'gpu', modules = {'test.counter'}})").find("The particle module \"test.counter\" of the plugin \"test\" gives no compute program"), std::string::npos);
}

// An emitter that asks for the GPU simulates there on a device with compute programs, keeps its particles away from scripts and tells where it simulates.
TEST(Particles2DTest, SimulatesTheEmittersThatAskForTheGpuOnTheGpu) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        particles2d = require('haylen.particles2d')
        graphics = require('haylen.graphics')
        sparks = particles2d.newEmitter({texture = graphics.whiteTexture(), simulation = 'gpu', rate = 100})
        dust = particles2d.newEmitter({texture = graphics.whiteTexture()})
        sparks:update(0.1)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local support = particles2d.support() return support.state .. ' ' .. math.min(support.maxParticles, 1000) .. ' ' .. sparks.simulation .. ' ' .. dust.simulation .. ' ' .. sparks.config.simulation .. ' ' .. tostring(sparks.alive)"), "supported 1000 gpu cpu gpu true");
    EXPECT_NE(fixture.lua("sparks:positions()").find("keeps its particles on the GPU"), std::string::npos);
    EXPECT_NE(fixture.lua("particles2d.newEmitter({texture = graphics.whiteTexture(), simulation = 'fast'})").find("unknown value 'fast'"), std::string::npos);
}

TEST(Particles2DTest, ReadsAndReturnsEveryOption) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        particles2d = require('haylen.particles2d')
        graphics = require('haylen.graphics')
        spark = particles2d.newEmitter({texture = graphics.whiteTexture(), rate = 0, lifetime = 0.2})
        full = particles2d.newEmitter({
            texture = graphics.whiteTexture(), frameGrid = {columns = 1, rows = 1}, frameMode = 'loop', frameRate = 6,
            rate = 10, rateOverDistance = 0.2, bursts = {{time = 0, count = {2, 3}, cycles = 2, interval = 0.1, probability = 0.5}}, delay = 0.1, cycle = 'once', duration = 1,
            speedCurve = 'quadOut', directionMode = 'tangent', inheritVelocity = 0.4, turbulence = {strength = 20, frequency = 0.03, speed = 2},
            attractors = {{x = 1, y = 2, strength = 30, radius = 40, killRadius = 3, space = 'world'}},
            collision = {type = 'bounds', area = {-10, -10, 20, 20}, bounce = 0.8, friction = 0.1, result = 'bounce', lifeLoss = 0.2, sizeScale = 0.5},
            bounds = {-100, -100, 200, 200}, boundsMode = 'wrap', endSizeScale = {1, 1.5}, sizeCurve = {curve = 'backOut', overshoot = 2},
            aspect = {1, 3}, stretch = 0.1, rotation = {0, 1}, rotationStep = 0.5, tilt = 1.25, alignToVelocity = true, spinCurve = {steps = 3, position = 'start'},
            colors = {'#FFFF0000', '#FF00FF00'}, colorTimes = {0, 1}, colorBlend = 'steps', tints = {'#FFFFFFFF'}, tintMode = 'cycleTime',
            shape = 'polyline', shapePoints = {{0, 0}, {10, 0}}, shapeAngle = 0.2, shapeArc = {0, 2}, shapeThickness = 3, pixelSnap = 2,
            particleOrder = 'newestFirst', trail = {length = 5, lifetime = 0.3, widthStart = 6, widthEnd = 1, colors = {'#FFFFFFFF'}},
            light = {type = 'point', offset = {0, -5}, radius = 50, color = '#FFFFA040', intensity = 2, flicker = {speed = 3, amount = 0.4}, fade = 'count'},
            particleLights = {radius = 10, intensity = 0.3, max = 4}, sortOffset = 2, visibility = 4, emission = 0.5, unshaded = true, lightMask = 2, distortion = 0.5,
            subEmitters = {{effect = spark.config, trigger = 'alive', count = {1, 2}, rate = 3, probability = 0.7, inheritVelocity = 0.1, inheritColor = true}},
        })
        config = full.config
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return config.frameGrid.columns .. config.frameMode .. config.frameRate .. ' ' .. config.bursts[1].count[2] .. ' ' .. config.bursts[1].cycles .. ' ' .. config.speedCurve .. ' ' .. config.directionMode"), "1loop6.0 3 2 quadOut tangent");
    EXPECT_EQ(fixture.lua("return config.turbulence.speed .. ' ' .. config.attractors[1].space .. ' ' .. config.collision.type .. ' ' .. config.collision.area.width .. ' ' .. config.collision.sizeScale .. ' ' .. config.bounds.width .. ' ' .. config.boundsMode"), "2.0 world bounds 20.0 0.5 200.0 wrap");
    EXPECT_EQ(fixture.lua("return config.endSizeScale[2] .. ' ' .. config.sizeCurve.curve .. ' ' .. config.sizeCurve.overshoot .. ' ' .. config.spinCurve.steps .. config.spinCurve.position .. ' ' .. config.aspect[2] .. ' ' .. config.tilt .. ' ' .. tostring(config.alignToVelocity)"), "1.5 backOut 2.0 3start 3.0 1.25 true");
    EXPECT_EQ(fixture.lua("return config.colorBlend .. ' ' .. config.tintMode .. ' ' .. config.shape .. ' ' .. #config.shapePoints .. ' ' .. config.shapeThickness .. ' ' .. config.particleOrder .. ' ' .. config.trail.length"), "steps cycleTime polyline 2 3.0 newestFirst 5");
    EXPECT_EQ(fixture.lua("return string.format('%.1f', config.light.flicker.amount) .. ' ' .. config.light.fade .. ' ' .. config.particleLights.max .. ' ' .. config.visibility .. ' ' .. tostring(config.unshaded) .. ' ' .. config.lightMask .. ' ' .. config.distortion"), "0.4 count 4 4 true 2 0.5");
    EXPECT_EQ(fixture.lua("local sub = config.subEmitters[1] return sub.trigger .. ' ' .. sub.count[2] .. ' ' .. tostring(sub.inheritColor) .. ' ' .. string.format('%.1f', sub.effect.lifetime[1])"), "alive 2 true 0.2");

    // A table inside the options keeps the values that it leaves out.
    EXPECT_EQ(fixture.lua("full:configure({light = {intensity = 1}, particleLights = {max = 3}}) local c = full.config return c.light.radius .. ' ' .. c.light.fade .. ' ' .. c.light.intensity .. ' ' .. string.format('%.1f', c.particleLights.radius) .. ' ' .. c.particleLights.max"), "50.0 count 1.0 10.0 3");

    // A configuration goes back into a new emitter as it is, and `false` removes the optional parts.
    EXPECT_EQ(fixture.lua("local copy = particles2d.newEmitter(config) copy:update(0.5) return copy.config.light.radius .. ' ' .. #copy.config.subEmitters"), "50.0 1");
    EXPECT_EQ(fixture.lua("full:configure({light = false, particleLights = false, bounds = false, endSizeScale = false, speedCurve = false, spinCurve = false}) local c = full.config return tostring(c.light) .. ' ' .. tostring(c.particleLights) .. ' ' .. tostring(c.bounds) .. ' ' .. tostring(c.endSizeScale) .. ' ' .. tostring(c.speedCurve) .. ' ' .. tostring(c.spinCurve)"), "nil nil nil nil nil nil");

    EXPECT_NE(fixture.lua("full:configure({sizeCurve = function(t) return t end})").find("takes a curve name or a table, not a function"), std::string::npos);
    EXPECT_NE(fixture.lua("full:configure({endSizeScale = 'big'})").find("number or {min, max} pair expected, got string"), std::string::npos);
    EXPECT_NE(fixture.lua("full:configure({endSizeScale = {1, 2, 3}})").find("a range needs a number or the pair {min, max}"), std::string::npos);
    EXPECT_NE(fixture.lua("full:configure({turbulence = {strenght = 1}})").find("Unknown option \"strenght\""), std::string::npos);
    EXPECT_NE(fixture.lua("full:configure({collision = {type = 'sticky'}})").find("unknown value 'sticky'"), std::string::npos);
    EXPECT_NE(fixture.lua("full:configure({subEmitters = {{trigger = 'death'}}})").find("needs a \"ParticleEffect\" or an options table"), std::string::npos);
    EXPECT_NE(fixture.lua("local first = {} first.subEmitters = {{effect = {subEmitters = {{effect = first}}}}} full:configure(first)").find("A sub-emitter cannot take as its effect an options table that holds it."), std::string::npos);
    EXPECT_NE(fixture.lua("local looped = {} looped.subEmitters = {{effect = {}, overrides = looped}} full:configure(looped)").find("A sub-emitter cannot take as its overrides an options table that holds it."), std::string::npos);
    EXPECT_EQ(fixture.lua("local shared = spark.config full:configure({subEmitters = {{effect = shared}, {effect = shared}}}) return #full.config.subEmitters"), "2");
    EXPECT_NE(fixture.lua("full:configure({frameGrid = {columns = 2, rows = 1}, frames = {{0, 0, 1, 1}}})").find("either frames or a frame grid"), std::string::npos);
}

TEST(Particles2DTest, ReadsParticlesAndSteersEmitters) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        particles2d = require('haylen.particles2d')
        graphics = require('haylen.graphics')
        physics2d = require('haylen.physics2d')
        coins = particles2d.newEmitter({
            texture = graphics.whiteTexture(), rate = 0, lifetime = 10, speed = 0, startSize = 6, endSize = 6, colors = {'#FFFFE040'},
            attractors = {{strength = 4000, radius = 1000, killRadius = 4, space = 'world'}},
        })
        coins.position = {0, 0}
        coins:setAttractor(1, 300, 0)
        coins:burst(1)
        coins:update(0.1)
        bolt = particles2d.newEmitter({texture = graphics.whiteTexture(), rate = 0, speed = 0, shape = 'polyline', shapePoints = {{0, 0}, {1, 0}}})
        bolt:setShapePoints({{0, 50}, {0, 100}})
        bolt:burst(5)
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 0}})
        wall = world:addBody({type = 'static', position = {60, 0}, shape = physics2d.newBox({10, 200})})
        rain = particles2d.newEmitter({texture = graphics.whiteTexture(), rate = 0, lifetime = 5, speed = 300, direction = 0, spread = 0, collision = {type = 'world', result = 'die'}})
        rain:setCollisionWorld(world, {mask = 1})
        rain:burst(3)
        for step = 1, 10 do rain:update(0.05) end
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("local p = coins:particle(1) return (p.x > 0) and p.vx > 0 and p.width == 6 and p.color:toHex() == '#FFFFE040' and p.lifetime == 10"), "true");
    EXPECT_EQ(fixture.lua("local p = bolt:particle(3) return math.abs(p.x) < 1e-4 and p.y >= 50 and p.y <= 100"), "true");
    EXPECT_EQ(fixture.lua("return rain.count"), "0");
    fixture.runLua("rain:setCollisionWorld(nil) rain:burst(3) for step = 1, 10 do rain:update(0.05) end");
    EXPECT_EQ(fixture.lua("return rain.count"), "3");

    fixture.runLua("coins.scale = 2 coins.rotation = 1.5 coins:burst(1)");
    EXPECT_EQ(fixture.lua("return coins.scale .. ' ' .. coins.rotation .. ' ' .. coins:particle(2).width"), "2.0 1.5 12.0");
    EXPECT_NE(fixture.lua("coins:particle(9)").find("no live particle at this index"), std::string::npos);
    EXPECT_NE(fixture.lua("coins:setAttractor(2, 0, 0)").find("no attractor at this index"), std::string::npos);
    EXPECT_NE(fixture.lua("bolt:setShapePoints({{0, 0}})").find("needs at least two points"), std::string::npos);
}

TEST(Particles2DTest, CreatesSystemsTrailsAndImageShapes) {
    const std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU);
    const std::vector<std::uint8_t> faint = test::TestFiles::pngImage(2, 2, 0x20FFFFFFU);
    test::LuaFixture fixture({
        {"content/effects/spark.particles2d", R"({"texture": "../images/dot.png", "rate": 0, "bursts": [{"time": 0, "count": 4}], "cycle": "once", "duration": 0.1, "speed": 0})"},
        {"content/effects/blast.particles2d", R"({"emitters": [{"name": "core", "effect": "spark.particles2d"}, {"name": "ring", "effect": "spark.particles2d", "offset": [20, 0], "delay": 0.2}]})"},
        {"content/images/dot.png", std::string(png.begin(), png.end())},
        {"content/images/faint.png", std::string(faint.begin(), faint.end())},
    });
    // clang-format off
    fixture.runLua(R"(
        assets = require('haylen.assets')
        particles2d = require('haylen.particles2d')
        graphics = require('haylen.graphics')
        blast = assets.load('effects/blast.particles2d')
        system = particles2d.newSystem(blast, {seed = 3})
        system.position = {100, 0}
        system:update(0.05)
        trail = particles2d.newTrail({lifetime = 0.5, minDistance = 5, widthStart = 10, colors = {'#FFFFFFFF', '#00FFFFFF'}, layer = 2, blend = 'additive'})
        for step = 1, 5 do trail.x = step * 10 trail:update(0.05) end
        shape = assets.load('images/dot.png', 'imageShape2d', {source = {0, 0, 2, 4}})
        sparkle = particles2d.newEmitter({texture = graphics.whiteTexture(), rate = 0, speed = 0, shape = 'image', shapeImage = shape, shapeSize = {20, 40}})
        sparkle:burst(10)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(blast.composite) .. ' ' .. tostring(blast.config) .. ' ' .. tostring(blast.texturePath) .. ' ' .. #blast.parts .. ' ' .. blast.parts[2].name .. ' ' .. blast.parts[2].offset.x .. ' ' .. blast.parts[2].texturePath"), "true nil nil 2 ring 20.0 images/dot.png");
    EXPECT_EQ(fixture.lua("return system.count .. ' ' .. tostring(system.alive) .. ' ' .. tostring(system.emitting) .. ' ' .. #system:emitters()"), "4 true true 2");
    EXPECT_EQ(fixture.lua("system:update(0.3) return system.count .. ' ' .. system:emitter('ring'):positions()[1].x .. ' ' .. tostring(system:emitter('smoke'))"), "8 120.0 nil");
    EXPECT_EQ(fixture.lua("system.emitting = false system:restart() return system.count .. ' ' .. tostring(system.emitting)"), "0 true");
    EXPECT_NE(fixture.lua("particles2d.newEmitter(blast)").find("create it with \"particles2d.newSystem\""), std::string::npos);
    EXPECT_EQ(fixture.lua("return particles2d.newSystem(assets.load('effects/spark.particles2d')).alive"), "true");

    // An emitter of a system keeps colliding with its world after the Lua values that gave it the world are collected, while the world of nodes that holds the physics world lives.
    // clang-format off
    fixture.runLua(R"(
        local physics = require('haylen.physics2d')
        ringWorld = require('haylen.nodes').newWorld()
        local world = physics.world(ringWorld, {gravity = {0, 0}})
        world:addBody({type = 'static', position = {200, 0}, shape = physics.newBox({10, 400})})
        local ring = system:emitter('ring')
        ring:configure({bursts = {}, speed = 300, direction = 0, spread = 0, lifetime = 5, collision = {type = 'world', result = 'die'}})
        ring:setCollisionWorld(world)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("collectgarbage() collectgarbage() local ring = system:emitter('ring') ring:clear() ring:burst(3) for step = 1, 10 do ring:update(0.05) end return ring.count"), "0");

    EXPECT_EQ(fixture.lua("return trail.count .. ' ' .. trail.config.widthStart .. ' ' .. trail.config.blend .. ' ' .. trail.config.layer"), "5 10.0 additive 2");
    EXPECT_EQ(fixture.lua("trail:configure({widthCurve = 'quadOut', colorTimes = {0.2, 0.6}}) return trail.config.widthCurve .. ' ' .. #trail.config.colorTimes"), "quadOut 2");
    EXPECT_EQ(fixture.lua("trail:configure({widthStart = 4, maxPoints = 3}) return trail.count .. ' ' .. trail.config.widthStart .. ' ' .. trail.config.layer"), "3 4.0 2");
    EXPECT_EQ(fixture.lua("trail.emitting = false trail:update(1) return trail.count .. ' ' .. tostring(trail.alive)"), "0 false");
    EXPECT_NE(fixture.lua("particles2d.newTrail({lifetime = 0})").find("positive, finite lifetime"), std::string::npos);

    EXPECT_EQ(fixture.lua("return shape.count .. ' ' .. shape.width .. ' ' .. shape.height .. ' ' .. tostring(sparkle.config.shapeImage == shape)"), "8 2.0 4.0 true");
    EXPECT_EQ(fixture.lua("local x = sparkle:particle(1).x return x >= -10 and x <= 10"), "true");
    EXPECT_NE(fixture.lua("assets.load('images/faint.png', 'imageShape2d')").find("at least one pixel"), std::string::npos);
    EXPECT_NE(fixture.lua("assets.load('images/dot.png', 'imageShape2d', {edge = 1})").find("edge"), std::string::npos);
    EXPECT_EQ(fixture.lua("return assets.load('images/faint.png', 'imageShape2d', {alphaThreshold = 0.1}).count"), "4");
    EXPECT_NE(fixture.lua("assets.load('images/dot.png', 'imageShape2d', {source = {0, 0, 2}})").find("The source of an image shape needs four numbers: x, y, width and height."), std::string::npos);

    // Options that C++ leaves out are the same as no options.
    haylen::assets::Manager& manager = fixture.engine().getAssets();
    EXPECT_EQ(manager.load<std::shared_ptr<haylen::particles2d::ImageShape2D>>("imageShape2d", "images/dot.png", haylen::core::Json()), manager.load<std::shared_ptr<haylen::particles2d::ImageShape2D>>("imageShape2d", "images/dot.png"));
    EXPECT_EQ(manager.load<std::shared_ptr<haylen::particles2d::ParticleEffect2D>>("particles2d", "effects/spark.particles2d", haylen::core::Json()), manager.load<std::shared_ptr<haylen::particles2d::ParticleEffect2D>>("particles2d", "effects/spark.particles2d"));
}

TEST(Particles2DTest, LoadsEffectFilesForLua) {
    const std::vector<std::uint8_t> png = test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU);
    test::LuaFixture fixture({
        // clang-format off
        {"content/effects/sparks.particles2d", R"({
            "texture": "../images/spark.png", "frames": [[0, 0, 4, 4], [4, 0, 4, 4]], "rate": 0, "bursts": [{"time": 0, "count": 12}],
            "cycle": "loop", "duration": 0.5, "maxParticles": 64, "lifetime": [0.4, 0.6], "speed": 80, "gravity": [0, 200],
            "tangentialAcceleration": [0, 5], "endSize": 0, "colors": ["#FFFFE080", "#00FF4000"], "shape": "cone", "shapeSize": [6, 0],
            "localSpace": true, "layer": 4, "depth": 0.5, "blend": "additive"
        })"},
        // clang-format on
        {"content/images/spark.png", std::string(png.begin(), png.end())},
    });
    // clang-format off
    fixture.runLua(R"(
        particles2d = require('haylen.particles2d')
        sparks = particles2d.newEmitter(require('haylen.assets').load('effects/sparks.particles2d'), {seed = 5, rate = 2})
        sparks:update(0.1)
        plain = particles2d.newEmitter(require('haylen.assets').load('effects/sparks.particles2d'))
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return sparks.count .. ' ' .. tostring(sparks.emitting) .. ' ' .. tostring(math.abs(sparks.cycleTime - 0.1) < 1e-6)"), "12 true true");
    EXPECT_EQ(fixture.lua("sparks:restart() return sparks.count .. ' ' .. sparks.cycleTime"), "0 0.0");
    EXPECT_EQ(fixture.lua("plain:update(0.2) return plain.count"), "12");

    // Overrides change only the keys they name, so the draw order of the effect survives them.
    EXPECT_EQ(fixture.lua("return sparks.config.blend .. ' ' .. sparks.config.layer .. ' ' .. sparks.config.depth .. ' ' .. sparks.config.rate"), "additive 4 0.5 2.0");

    fixture.runLua("effect = require('haylen.assets').load('effects/sparks.particles2d') config = effect.config");
    EXPECT_EQ(fixture.lua("return effect.texturePath .. ' ' .. tostring(effect.composite) .. ' ' .. tostring(config.texture == require('haylen.assets').texture('images/spark.png')) .. ' ' .. #config.frames .. ' ' .. config.frames[2].x"), "images/spark.png false true 2 4.0");
    EXPECT_EQ(fixture.lua("return tostring(effect == require('haylen.assets').load('effects/sparks.particles2d'))"), "true");
    EXPECT_EQ(fixture.lua("return config.bursts[1].time .. ':' .. config.bursts[1].count[1] .. ' ' .. config.cycle .. ' ' .. config.maxParticles .. ' ' .. config.speed[1] .. ',' .. config.speed[2] .. ' ' .. config.shape .. ' ' .. config.blend .. ' ' .. config.layer .. ' ' .. config.depth .. ' ' .. tostring(config.localSpace)"), "0.0:12 loop 64 80.0,80.0 cone additive 4 0.5 true");
    EXPECT_EQ(fixture.lua("return config.gravity.y .. ' ' .. config.shapeSize.x .. ' ' .. config.colors[2]:toHex() .. ' ' .. config.tangentialAcceleration[2] .. ' ' .. config.endSize[1]"), "200.0 6.0 #00FF4000 5.0 0.0");
}

// The steps that the snapshots play again hold the bursts of emitters, which showed when the steps first ran.
TEST(Particles2DTest, HoldsBurstsWhileTheSnapshotsPlayStepsAgain) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local particles2d = require('haylen.particles2d')
        local graphics = require('haylen.graphics')
        local snapshots = require('haylen.snapshots')
        local emitter = particles2d.newEmitter({texture = graphics.whiteTexture(), rate = 0})
        snapshots.setResimulating(true)
        emitter:burst(10)
        local held = emitter.count
        snapshots.setResimulating(false)
        emitter:burst(10)
        return held .. ' ' .. emitter.count
    )"), "0 10");
    // clang-format on
}

} // namespace haylen::lua::particles2d
