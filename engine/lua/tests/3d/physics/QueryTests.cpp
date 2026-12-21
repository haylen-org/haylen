#include <gtest/gtest.h>

#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

class PhysicsQuery3DLuaTest : public ::testing::Test {
  protected:
    // A floor whose top lies at zero, a crate of one meter at two meters and a sensor above it.
    static void addScene(test::LuaFixture& fixture) {
        // clang-format off
        fixture.runLua(R"(
            physics3d = require('haylen.physics3d')
            nodes = require('haylen.nodes')
            m = require('haylen.math')
            place = nodes.newWorld()
            world = physics3d.world(place)
            floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
            crate = world:addBody({type = 'static', shape = physics3d.newBox({1, 1, 1}), position = {0, 2, 0}, category = 8})
            zone = world:addBody({type = 'static', shape = physics3d.newBox({1, 1, 1}), position = {0, 5, 0}, sensor = true})
            ball = physics3d.newSphere(0.5)
            down = m.ray3d({0, 10, 0}, {0, -1, 0}, 20)
        )");
        // clang-format on
    }
};

TEST_F(PhysicsQuery3DLuaTest, CastsRaysAndReturnsHitTables) {
    test::LuaFixture fixture;
    addScene(fixture);

    EXPECT_EQ(fixture.lua("local hit = world:raycast(down) return string.format('%s %.2f %.3f %.2f %.1f %s', tostring(hit.body == crate), hit.distance, hit.fraction, hit.point.y, hit.normal.y, tostring(hit.shape))"), "true 7.50 0.375 2.50 1.0 nil");
    EXPECT_EQ(fixture.lua("return tostring(world:raycast(down, {mask = 0xFFFFFFF7}).body == floor) .. ' ' .. tostring(world:raycast(down, {sensors = true}).body == zone) .. ' ' .. tostring(world:raycast(down, {ignore = crate}).body == floor)"), "true true true");
    EXPECT_EQ(fixture.lua("local hits = world:raycastAll(down) return #hits .. ' ' .. tostring(hits[1].body == crate) .. ' ' .. tostring(hits[2].body == floor)"), "2 true true");
    EXPECT_EQ(fixture.lua("return tostring(world:raycastAny(down) ~= nil) .. ' ' .. tostring(world:raycast(m.ray3d({0, 10, 0}, {0, 1, 0})))"), "true nil");
    EXPECT_EQ(fixture.lua("return string.format('%.1f', world:raycast(m.ray3d({0, 900, 0}, {0, -1, 0})).distance)"), "897.5");
}

TEST_F(PhysicsQuery3DLuaTest, CastsAndOverlapsShapesAndFindsBodiesByPointSphereAndBox) {
    test::LuaFixture fixture;
    addScene(fixture);

    EXPECT_EQ(fixture.lua("local hit = world:castShape(ball, {0, 1.2, 3}, {0, -10, 0}) return string.format('%s %.2f %.3f', tostring(hit.body == floor), hit.distance, hit.fraction)"), "true 0.70 0.070");
    EXPECT_EQ(fixture.lua("return #world:castShapeAll(ball, {0, 10, 0}, {0, -20, 0}) .. ' ' .. tostring(world:castShapeAny(ball, {0, 10, 0}, {0, -20, 0}) ~= nil)"), "2 true");
    EXPECT_EQ(fixture.lua("local hits = world:collideShape(ball, {0, 0.3, 0}, {rotation = m.quat()}) return string.format('%d %s %.2f %.1f', #hits, tostring(hits[1].body == floor), hits[1].depth, hits[1].normal.y)"), "1 true 0.20 1.0");
    EXPECT_EQ(fixture.lua("local bodies = world:overlapShape(ball, {0, 0.3, 0}) return #bodies .. ' ' .. tostring(bodies[1] == floor)"), "1 true");
    EXPECT_EQ(fixture.lua("local bodies = world:queryPoint({0, 2, 0}) return #bodies .. ' ' .. tostring(bodies[1] == crate)"), "1 true");
    EXPECT_EQ(fixture.lua("return #world:querySphere(m.sphere3d({0, 1, 0}, 1.05)) .. ' ' .. #world:querySphere(m.sphere3d({0, 5, 0}, 0.1), {sensors = true})"), "2 1");
    EXPECT_EQ(fixture.lua("return #world:queryBox(m.box3d({-1, -1, -1}, {1, 3, 1}))"), "2");
}

TEST_F(PhysicsQuery3DLuaTest, FillsTheResultsTablesThatQueriesTake) {
    test::LuaFixture fixture;
    addScene(fixture);
    // clang-format off
    fixture.runLua(R"(
        results = {'a', 'b', 'c', 'd'}
        hits = world:raycastAll(down, nil, results)
        hitCount = #results
        bodies = world:queryBox(m.box3d({-1, -1, -1}, {1, 3, 1}), {}, results)
        rail = world:addBody({type = 'static', shape = physics3d.newCompound({{shape = ball, position = {-1, 0, 0}}, {shape = ball, position = {1, 0, 0}}}), position = {10, 1, 0}})
        part = world:raycast(m.ray3d({11, 10, 0}, {0, -1, 0}, 20)).shape
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%s %d %s %d %s %d', tostring(hits == results), hitCount, tostring(bodies == results), #results, tostring(results[3]), part)"), "true 2 true 2 nil 2");
}

TEST_F(PhysicsQuery3DLuaTest, RefusesQueriesWithSentencesThatSayWhatToChange) {
    test::LuaFixture fixture;
    addScene(fixture);

    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.raycast, world, down, {radius = 1}) return message:match('Unknown.*')"), "Unknown option \"radius\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.raycast, world, m.ray3d({0, 2e6, 0}, {0, -1, 0})) return message:match('The origin.*')"), "The origin of a 3D physics query must be a point of finite numbers within a thousand kilometers of the origin.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.castShape, world, physics3d.newPlane({0, 1, 0}, 0), {0, 0, 0}, {0, -1, 0}) return message:match('A 3D.*')"), "A 3D physics query takes a shape with a volume, and a plane has none. Give the query a convex shape or a compound of convex shapes.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.raycast, world, down, {mask = 1.5}) return message:match('The option.*')"), "The option \"mask\" of a 3D physics query takes the names of categories or whole numbers of 32 bits.");
    EXPECT_EQ(fixture.lua("local otherPlace = nodes.newWorld() local other = physics3d.world(otherPlace) local stranger = other:addBody({type = 'static', shape = ball}) local ok, message = pcall(world.raycast, world, down, {ignore = {stranger}}) return message:match('The bodies.*')"), "The bodies that a 3D physics query ignores must be live bodies of its world.");
}

TEST_F(PhysicsQuery3DLuaTest, CastsABatchOfRaysThroughFloatBuffersAndInTheBackground) {
    test::LuaFixture fixture;
    addScene(fixture);
    // clang-format off
    fixture.runLua(R"(
        collections = require('haylen.collections')
        async = require('async')
        batch = physics3d.newRayBatch(200)
        rays = collections.newFloatBuffer(200 * 7)
        for index = 0, 199 do
            local x = (index % 100) * 0.04 - 2
            rays:set(index * 7 + 1, {x, 10, 0, 0, -1, 0, 20})
        end
        batch:writeRays(rays)
        world:raycastBatch(batch)
        hits = collections.newFloatBuffer(200 * 8)
        batch:readHits(hits)
        crateHit = batch:body(51) == crate
        async.spawn(function()
            local cast = world:raycastBatchAsync(batch, {mask = 0xFFFFFFF7}):await()
            done = tostring(cast == batch) .. ' ' .. string.format('%.1f', cast:hit(51).distance)
        end)
        casting = batch.casting
        local ok, message = pcall(batch.hit, batch, 51)
        refused = message:match('A 3D.*')
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%d %.1f %.1f %s %s', batch.size, hits[2], hits[51 * 8 + 2], tostring(crateHit), tostring(casting))"), "200 10.0 7.5 true true");
    EXPECT_EQ(fixture.lua("return refused"), "A 3D physics world casts the ray batch now, so its hits are ready once the cast ends.");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done .. ' ' .. tostring(batch.casting)"), "true 10.0 false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(batch.ray, batch, 201) return message:match('the ray index.*')"), "the ray index is outside the batch)");
}

// A batch cast in the background gives its call up when the owner ends or the cancellation is cancelled first, and rejects when its world is destroyed before the casts reach the frame thread, so its promise always settles and the app goes on.
TEST_F(PhysicsQuery3DLuaTest, GivesUpABatchWhenTheOwnerOrTheCancellationEndsOrTheWorldGoes) {
    test::LuaFixture fixture;
    addScene(fixture);
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        function aimed()
            local batch = physics3d.newRayBatch(4)
            batch:setRay(1, down)
            return batch
        end
        doomedPlace = nodes.newWorld()
        doomed = physics3d.world(doomedPlace)
        giveUp('world:raycastBatchAsync', 'owner', world:raycastBatchAsync(aimed(), {owner = owner}))
        giveUp('world:raycastBatchAsync', 'cancel', world:raycastBatchAsync(aimed(), {cancel = cancellation}))
        giveUp('world:raycastBatchAsync', 'destroyed', doomed:raycastBatchAsync(aimed()))
        expected['world:raycastBatchAsync destroyed'] = 'The call "world:raycastBatchAsync" was cancelled because its world was destroyed. cancelled'
        doomed:destroy()
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("world:raycastBatchAsync(aimed(), {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

TEST_F(PhysicsQuery3DLuaTest, KeepsTheHitsOfRayAndShapeCastsAfterEveryStep) {
    test::LuaFixture fixture;
    addScene(fixture);
    // clang-format off
    fixture.runLua(R"(
        walker = world:addBody({type = 'kinematic', shape = physics3d.newBox({1, 1, 1}), position = {4, 3, 0}})
        feet = world:addRaycast({body = walker, origin = {0, -0.5, 0}, length = 10})
        probe = world:addShapeCast({shape = ball, position = {4, 5, 0}, motion = {0, -10, 0}, ignore = walker})
        before = tostring(feet.hit)
        world:step(1 / 60)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return before .. ' ' .. tostring(feet.hit.body == floor) .. string.format(' %.2f %.2f', feet.hit.distance, probe.hit.distance)"), "nil true 2.50 4.50");
    EXPECT_EQ(fixture.lua("feet.length = 1 feet:update() return tostring(feet.hit) .. ' ' .. feet.length .. ' ' .. tostring(feet.valid) .. ' ' .. #probe.ignore"), "nil 1.0 true 1");
    EXPECT_EQ(fixture.lua("probe:destroy() return tostring(probe.valid) .. ' ' .. tostring(probe.hit)"), "false nil");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addShapeCast, world, {}) return message:match('A shape cast.*')"), "A shape cast needs the option \"shape\", such as \"physics3d.newSphere(0.3)\".");
    EXPECT_EQ(fixture.lua("walker:destroy() local ok, message = pcall(world.step, world, 1 / 60) return message:match('The body.*')"), "The body that a ray cast moves with was destroyed. Destroy the ray cast with its body.");
}

} // namespace haylen::lua::physics3d
