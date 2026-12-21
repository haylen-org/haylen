#include <gtest/gtest.h>

#include <string>

#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics2d {

class PhysicsQuery2DLuaTest : public ::testing::Test {
  protected:
    // Three thin posts along x at 100, 200 and 300, whose categories are 1, 2 and 1, two mirrors of the category 4 at x = -400 and x = 400, and the ray `across` through every post to the right mirror.
    static void addScene(test::LuaFixture& fixture) {
        // clang-format off
        fixture.runLua(R"(
            physics2d = require('haylen.physics2d')
            m = require('haylen.math')
            nodesWorld = require('haylen.nodes').newWorld()
            world = physics2d.world(nodesWorld, {gravity = {0, 0}})
            posts = {}
            local post = physics2d.newBox({10, 100})
            for index = 1, 3 do
                posts[index] = world:addBody({type = 'static', position = {index * 100, 0}, shape = post, category = index == 2 and 2 or 1})
                posts[index].data = {name = 'post' .. index}
            end
            local wall = physics2d.newBox({10, 1000})
            mirror = world:addBody({type = 'static', position = {400, 0}, shape = wall, category = 4})
            mirror.data = {name = 'right'}
            leftMirror = world:addBody({type = 'static', position = {-400, 0}, shape = wall, category = 4})
            leftMirror.data = {name = 'left'}
            ball = physics2d.newCircle(10)
            across = m.ray2dBetween({0, 0}, {1000, 0})
            function names(hits)
                local list = {}
                for _, hit in ipairs(hits) do list[#list + 1] = hit and hit.body.data.name or 'miss' end
                return table.concat(list, ',')
            end
            function bodyNames(bodies)
                local list = {}
                for _, body in ipairs(bodies) do list[#list + 1] = body.data.name end
                return table.concat(list, ',')
            end
        )");
        // clang-format on
    }
};

TEST_F(PhysicsQuery2DLuaTest, CastsRaysAndReturnsHitTables) {
    test::LuaFixture fixture;
    addScene(fixture);

    EXPECT_EQ(fixture.lua("local hit = world:raycast(across) return string.format('%s %.1f %.1f %.1f %.3f %s', hit.body.data.name, hit.point.x, hit.normal.x, hit.distance, hit.fraction, tostring(hit.shape))"), "post1 95.0 -1.0 95.0 0.095 nil");
    EXPECT_EQ(fixture.lua("return names(world:raycastAll(across))"), "post1,post2,post3,right");
    EXPECT_EQ(fixture.lua("return world:raycast(across, {mask = 2}).body.data.name .. ' ' .. world:raycast(across, {mask = {2, 4}, ignore = posts[2]}).body.data.name .. ' ' .. world:raycast(across, {ignore = {posts[1], posts[2]}}).body.data.name"), "post2 right post3");
    EXPECT_EQ(fixture.lua("return tostring(world:raycastAny(m.ray2dBetween({0, 200}, {300, 200}))) .. ' ' .. tostring(world:raycastAny(across) ~= nil) .. ' ' .. tostring(world:raycastAny(m.ray2dBetween({0, 0}, {300, 0}), {mask = 4}))"), "nil true nil");
    EXPECT_EQ(fixture.lua("return world:raycast(across, {accept = function(hit) return hit.body.data.name == 'post3' end}).body.data.name"), "post3");
    EXPECT_EQ(fixture.lua("return names(world:raycastAll(across, {accept = function(hit) return hit.point.x > 150 end}))"), "post2,post3,right");
}

TEST_F(PhysicsQuery2DLuaTest, CastsAndOverlapsShapesAndFindsBodiesByPointCircleAndRect) {
    test::LuaFixture fixture;
    addScene(fixture);
    // clang-format off
    fixture.runLua(R"(
        crate = physics2d.newBox({40, 20})
        pill = physics2d.newCapsule({-20, 0}, {20, 0}, 5)
        wedge = physics2d.newPolygon({{0, -10}, {30, 0}, {0, 10}})
        swing = physics2d.newBox({220, 20})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.0f %.0f %.0f', world:castShape(ball, {0, 0}, {500, 0}).distance, world:castShape(crate, {0, 0}, {500, 0}).distance, world:castShape(crate, {0, 0}, {500, 0}, {rotation = math.pi / 2}).distance)"), "85 75 85");
    EXPECT_EQ(fixture.lua("return string.format('%.0f %.0f', world:castShape(pill, {0, 0}, {500, 0}).distance, world:castShape(wedge, {0, 0}, {500, 0}).distance)"), "70 65");
    EXPECT_EQ(fixture.lua("return tostring(world:castShape(ball, {0, 200}, {300, 0})) .. ' ' .. world:castShape(ball, {0, 0}, {500, 0}, {mask = 2}).body.data.name"), "nil post2");
    EXPECT_EQ(fixture.lua("return names(world:castShapeAll(ball, {0, 0}, {500, 0})) .. ' ' .. world:castShapeAny(ball, {0, 0}, {500, 0}, {mask = 4}).body.data.name"), "post1,post2,post3,right right");
    EXPECT_EQ(fixture.lua("return names(world:castShapeAll(ball, {0, 0}, {500, 0}, {accept = function(hit) return hit.body ~= posts[2] end}))"), "post1,post3,right");

    EXPECT_EQ(fixture.lua("return #world:overlapShape(swing, {200, 0}) .. ' ' .. bodyNames(world:overlapShape(swing, {200, 0}, {rotation = math.pi / 2}))"), "3 post2");
    EXPECT_EQ(fixture.lua("return bodyNames(world:queryPoint({100, 0})) .. ' ' .. bodyNames(world:queryCircle({center = {200, 0}, radius = 10})) .. ' ' .. #world:queryRect({90, -10, 220, 20})"), "post1 post2 3");
    EXPECT_EQ(fixture.lua("return bodyNames(world:pick({202, 0}, {radius = 100}))"), "post2,post3,post1");
}

TEST_F(PhysicsQuery2DLuaTest, FillsTheResultsTablesThatQueriesTake) {
    test::LuaFixture fixture;
    addScene(fixture);
    // clang-format off
    fixture.runLua(R"(
        results = {'a', 'b', 'c', 'd', 'e', 'f'}
        hits = world:raycastAll(across, nil, results)
        hitCount = #results
        bodies = world:queryRect({90, -10, 220, 20}, nil, results)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(hits == results) .. ' ' .. hitCount .. ' ' .. tostring(bodies == results) .. ' ' .. #results .. ' ' .. tostring(results[4])"), "true 4 true 3 nil");
}

// A bounce measures each hit along the whole path, and a fan answers `false` for a ray that hit nothing.
TEST_F(PhysicsQuery2DLuaTest, BouncesRaysAndCastsFans) {
    test::LuaFixture fixture;
    addScene(fixture);

    EXPECT_EQ(fixture.lua("local hits, finish = world:bounceRay(m.ray2d({0, 50}, {1, 0}, 5000), 2, {mask = 4}) return names(hits) .. ' ' .. string.format('%.0f %.0f', hits[2].distance, finish.x)"), "right,left,right 1185 395");
    EXPECT_EQ(fixture.lua("return names(world:rayFan({0, 0}, 0, math.pi, 5, 1000, {mask = 4}))"), "miss,right,right,right,miss");
}

TEST_F(PhysicsQuery2DLuaTest, CastsABatchOfRaysThroughFloatBuffers) {
    test::LuaFixture fixture;
    addScene(fixture);
    // clang-format off
    fixture.runLua(R"(
        batch = physics2d.newRayBatch(3)
        batch:setRay(1, across)
        batch:setRay(2, m.ray2dBetween({0, 300}, {1000, 300}))
        batch:setRay(3, m.ray2dBetween({0, 0}, {-1000, 0}))
        world:raycastBatch(batch, {mask = 5})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local hit = batch:hit(1) return string.format('%.0f %.1f %.3f', hit.point.x, hit.normal.x, hit.fraction) .. ' ' .. batch:body(1).data.name .. ' ' .. batch:body(2).data.name .. ' ' .. batch:hit(3).body.data.name .. ' ' .. batch:ray(2).length .. ' ' .. batch.size"), "95 -1.0 0.095 post1 right left 1000.0 3");
    EXPECT_EQ(fixture.lua("batch.size = 1 return batch.size"), "1");
    EXPECT_EQ(fixture.lua("local empty = physics2d.newRayBatch() local before = empty.size empty.size = 2 return before .. ' ' .. empty.size .. ' ' .. empty:ray(2).length .. ' ' .. tostring(empty:hit(2))"), "0 2 0.0 nil");

    // clang-format off
    fixture.runLua(R"(
        local collections = require('haylen.collections')
        local pair = physics2d.newRayBatch(2)
        local rays = collections.newFloatBuffer(10)
        rays:set(1, {0, 0, 1, 0, 1000, 0, 200, 1, 0, 300})
        pair:writeRays(rays)
        world:raycastBatch(pair)
        hits = collections.newFloatBuffer(12)
        pair:readHits(hits)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return string.format('%.0f %.0f %.1f %.0f', hits[1], hits[2], hits[5], hits[7])"), "1 95 -1.0 0");
}

TEST_F(PhysicsQuery2DLuaTest, CastsABatchOfRaysInTheBackground) {
    test::LuaFixture fixture;
    addScene(fixture);
    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        batch = physics2d.newRayBatch(200)
        for index = 1, 200 do batch:setRay(index, across) end
        async.spawn(function()
            local cast = world:raycastBatchAsync(batch, {mask = 2}):await()
            done = tostring(cast == batch) .. ' ' .. cast:body(51).data.name .. string.format(' %.1f', cast:hit(200).distance)
        end)
        casting = batch.casting
        local ok, message = pcall(batch.hit, batch, 51)
        refused = message:match('A 2D.*')
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(casting)"), "true");
    EXPECT_EQ(fixture.lua("return refused"), "A 2D physics world casts the ray batch now, so its hits are ready once the cast ends.");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done .. ' ' .. tostring(batch.casting)"), "true post2 195.0 false");
}

// A batch cast in the background gives its call up when the owner ends or the cancellation is cancelled first, and rejects when its world is destroyed before the casts reach the frame thread, so its promise always settles and the app goes on.
TEST_F(PhysicsQuery2DLuaTest, GivesUpABatchWhenTheOwnerOrTheCancellationEndsOrTheWorldGoes) {
    test::LuaFixture fixture;
    addScene(fixture);
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        function aimed()
            local batch = physics2d.newRayBatch(4)
            batch:setRay(1, across)
            return batch
        end
        doomedWorld = require('haylen.nodes').newWorld()
        doomed = physics2d.world(doomedWorld)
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

TEST_F(PhysicsQuery2DLuaTest, RefusesQueriesWithSentencesThatSayWhatToChange) {
    test::LuaFixture fixture;
    addScene(fixture);
    fixture.runLua("batch = physics2d.newRayBatch(1)");

    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.raycast, world, across, {limit = 2}) return message:match('Unknown.*')"), "Unknown option \"limit\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.raycast, world, across, {mask = 1.5}) return message:match('The option.*')"), "The option \"mask\" of a 2D physics query takes whole numbers of 32 bits.");
    EXPECT_EQ(fixture.lua("local otherWorld = require('haylen.nodes').newWorld() local other = physics2d.world(otherWorld) local stranger = other:addBody({type = 'static', shape = ball}) local ok, message = pcall(world.raycast, world, across, {ignore = {stranger}}) return message:match('The bodies.*')"), "The bodies that a 2D physics query ignores must be live bodies of its world.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.raycast, world, m.ray2d({1e8, 0}, {1, 0}, 10)) return message:match('The origin.*')"), "The origin of a 2D physics query must be a point of finite numbers within the hundred kilometers around the origin that a 2D world holds.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.pick, world, {200, 0}, {radius = -1}) return message:match('The radius.*')"), "The radius of a 2D physics query must be a number from 0 to a hundred kilometers.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.pick, world, {200, 0}, {group = 1}) return message:match('Unknown.*')"), "Unknown option \"group\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.queryPoint, world, {200, 0}, {accept = function() return true end}) return message:match('Unknown.*')"), "Unknown option \"accept\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.raycastBatch, world, batch, {accept = function() return true end}) return message:match('Unknown.*')"), "Unknown option \"accept\".");

    EXPECT_NE(fixture.lua("world:raycast(across, {accept = function() error('filter failed') end})").find("filter failed"), std::string::npos);
    EXPECT_NE(fixture.lua("world:bounceRay(m.ray2d({0, 0}, {1, 0}), 1)").find("the ray must have an end"), std::string::npos);
    EXPECT_NE(fixture.lua("world:rayFan({0, 0}, 0, 1, 3, math.huge)").find("the length must be finite"), std::string::npos);
    EXPECT_NE(fixture.lua("batch:hit(9)").find("the ray index is outside the batch"), std::string::npos);
}

// Recorded casts and single rays draw inside a world canvas, and the world point under a screen point picks the bodies there.
TEST_F(PhysicsQuery2DLuaTest, DrawsRecordedRaysAndPicksBodiesUnderAScreenPoint) {
    test::LuaFixture fixture;
    addScene(fixture);

    fixture.runLua("world.debugRays = true world:raycast(across) world:raycastAll(m.ray2dBetween({0, 20}, {1000, 20}))");
    EXPECT_EQ(fixture.lua("return tostring(world.debugRays)"), "true");
    EXPECT_EQ(fixture.lua("world.debugRays = false return tostring(world.debugRays)"), "false");

    // clang-format off
    fixture.runLua(R"(
        local graphics2d = require('haylen.graphics2d')
        camera = graphics2d.newCamera()
        local screen = require('haylen.viewport').visibleRect()
        cx, cy = screen.x + screen.width / 2, screen.y + screen.height / 2
        world.debugRays = true
        require('haylen.scene').push({
            update = function() world:rayFan({0, 0}, 0, 1, 5, 500) end,
            render = function()
                graphics2d.beginWorld(camera)
                world:debugDrawRays({layer = 5})
                physics2d.drawRay({0, 0}, {100, 0}, world:raycast(across))
                physics2d.drawRay({0, 0}, {100, 0}, false, {layer = 6})
            end,
        })
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const haylen::graphics2d::Renderer2D::Stats& stats = fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().getStats();
    EXPECT_GT(stats.instances, stats.sprites);

    EXPECT_EQ(fixture.lua("camera.position = {200, 0} local x, y = camera:screenToWorld(cx, cy) return bodyNames(world:pick({x, y}))"), "post2");
    EXPECT_EQ(fixture.lua("local x, y = camera:screenToWorld(cx, cy) return #world:pick({x, y - 200}) .. ' ' .. #world:pick({x, y}, {mask = 1})"), "0 0");
}

} // namespace haylen::lua::physics2d
