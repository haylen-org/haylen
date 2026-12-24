#include <gtest/gtest.h>
#include <lua.hpp>

#include <chrono>
#include <optional>
#include <string>

#include "3d/navigation/FloorWorld.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/lua/3d/RayWorlds3D.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Userdata.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::navigation3d {

// Bakes and walks navigation meshes and volumes and searches graphs of waypoints from Lua on the headless engine: paths and filters by area names, obstacles and links that rebuild tiles, bytes, assets, crowds read and steered in float buffers, and paths that fly and swim through volumes.
class Navigation3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            navigation3d = require('haylen.navigation3d')
            collections = require('haylen.collections')
            function floor(geometry, side, area)
                local h = side / 2
                geometry:addMesh({m.vec3(-h, 0, -h), m.vec3(-h, 0, h), m.vec3(h, 0, h), m.vec3(h, 0, -h)}, {1, 2, 3, 1, 3, 4}, {area = area})
            end
            function wall(geometry, center, half)
                geometry:addBox(m.obb3d(center, nil, half))
            end
            room = navigation3d.newSourceGeometry()
            floor(room, 30)
            wall(room, m.vec3(0, 1.5, -8), m.vec3(0.25, 1.5, 7))
            wall(room, m.vec3(0, 1.5, 8), m.vec3(0.25, 1.5, 7))
            settings = {tileSize = 12, agentRadius = 0.4}
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs an asynchronous call in a task and waits until it stores its result in the global `done`.
    void await(const std::string& call) {
        fixture.runLua("done = nil require('async').spawn(function() done = {" + call + ":await()} end)");
        ASSERT_TRUE(fixture.frameUntil([this] { return lua("return done ~= nil") == "true"; }, std::chrono::seconds(10)));
    }

    test::LuaFixture fixture;
};

TEST_F(Navigation3DTest, BakesAGeometryAndFindsThePathThroughTheDoor) {
    fixture.runLua("mesh = navigation3d.buildNavMesh(room, settings)");

    EXPECT_EQ(lua("local path = mesh:findPath({-10, 0, 8}, {10, 0, 8}) return path.status .. ' ' .. tostring(#path.points >= 3) .. ' ' .. tostring(#path.links == #path.points)"), "complete true true");
    EXPECT_EQ(lua("local path = mesh:findPath({-10, 0, 8}, {10, 0, 80}) return path.status .. ' ' .. #path.points"), "outside 0");
    EXPECT_EQ(lua("local near = mesh:findNearest({5, 0.5, 5}) return near.area .. ' ' .. tostring(near.polygon > 0)"), "ground true");
    EXPECT_EQ(lua("local hit = mesh:raycast({-10, 0, 8}, {10, 0, 8}) return tostring(hit.distance < 20) .. ' ' .. tostring(hit.normal.x < -0.99) .. ' ' .. tostring(hit.polygon > 0) .. ' ' .. tostring(mesh:raycast({-10, 0, 0}, {-5, 0, 0}))"), "true true true nil");
    EXPECT_EQ(lua("return mesh.areas[1] .. ' ' .. mesh.settings.tileSize .. ' ' .. mesh.settings.partition .. ' ' .. tostring(mesh.tileCount > 0) .. ' ' .. tostring(mesh.upToDate)"), "ground 12.0 watershed true true");
    EXPECT_EQ(lua("local wall = mesh:findDistanceToWall({-2, 0, 8}, 5) return tostring(wall.distance < 2)"), "true");
    EXPECT_EQ(lua("local triangles = mesh:triangles() return tostring(#triangles > 0) .. ' ' .. #triangles % 9"), "true 0");
}

TEST_F(Navigation3DTest, ReadsBackWhatItsGeometryHolds) {
    fixture.runLua("shape = navigation3d.newSourceGeometry() floor(shape, 4, 'grass') shape:addVolume({{0, 5, 0}, {1, 5, 0}, {0, 5, 1}}, -1, 2, {area = 'none'}) shape:addLink({0, 0, 0}, {1, 1, 0}, {kind = 'ladder'})");

    EXPECT_EQ(lua("local volume = shape:volumes()[1] return shape.vertexCount .. ' ' .. #shape:triangles() .. ' ' .. table.concat(shape:triangleAreas(), ',') .. ' ' .. #volume.outline .. ' ' .. volume.outline[2].y .. ' ' .. volume.area .. ' ' .. shape:links()[1].kind"), "4 6 grass,grass 3 -1.0 none ladder");
    EXPECT_NE(lua("shape:readVertices(require('haylen.collections').newFloatBuffer(3))").find("The vertices of the geometry take 12 floats, three for each vertex, and the values hold 3."), std::string::npos);
}

TEST_F(Navigation3DTest, AnswersWithClearSentencesForWrongOptionsAndAreas) {
    fixture.runLua("mesh = navigation3d.buildNavMesh(room, settings)");

    EXPECT_NE(lua("navigation3d.buildNavMesh(room, {tileSize = 9.6, agentRadio = 1})").find("Unknown option \"agentRadio\"."), std::string::npos);
    EXPECT_NE(lua("navigation3d.buildNavMesh(room, {partition = 'grid'})").find("unknown value 'grid'"), std::string::npos);
    EXPECT_NE(lua("room:addLink({0, 0, 0}, {1, 0, 0}, {kind = 'swim'})").find("unknown value 'swim'"), std::string::npos);
    EXPECT_NE(lua("navigation3d.buildNavMesh(room, {agentMaxSlope = 3})").find("The setting \"agentMaxSlope\" of a navigation mesh must be an angle in radians"), std::string::npos);
    EXPECT_NE(lua("mesh:newFilter({costs = {lava = 3}})").find("The navigation mesh has no area \"lava\". Name it in the geometry that the mesh bakes from."), std::string::npos);
    EXPECT_NE(lua("mesh:addObstacle({shape = 'box', position = {0, 0, 0}})").find("This navigation mesh was baked without obstacles."), std::string::npos);
    EXPECT_NE(lua("navigation3d.buildNavMesh(navigation3d.newSourceGeometry())").find("The geometry of a navigation mesh holds no triangles, so there is nothing to bake."), std::string::npos);
    EXPECT_NE(lua("navigation3d.decodeNavMesh('HNAV', 'levels/cave.navmesh')").find("The navigation mesh \"levels/cave.navmesh\" is damaged or was not made by this version of Haylen."), std::string::npos);
}

TEST_F(Navigation3DTest, WeighsAndSkipsAreasByTheirNames) {
    // clang-format off
    fixture.runLua(R"(
        field = navigation3d.newSourceGeometry()
        floor(field, 30, 'grass')
        field:addVolume({m.vec3(-15, 0, 6), m.vec3(-15, 0, 9), m.vec3(15, 0, 9), m.vec3(15, 0, 6)}, -1, 1, {area = 'road'})
        mesh = navigation3d.buildNavMesh(field, settings)
        slow = mesh:newFilter({costs = {grass = 10}})
        noRoad = mesh:newFilter({excluded = {'road'}})
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(field.areas, ' ') .. ' ' .. mesh:area('road') .. ' ' .. slow:cost('grass') .. ' ' .. tostring(noRoad:excluded('road'))"), "ground grass road 3 10.0 true");
    EXPECT_EQ(lua("return tostring(mesh:findPath({-12, 0, 0}, {12, 0, 0}, {filter = slow}).length > 28)"), "true");

    // A crowd gives every agent that walks with a filter another one at once, also once two filters became one.
    fixture.runLua("crowd = navigation3d.newCrowd(mesh, {maxAgents = 2}) walker = crowd:addAgent({position = {-10, 0, 0}, filter = slow}) other = crowd:addAgent({position = {10, 0, 0}, filter = noRoad}) crowd:setFilter(slow, noRoad) crowd:setFilter(noRoad, slow) crowd:setFilter(nil, noRoad) crowd:setFilter(nil, slow)");
    EXPECT_EQ(lua("return crowd:agentOptions(walker).filter:cost('grass') .. ' ' .. crowd:agentOptions(other).filter:cost('grass')"), "10.0 10.0");
    EXPECT_NE(lua("crowd:setFilter(noRoad, slow)").find("No agent of the crowd walks with this filter."), std::string::npos);
    EXPECT_EQ(lua("return tostring(mesh:findNearest({0, 0, 7.5}, {filter = noRoad, searchExtents = {0.5, 1, 0.5}}))"), "nil");
}

TEST_F(Navigation3DTest, PicksRandomPointsFromASeedOrAGenerator) {
    fixture.runLua("mesh = navigation3d.buildNavMesh(room, settings)");

    EXPECT_EQ(lua("return tostring(mesh:findRandomPoint({seed = 5}).position) == tostring(mesh:findRandomPoint({seed = 5}).position)"), "true");
    EXPECT_EQ(lua("local random = m.random(3) local a = mesh:findRandomPoint({random = random}) local b = mesh:findRandomPoint({random = random}) return tostring(tostring(a.position) ~= tostring(b.position))"), "true");
    EXPECT_EQ(lua("local near = mesh:findRandomPointAround({-6, 0, 0}, 2, {seed = 1}) return tostring((near.position - m.vec3(-6, near.position.y, 0)):length() <= 2.001)"), "true");
}

TEST_F(Navigation3DTest, CarvesObstaclesAndAddsLinksThatRebuildTiles) {
    // clang-format off
    fixture.runLua(R"(
        carved = navigation3d.buildNavMesh(room, {tileSize = 12, agentRadius = 0.4, obstacles = true})
        crate = carved:addObstacle({shape = 'box', position = {0, 0.5, 0}, halfExtents = {0.8, 0.5, 1.2}})
    )");
    // clang-format on
    await("carved:updatedAsync()");

    EXPECT_EQ(lua("return carved:findPath({-10, 0, 0}, {10, 0, 0}).status .. ' ' .. carved:obstacle(crate).shape .. ' ' .. carved.obstacleCount"), "partial box 1");
    EXPECT_EQ(lua("return tostring(carved:removeObstacle(crate)) .. ' ' .. tostring(carved:removeObstacle(crate))"), "true false");
    await("carved:updatedAsync()");
    EXPECT_EQ(lua("return carved:findPath({-10, 0, 0}, {10, 0, 0}).status"), "complete");

    fixture.runLua("ladder = carved:addLink({-1, 0, -10}, {1, 0, -10}, {kind = 'ladder', bidirectional = false})");
    await("carved:updatedAsync()");
    EXPECT_EQ(lua("local link = carved:link(ladder) return link.kind .. ' ' .. tostring(link.bidirectional) .. ' ' .. carved.linkCount"), "ladder false 1");
}

TEST_F(Navigation3DTest, RebuildsTheTilesOfAChangedGeometryInTheBackground) {
    // clang-format off
    fixture.runLua(R"(
        mesh = navigation3d.buildNavMesh(room, settings)
        open = navigation3d.newSourceGeometry()
        floor(open, 30)
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(mesh:findPath({-10, 0, 8}, {10, 0, 8}).length > 20.5)"), "true");

    await("mesh:rebuildAsync(open, m.box3d({-1, -1, -15}, {1, 3, 15}))");
    EXPECT_EQ(lua("return tostring(done[1]) .. ' ' .. string.format('%.1f', mesh:findPath({-10, 0, 8}, {10, 0, 8}).length)"), "true 20.0");
}

TEST_F(Navigation3DTest, SettlesTheRebuildOfAMeshThatTheAppLetGo) {
    fixture.runLua("dropped = navigation3d.buildNavMesh(room, settings):rebuildAsync(room, m.box3d({-1, -1, -15}, {1, 3, 15})) collectgarbage() collectgarbage()");

    await("dropped");
    EXPECT_EQ(lua("return tostring(done[1])"), "true");
}

TEST_F(Navigation3DTest, WritesBytesThatDecodeIntoTheSameMesh) {
    fixture.runLua("mesh = navigation3d.buildNavMesh(room, settings) bytes = mesh:encode() copy = navigation3d.decodeNavMesh(bytes, 'room.navmesh')");

    EXPECT_EQ(lua("return tostring(copy:encode() == bytes) .. ' ' .. tostring(copy.polygonCount == mesh.polygonCount)"), "true true");
    EXPECT_EQ(lua("return tostring(mesh.capabilities.walls and navigation3d.capabilities().crowds and navigation3d.capabilities('recast').files)"), "true");
}

TEST_F(Navigation3DTest, BakesInTheBackground) {
    await("navigation3d.buildNavMeshAsync(room, settings)");

    EXPECT_EQ(lua("return tostring(done[1].tileCount > 0) .. ' ' .. done[1]:findPath({-10, 0, 8}, {10, 0, 8}).status"), "true complete");
}

TEST_F(Navigation3DTest, StepsACrowdAndReadsEveryAgentInOneCall) {
    // clang-format off
    fixture.runLua(R"(
        mesh = navigation3d.buildNavMesh(room, settings)
        crowd = navigation3d.newCrowd(mesh, {maxAgents = 8})
        for index = 1, 6 do
            crowd:addAgent({position = {-10, 0, -12 + index * 3}, radius = 0.4, maxSpeed = 4})
        end
        targets = collections.newFloatBuffer(6 * 3)
        for index = 1, 6 do
            targets:set(index * 3 - 2, {10, 0, -12 + index * 3})
        end
        crowd:setTargets(targets)
        positions = collections.newFloatBuffer(6 * 3)
        for frame = 1, 200 do crowd:step(0.1) end
        crowd:readPositions(positions)
    )");
    // clang-format on

    EXPECT_EQ(lua("return crowd.count .. ' ' .. #crowd.agents"), "6 6");
    EXPECT_EQ(lua("local arrived = 0 for index = 1, 6 do if math.abs(positions[index * 3 - 2] - 10) < 1 then arrived = arrived + 1 end end return arrived"), "6");
    EXPECT_EQ(lua("local id = crowd.agents[1] return crowd:state(id) .. ' ' .. tostring(crowd:partial(id)) .. ' ' .. crowd:target(id).x .. ' ' .. crowd:target(id).z"), "walking false 10.0 -9.0");
    EXPECT_NE(lua("crowd:addAgent({position = {0, 0, 0}, speed = 3})").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(lua("crowd:readPositions(collections.newFloatBuffer(3))").find("The positions of 6 agents need 18 numbers, but there is room for 3."), std::string::npos);

    // Only the values that the table names change.
    EXPECT_EQ(lua("local id = crowd.agents[1] local before = crowd:agentOptions(id) crowd:setAgent(id, {maxSpeed = 2, avoidance = 'low'}) local after = crowd:agentOptions(id) return after.maxSpeed .. ' ' .. after.avoidance .. ' ' .. tostring(after.radius == before.radius) .. ' ' .. tostring(crowd:target(id) ~= nil)"), "2.0 low true true");
    EXPECT_NE(lua("crowd:setAgent(crowd.agents[1], {position = {0, 0, 0}})").find("Unknown option \"position\"."), std::string::npos);
}

// A plugin that hands a script the crowd it received gives it the same crowd, with the names of the areas for the filters of its agents.
TEST_F(Navigation3DTest, TakesACrowdBackFromAPlugin) {
    fixture.runLua("mesh = navigation3d.buildNavMesh(room, settings) crowd = navigation3d.newCrowd(mesh) guard = crowd:addAgent({position = {-10, 0, 8}})");
    lua_State* state = fixture.lua();
    lua_getglobal(state, "crowd");
    const std::optional<HaylenInstance> handed = RegisteredObjects::read(state, -1);
    ASSERT_TRUE(handed.has_value());
    RegisteredObjects::push(state, *handed);
    lua_setglobal(state, "returned");
    lua_pop(state, 1);

    EXPECT_EQ(lua("return tostring(returned == crowd) .. ' ' .. returned.count .. ' ' .. returned:agentOptions(guard).filter:cost('ground')"), "true 1 1.0");
}

// An agent that left its crowd is gone by its id, which no later agent takes, and every call that names it says so.
TEST_F(Navigation3DTest, RefusesTheAgentsThatLeftACrowd) {
    // clang-format off
    fixture.runLua(R"(
        crowd = navigation3d.newCrowd(navigation3d.buildNavMesh(room, settings), {maxAgents = 2})
        gone = crowd:addAgent({position = {-10, 0, -8}})
        kept = crowd:addAgent({position = {-10, 0, 8}})
        removed = tostring(crowd:removeAgent(gone)) .. ' ' .. tostring(crowd:removeAgent(gone))
        later = crowd:addAgent({position = {-10, 0, -8}})
        crowd:step(0.1)
        refused = 0
        for _, call in ipairs({'position', 'velocity', 'state', 'partial', 'target', 'clearTarget', 'completeLink'}) do
            local ok, message = pcall(crowd[call], crowd, gone)
            if not ok and message:find('The crowd has no agent ' .. gone .. '.', 1, true) then refused = refused + 1 end
        end
    )");
    // clang-format on

    EXPECT_EQ(lua("return removed .. ' ' .. tostring(crowd:hasAgent(gone)) .. ' ' .. tostring(crowd:hasAgent(kept)) .. ' ' .. tostring(later ~= gone) .. ' ' .. crowd.count"), "true false false true true 2");
    EXPECT_EQ(lua("return refused"), "7");
    EXPECT_NE(lua("crowd:setTarget(gone, {10, 0, 8})").find("The crowd has no agent"), std::string::npos);
}

// The components of a world of nodes walk and carve the mesh that a script gave it, and an agent tells its arrival to a listener that may remove it.
TEST_F(Navigation3DTest, WalksAndCarvesTheMeshOfAWorldWithComponentsOfNodes) {
    // clang-format off
    fixture.runLua(R"(
        nodes3d = require('haylen.nodes3d')
        world = require('haylen.nodes').newWorld()
        settings.obstacles = true
        room:addVolume({m.vec3(-14, 0, 10), m.vec3(-14, 0, 14), m.vec3(-10, 0, 14), m.vec3(-10, 0, 10)}, -1, 1, {area = 'lava'})
        mesh = navigation3d.buildNavMesh(room, settings)
        crowd = navigation3d.setMesh(world, mesh, {maxAgents = 8})
        tree = nodes3d.tree(world)
        crate = tree:add({position = m.vec3(-5, 0.5, 0)})
        crate:addComponent('obstacle3d', {shape = 'box', halfExtents = m.vec3(1, 0.5, 2)})
    )");
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return mesh.upToDate") == "true"; }, std::chrono::seconds(20)));
    fixture.runLua(R"(
        guard = tree:add({name = 'guard', position = m.vec3(-10, 0, 0)})
        component = guard:addComponent('agent3d', {radius = 0.4, maxSpeed = 5})
        agent = navigation3d.agent(component)
        agent.filter = mesh:newFilter({excluded = {'lava'}})
        agent:on('arrive', function(event) arrival = event guard:destroy() end)
        sent = agent:walkTo(m.vec3(10, 0, 0))
    )");
    // clang-format on

    fixture.frames(5);
    EXPECT_EQ(lua("return tostring(sent) .. ' ' .. tostring(agent.crowd == crowd) .. ' ' .. tostring(agent.mesh == mesh) .. ' ' .. tostring(navigation3d.crowd(world) == crowd) .. ' ' .. agent.state .. ' ' .. agent.target.x .. ' ' .. #crowd.agents .. ' ' .. tostring(agent.filter:excluded('lava'))"), "true true true true walking 10.0 1 true");
    EXPECT_EQ(lua("return #mesh:findPath({-10, 0, 0}, {10, 0, 0}).points > 2"), "true");
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return arrival ~= nil") == "true"; }, std::chrono::seconds(20)));
    EXPECT_EQ(lua("return tostring(math.abs(arrival.position.x - 10) < 0.2) .. ' ' .. tostring(arrival.partial) .. ' ' .. crowd.count"), "true false 0");
    EXPECT_NE(lua("navigation3d.agent(crate:component('obstacle3d'))").find("An agent needs a component of the type \"agent3d\"."), std::string::npos);
    EXPECT_EQ(lua("navigation3d.setMesh(world, mesh, {name = 'far', origin = m.dvec3(100000, 0, 50)}) local origin = navigation3d.meshOrigin(world, 'far') return origin.x .. ' ' .. origin.z .. ' ' .. tostring(navigation3d.meshOrigin(world, 'none'))"), "100000.0 50.0 nil");
    EXPECT_EQ(lua("navigation3d.setMesh(world, nil) return tostring(navigation3d.mesh(world))"), "nil");
}

// Agents of a crowd cross the links of their mesh by their kind, the crowd lists each entry of a step, and a manual crossing waits until the app lets it go.
TEST_F(Navigation3DTest, CrossesLinksAndListsEachEntryOfAStep) {
    // clang-format off
    fixture.runLua(R"(
        split = navigation3d.newSourceGeometry()
        split:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-20, 0, -20}, spacing = 40})
        wall(split, m.vec3(0, 1.5, 0), m.vec3(0.25, 1.5, 20))
        split:addLink({-1, 0, -10}, {1, 0, -10}, {kind = 'teleport'})
        split:addLink({-1, 0, 10}, {1, 0, 10}, {kind = 'jump'})
        crowd = navigation3d.newCrowd(navigation3d.buildNavMesh(split, settings))
        teleporting = crowd:addAgent({position = {-6, 0, -10}})
        waiting = crowd:addAgent({position = {-6, 0, 10}, linkTraversal = 'manual'})
        crowd:setTarget(teleporting, {6, 0, -10})
        crowd:setTarget(waiting, {6, 0, 10})
        entries = {}
        for step = 1, 100 do
            crowd:step(0.1)
            for _, entry in ipairs(crowd:linkEntries()) do entries[entry.kind] = entry end
        end
    )");
    // clang-format on

    EXPECT_EQ(lua("local jump, teleport = entries.jump, entries.teleport return tostring(teleport.agent == teleporting) .. ' ' .. tostring(jump.agent == waiting) .. ' ' .. tostring(jump.start.x < 0 and jump['end'].x > 0) .. ' ' .. tostring(jump.link ~= teleport.link)"), "true true true true");
    EXPECT_EQ(lua("return tostring(crowd:position(teleporting).x > 5) .. ' ' .. crowd:state(waiting) .. ' ' .. tostring(crowd:position(waiting).x < 0)"), "true onLink true");
    EXPECT_EQ(lua("return tostring(crowd:completeLink(teleporting)) .. ' ' .. tostring(crowd:completeLink(waiting))"), "false true");
    EXPECT_EQ(lua("for step = 1, 60 do crowd:step(0.1) end return tostring(crowd:position(waiting).x > 5)"), "true");
}

// A pillar of the geometry stands in the way of the paths beside it, and a cylinder without a radius is refused.
TEST_F(Navigation3DTest, BakesThePillarsOfItsGeometry) {
    fixture.runLua("hall = navigation3d.newSourceGeometry() floor(hall, 30) before = hall.vertexCount hall:addCylinder({-6, 0, 0}, {-6, 3, 0}, 1) mesh = navigation3d.buildNavMesh(hall, settings)");

    EXPECT_EQ(lua("return tostring(hall.vertexCount > before) .. ' ' .. tostring(mesh:findPath({-10, 0, 0}, {-2, 0, 0}).length > 8.5)"), "true true");
    EXPECT_NE(lua("hall:addCylinder({0, 0, 0}, {0, 3, 0}, 0)").find("The radius of a cylinder of the geometry of a navigation mesh must be a finite number above zero."), std::string::npos);
    EXPECT_NE(lua("hall:addHeightfield({0, 0, 0}, 2, 2)").find("A heightfield of 2 columns and 2 rows needs 4 heights, but it holds 3."), std::string::npos);
}

// A steering agent of 3D turns toward and away from points in meters and wanders the same way for the same seed.
TEST_F(Navigation3DTest, SteersAnAgentThroughSpace) {
    fixture.runLua("agent = navigation3d.newAgent({position = {0, 0, 0}, maxSpeed = 10, seed = 3}) twin = navigation3d.newAgent({position = {0, 0, 0}, maxSpeed = 10, seed = 3})");

    EXPECT_EQ(lua("return agent:seek({0, 0, -20}).z .. ' ' .. agent:flee({0, 0, 5}).z .. ' ' .. agent:arrive({0, 0, -5}, 10).z"), "-10.0 -10.0 -5.0");
    EXPECT_EQ(lua("local a, b = agent:wander(0.1), twin:wander(0.1) return tostring(a.x == b.x and a.y == b.y and a.z == b.z)"), "true");
    EXPECT_EQ(lua("agent:apply({0, 4, 0}, 1) return agent.velocity.y .. ' ' .. agent.maxSpeed"), "4.0 10.0");
    EXPECT_NE(lua("navigation3d.newAgent({speed = 3})").find("Unknown option \"speed\"."), std::string::npos);
}

// The meshes, volumes and crowds of Lua draw in the views of 3D under the drawing `navigation3d` while they live.
TEST_F(Navigation3DTest, DrawsItsMeshesVolumesAndCrowdsWhileTheDrawingIsOn) {
    fixture.runLua("mesh = navigation3d.buildNavMesh(room, settings) crowd = navigation3d.newCrowd(mesh, {maxAgents = 2}) crowd:addAgent({position = {-10, 0, 0}}) require('haylen.debug').setDrawing('navigation3d', true)");
    fixture.runLua("volume = navigation3d.buildVolume(room, {cellSize = 1, bounds = m.box3d({-20, 0, -20}, {20, 4, 20})})");
    haylen::debug::DebugPlugin& debugging = fixture.engine().getService<haylen::debug::DebugPlugin>();
    haylen::graphics3d::DebugDraw3D draw;
    draw.begin(haylen::math::Vec3::right(), haylen::math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_GT(draw.getLines().size(), 0U);
    EXPECT_EQ(draw.getLabels().size(), 1U);

    fixture.runLua("mesh = nil crowd = nil volume = nil collectgarbage() collectgarbage()");
    draw.begin(haylen::math::Vec3::right(), haylen::math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_TRUE(draw.getLines().empty());
}

TEST_F(Navigation3DTest, FliesOverWallsAndSwimsInWaterThroughAVolume) {
    // clang-format off
    fixture.runLua(R"(
        tank = navigation3d.newSourceGeometry()
        wall(tank, m.vec3(0, -0.5, 0), m.vec3(20, 0.5, 20))
        wall(tank, m.vec3(0, 6, 0), m.vec3(0.5, 6, 20))
        tank:addVolume({m.vec3(-20, 0, -20), m.vec3(-20, 0, 20), m.vec3(20, 0, 20), m.vec3(20, 0, -20)}, 0, 4, {area = 'water'})
        volume = navigation3d.buildVolume(tank, {cellSize = 0.5, agentRadius = 0.5, bounds = m.box3d({-20, 0, -20}, {20, 16, 20})})
        fish = volume:newFilter({excluded = {'open'}})
        bird = volume:newFilter({excluded = {'water'}})
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(volume.areas, ' ') .. ' ' .. volume.settings.cellSize .. ' ' .. tostring(volume.cellCount > 0) .. ' ' .. tostring(volume.bounds.max.y)"), "open water 0.5 true 16.0");
    EXPECT_EQ(lua("local path = volume:findPath({-10, 8, 0}, {10, 8, 0}, {filter = bird}) local top = 0 for _, point in ipairs(path.points) do top = math.max(top, point.y) end return path.status .. ' ' .. tostring(top >= 12.5)"), "complete true");
    EXPECT_EQ(lua("local path = volume:findPath({-10, 2, -10}, {-10, 2, 10}, {filter = fish}) local top = 0 for _, point in ipairs(path.points) do top = math.max(top, point.y) end return path.status .. ' ' .. #path.points .. ' ' .. tostring(top <= 4)"), "complete 2 true");
    EXPECT_EQ(lua("return volume:findPath({-10, 2, 0}, {10, 2, 0}, {filter = fish}).status"), "partial");
    EXPECT_EQ(lua("local near = volume:findNearest({-10, 3, 0}, {filter = bird}) return near.area .. ' ' .. tostring(near.position.y >= 4)"), "open true");
    EXPECT_EQ(lua("local hit = volume:raycast({-10, 8, 0}, {10, 8, 0}) return tostring(hit.distance < 20) .. ' ' .. tostring(hit.normal.x) .. ' ' .. tostring(volume:raycast({-10, 8, 0}, {-5, 8, 0}))"), "true -1.0 nil");
    EXPECT_EQ(lua("local cells = volume:cells() return volume:findPath({-10, 40, 0}, {10, 8, 0}).status .. ' ' .. tostring(#cells > 0) .. ' ' .. #cells % 7 .. ' ' .. volume:area('water')"), "outside true 0 2");
    EXPECT_EQ(lua("local path = volume:findPath({-10, 8, 0}, {10, 8, 0}, {filter = bird, smooth = false}) return tostring(#path.points > 3)"), "true");

    await("volume:findPathAsync({-10, 8, 0}, {10, 8, 0}, {filter = bird})");
    EXPECT_EQ(lua("return done[1].status .. ' ' .. tostring(#done[1].points == #volume:findPath({-10, 8, 0}, {10, 8, 0}, {filter = bird}).points)"), "complete true");
    await("navigation3d.buildVolumeAsync(tank, {cellSize = 0.5, bounds = m.box3d({-20, 0, -20}, {20, 16, 20})})");
    EXPECT_EQ(lua("return tostring(done[1].cellCount == volume.cellCount)"), "true");
}

TEST_F(Navigation3DTest, AnswersWithClearSentencesForWrongVolumes) {
    fixture.runLua("volume = navigation3d.buildVolume(room, {bounds = m.box3d({-15, 0, -15}, {15, 6, 15})})");

    EXPECT_NE(lua("navigation3d.buildVolume(room, {cellSize = 0.5, agentHeight = 2})").find("Unknown option \"agentHeight\"."), std::string::npos);
    EXPECT_NE(lua("navigation3d.buildVolume(room, {cellSize = 1000})").find("The setting \"cellSize\" of a navigation volume must be a number from 0.01 to 100 meters."), std::string::npos);
    EXPECT_NE(lua("navigation3d.buildVolume(navigation3d.newSourceGeometry())").find("A navigation volume fills the bounds of its geometry, which holds no triangles, so give it the setting \"bounds\"."), std::string::npos);
    EXPECT_NE(lua("volume:newFilter({costs = {lava = 3}})").find("The navigation volume has no area \"lava\". Name it in a volume of the geometry that it bakes from."), std::string::npos);
    EXPECT_NE(lua("volume:findPath({0, 1, 0}, {1, 1, 0}, {maxNodes = 0})").find("The option \"maxNodes\" of a query of a navigation volume must be at least 1."), std::string::npos);
    EXPECT_NE(lua("volume:findPath({0, 1, 0}, {1, 1, 0}, {smoothing = true})").find("Unknown option \"smoothing\"."), std::string::npos);
    EXPECT_NE(lua("volume:newFilter():cost('lava')").find("The filter has no area \"lava\", since the navigation mesh or volume it was made for has none."), std::string::npos);
}

TEST_F(Navigation3DTest, ThrowsATeleportArcThatLandsOnTheFloorOfAWorldAndOnTheMesh) {
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({40, 1, 40}), position = {0, -0.5, 0}})
        world:step(1 / 60)
        mesh = navigation3d.buildNavMesh(room, settings)
        arc = navigation3d.newTeleportArc({segments = 48})
        aim = m.ray3d({5, 1.5, 0}, {0, 0, -1})
    )");
    // clang-format on

    EXPECT_EQ(lua("local landed = arc:trace(aim, world) return string.format('%s %.1f %.2f %.1f %s', tostring(landed), arc.landing.y, arc.landing.z, arc.hit.normal.y, tostring(#arc.points > 2))"), "true 0.0 -4.42 1.0 true");
    EXPECT_EQ(lua("local landed = arc:trace(aim, world, {navMesh = mesh}) return string.format('%s %.0f', tostring(landed), arc.landing.x)"), "true 5");
    EXPECT_EQ(lua("arc.speed = 30 return tostring(arc:trace(aim, world, {navMesh = mesh})) .. ' ' .. tostring(arc.landing) .. ' ' .. tostring(arc.hit ~= nil)"), "false nil true");
    EXPECT_EQ(lua("arc.gravity = 0 arc.speed = 1 return tostring(arc:trace(aim, world)) .. ' ' .. tostring(arc.hit) .. ' ' .. #arc.points .. ' ' .. arc.segments"), "false nil 49 48");
    EXPECT_NE(lua("arc:trace(aim, mesh)").find("PhysicsWorld3D or RenderWorld3D expected"), std::string::npos);
    EXPECT_NE(lua("arc:trace(aim, world, {layers = 1})").find("Unknown option \"layers\"."), std::string::npos);
    EXPECT_NE(lua("arc.segments = 0").find("The \"segments\" of the arc of a teleport are from 1 to 256."), std::string::npos);
}

// The arc meets a world whose class a plugin added, with the options of its filter next to those of the arc.
TEST_F(Navigation3DTest, ThrowsATeleportArcIntoTheWorldOfAPlugin) {
    lua_State* L = fixture.lua();
    lua::ClassBuilder<FloorWorld>(L).install();
    lua::RayWorlds3D::add<FloorWorld, FloorWorld::Segments>(L);
    lua::Userdata::emplace<FloorWorld>(L, FloorWorld{.height = 0.5F});
    lua_setglobal(L, "world");
    fixture.runLua("arc = navigation3d.newTeleportArc() aim = m.ray3d({5, 1.5, 0}, {0, 0, -1})");

    EXPECT_EQ(lua("return tostring(arc:trace(aim, world)) .. string.format(' %.2f', arc.landing.y)"), "true 0.50");
    EXPECT_EQ(lua("return tostring(arc:trace(aim, world, {below = 1})) .. string.format(' %.2f', arc.landing.y)"), "true -0.50");
    EXPECT_NE(lua("arc:trace(aim, world, {mask = 1})").find("Unknown option \"mask\"."), std::string::npos);
    EXPECT_NE(lua("arc:trace(aim, 7)").find("PhysicsWorld3D, RenderWorld3D or test.FloorWorld expected"), std::string::npos);
}

// Every option of an arc that an app writes reads back as it was written.
TEST_F(Navigation3DTest, WritesTheOptionsOfATeleportArc) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local arc, kept, wrong = navigation3d.newTeleportArc(), {}, {}
        local values = {maxSeconds = 3.5, maxSlope = 0.5, meshDistance = 0.25}
        for name, value in pairs(values) do
            arc[name] = value
        end
        for name, value in pairs(values) do
            table.insert(arc[name] == value and kept or wrong, name)
        end
        return #kept .. ' ' .. table.concat(wrong, ' ')
    )"), "3 ");
    // clang-format on
}

// The bakes, rebuilds and searches that answer a promise give their call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST_F(Navigation3DTest, GivesUpBakesRebuildsAndSearchesWhenTheOwnerOrTheCancellationEndsFirst) {
    // clang-format off
    fixture.runLua(R"(
        mesh = navigation3d.buildNavMesh(room, settings)
        sky = navigation3d.newSourceGeometry()
        wall(sky, m.vec3(0, -0.5, 0), m.vec3(5, 0.5, 5))
        skySettings = {cellSize = 0.5, agentRadius = 0.5, bounds = m.box3d({-5, 0, -5}, {5, 4, 5})}
        volume = navigation3d.buildVolume(sky, skySettings)
        door = m.box3d({-1, -1, -15}, {1, 3, 15})
    )");
    test::GiveUpCheck check(fixture);
    fixture.runLua(R"(
        giveUp('navigation3d.buildNavMeshAsync', 'owner', navigation3d.buildNavMeshAsync(room, {tileSize = 12, owner = owner}))
        giveUp('navigation3d.buildNavMeshAsync', 'cancel', navigation3d.buildNavMeshAsync(room, {tileSize = 12, cancel = cancellation}))
        giveUp('navigation3d.buildVolumeAsync', 'owner', navigation3d.buildVolumeAsync(sky, {cellSize = 0.5, bounds = skySettings.bounds, owner = owner}))
        giveUp('navigation3d.buildVolumeAsync', 'cancel', navigation3d.buildVolumeAsync(sky, {cellSize = 0.5, bounds = skySettings.bounds, cancel = cancellation}))
        giveUp('mesh:rebuildAsync', 'owner', mesh:rebuildAsync(room, door, {owner = owner}))
        giveUp('mesh:rebuildAsync', 'cancel', mesh:rebuildAsync(room, door, {cancel = cancellation}))
        giveUp('mesh:updatedAsync', 'owner', mesh:updatedAsync({owner = owner}))
        giveUp('mesh:updatedAsync', 'cancel', mesh:updatedAsync({cancel = cancellation}))
        giveUp('volume:findPathAsync', 'owner', volume:findPathAsync({-4, 2, -4}, {4, 2, 4}, {owner = owner}))
        giveUp('volume:findPathAsync', 'cancel', volume:findPathAsync({-4, 2, -4}, {4, 2, 4}, {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(lua("navigation3d.buildNavMeshAsync(room, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(lua("mesh:updatedAsync({owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(lua("volume:findPathAsync({-4, 2, -4}, {4, 2, 4}, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

// The height of a point counts as its place on the ground does, in the cost of a step, in the way a path takes and in the point closest to a place.
TEST_F(Navigation3DTest, FindsGraphPathsOverPointsOfDifferentHeights) {
    // clang-format off
    fixture.runLua(R"(
        tower = navigation3d.newGraph()
        tower:addPoint(1, {0, 0, 0})
        tower:addPoint(2, {3, 40, 0})
        tower:addPoint(3, {3, 0, 4})
        tower:addPoint(4, {6, 0, 0})
        tower:connect(1, 2)
        tower:connect(2, 4)
        tower:connect(1, 3)
        tower:connect(3, 4)
    )");
    // clang-format on
    EXPECT_EQ(lua("local route, cost = tower:findPath(1, 4) return table.concat(route, ' ') .. ' ' .. cost"), "1 3 4 10.0");
    EXPECT_EQ(lua("return string.format('%.3f', tower:distances(1)[2])"), "40.112");
    EXPECT_EQ(lua("return tower:closestPoint({3, 39, 4}) .. ' ' .. tower:closestPoint({3, 1, 1})"), "2 3");
    EXPECT_EQ(lua("tower:setPosition(2, m.vec3(3, 1, 0)) local route = tower:findPath(1, 4) return table.concat(route, ' ') .. ' ' .. tower:position(2).y"), "1 2 4 1.0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::navigation3d
