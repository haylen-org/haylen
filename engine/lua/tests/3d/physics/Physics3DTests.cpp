#include <gtest/gtest.h>

#include <string>

#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"

#include "support/GiveUpCheck.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(Physics3DTest, MakesAndStepsWorldsInMeters) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        math3d = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place)
        for i = 1, 30 do world:step(1 / 60) end
        stats = world:stats()
        roomyPlace = nodes.newWorld()
        roomy = physics3d.world(roomyPlace, {maxContactConstraints = 65536}):stats()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return world.backend .. ' ' .. table.concat(physics3d.backends(), ',')"), "jolt jolt");
    EXPECT_EQ(fixture.lua("return tostring(world.capabilities.joints and physics3d.capabilities().softBodies and physics3d.capabilities('jolt').snapshots)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(world.gravity == math3d.vec3(0, -math3d.standardGravity, 0))"), "true");
    EXPECT_EQ(fixture.lua("return world.velocitySteps .. ' ' .. world.positionSteps .. ' ' .. world.collisionSteps .. ' ' .. tostring(world.sleepEnabled)"), "10 2 1 true");
    EXPECT_EQ(fixture.lua("return world.maxBodies .. ' ' .. world.maxBodyPairs .. ' ' .. world.maxContactConstraints"), "10240 65536 20480");
    EXPECT_EQ(fixture.lua("return stats.bodies .. ' ' .. stats.activeBodies .. ' ' .. world.bodyCount .. ' ' .. type(stats.stepMilliseconds) .. ' ' .. math.type(world:stateHash()) .. ' ' .. tostring(roomy.temporaryMemory > stats.temporaryMemory)"), "0 0 0 number integer true");
}

// The body of a query and of an event is the very value that made it, so a table finds what a script keeps under a body. A body that takes the place of one that went is another key, also once the ids of that place came back.
TEST(Physics3DTest, FindsWhatATableKeepsUnderABody) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        world = physics3d.world(require('haylen.nodes').newWorld())
        box = physics3d.newBox({1, 1, 1})
        ground = world:addBody({type = 'static', position = {0, -0.5, 0}, shape = physics3d.newBox({20, 1, 20})})
        crate = world:addBody({position = {0, 1, 0}, shape = box})
        names = {[ground] = 'ground', [crate] = 'crate'}
        world:on('contactBegin', function(contact) met = {names[contact.first], names[contact.second]} table.sort(met) end)
        for i = 1, 60 do world:step(1 / 60) end
        hit = world:raycast(require('haylen.math').ray3d({0, 10, 0}, {0, -1, 0}, 20))
        seen, again = {[crate] = true}, 0
        for i = 1, 600 do
            crate:destroy()
            crate = world:addBody({position = {0, 1, 0}, shape = box})
            again = again + (seen[crate] and 1 or 0)
            seen[crate] = true
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return table.concat(met, ' ') .. ' ' .. tostring(names[hit.body]) .. ' ' .. again"), "crate ground crate 0");
}

// The worlds of Lua draw in the views of 3D under the drawing `physics3d` while they live.
TEST(Physics3DTest, DrawsItsWorldsWhileTheDrawingIsOn) {
    test::LuaFixture fixture;
    fixture.runLua("physics3d = require('haylen.physics3d') place = require('haylen.nodes').newWorld() world = physics3d.world(place) world:addBody({shape = physics3d.newBox({1, 1, 1})}) require('haylen.debug').setDrawing('physics3d', true)");
    haylen::debug::DebugPlugin& debugging = fixture.engine().getService<haylen::debug::DebugPlugin>();
    haylen::graphics3d::DebugDraw3D draw;
    draw.begin(haylen::math::Vec3::right(), haylen::math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_GT(draw.getLines().size(), 0U);

    fixture.runLua("place:destroy()");
    draw.begin(haylen::math::Vec3::right(), haylen::math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_TRUE(draw.getLines().empty());
}

TEST(Physics3DTest, MakesWorldsAndShapesWithTheBackendThatTheirOptionsName) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place, {backend = 'jolt'})
        box = physics3d.newBox({1, 1, 1}, {backend = 'jolt'})
        mesh = physics3d.newMesh({{0, 0, 0}, {1, 0, 0}, {0, 0, 1}}, nil, {backend = 'jolt'})
        scaled = physics3d.newScaled(box, 2)
        compound = physics3d.newCompound({{shape = box}})
        cloth = physics3d.newCloth({backend = 'jolt'})
        world:addBody({type = 'dynamic', shape = compound})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return table.concat({world.backend, box.backend, mesh.backend, scaled.backend, compound.backend, cloth.backend, world.bodyCount}, ' ')"), "jolt jolt jolt jolt jolt jolt 1");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.world, nodes.newWorld(), {backend = 'acme'}) return message:match('No 3D.*')"), "No 3D physics backend is named \"acme\". The registered backends are \"jolt\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newSphere, 1, {backend = 'acme'}) return message:match('No 3D.*')"), "No 3D physics backend is named \"acme\". The registered backends are \"jolt\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newSoftBox, {backend = 'acme'}) return message:match('No 3D.*')"), "No 3D physics backend is named \"acme\". The registered backends are \"jolt\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newBox, {1, 1, 1}, {backend = 1}) return tostring(message:find('string expected, got number', 1, true) ~= nil)"), "true");
}

TEST(Physics3DTest, ChangesTheSettingsOfAWorldAndRefusesValuesOutOfRange) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, -1.62, 0}, velocitySteps = 6, sleepEnabled = false, maxBodies = 512, threads = 1})
        world.positionSteps = 3
        world.restitutionThreshold = 0.5
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.2f %d %d %s %d %d %.1f', world.gravity.y, world.velocitySteps, world.positionSteps, tostring(world.sleepEnabled), world.maxBodies, world.threads, world.restitutionThreshold)"), "-1.62 6 3 false 512 1 0.5");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world.velocitySteps = 1 end) return message:match('The value.*')"), "The value of \"velocitySteps\" must be from 2 to 64.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.world, nodes.newWorld(), {maxBodies = 0}) return message:match('The value.*')"), "The value of \"maxBodies\" must be from 1 to 8388607.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.world, nodes.newWorld(), {velocity = 8}) return message:match('Unknown.*')"), "Unknown option \"velocity\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:step(-1) end) return message:match('A step.*')"), "A step of a 3D physics world takes a time of zero seconds or more.");
}

// A physics world ends with its world, which the owner of the world holds until the owner ends.
TEST(Physics3DTest, EndsAWorldWithTheOwnerOfItsWorldOrWhenDestroyed) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        owner = {}
        owned = physics3d.world(nodes.newWorld({owner = owner}))
        keptPlace = nodes.newWorld()
        kept = physics3d.world(keptPlace)
        kept:destroy()
        owner = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on

    // What a collected owner held ends at the end of the frame.
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(owned.destroyed) .. ' ' .. tostring(kept.destroyed)"), "true true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() kept:step(1 / 60) end) return message:match('The 3D.*')"), "The 3D physics world was destroyed.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return owned.gravity end) return message:match('The 3D.*')"), "The 3D physics world was destroyed.");
}

// A world tells its listeners that it ended at once when Lua destroys it, and in a later frame when the owner of its world ends it.
TEST(Physics3DTest, TellsItsListenersThatTheWorldEnded) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        heard = {}
        listeners = {}
        destroyedPlace = nodes.newWorld()
        destroyed = physics3d.world(destroyedPlace)
        destroyed:on('destroyed', function(world)
            heard[#heard + 1] = 'destroyed:' .. tostring(world == destroyed)
        end, {owner = listeners})
        destroyed:destroy()
        destroyed:destroy()
        owner = {}
        owned = physics3d.world(nodes.newWorld({owner = owner}))
        owned:on('destroyed', function(world)
            heard[#heard + 1] = 'owned:' .. tostring(world == owned) .. ':' .. tostring(world.destroyed)
        end, {owner = listeners})
        owner = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return table.concat(heard, ',')"), "destroyed:true");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ',')"), "destroyed:true,owned:true:true");
}

// The types of the 3D physics reach the tools of Lua through the type registry, by the names that Lua gives them.
TEST(Physics3DTest, DescribesItsTypesThroughTheTypeRegistry) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        types = require('haylen.types')
        function property(type, name)
            for _, found in ipairs(types.describe(type).properties) do
                if found.name == name then return found end
            end
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local position = property('Body3D', 'position') return position.kind .. ' ' .. position.unit .. ' ' .. tostring(position.animate) .. ' ' .. tostring(position.inspect)"), "vec3 meters true true");
    EXPECT_EQ(fixture.lua("local kind = property('Body3D', 'type') return kind.kind .. ' ' .. tostring(kind.readOnly)"), "enum false");
    EXPECT_EQ(fixture.lua("local force = property('Joint3D', 'breakForce') return tostring(force.nullable) .. ' ' .. force.unit"), "true newtons");
    EXPECT_EQ(fixture.lua("return tostring(property('PhysicsWorld3D', 'gravity') ~= nil) .. ' ' .. tostring(property('SoftBody3D', 'volume').readOnly) .. ' ' .. tostring(types.describe('Character3D') ~= nil)"), "true true true");
}

TEST(Physics3DTest, StartsEveryWorldFromThePhysics3DSectionOfHaylenJson) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Moon Base", "identifier": "com.haylen.app.moon", "physics3d": {"gravity": [0, -1.62, 0], "velocitySteps": 8, "maxContactConstraints": 4096}})"}});
    EXPECT_EQ(fixture.lua("local place = require('haylen.nodes').newWorld() local world = require('haylen.physics3d').world(place, {positionSteps = 1}) return string.format('%.2f %d %d %d', world.gravity.y, world.velocitySteps, world.positionSteps, world.maxContactConstraints)"), "-1.62 8 1 4096");
}

TEST(Physics3DTest, MakesShapesInMetersWithTheirVolumeAndMass) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        math3d = require('haylen.math')
        ball = physics3d.newSphere(0.5)
        crate = physics3d.newBox({2, 1, 0.5}, {density = 500, convexRadius = 0.02})
        pill = physics3d.newCapsule(2, 0.25)
        cone = physics3d.newTaperedCylinder(1, 0.1, 0.5)
        hull = physics3d.newConvexHull({{-0.5, -0.5, -0.5}, {0.5, -0.5, -0.5}, {-0.5, 0.5, -0.5}, {0.5, 0.5, -0.5}, {-0.5, -0.5, 0.5}, {0.5, -0.5, 0.5}, {-0.5, 0.5, 0.5}, {0.5, 0.5, 0.5}}, {convexRadius = 0})
        pair = physics3d.newCompound({{shape = crate, position = {0, 2, 0}}, {shape = ball, position = {0, -2, 0}, rotation = math3d.quat()}})
        tall = physics3d.newScaled(crate, {1, 2, 1})
        low = physics3d.newOffsetCenterOfMass(crate, {0, -0.4, 0})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return ball.kind .. ' ' .. crate.kind .. ' ' .. pill.kind .. ' ' .. cone.kind .. ' ' .. hull.kind .. ' ' .. pair.kind .. ' ' .. tall.kind .. ' ' .. low.kind"), "sphere box capsule taperedCylinder convexHull staticCompound scaled offsetCenterOfMass");
    EXPECT_EQ(fixture.lua("return string.format('%.3f %.1f %.2f %.2f', ball.volume, crate.mass, crate.bounds.max.x, pill.bounds.max.y)"), "0.524 500.0 1.00 1.00");
    EXPECT_EQ(fixture.lua("return string.format('%.3f %.1f %.2f %s %s', hull.volume, tall.mass, low.centerOfMass.y, tostring(pair.solid), ball.backend)"), "1.000 1000.0 -0.40 true jolt");
    EXPECT_EQ(fixture.lua("return tostring(ball == ball) .. ' ' .. tostring(ball == crate)"), "true false");
    EXPECT_EQ(fixture.lua("local corners = physics3d.newBox({1, 2, 3}, {convexRadius = 0}):triangles() return string.format('%d %.1f', #corners, math.abs(corners[1]) + math.abs(corners[2]) + math.abs(corners[3]))"), "108 3.0");
    EXPECT_EQ(fixture.lua("local barrel, limb = physics3d.newCylinder(1, 0.5), physics3d.newTaperedCapsule(1, 0.2, 0.3) return string.format('%s %s %.3f %.2f %.2f', barrel.kind, limb.kind, barrel.volume, barrel.bounds.max.y, limb.bounds.max.y - limb.bounds.min.y)"), "cylinder taperedCapsule 0.785 0.50 1.00");
}

// A drawing of a shape reads the geometry the physics holds, with the fields that make its kind, so a small box gives the rounding it resolved and a compound its children in its own space.
TEST(Physics3DTest, DescribesTheGeometryOfEachShapeWithTheFieldsThatMakeIt) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        tile = physics3d.newBox({1, 0.04, 1})
        pill = physics3d.newCapsule(1.8, 0.3)
        cone = physics3d.newTaperedCylinder(1, 0, 0.5, {convexRadius = 0})
        hull = physics3d.newConvexHull({{-0.5, 2, -0.5}, {0.5, 2, -0.5}, {-0.5, 4, -0.5}, {0.5, 4, -0.5}, {-0.5, 2, 0.5}, {0.5, 2, 0.5}, {-0.5, 4, 0.5}, {0.5, 4, 0.5}, {0, 3, 0}}, {convexRadius = 0})
        pair = physics3d.newCompound({{shape = tile, position = {0, 0.5, 0}}, {shape = cone, position = {3, 1, 0}}})
        tall = physics3d.newScaled(tile, {1, 2, 1})
        low = physics3d.newOffsetCenterOfMass(pill, {0, -0.4, 0})
        floor = physics3d.newPlane({0, 1, 0}, 2, {halfExtent = 30})
        hills = physics3d.newHeightField({0, 1, 2, 3, 4, 5, 6, 7, 8}, 3, {scale = {2, 1, 2}, holes = {5}})
        standing = physics3d.newCompound({{shape = pill, position = {0, 0.9, 0}}})
        ship = physics3d.newCompound({{shape = tile}, {shape = pill, position = {0, 1, 0}}}, {mutable = true})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local box = tile:geometry() return string.format('%.2f %.2f %.3f', box.size.x, box.size.y, box.convexRadius)"), "1.00 0.04 0.020");
    EXPECT_EQ(fixture.lua("local capsule = pill:geometry() local cut = cone:geometry() return string.format('%.2f %.2f %.2f %.2f %.2f %.2f', capsule.height, capsule.radius, cut.height, cut.topRadius, cut.bottomRadius, cut.convexRadius)"), "1.80 0.30 1.00 0.00 0.50 0.00");
    EXPECT_EQ(fixture.lua("local solid = hull:geometry() local high = -math.huge for point = 2, #solid.points, 3 do high = math.max(high, solid.points[point]) end return string.format('%d %.2f %.2f', #solid.points, high, solid.convexRadius)"), "24 4.00 0.00");
    EXPECT_EQ(fixture.lua("local children = pair:geometry().children return string.format('%d %s %.2f %s %.2f', #children, children[1].shape.kind, children[1].position.y, children[2].shape.kind, children[2].position.x)"), "2 box 0.50 taperedCylinder 3.00");
    EXPECT_EQ(fixture.lua("local scaled = tall:geometry() local moved = low:geometry() return string.format('%s %.1f %s %.1f', scaled.shape.kind, scaled.scale.y, moved.shape.kind, moved.offset.y)"), "box 2.0 capsule -0.4");
    EXPECT_EQ(fixture.lua("local plane = floor:geometry() return string.format('%.1f %.1f %.1f', plane.normal.y, plane.distance, plane.halfExtent)"), "1.0 2.0 30.0");
    EXPECT_EQ(fixture.lua("local field = hills:geometry() return string.format('%d %d %.1f %.2f %s', field.sampleCount, #field.heights, field.scale.x, field.heights[3], table.concat(field.holes, ' '))"), "3 9 2.0 2.00 5");
    EXPECT_EQ(fixture.lua("local children = standing:geometry().children return string.format('%d %s %.2f', #children, children[1].shape.kind, children[1].position.y)"), "1 capsule 0.90");
    EXPECT_EQ(fixture.lua("local children = ship:geometry().children return string.format('%s %d %s %s %.2f', ship.kind, #children, children[1].shape.kind, children[2].shape.kind, children[2].position.y)"), "mutableCompound 2 box capsule 1.00");
}

TEST(Physics3DTest, MakesSurfacesFromBuffersMeshTreesAndHeights) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        spatial3d = require('haylen.spatial3d')
        collections = require('haylen.collections')
        floor = {{-5, 0, -5}, {5, 0, -5}, {5, 0, 5}, {-5, 0, 5}}
        ground = physics3d.newMesh(floor, {1, 3, 2, 1, 4, 3})
        tree = physics3d.newMesh(spatial3d.newMeshBvh(floor, {1, 3, 2, 1, 4, 3}))
        heights = collections.newFloatBuffer(16)
        heights[6] = 3
        hills = physics3d.newHeightField(heights, 4, {scale = {2, 1, 2}, holes = {16}})
        sea = physics3d.newPlane({0, 1, 0}, -1, {halfExtent = 100})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return ground.kind .. ' ' .. tree.kind .. ' ' .. hills.kind .. ' ' .. sea.kind .. ' ' .. tostring(ground.solid) .. ' ' .. ground.mass"), "mesh mesh heightField plane false 0.0");
    EXPECT_EQ(fixture.lua("return string.format('%.1f %.1f %.1f', tree.bounds.min.z, hills.bounds.max.x, hills.bounds.max.y)"), "-5.0 6.0 3.0");
}

// The cube of the node "Box" of the file measures 2, 6 and 1 meters in the world, which its shapes take.
TEST(Physics3DTest, MakesShapesOfTheMeshesOfGltfNodes) {
    test::LuaFixture fixture(test::GltfFiles::getPackageFiles());
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        gltf = require('haylen.gltf')
        document = gltf.read('scaled-nodes.glb')
        box = document.nodes[2]
        surface = physics3d.newMesh(document, box)
        hull = physics3d.newConvexHull(document, box, {convexRadius = 0, density = 500})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%s %s %.1f %.1f %.1f %.0f', surface.kind, hull.kind, surface.bounds.max.x, surface.bounds.max.y, surface.bounds.max.z, hull.mass)"), "mesh convexHull 1.0 3.0 0.5 6000");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newMesh, document, document.nodes[3]) return message:match('The mesh.*')"), "The mesh of the node 2 of the glTF file \"scaled-nodes.glb\" draws no triangles, so it makes no triangle mesh. Make a convex hull of it instead.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newMesh, document, 2) return message:match('table expected.*')"), "table expected, got number)");
}

TEST(Physics3DTest, BuildsHeavyShapesOnTheTaskPool) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        async = require('async')
        async.spawn(function()
            local mesh = physics3d.newMeshAsync({{0, 0, 0}, {1, 0, 0}, {0, 0, 1}}):await()
            local hull = physics3d.newConvexHullAsync({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}):await()
            local field = physics3d.newHeightFieldAsync({0, 0, 0, 0, 1, 0, 0, 0, 0}, 3):await()
            local _, failure = physics3d.newConvexHullAsync({{0, 0, 0}, {1, 0, 0}, {0, 0, 1}, {1, 0, 1}}):await()
            done = mesh.kind .. ' ' .. hull.kind .. ' ' .. field.kind .. ' ' .. tostring(failure)
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return done") != "nil" || fixture.engine().getError() != nullptr; }));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return done"), "mesh convexHull heightField The points of a convex hull lie too close to one plane or one line to hold a volume that the physics builds. Spread them along every axis by at least a millimeter and a thousandth of the length of the hull.");
}

// The heavy shapes give their call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST(Physics3DTest, GivesUpHeavyShapesWhenTheOwnerOrTheCancellationEndsFirst) {
    test::LuaFixture fixture;
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        corners, triangle = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, 0, 0}, {1, 0, 0}, {0, 0, 1}}
        heights = {0, 0, 0, 0, 1, 0, 0, 0, 0}
        giveUp('physics3d.newConvexHullAsync', 'owner', physics3d.newConvexHullAsync(corners, {owner = owner}))
        giveUp('physics3d.newConvexHullAsync', 'cancel', physics3d.newConvexHullAsync(corners, {cancel = cancellation}))
        giveUp('physics3d.newMeshAsync', 'owner', physics3d.newMeshAsync(triangle, nil, {owner = owner}))
        giveUp('physics3d.newMeshAsync', 'cancel', physics3d.newMeshAsync(triangle, nil, {cancel = cancellation}))
        giveUp('physics3d.newHeightFieldAsync', 'owner', physics3d.newHeightFieldAsync(heights, 3, {owner = owner}))
        giveUp('physics3d.newHeightFieldAsync', 'cancel', physics3d.newHeightFieldAsync(heights, 3, {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("physics3d.newConvexHullAsync(corners, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(fixture.lua("physics3d.newMeshAsync(triangle, nil, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(fixture.lua("physics3d.newHeightFieldAsync(heights, 3, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

TEST(Physics3DTest, RefusesShapesWithSentencesThatSayWhatTheyTake) {
    test::LuaFixture fixture;
    fixture.runLua("physics3d = require('haylen.physics3d')");

    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newSphere, -1) return message:match('The radius.*')"), "The radius of a sphere must be a finite number above zero.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newSphere, 1, {convexRadius = 0.1}) return message:match('Unknown.*')"), "Unknown option \"convexRadius\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newMesh, {{0, 0, 0}, {1, 0, 0}, {0, 0, 1}}, {1, 2, 4}) return message:match('Item.*')"), "Item 3 of the indices of a mesh names vertex 4, but the vertex count of the mesh is 3.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newHeightField, {0, 0, 0}, 3) return message:match('A heightfield.*')"), "A heightfield of 3 samples on each side needs 9 heights, and it has 3.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newHeightField, {0, 0, 0, 0, 0, 0, 0, 0, 0}, 3, {holes = {10}}) return message:match('Item.*')"), "Item 1 of the holes of a heightfield must name a sample from 1 to 9.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newCompound, {}) return message:match('A static.*')"), "A static compound needs at least one child.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics3d.newScaled, physics3d.newSphere(1), {1, 2, 1}) return message:match('The scale.*')"), "The scale does not suit the shape it scales. Spheres and capsules take the same scale on every axis, cylinders the same scale on x and z, and the children of a compound the scales their own shapes take.");
}

TEST(Physics3DTest, MakesBodiesThatFallRestAndKeepTheirData) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        floor = world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.25), position = {0, 3, 0}, friction = 0.4, restitutionCombine = 'maximum'})
        ball.data = {name = 'marble'}
        for i = 1, 240 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.1f %s %s %s %.1f', ball.y, tostring(ball.awake), ball.type, ball.restitutionCombine, ball.friction)"), "0.2 false dynamic maximum 0.4");
    EXPECT_EQ(fixture.lua("return ball.data.name .. ' ' .. tostring(ball.world == world) .. ' ' .. tostring(ball == ball) .. ' ' .. tostring(ball == floor) .. ' ' .. ball.shape.kind .. ' ' .. world.bodyCount"), "marble true true false sphere 2");
    EXPECT_EQ(fixture.lua("return string.format('%.1f %s %s', ball.mass, ball.motionQuality, tostring(ball.locks.y))"), "65.4 discrete false");

    // A floor that changes far from the ball leaves it asleep, and one that may have changed anywhere wakes it.
    fixture.runLua("m = require('haylen.math') floor:replaceShape(floor.shape, {changed = m.box3d(m.vec3(20, -1, 20), m.vec3(30, 1, 30))})");
    EXPECT_EQ(fixture.lua("local slept = not ball.awake floor:replaceShape(floor.shape) return tostring(slept) .. ' ' .. tostring(ball.awake)"), "true true");
}

TEST(Physics3DTest, PushesMovesAndTeleportsBodies) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), mass = 2, linearDamping = 0, angularDamping = 0})
        crate:applyImpulse({4, 0, 0})
        crate:applyImpulse({0, 0, 1}, {0.5, 0, 0})
        speed = crate.linearVelocity.x
        spin = crate.angularVelocity.y
        crate:setTransform({0, 9, 0}, m.fromAxisAngle({0, 1, 0}, 1))
        turned = crate.rotation.y
        platform = world:addBody({type = 'kinematic', shape = physics3d.newBox({4, 0.5, 4})})
        platform:moveTo({1, 0, 0}, m.quat(), 0.5)
        world:step(1 / 60)
        crate.locks = {x = true, rotationY = true}
        crate.z = 3
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.1f %s %.1f %.2f %.1f', speed, tostring(spin < 0), crate.y, turned, platform.linearVelocity.x)"), "2.0 true 9.0 0.48 2.0");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.1f %.1f', tostring(crate.locks.x), tostring(crate.locks.rotationY), crate.position.z, crate:velocityAt(crate.worldCenter).x)"), "true true 3.0 0.0");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() platform:applyForce({1, 0, 0}) end) return message:match('Only.*')"), "Only a dynamic 3D body takes forces.");
}

// A body gives the inverse of its inertia in the axes of the world as it is turned now, so an app can find how a push at a point moves that point.
TEST(Physics3DTest, ReadsTheInverseInertiaOfABodyInTheAxesOfTheWorld) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        hull = world:addBody({shape = physics3d.newBox({2, 1, 1}), inertia = {1, 2, 4}})
        wall = world:addBody({type = 'static', shape = physics3d.newBox({1, 1, 1}), position = {0, 5, 0}})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local inverse = hull.inverseInertia return string.format('%.2f %.2f %.2f', inverse:column(1).x, inverse:column(2).y, inverse:column(3).z)"), "1.00 0.50 0.25");
    EXPECT_EQ(fixture.lua("hull:setTransform({0, 0, 0}, m.fromAxisAngle({0, 0, 1}, math.pi / 2)) local inverse = hull.inverseInertia return string.format('%.2f %.2f', inverse:column(1).x, inverse:column(2).y)"), "0.50 1.00");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return wall.inverseInertia end) return message:match('Only.*')"), "Only a dynamic 3D body has an inverse inertia.");
}

TEST(Physics3DTest, TweensTheTransformOfABodyNatively) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        tween = require('haylen.tween')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        door = world:addBody({type = 'kinematic', shape = physics3d.newBox({1, 2, 0.1})})
        tween.to(door, 1, {position = m.vec3(4, 0, 0), rotation = m.fromAxisAngle({0, 1, 0}, math.pi / 2)})
        gone = world:addBody({type = 'kinematic', shape = physics3d.newSphere(1)})
        tween.to(gone, 1, {position = m.vec3(0, 5, 0)})
        gone:destroy()
    )");
    // clang-format on

    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return string.format('%.1f %.3f', door.x, door.rotation:angle())"), "2.0 0.785");
    fixture.frames(4, 0.125);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%.1f %s', door.x, tostring(gone.valid))"), "4.0 false");
}

TEST(Physics3DTest, ReadsAndWritesTheTransformsOfManyBodiesThroughABuffer) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        collections = require('haylen.collections')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}, interpolate = true})
        ball = physics3d.newSphere(0.5)
        bodies = world:newBodyList()
        for i = 1, 3 do bodies[i] = world:addBody({shape = ball, position = {i, 0, 0}, linearVelocity = {0, 6, 0}, linearDamping = 0}) end
        world:step(1 / 60)
        world:step(1 / 60)
        buffer = collections.newFloatBuffer(22)
        world:readTransforms(bodies, buffer, 2)
        smooth = collections.newFloatBuffer(21)
        world:readTransforms(bodies, smooth, 1, {interpolated = true})
        buffer[16] = 9
        world:writeTransforms(bodies, buffer, 2)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.1f %.1f %.2f %.1f %s', buffer[2], buffer[9], buffer[10], buffer[8], tostring(smooth[2] < buffer[3]))"), "1.0 2.0 0.20 1.0 true");
    EXPECT_EQ(fixture.lua("return string.format('%.1f %s', bodies[3].x, tostring(world.interpolate))"), "9.0 true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:readTransforms(bodies, collections.newFloatBuffer(20)) end) return message:match('Body.*')"), "Body transforms take seven floats for each body.");
    EXPECT_EQ(fixture.lua("local x, rotation = bodies[1]:renderTransform() return string.format('%.1f %.1f', x.x, rotation.w)"), "1.0 1.0");
}

// A list of bodies reads like an array of Lua and holds only live bodies of its world, so the bulk calls read it in place.
TEST(Physics3DTest, KeepsTheBodiesOfAListInOrder) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        collections = require('haylen.collections')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        ball = physics3d.newSphere(0.5)
        made = {}
        for i = 1, 4 do made[i] = world:addBody({shape = ball, position = {i, 0, 0}}) end
        bodies = world:newBodyList({made[1], made[2]})
        bodies:add(made[3])
        bodies[#bodies + 1] = made[4]
        removed = bodies:remove(2)
        last = bodies:remove()
        bodies[2] = made[2]
        walked = 0
        for _, body in ipairs(bodies) do walked = walked + body.x end
        buffer = collections.newFloatBuffer(14)
        world:readTransforms(bodies, buffer)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%d %.0f %.0f %.0f %.0f %.0f %s', #bodies, removed.x, last.x, walked, buffer[1], buffer[8], tostring(bodies[3]))"), "2 2 4 3 1 2 nil");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() local other = nodes.newWorld() bodies:add(physics3d.world(other):addBody({shape = ball})) end) return message:match('This.*')"), "This 3D body belongs to another 3D physics world.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() local other = nodes.newWorld() world:readTransforms(physics3d.world(other):newBodyList(), buffer) end) return message:match('This.*')"), "This list of bodies belongs to another 3D physics world.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() bodies[2] = nil end) return message:match('A list.*')"), "A list holds no nil. Take a value out with \"remove\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() bodies[5] = made[1] end) return message:match('The list.*')"), "The list holds 2 values, so a value goes at a position from 1 to 3.");
    EXPECT_EQ(fixture.lua("made[2]:destroy() local ok, message = pcall(function() world:readTransforms(bodies, buffer) end) return message:match('Body.*')"), "Body transforms need live bodies of this world.");
    EXPECT_EQ(fixture.lua("bodies:clear() local ok, message = pcall(function() bodies:remove() end) return #bodies .. ' ' .. message:match('The list.*')"), "0 The list is empty, so it has nothing to remove.");
}

TEST(Physics3DTest, ChangesTheChildrenOfTheOwnCompoundOfABody) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        crate = physics3d.newBox({1, 1, 1})
        ship = physics3d.newCompound({{shape = crate}}, {mutable = true})
        first = world:addBody({shape = ship})
        second = world:addBody({shape = ship, position = {10, 0, 0}})
        index = first:addChild(crate, {2, 0, 0})
        first:setChildTransform(2, {0, 2, 0}, require('haylen.math').quat())
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return index .. ' ' .. first.childCount .. ' ' .. second.childCount .. ' ' .. string.format('%.1f', first.bounds.max.y)"), "2 2 1 2.5");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() first:removeChild(3) end) return message:match('The 3D.*')"), "The 3D body has no child 3, since its children go from 1 to 2.");
    EXPECT_EQ(fixture.lua("first:removeChild(1) return first.childCount"), "1");
}

TEST(Physics3DTest, RefusesBodiesThatTheirOptionsDoNotSuitAndHandlesThatOutliveThem) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        ball = physics3d.newSphere(0.5)
        body = world:addBody({shape = ball})
        body.data = 'kept'
        body:destroy()
        otherPlace = nodes.newWorld()
        other = physics3d.world(otherPlace)
        stranger = other:addBody({shape = ball})
        other:destroy()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:addBody({}) end) return message:match('A 3D.*')"), "A 3D body needs the option \"shape\", such as \"physics3d.newBox({1, 1, 1})\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:addBody({shape = ball, spin = 1}) end) return message:match('Unknown.*')"), "Unknown option \"spin\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:addBody({shape = ball, type = 'flying'}) end) return tostring(message:find('flying') ~= nil)"), "true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:addBody({shape = physics3d.newPlane({0, 1, 0}, 0)}) end) return message:match('A dynamic.*')"), "A dynamic 3D body needs a shape with a volume, and a plane has none. Make the body static or kinematic, or give it a convex hull or a compound of convex shapes.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return body.position end) return tostring(body.valid) .. ' ' .. message:match('The 3D.*')"), "false The 3D physics body was destroyed.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return stranger.mass end) return message:match('The 3D.*')"), "The 3D physics world of the body was destroyed.");
}

TEST(Physics3DTest, FiltersCollisionsByTheCategoriesOfHaylenJson) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Layers", "identifier": "com.haylen.app.layers", "physics3d": {"categories": ["ground", "player", "ghost"]}})"}});
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        crate = physics3d.newBox({1, 1, 1})
        world:addBody({type = 'static', shape = physics3d.newBox({40, 1, 40}), position = {0, -0.5, 0}, category = 'ground'})
        hero = world:addBody({shape = crate, position = {-3, 1, 0}, category = 'player', mask = {'ground', 'player'}})
        ghost = world:addBody({shape = crate, position = {3, 1, 0}, category = 'ghost', mask = 'player'})
        for i = 1, 90 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%s %s %d %d %d', tostring(hero.y > 0.4), tostring(ghost.y < -1), hero.category, hero.mask, physics3d.category('ghost'))"), "true true 2 3 4");
    EXPECT_EQ(fixture.lua("return table.concat(physics3d.categories(), ',')"), "ground,player,ghost");
    EXPECT_EQ(fixture.lua("hero.group = -2 hero.mask = 0xFFFFFFFF return hero.group .. ' ' .. hero.mask"), "-2 4294967295");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() hero.category = 'water' end) return message:match('No 3D.*')"), "No 3D collision category is named \"water\". The categories of \"physics3d.categories\" in \"haylen.json\" are \"ground\", \"player\", \"ghost\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() hero.mask = -1 end) return message:match('The option.*')"), "The option \"mask\" of a 3D body takes the names of categories or whole numbers of 32 bits.");
}

TEST(Physics3DTest, HoldsBodiesWithJointsAndReportsEachBreakOnce) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place, {sleepEnabled = false})
        crate = physics3d.newBox({1, 1, 1})
        lamp = world:addBody({shape = crate, position = {0, -1, 0}})
        cord = world:addJoint('fixed', lamp, nil, {point = {0, -0.5, 0}, breakForce = 2 * lamp.mass * m.standardGravity})
        breaks = {}
        world:on('jointBreak', function(joint, info)
            breaks[#breaks + 1] = string.format('%s %s %s %s', tostring(joint == cord), tostring(info.first == lamp), tostring(info.second), tostring(info.force > 0))
        end)
        for i = 1, 20 do world:step(1 / 60) end
        before = #breaks
        lamp:applyForce({0, -4 * lamp.mass * m.standardGravity, 0})
        for i = 1, 20 do world:step(1 / 60) end
        door = world:addBody({shape = physics3d.newBox({2, 0.2, 0.2}), position = {1, 3, 0}})
        hinge = world:addJoint('hinge', door, nil, {point = {0, 3, 0}, lower = -0.5, upper = 0.5, motor = {state = 'velocity', targetVelocity = 1, maxTorque = 50}, limitSpring = {frequency = 20, damping = 1}})
        for i = 1, 60 do world:step(1 / 60) end
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return before .. ' ' .. #breaks .. ' ' .. breaks[1] .. ' ' .. tostring(cord.valid)"), "0 1 true true nil true false");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.1f %.1f %s %.0f', hinge.type, tostring(hinge.first == door), hinge.lower, hinge.upper, hinge.motor.state, hinge.limitSpring.frequency)"), "hinge true -0.5 0.5 velocity 20");
    EXPECT_EQ(fixture.lua("return tostring(math.abs(hinge.angle) <= 0.55) .. ' ' .. tostring(hinge.second)"), "true nil");
    EXPECT_EQ(fixture.lua("hinge:setLimits(-1, 1) hinge.motor = {state = 'off'} hinge.breakTorque = 1000 return hinge.upper .. ' ' .. hinge.motor.state .. ' ' .. hinge.breakTorque"), "1.0 off 1000.0");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return hinge.ratio end) return message:match('Only.*')"), "Only the joints \"gear\", \"rackAndPinion\", \"pulley\" have a ratio, and this joint is \"hinge\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:addJoint('hinge', door, nil, {spin = 1}) end) return message:match('Unknown.*')"), "Unknown option \"spin\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:on('jointBroke', function() end) end) return message:match('The 3D.*')"), "The 3D physics world has no event \"jointBroke\". Its events are \"contactBegin\", \"contactPersist\", \"contactEnd\", \"hit\", \"sensorBegin\", \"sensorEnd\", \"bodyWake\", \"bodySleep\", \"jointBreak\" and \"destroyed\".");
}

TEST(Physics3DTest, MakesSixDofPathAndGearJointsFromTables) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        m = require('haylen.math')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        crate = physics3d.newBox({1, 1, 1})
        base = world:addBody({type = 'static', shape = crate, position = {0, -5, 0}})
        slider = world:addBody({shape = crate})
        six = world:addJoint('sixDof', slider, nil, {axis = {1, 0, 0}, normal = {0, 1, 0}, axes = {x = {mode = 'limited', lower = -1, upper = 1}, y = {mode = 'fixed'}, z = {mode = 'fixed'}, rotationX = {mode = 'fixed'}, rotationY = {mode = 'fixed'}, rotationZ = {mode = 'fixed'}}})
        cart = world:addBody({shape = crate, position = {0, 10, 0}})
        rail = world:addJoint('path', base, cart, {path = m.spline3d({m.vec3(0, 10, 0), m.vec3(5, 10, 0)}), pathRotation = 'free', motor = {state = 'position', targetPosition = 0.5}})
        for i = 1, 120 do world:step(1 / 60) end
        six:setAxis('x', {mode = 'free', motor = {state = 'velocity', targetVelocity = 2}})
        for i = 1, 30 do world:step(1 / 60) end
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.1f %s', six.type, six:axis('x').mode, slider.linearVelocity.x, six:axis('y').mode)"), "sixDof free 2.0 fixed");
    EXPECT_EQ(fixture.lua("return string.format('%s %.1f %.1f', rail.type, rail.fraction, cart.x)"), "path 0.5 2.5");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() world:addJoint('sixDof', slider, nil, {axes = {w = {}}}) end) return message:match('The axes.*')"), "The axes of a 3D joint are \"x\", \"y\", \"z\", \"rotationX\", \"rotationY\" and \"rotationZ\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() six:setAxis('rotationX', {motor = {state = 'position', targetPosition = 1}}) end) return message:match('The motor.*')"), "The motor of a turning axis of a six degrees of freedom 3D joint takes no target position. Set the target rotation of the joint, which its motors of position drive toward.");
}

TEST(Physics3DTest, SavesAStateInMemoryAndStepsFromItToTheSameHash) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        places = {}
        function build()
            local place = nodes.newWorld()
            places[#places + 1] = place
            local made = physics3d.world(place)
            made:addBody({type = 'static', shape = physics3d.newBox({20, 1, 20}), position = {0, -0.5, 0}})
            made:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 4, 0}})
            return made
        end
        world = build()
        for i = 1, 20 do world:step(1 / 60) end
        state = world:save()
        reused = world:save(state)
        for i = 1, 40 do world:step(1 / 60) end
        ahead = world:stateHash()
        world:restore(state)
        for i = 1, 40 do world:step(1 / 60) end
        twin = build()
        twin:restore(state)
        for i = 1, 40 do twin:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return type(state) .. ' ' .. tostring(reused == state) .. ' ' .. tostring(world:stateHash() == ahead) .. ' ' .. tostring(twin:stateHash() == ahead)"), "userdata true true true");
    EXPECT_EQ(fixture.lua("world:addBody({shape = physics3d.newSphere(0.5)}) local ok, message = pcall(world.restore, world, state) return message:match('The state.*')"), "The state of the 3D physics world was saved from a world that holds other bodies, soft bodies or joints, or other characters, vehicles, boats, articulations, ragdolls, chains, grabbers or force fields. Restore it into a world that holds the same ones, made in the same order.");
    EXPECT_EQ(fixture.lua("return tostring((pcall(world.restore, world, 'bytes')))"), "false");
}

TEST(Physics3DTest, JoinsTheSnapshotsAsAPartThatRollsBackItsSteps) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        snapshots = require('haylen.snapshots')
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({20, 1, 20}), position = {0, -0.5, 0}})
        crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 4, 0}, mass = 1})
        snapshots.add('physics3d', world)
        for step = 0, 19 do snapshots.save(step) world:step(1 / 60) end
        first = snapshots.hash(15)
        ahead = world:stateHash()
        snapshots.restore(10)
        for step = 10, 19 do snapshots.save(step) world:step(1 / 60) end
        replayed = world:stateHash()
        snapshots.restore(10)
        crate:applyImpulse({3, 0, 0})
        for step = 10, 19 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(snapshots.hash(15) == first) .. ' ' .. tostring(replayed == ahead) .. ' ' .. tostring(world:stateHash() ~= ahead) .. ' ' .. tostring(crate.position.x > 0.1)"), "true true true true");
}

TEST(Physics3DTest, RestoresAPortableStateFromBytesIntoAWorldBuiltInTheSameOrder) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        places = {}
        function build()
            local place = nodes.newWorld()
            places[#places + 1] = place
            local made = physics3d.world(place)
            made:addBody({type = 'static', shape = physics3d.newBox({20, 1, 20}), position = {0, -0.5, 0}})
            crate = made:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 4, 0}})
            door = made:addBody({shape = physics3d.newBox({1, 2, 0.1}), position = {3, 1, 0}})
            hinge = made:addJoint('hinge', door, nil, {point = {2.5, 1, 0}, axis = {0, 1, 0}, normal = {1, 0, 0}})
            return made
        end
        world = build()
        for i = 1, 20 do world:step(1 / 60) end
        hinge.motor = {state = 'velocity', targetVelocity = 1.5}
        crate.friction = 0.8
        bytes = world:encode()
        height = crate.position.y
        twin = build()
        twin:decode(bytes)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return type(bytes) .. ' ' .. tostring(#twin:encode() == #bytes)"), "string true");
    EXPECT_EQ(fixture.lua("return string.format('%s %.1f %s %.1f', tostring(crate.position.y == height), crate.friction, hinge.motor.state, hinge.motor.targetVelocity)"), "true 0.8 velocity 1.5");
    EXPECT_EQ(fixture.lua("twin:addBody({shape = physics3d.newSphere(0.5)}) local ok, message = pcall(twin.decode, twin, bytes) return message:match('The portable.*')"), "The portable state holds other bodies or joints than this 3D world. Restore it into a world that holds the same bodies and joints, made in the same order, such as a world that loads the same level and adds the same objects.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.decode, world, 'bytes') return message:match('The portable.*')"), "The portable state of a 3D world is damaged or was not made by this version of Haylen.");
}

} // namespace haylen::lua::physics3d
