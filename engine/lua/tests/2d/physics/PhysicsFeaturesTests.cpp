#include <gtest/gtest.h>

#include <string>

#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics2d {

class PhysicsFeatures2DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("physics2d = require('haylen.physics2d') nodes = require('haylen.nodes') nodesWorld = nodes.newWorld() world = physics2d.world(nodesWorld) function run(seconds) for i = 1, math.floor(seconds * 60) do world:step(1 / 60) end end");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(PhysicsFeatures2DTest, BuildsRopesBridgesRagdollsAndVehicles) {
    // clang-format off
    fixture.runLua(R"(
        hook = world:addBody({type = 'static', position = {0, 0}})
        rope = world:addRope({start = {0, 0}, ['end'] = {100, 0}, segments = 5, startBody = hook, linearDamping = 1})
        bridge = world:addBridge({start = {200, 100}, ['end'] = {400, 100}, segments = 8, thickness = 6})
        doll = world:addRagdoll({position = {600, 0}, height = 100, stiffness = 0.3, category = 2, mask = 1})
        ground = world:addBody({type = 'static', position = {1000, 300}, shape = physics2d.newBox({2000, 20})})
        car = world:addVehicle({position = {900, 250}, chassisWidth = 100, chassisHeight = 20, rearWheel = {-35, 15}, frontWheel = {35, 15}, drive = 'all'})
    )");
    // clang-format on
    EXPECT_EQ(lua("return #rope:bodies() .. ' ' .. #rope:joints() .. ' ' .. rope.segmentLength .. ' ' .. #rope:points() .. ' ' .. tostring(rope.valid)"), "5 6 20.0 6 true");
    EXPECT_EQ(lua("local segments = rope:segments() return #segments .. ' ' .. segments[1].position.x .. ' ' .. segments[1].length"), "5 10.0 20.0");
    EXPECT_EQ(lua("return #bridge:bodies() .. ' ' .. #bridge:joints()"), "8 9");
    EXPECT_EQ(lua("local bodies = doll:bodies() return tostring(bodies.head ~= nil) .. ' ' .. tostring(doll:body('chest') == bodies.chest) .. ' ' .. #doll:joints() .. ' ' .. doll:body('head').category .. ' ' .. tostring(doll.mass > 0)"), "true true 10 2 true");
    EXPECT_EQ(lua("return car.drive .. ' ' .. #car:joints() .. ' ' .. tostring(car.body.valid) .. ' ' .. tostring(car.rearWheel.x < car.frontWheel.x)"), "all 2 true true");

    fixture.runLua("run(1) start = car.body.x car.forward = 1 run(1)");
    EXPECT_EQ(lua("return tostring(car.body.x > start + 50) .. ' ' .. car.forward .. ' ' .. tostring(car.onGround) .. ' ' .. tostring(car.speed > 100)"), "true 1.0 true true");
    fixture.runLua("car.forward = 0 car.brake = 1 run(2)");
    EXPECT_EQ(lua("return car.brake .. ' ' .. math.floor(math.abs(car.speed))"), "1.0 0");
    EXPECT_EQ(lua("return tostring(rope:points()[6].y > 30)"), "true");

    fixture.runLua("rope:destroy() doll:destroy() car:destroy() bridge:destroy()");
    EXPECT_EQ(lua("return tostring(rope.valid) .. ' ' .. tostring(doll.valid) .. ' ' .. tostring(car.valid) .. ' ' .. world.bodyCount"), "false false false 2");
    EXPECT_NE(lua("doll:body('tail')").find("unknown ragdoll part"), std::string::npos);
    EXPECT_NE(lua("world:addRope({start = {0, 0}, ['end'] = {0, 0}})").find("two distinct ends"), std::string::npos);
    EXPECT_NE(lua("world:addVehicle({drive = 'tracks'})").find("unknown value 'tracks'"), std::string::npos);
    EXPECT_NE(lua("world:addRagdoll({size = 2})").find("Unknown option \"size\""), std::string::npos);
    EXPECT_NE(lua("world:addRagdoll({stiffness = 2})").find("A ragdoll needs a positive height, a negative collision group and a stiffness from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("world:addVehicle({topSpeed = 0})").find("A vehicle needs"), std::string::npos);
    EXPECT_NE(lua("return car.motorSpeed").find("has no member \"motorSpeed\""), std::string::npos);
}

// A scene that hands the transforms of its bodies over in every frame reads and writes them through a list of bodies that the world reads in place.
TEST_F(PhysicsFeatures2DTest, ReadsAndWritesTheTransformsOfBodiesInFramesThatAllocateNothing) {
    // clang-format off
    fixture.runLua(R"(
        bodies = world:newBodyList()
        local cube = physics2d.newBox({8, 8})
        for index = 1, 100 do
            bodies:add(world:addBody({position = {index * 10, 0}, shape = cube}))
        end
        places = require('haylen.collections').newFloatBuffer(3 * 100)
        require('haylen.scene').push({update = function()
            world:readTransforms(bodies, places)
            world:writeTransforms(bodies, places)
        end})
    )");
    // clang-format on

    fixture.frames(10);
    EXPECT_EQ(lua("return places:get(10) .. ' ' .. bodies[4].x"), "40.0 40.0");
    const test::AllocationTracker tracker;
    fixture.frames(30);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(PhysicsFeatures2DTest, MovesABodyToAnotherWorldWithItsData) {
    // clang-format off
    fixture.runLua(R"(
        spaceWorld = nodes.newWorld()
        space = physics2d.world(spaceWorld, {gravity = {0, 0}})
        floor = space:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({400, 20})})
        touched = 0
        space:on('contactBegin', function() touched = touched + 1 end)
        ball = world:addBody({position = {0, 0}, linearVelocity = {0, 300}, shape = physics2d.newCircle(10), restitution = 0.5})
        ball.data = {name = 'ball'}
        moved = ball:moveToWorld(space)
        for i = 1, 60 do space:step(1 / 60) end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(ball.valid) .. ' ' .. tostring(moved.valid) .. ' ' .. tostring(moved.world == space) .. ' ' .. moved.data.name"), "false true true ball");
    EXPECT_EQ(lua("return tostring(touched > 0) .. ' ' .. moved.restitution .. ' ' .. moved.shape.kind"), "true 0.5 circle");
    EXPECT_EQ(lua("local ok, message = pcall(moved.moveToWorld, moved, space) return message"), "A body moves only to another world.");
}

TEST_F(PhysicsFeatures2DTest, OneWayPlatformsAndConveyors) {
    // clang-format off
    fixture.runLua(R"(
        platform = world:addBody({type = 'static', position = {0, 0}, shape = physics2d.newBox({200, 10}), oneWay = {0, -1}})
        ball = world:addBody({position = {0, 60}, linearVelocity = {0, -700}, shape = physics2d.newCircle(8)})
        belt = world:addBody({type = 'static', position = {5000, 0}, shape = physics2d.newBox({2000, 10}), friction = 0.8, tangentSpeed = 100})
        crate = world:addBody({position = {5000, -20}, shape = physics2d.newBox({20, 20})})
        run(2.5)
    )");
    // clang-format on
    EXPECT_EQ(lua("return platform.oneWay.y .. ' ' .. tostring(ball.y < -5) .. ' ' .. belt.tangentSpeed"), "-1.0 true 100.0");
    EXPECT_EQ(lua("return tostring(crate.x > 5100)"), "true");
    EXPECT_EQ(lua("platform.oneWay = nil belt.tangentSpeed = 0 return tostring(platform.oneWay) .. ' ' .. belt.tangentSpeed"), "nil 0.0");
}

// The contact rules of a world are data that scripts set and read back, so a ghost passes the floor by its category and a ball of another category bounces at its speed.
TEST_F(PhysicsFeatures2DTest, ContactRulesIgnorePairsAndChangeMaterials) {
    // clang-format off
    fixture.runLua(R"(
        floor = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({4000, 20})})
        ghost = world:addBody({position = {0, 0}, shape = physics2d.newBox({20, 20}), category = 2})
        ball = world:addBody({position = {300, 100}, shape = physics2d.newCircle(10), category = 4})
        world.contactRules = {ignore = {{first = 2, second = 1}}, ignoreGroups = {{first = 3, second = 5}}, materials = {{first = 4, restitution = 1}}}
        bounced = false
        for step = 1, 90 do
            world:step(1 / 60)
            bounced = bounced or ball.linearVelocity.y < -200
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(ghost.y > 300) .. ' ' .. tostring(bounced)"), "true true");
    EXPECT_EQ(lua("local rules = world.contactRules return #rules.ignore .. ' ' .. rules.ignore[1].first .. ' ' .. rules.ignoreGroups[1].second .. ' ' .. rules.materials[1].second .. ' ' .. rules.materials[1].restitution .. ' ' .. tostring(rules.materials[1].friction)"), "1 2 5 4294967295 1.0 nil");
    EXPECT_EQ(lua("local ok, message = pcall(function() world.contactRules = {materials = {{first = 4}}} end) return message:match('The material.*') .. ' ' .. #world.contactRules.materials"), "The material 1 of the contact rules of a 2D physics world gives neither a friction nor a restitution. 1");
    EXPECT_EQ(lua("local ok, message = pcall(function() world.contactRules = {ignore = {{first = 2, third = 1}}} end) return message:match('Unknown.*')"), "Unknown option \"third\".");
    EXPECT_EQ(lua("world.contactRules = {} return #world.contactRules.ignore"), "0");
}

TEST_F(PhysicsFeatures2DTest, CarvesTerrainAndBreaksBodies) {
    // clang-format off
    fixture.runLua(R"(
        terrain = world:addTerrain({columns = 65, rows = 33, cellSize = 8, chunkSize = 16})
        terrain.samples = function(column, row) return row >= 16 and 1 or 0 end
        built = terrain:update()
        crate = world:addBody({position = {200, 100}, shape = physics2d.newBox({20, 20})})
        run(1)
    )");
    // clang-format on
    EXPECT_EQ(lua("return terrain.columns .. ' ' .. terrain.rows .. ' ' .. terrain.cellSize .. ' ' .. terrain.chunkCount .. ' ' .. built .. ' ' .. #terrain:bodies()"), "65 33 8.0 8 8 8");
    EXPECT_EQ(lua("return tostring(terrain:isSolid({100, 200})) .. ' ' .. terrain:sample(0, 20) .. ' ' .. #terrain.samples .. ' ' .. terrain.bounds.width"), "true 1.0 2145 512.0");
    EXPECT_EQ(lua("return tostring(#terrain:outlines() >= 4)"), "true");

    // clang-format off
    fixture.runLua(R"(
        hits = terrain:explode({center = {180, 130}, radius = 24}, {impulse = 600})
        dirty = terrain.dirtyChunkCount
        rebuilt = terrain:update()
        terrain:carve({center = {400, 128}, radius = 10})
        terrain:fill({center = {400, 128}, radius = 20})
        terrain:carvePolygon({{0, 120}, {30, 120}, {30, 140}, {0, 140}})
        terrain:fillPolygon({{0, 120}, {30, 120}, {30, 140}, {0, 140}})
    )");
    // clang-format on
    EXPECT_EQ(lua("return #hits .. ' ' .. tostring(hits[1].body == crate) .. ' ' .. tostring(hits[1].impulse.x > 0) .. ' ' .. tostring(dirty > 0 and rebuilt == dirty)"), "1 true true true");
    EXPECT_EQ(lua("return tostring(terrain:isSolid({180, 140})) .. ' ' .. tostring(terrain:isSolid({400, 140}))"), "false true");

    fixture.runLua("world.gravity = {0, 0} blast = world:explode({center = {0, 0}, radius = 1000, impulse = 50, falloff = 'none', occlusion = false})");
    EXPECT_EQ(lua("return #blast .. ' ' .. math.floor(blast[1].impulse:length() + 0.5)"), "1 50");

    // clang-format off
    fixture.runLua(R"(
        glass = world:addBody({position = {300, -200}, shape = physics2d.newBox({60, 40})})
        pieces = physics2d.fracture(glass, {pieces = 6, impact = {310, -200}, seed = 3})
        parts = physics2d.splitPolygon({{0, 0}, {100, 0}, {100, 100}, {0, 100}}, {pieces = 5, seed = 2, minPieceArea = 0})
        area = 0
        for _, part in ipairs(parts) do area = area + require('haylen.math').polygon.area(part) end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(#pieces >= 4) .. ' ' .. tostring(glass.valid) .. ' ' .. tostring(pieces[1].valid) .. ' ' .. #parts .. ' ' .. math.floor(area + 0.5)"), "true false true 5 10000");
    EXPECT_NE(lua("world:addTerrain({columns = 1})").find("at least 2 by 2"), std::string::npos);
    EXPECT_NE(lua("terrain.samples = {1, 2}").find("The terrain needs one value per sample."), std::string::npos);
    EXPECT_NE(lua("world:addTerrain({friction = -1})").find("A physics material needs a finite density, friction, restitution and rolling resistance of zero or more."), std::string::npos);
    EXPECT_NE(lua("world:explode({center = {0, 0}, radius = 10, falloff = 'cubic'})").find("unknown value 'cubic'"), std::string::npos);
}

// Every part of a body draws as one outline in the world, a chain as one outline of all its segments.
TEST_F(PhysicsFeatures2DTest, ReadsTheOutlinesOfBodiesForDrawing) {
    // clang-format off
    fixture.runLua(R"(
        body = world:addBody({type = 'static', position = {100, 50}, shape = physics2d.newCompound({
            {shape = physics2d.newBox({40, 20})},
            {shape = physics2d.newCircle(12), position = {0, 30}},
            {shape = physics2d.newCapsule({0, -10}, {0, 10}, 6)},
            {shape = physics2d.newSegment({-50, 0}, {50, 0})},
        })})
        ground = world:addBody({type = 'static', shape = physics2d.newChain({{0, 0}, {100, 0}, {100, 100}, {0, 100}}, {loop = true})})
        glass = world:addBody({position = {300, -200}, shape = physics2d.newBox({64, 64})})
        pieces = physics2d.fracture(glass)
        function find(count, closed)
            for _, outline in ipairs(body:outlines()) do
                if #outline.points == count and outline.closed == closed then return outline end
            end
        end
        function round(value) return math.floor(value + 0.5) end
    )");
    // clang-format on
    EXPECT_EQ(lua("return #body:outlines() .. ' ' .. body.shape.kind .. ' ' .. body.childCount"), "4 compound 4");
    EXPECT_EQ(lua("local low, high = {x = math.huge, y = math.huge}, {x = -math.huge, y = -math.huge} for _, p in ipairs(find(4, true).points) do low.x, low.y, high.x, high.y = math.min(low.x, p.x), math.min(low.y, p.y), math.max(high.x, p.x), math.max(high.y, p.y) end return round(low.x) .. ',' .. round(low.y) .. ' ' .. round(high.x) .. ',' .. round(high.y)"), "80,40 120,60");
    EXPECT_EQ(lua("local x, y = 0, 0 local points = find(16, true).points for _, p in ipairs(points) do x, y = x + p.x / #points, y + p.y / #points end return round(x) .. ',' .. round(y)"), "100,80");
    EXPECT_EQ(lua("local line = find(2, false).points return round(line[1].x) .. ' ' .. round(line[2].x) .. ' ' .. tostring(find(18, true) ~= nil)"), "50 150 true");
    EXPECT_EQ(lua("local outlines = ground:outlines() return #outlines .. ' ' .. #outlines[1].points .. ' ' .. tostring(outlines[1].closed) .. ' ' .. ground.shape.kind"), "1 4 true chain");

    // The pieces of a fracture are compounds of polygons whose outlines draw them where they are.
    EXPECT_EQ(lua("local outline = pieces[1]:outlines()[1] return pieces[1].shape.kind .. ' ' .. tostring(pieces[1].childCount >= 1) .. ' ' .. tostring(outline.closed) .. ' ' .. tostring(#outline.points >= 3)"), "compound true true true");
}

TEST_F(PhysicsFeatures2DTest, FluidsExposePositionsInBulk) {
    // clang-format off
    fixture.runLua(R"(
        floor = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({400, 20})})
        water = world:addFluid({radius = 4, smoothingRadius = 16, maxParticles = 100, viscosity = 0.2, iterations = 2, gravityScale = 1})
        added = water:fill({-40, 0, 80, 40})
        spawned = water:spawn({0, -50}, {0, 10})
        run(1)
        buffer = {}
        water:readPositions(buffer)
        velocities = water:readVelocities()
        floats = require('haylen.collections').newFloatBuffer(water.count * 2 + 2)
        water:readPositions(floats, 3)
    )");
    // clang-format on
    EXPECT_EQ(lua("return added .. ' ' .. tostring(spawned) .. ' ' .. water.count .. ' ' .. water.radius .. ' ' .. #buffer .. ' ' .. #velocities .. ' ' .. tostring(water.stepTime >= 0)"), "50 true 51 4.0 102 102 true");
    EXPECT_EQ(lua("return tostring(floats:get(3) == buffer[1]) .. ' ' .. tostring(floats:get(4) == buffer[2]) .. ' ' .. tostring(buffer[2] < 200)"), "true true true");
    EXPECT_EQ(lua("water:remove(1) water:readPositions(buffer) return water.count .. ' ' .. #buffer .. ' ' .. tostring(buffer[101])"), "50 100 nil");
    EXPECT_NE(lua("water:readPositions(require('haylen.collections').newFloatBuffer(1))").find("the buffer needs two values for each particle"), std::string::npos);

    // The particles draw as metaballs straight from the fluid.
    fixture.runLua("require('haylen.scene').push({render = function() require('haylen.graphics2d').beginWorld(require('haylen.graphics2d').newCamera()) water:draw({color = '#FF4FA3F7', threshold = 0.5, layer = 2}) end})");
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(lua("water:clear() return water.count .. ' ' .. world.bodyCount"), "0 1");
    EXPECT_NE(lua("water:remove(0)").find("particles count from 1"), std::string::npos);
    EXPECT_NE(lua("water:draw({size = 2})").find("Unknown option \"size\""), std::string::npos);
    EXPECT_NE(lua("world:addFluid({radius = 4, smoothingRadius = 3})").find("larger smoothing radius"), std::string::npos);
    EXPECT_NE(lua("world:addFluid({density = -1})").find("A fluid needs"), std::string::npos);
    EXPECT_NE(lua("world:addFluid({iterations = 0})").find("from 1 to 64 iterations"), std::string::npos);
    EXPECT_NE(lua("world:addFluid({stiffness = 0.1})").find("Unknown option \"stiffness\""), std::string::npos);
}

TEST_F(PhysicsFeatures2DTest, ReleasesTheDataOfBodiesHoweverTheyAreDestroyed) {
    // clang-format off
    fixture.runLua(R"(
        released = setmetatable({}, {__mode = 'v'})
        local glass = world:addBody({position = {0, -500}, shape = physics2d.newBox({40, 40})})
        glass.data = {}
        released.glass = glass.data
        local rope = world:addRope({start = {0, -800}, ['end'] = {100, -800}, segments = 2})
        rope:bodies()[1].data = {}
        released.rope = rope:bodies()[1].data
        local doll = world:addRagdoll({position = {0, -1200}})
        doll:body('head').data = {}
        released.doll = doll:body('head').data
        kept = world:addBody({position = {300, -500}})
        kept.data = {}
        released.kept = kept.data
        physics2d.fracture(glass)
        rope:destroy()
        doll:destroy()
        world:step(0)
        collectgarbage()
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(released.glass) .. ' ' .. tostring(released.rope) .. ' ' .. tostring(released.doll) .. ' ' .. tostring(released.kept == kept.data)"), "nil nil nil true");
}

TEST_F(PhysicsFeatures2DTest, TunesWorldsAndReadsTheirState) {
    // clang-format off
    fixture.runLua(R"(
        tunedWorld = nodes.newWorld()
        tuned = physics2d.world(tunedWorld, {gravity = {0, 980}, subSteps = 6, threads = 2, continuous = false, sleepEnabled = false, interpolate = true, contactSpring = {frequency = 40, damping = 5}, contactPushSpeed = 300, maxLinearSpeed = 50000, restitutionThreshold = 10, hitThreshold = 20})
        floor = tuned:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({1000, 20})})
        crate = tuned:addBody({position = {0, 0}, fastRotation = true, sleepVelocity = 4, shape = physics2d.newBox({20, 20})})
        for i = 1, 30 do tuned:step(1 / 60) end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tuned.subSteps .. ' ' .. tuned.threads .. ' ' .. tostring(tuned.continuous) .. ' ' .. tostring(tuned.sleepEnabled) .. ' ' .. tostring(tuned.interpolate)"), "6 2 false false true");
    EXPECT_EQ(lua("return tuned.contactSpring.frequency .. ' ' .. tuned.contactSpring.damping .. ' ' .. math.floor(tuned.contactPushSpeed + 0.5) .. ' ' .. math.floor(tuned.maxLinearSpeed + 0.5) .. ' ' .. math.floor(tuned.restitutionThreshold + 0.5) .. ' ' .. math.floor(tuned.hitThreshold + 0.5)"), "40.0 5.0 300 50000 10 20");
    EXPECT_EQ(lua("tuned.subSteps = 2 tuned.continuous = true tuned.sleepEnabled = true tuned.maxLinearSpeed = 20000 tuned.contactSpring = {frequency = 30} tuned.contactPushSpeed = 192 tuned.restitutionThreshold = 64 tuned.hitThreshold = 64 return tuned.subSteps .. ' ' .. tostring(tuned.continuous) .. ' ' .. math.floor(tuned.maxLinearSpeed + 0.5) .. ' ' .. tuned.contactSpring.frequency .. ' ' .. tuned.contactSpring.damping"), "2 true 20000 30.0 5.0");
    EXPECT_EQ(lua("local stats = tuned:stats() return stats.bodies .. ' ' .. stats.activeBodies .. ' ' .. tostring(stats.stepTime >= 0) .. ' ' .. tostring(stats.contacts >= 1) .. ' ' .. tuned.activeBodyCount"), "2 1 true true 1");
    EXPECT_EQ(lua("local hash = tuned:stateHash() return math.type(hash) .. ' ' .. tostring(hash == tuned:stateHash())"), "integer true");
    EXPECT_EQ(lua("local position, rotation = crate:renderTransform() return tostring(math.abs(position.y - crate.y) < 20) .. ' ' .. tostring(rotation ~= nil)"), "true true");
    EXPECT_EQ(lua("local buffer = require('haylen.collections').newFloatBuffer(3) tuned:readTransforms(tuned:newBodyList({crate}), buffer, 1, {interpolated = true}) return tostring(math.abs(buffer:get(2) - crate.y) < 20)"), "true");
    EXPECT_EQ(lua("tuned:wakeAll() return crate.awake"), "true");

    // A predicted throw ends at the floor it would hit.
    EXPECT_EQ(lua("local points, hit = tuned:predictPath({0, -200}, {100, 0}, {steps = 120, radius = 4}) return tostring(#points > 2) .. ' ' .. tostring(hit.body == floor) .. ' ' .. tostring(points[#points].y < 90)"), "true true true");
    EXPECT_EQ(lua("local points, hit = tuned:predictPath({0, -200}, {0, -100}, {steps = 5}) return #points .. ' ' .. tostring(hit)"), "6 nil");

    // A joint loaded beyond its break force breaks inside the step that loads it, and the callback receives it.
    // clang-format off
    fixture.runLua(R"(
        broken = nil
        holder = tuned:addBody({type = 'static', position = {400, -100}})
        shelf = tuned:addBody({position = {400, -60}, shape = physics2d.newBox({40, 10})})
        fixed = tuned:addJoint('fixed', holder, shelf, {point = {400, -100}, breakForce = shelf.mass * 980 * 5})
        tuned:on('jointBreak', function(joint, info) broken = {valid = joint.valid, first = info.first, second = info.second, force = info.force} end)
        for i = 1, 10 do tuned:step(1 / 60) end
        intact = fixed.valid
        anvil = tuned:addBody({position = {400, -150}, shape = physics2d.newBox({40, 40}), density = 20})
        for i = 1, 60 do tuned:step(1 / 60) end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(intact) .. ' ' .. tostring(fixed.valid) .. ' ' .. tostring(broken.valid) .. ' ' .. tostring(broken.first == holder) .. ' ' .. tostring(broken.second == shelf) .. ' ' .. tostring(broken.force > 0)"), "true false false true true true");
    EXPECT_NE(lua("tuned.subSteps = 0").find("from 1 to 64 sub-steps"), std::string::npos);
    EXPECT_NE(lua("physics2d.world(nodes.newWorld(), {threads = 0})").find("at least one thread"), std::string::npos);
    EXPECT_NE(lua("tuned.maxLinearSpeed = -1").find("A physics speed needs to be finite and zero or more."), std::string::npos);
    EXPECT_NE(lua("physics2d.world(nodes.newWorld(), {warp = 1})").find("Unknown option \"warp\""), std::string::npos);
    EXPECT_NE(lua("local other = nodes.newWorld() local plain = physics2d.world(other) plain:readTransforms(plain:newBodyList(), require('haylen.collections').newFloatBuffer(3), 1, {interpolated = true})").find("interpolation"), std::string::npos);
}

TEST_F(PhysicsFeatures2DTest, ChangesBodiesAndJointsWhileRunning) {
    // clang-format off
    fixture.runLua(R"(
        ground = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({2000, 20}), rollingResistance = 0.1, contactEvents = false, hitEvents = false, sensorEvents = true})
        box = world:addBody({position = {0, 70}, shape = physics2d.newBox({40, 40})})
        zone = world:addBody({type = 'static', position = {0, 50}, shape = physics2d.newBox({200, 40}), sensor = true})
        platform = world:addBody({type = 'kinematic', position = {500, 0}, shape = physics2d.newBox({100, 10}), oneWay = {0, -1}})
        run(1)
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%.2f', ground.rollingResistance) .. ' ' .. tostring(ground.contactEvents) .. ' ' .. tostring(ground.hitEvents) .. ' ' .. tostring(ground.sensorEvents)"), "0.10 false false true");
    EXPECT_EQ(lua("box.friction = 0.2 box.restitution = 0.3 box.density = 2 box.rollingResistance = 0.05 box.hitEvents = false return string.format('%.2f %.2f %.2f %.2f ', box.friction, box.restitution, box.density, box.rollingResistance) .. tostring(box.hitEvents)"), "0.20 0.30 2.00 0.05 false");
    EXPECT_EQ(lua("local contacts = box:contacts() return #contacts .. ' ' .. tostring(contacts[1].second == ground) .. ' ' .. tostring(contacts[1].secondShape) .. ' ' .. contacts[1].normal.y .. ' ' .. tostring(contacts[1].points[1].normalImpulse > 0)"), "1 true nil 1.0 true");
    EXPECT_EQ(lua("local inside = zone:overlaps() return #inside .. ' ' .. tostring(inside[1] == box) .. ' ' .. #box:overlaps()"), "1 true 0");

    EXPECT_EQ(lua("local mass = box.mass box.mass = mass * 2 return tostring(math.abs(box.mass - mass * 2) < 1e-4) .. ' ' .. tostring(box.inertia > 0)"), "true true");
    EXPECT_EQ(lua("box.centerOfMass = {0, 10} local center = box.centerOfMass return center.y .. ' ' .. math.floor(box.worldCenter.y - box.y + 0.5)"), "10.0 10");
    EXPECT_EQ(lua("box.inertia = 5 local inertia = box.inertia box:resetMass() return string.format('%.1f %.1f', inertia, box.centerOfMass.y)"), "5.0 0.0");
    EXPECT_EQ(lua("box.sleepEnabled = false box.sleepVelocity = 2 return tostring(box.sleepEnabled) .. ' ' .. box.sleepVelocity"), "false 2.0");

    // A platform moved to targets moves by velocity, and the velocity of a point includes the spin.
    EXPECT_EQ(lua("platform:moveTo({510, -6}, 0, 1 / 60) return string.format('%.0f %.0f', platform.linearVelocity.x, platform.linearVelocity.y)"), "600 -360");
    EXPECT_EQ(lua("platform.angularVelocity = 2 platform.linearVelocity = {0, 0} local v = platform:velocityAt({500, 50}) return string.format('%.0f %.0f', v.x, v.y)"), "-100 0");
    EXPECT_EQ(lua("local before = box.droppingThrough box:dropThrough() box:dropThrough(0.5) return tostring(box.awake) .. ' ' .. tostring(before) .. ' ' .. tostring(box.droppingThrough)"), "true false true");

    // Joints read and change every setting they have, and the members of other joint types raise errors that name the types.
    // clang-format off
    fixture.runLua(R"(
        hinge = world:addJoint('hinge', ground, box, {point = {0, 70}, motor = {state = 'position', targetPosition = 0.2, spring = {frequency = 3, damping = 1}}})
        rope = world:addJoint('distance', ground, box, {point = {0, 0}, secondPoint = {0, 70}, lower = 10, upper = 100})
        slider = world:addJoint('slider', ground, box, {point = {0, 70}, axis = {0, 1}, motor = {state = 'position', targetPosition = 5, spring = {frequency = 2, damping = 1}}, breakForce = 1000000})
        puppet = world:addJoint('motor', ground, box, {enabled = false, motor = {maxForce = 100, maxTorque = 100}})
    )");
    // clang-format on
    EXPECT_EQ(lua("local before = puppet.enabled puppet.enabled = true return tostring(before) .. ' ' .. tostring(puppet.enabled) .. ' ' .. tostring(rope.enabled)"), "false true true");
    EXPECT_EQ(lua("return hinge.type .. ' ' .. tostring(hinge.first == ground) .. ' ' .. tostring(hinge.second == box) .. ' ' .. hinge.motor.state .. ' ' .. tostring(math.abs(hinge.motor.targetPosition - 0.2) < 1e-6) .. ' ' .. hinge.motor.spring.frequency"), "hinge true true position true 3.0");
    EXPECT_EQ(lua("hinge:setLimits(-0.5, 0.5) hinge.motor = {state = 'velocity', targetVelocity = 1, maxTorque = 50} return hinge.lower .. ' ' .. hinge.upper .. ' ' .. hinge.motor.state .. ' ' .. math.floor(hinge.motor.maxTorque + 0.5) .. ' ' .. hinge.motor.targetVelocity .. ' ' .. tostring(hinge.motorTorque ~= nil)"), "-0.5 0.5 velocity 50 1.0 true");
    EXPECT_EQ(lua("rope.restLength = 60 rope:setLimits(10, 90) return math.floor(rope.restLength + 0.5) .. ' ' .. math.floor(rope.lower + 0.5) .. ' ' .. math.floor(rope.upper + 0.5) .. ' ' .. tostring(rope.length > 0)"), "60 10 90 true");
    EXPECT_EQ(lua("slider.motor = {state = 'position', targetPosition = 8, spring = {frequency = 2, damping = 1}} return math.floor(slider.motor.targetPosition + 0.5) .. ' ' .. math.floor(slider.breakForce + 0.5) .. ' ' .. tostring(slider.position ~= nil) .. ' ' .. tostring(slider.breakTorque)"), "8 1000000 true nil");
    EXPECT_EQ(lua("puppet.linearOffset = {0, -20} puppet.angularOffset = 0.3 puppet.motor = {maxForce = 200, maxTorque = 100} puppet.spring = {frequency = 5, damping = 0.5} return puppet.linearOffset.y .. ' ' .. tostring(math.abs(puppet.angularOffset - 0.3) < 1e-6) .. ' ' .. math.floor(puppet.motor.maxForce + 0.5) .. ' ' .. puppet.spring.frequency"), "-20.0 true 200 5.0");
    EXPECT_EQ(lua("hinge.constraintSpring = {frequency = 30, damping = 1} return hinge.constraintSpring.frequency .. ' ' .. hinge.constraintSpring.damping .. ' ' .. tostring(hinge.force >= 0) .. ' ' .. tostring(hinge.torque >= 0) .. ' ' .. tostring(hinge.linearSeparation >= 0) .. ' ' .. tostring(hinge.angle ~= nil)"), "30.0 1.0 true true true true");
    EXPECT_EQ(lua("slider.breakForce = nil return tostring(slider.breakForce) .. ' ' .. tostring(hinge == hinge)"), "nil true");
    EXPECT_EQ(lua("local a, b = hinge.point, hinge.secondPoint return math.floor(a.x + 0.5) .. ' ' .. math.floor(a.y + 0.5) .. ' ' .. tostring(math.abs(b.x - a.x) < 1 and math.abs(b.y - a.y) < 1)"), "0 70 true");
    EXPECT_NE(lua("return puppet.angle").find("Only hinges have an angle."), std::string::npos);
    EXPECT_NE(lua("return hinge.length").find("Only distance joints have a length."), std::string::npos);
    EXPECT_NE(lua("puppet:setLimits(-1, 1)").find("Only hinges, sliders, wheels and distance joints have limits."), std::string::npos);
    EXPECT_NE(lua("hinge.spring = {frequency = 1, damping = 1}").find("Only fixed, distance, wheel, target and motor joints have a spring."), std::string::npos);
    EXPECT_NE(lua("slider:setLimits(2, 1)").find("A joint needs finite limits whose lower one is not above the upper one."), std::string::npos);
    EXPECT_NE(lua("rope.restLength = 0").find("A distance joint needs a rest length of at least 0.005 meters."), std::string::npos);
    EXPECT_NE(lua("hinge.constraintSpring = {frequency = 0, damping = 1}").find("A joint needs a constraint spring of a positive frequency"), std::string::npos);
    EXPECT_NE(lua("hinge:destroy() return hinge.motor").find("The physics joint was destroyed."), std::string::npos);
    EXPECT_NE(lua("box.mass = -1").find("A physics body needs a finite mass"), std::string::npos);
    EXPECT_NE(lua("box:moveTo({0, 0}, 0, 0)").find("A physics body moves to a target over a positive time."), std::string::npos);
    EXPECT_NE(lua("box.friction = -1").find("A physics material needs a finite density"), std::string::npos);
    EXPECT_NE(lua("world:addBody({spin = 1})").find("Unknown option \"spin\""), std::string::npos);
}

TEST_F(PhysicsFeatures2DTest, KeepsACharacterLowUnderACeiling) {
    // clang-format off
    fixture.runLua(R"(
        upright = physics2d.newCapsule({0, -52}, {0, -12}, 12)
        crouched = physics2d.newCapsule({0, -20}, {0, -12}, 12)
        world:addBody({type = 'static', position = {200, -70}, shape = physics2d.newBox({100, 60})})
        hero = world:addCharacter({shape = upright, position = {0, 0}})
    )");
    // clang-format on
    EXPECT_EQ(lua("local low = hero:switchShape(crouched) hero.position = {200, 0} return tostring(low) .. ' ' .. tostring(hero:switchShape(upright)) .. ' ' .. tostring(hero.shape == crouched) .. ' ' .. hero.y"), "true false true 0.0");
    EXPECT_EQ(lua("hero.position = {0, 0} return tostring(hero:switchShape(upright)) .. ' ' .. tostring(hero.shape == upright)"), "true true");
    EXPECT_NE(lua("hero:switchShape(physics2d.newBox({20, 20}))").find("A 2D character takes a circle or an upright capsule as its shape."), std::string::npos);
}

TEST_F(PhysicsFeatures2DTest, MovesCharactersAndDragsBodies) {
    // clang-format off
    fixture.runLua(R"(
        ground = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({2000, 20})})
        step = world:addBody({type = 'static', position = {300, 82}, shape = physics2d.newBox({200, 16})})
        hero = world:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12), position = {0, 60}, stepHeight = 20, floorDistance = 8, maxSlopeAngle = 0.8, strength = 1000})
        velocity = {x = 0, y = 0}
        for i = 1, 60 do
            velocity = hero:clip({300, velocity.y + 980 / 60})
            hero:move(velocity / 60)
            world:step(1 / 60)
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("local ground = hero:ground() return tostring(hero.onGround) .. ' ' .. tostring(hero.x > 250) .. ' ' .. math.floor(hero.y + 0.5) .. ' ' .. ground.state .. ' ' .. ground.normal.y .. ' ' .. tostring(ground.body == step)"), "true true 50 onGround -1.0 true");
    EXPECT_EQ(lua("return hero.shape.radius .. ' ' .. hero.stepHeight .. ' ' .. hero.floorDistance .. ' ' .. hero.strength .. ' ' .. tostring(hero.onWall) .. ' ' .. tostring(hero.onCeiling) .. ' ' .. hero.body.type .. ' ' .. hero:ground().velocity.x"), "12.0 20.0 8.0 1000.0 false false kinematic 0.0");
    EXPECT_EQ(lua("hero.position = {0, 60} hero.maxSlopeAngle = 0.5 hero.floorDistance = 4 return hero.position.x .. ' ' .. hero.maxSlopeAngle .. ' ' .. hero.floorDistance"), "0.0 0.5 4.0");
    EXPECT_EQ(lua("local moved = hero:move({10, 0}) return math.floor(moved.x + 0.5)"), "10");
    EXPECT_EQ(lua("hero:dropThrough() hero:dropThrough(0.5) return tostring(hero.onGround) .. ' ' .. hero:ground().state"), "false inAir");
    EXPECT_NE(lua("hero:dropThrough(-1)").find("for a finite time of zero or more"), std::string::npos);
    EXPECT_NE(lua("world:addCharacter({position = {0, 0}})").find("A 2D character needs the option \"shape\""), std::string::npos);
    EXPECT_NE(lua("hero.maxSlopeAngle = 2").find("A character needs a slope"), std::string::npos);
    EXPECT_EQ(lua("hero:destroy() return tostring(hero.valid)"), "false");
    EXPECT_NE(lua("hero:move({1, 0})").find("The character was destroyed."), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        crate = world:addBody({position = {-300, 70}, shape = physics2d.newBox({40, 40})})
        hand = world:addGrabber({pickRadius = 30, strength = 40, spring = {frequency = 6, damping = 0.8}})
        taken = hand:grab({-300, 20})
        hand:moveTo({-300, -200})
        run(1)
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(taken == crate) .. ' ' .. tostring(hand.holding) .. ' ' .. tostring(hand.body == crate) .. ' ' .. tostring(crate.y < -100) .. ' ' .. hand.target.y .. ' ' .. tostring(hand.force > 0) .. ' ' .. tostring(math.abs(hand.handle.y + 200) < 40)"), "true true true true -200.0 true true");
    EXPECT_EQ(lua("hand.strength = 10 hand.spring = {frequency = 4, damping = 1} hand.pickRadius = 5 return hand.strength .. ' ' .. hand.spring.frequency .. ' ' .. hand.spring.damping .. ' ' .. hand.pickRadius"), "10.0 4.0 1.0 5.0");
    EXPECT_EQ(lua("hand:release() return tostring(hand.holding) .. ' ' .. tostring(hand.body) .. ' ' .. tostring(hand:grab({5000, 5000}))"), "false nil nil");
    EXPECT_NE(lua("world:addGrabber({strength = 0})").find("A grabber needs a positive \"strength\""), std::string::npos);

    // A pick with a radius finds a thin rod near the point, nearest first.
    // clang-format off
    fixture.runLua(R"(
        rod = world:addBody({type = 'static', position = {1000, 0}, shape = physics2d.newBox({4, 200})})
    )");
    // clang-format on
    EXPECT_EQ(lua("return #world:pick({1010, 0}) .. ' ' .. tostring(world:pick({1010, 0}, {radius = 12})[1] == rod)"), "0 true");
}

TEST_F(PhysicsFeatures2DTest, PushesBodiesWithFieldsAndDrivesTopDownCars) {
    // clang-format off
    fixture.runLua(R"(
        spaceWorld = nodes.newWorld()
        space = physics2d.world(spaceWorld, {gravity = {0, 0}})
        ball = space:addBody({position = {200, 0}, shape = physics2d.newCircle(10)})
        magnet = space:addForceField({kind = 'radial', position = {0, 0}, radius = 400, strength = 1000, falloff = 'linear', linearDrag = 1, mask = 1})
        wind = space:addForceField({kind = 'directional', position = {0, 2000}, size = {400, 400}, strength = 500, direction = {0, -1}, acceleration = false, enabled = false})
        breeze = space:addForceField({kind = 'wind', position = {0, 6000}, size = {400, 400}, strength = 300, airDrag = 0.8, lift = 0.5})
        water = space:addForceField({kind = 'buoyancy', position = {0, 4000}, points = {{-200, 0}, {200, 0}, {200, 200}, {-200, 200}}, density = 1.5, linearDrag = 2, angularDrag = 1, flow = {50, 0}})
        for i = 1, 60 do space:step(1 / 60) end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(ball.x < 200) .. ' ' .. magnet.kind .. ' ' .. magnet.bodyCount .. ' ' .. tostring(magnet.valid) .. ' ' .. magnet.bounds.width"), "true radial 1 true 800.0");
    EXPECT_EQ(lua("magnet.strength = -500 magnet.position = {10, 0} magnet.enabled = false magnet.linearDrag = 0 magnet.angularDrag = 0 return magnet.strength .. ' ' .. magnet.position.x .. ' ' .. tostring(magnet.enabled) .. ' ' .. magnet.linearDrag"), "-500.0 10.0 false 0.0");
    EXPECT_EQ(lua("wind.direction = {1, 0} wind.enabled = true water.density = 2 water.flow = {0, 0} return wind.direction.x .. ' ' .. tostring(wind.enabled) .. ' ' .. water.density .. ' ' .. water.flow.x .. ' ' .. water.kind"), "1.0 true 2.0 0.0 buoyancy");
    EXPECT_EQ(lua("breeze.airDrag = 0.5 breeze.lift = 0.25 return breeze.kind .. ' ' .. breeze.airDrag .. ' ' .. breeze.lift"), "wind 0.5 0.25");
    EXPECT_NE(lua("breeze.lift = 0 / 0").find("The values of a force field must be finite numbers."), std::string::npos);
    EXPECT_EQ(lua("magnet:destroy() return tostring(magnet.valid)"), "false");
    EXPECT_NE(lua("return magnet.strength").find("The force field was destroyed."), std::string::npos);
    EXPECT_EQ(lua("local boat = space:addBody({position = {0, 9000}, shape = physics2d.newBox({40, 40})}) water.exclusions = {{body = boat, position = {0, 5}, rotation = 0.5, size = {30, 20}}, {size = {10, 10}}} local list = water.exclusions return #list .. ' ' .. tostring(list[1].body == boat) .. ' ' .. list[1].size.x .. ' ' .. list[1].rotation .. ' ' .. tostring(list[2].body)"), "2 true 30.0 0.5 nil");
    EXPECT_NE(lua("space:addForceField({kind = 'tornado', radius = 10})").find("unknown value 'tornado'"), std::string::npos);
    EXPECT_NE(lua("space:addForceField({kind = 'buoyancy', radius = 10})").find("A force field needs"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        car = space:addTopDownVehicle({position = {0, -2000}, rotation = 0, length = 80, width = 40, grip = 1200, maxSteerAngle = 0.5, drive = 'all'})
        car.forward = 1
        for i = 1, 60 do space:step(1 / 60) end
        cruising = car.speed
        car.right = 1
        car.handBrake = true
        drifted = false
        for i = 1, 60 do space:step(1 / 60) drifted = drifted or car.drifting end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(cruising > 300) .. ' ' .. tostring(drifted) .. ' ' .. car.forward .. ' ' .. car.right .. ' ' .. tostring(car.handBrake) .. ' ' .. tostring(car.steeringAngle > 0) .. ' ' .. tostring(car.slip ~= nil) .. ' ' .. car.body.type"), "true true 1.0 1.0 true true true dynamic");
    EXPECT_EQ(lua("car.brake = 2 return car.brake .. ' ' .. tostring(car.valid)"), "1.0 true");
    EXPECT_EQ(lua("car:destroy() return tostring(car.valid)"), "false");
    EXPECT_NE(lua("return car.speed").find("The vehicle was destroyed."), std::string::npos);
    EXPECT_NE(lua("space:addTopDownVehicle({grip = 0})").find("A top-down vehicle needs"), std::string::npos);
}

TEST_F(PhysicsFeatures2DTest, WalksARigidCharacterThatTheSolverMoves) {
    // clang-format off
    fixture.runLua(R"(
        floor = world:addBody({type = 'static', position = {0, 110}, shape = physics2d.newBox({2000, 20})})
        hero = world:addRigidCharacter({shape = physics2d.newCapsule({0, -44}, {0, -12}, 12), position = {0, 90}, mass = 80})
        first = hero.onGround
        run(1)
        hero.velocity = {120, hero.velocity.y}
    )");
    // clang-format on
    EXPECT_EQ(lua("local ground = hero:ground() return tostring(first) .. ' ' .. tostring(hero.onGround) .. ' ' .. ground.state .. ' ' .. tostring(ground.body == floor) .. ' ' .. math.floor(hero.body.mass + 0.5) .. ' ' .. math.floor(hero.velocity.x + 0.5)"), "false true onGround true 80 120");
    EXPECT_EQ(lua("local stood = hero:switchShape(physics2d.newCapsule({0, -16}, {0, -12}, 12)) hero:destroy() return tostring(stood) .. ' ' .. tostring(hero.valid)"), "true false");
    EXPECT_NE(lua("world:addRigidCharacter({})").find("A 2D rigid character needs the option \"shape\""), std::string::npos);
}

} // namespace haylen::lua::physics2d
