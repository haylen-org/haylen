#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::navigation2d {

class Navigation2DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            navigation2d = require('haylen.navigation2d')
            function cells(path)
                local list = {}
                for _, cell in ipairs(path) do list[#list + 1] = cell.x .. ':' .. cell.y end
                return table.concat(list, ' ')
            end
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

TEST_F(Navigation2DTest, FindsPathsAndSteersAgents) {
    // clang-format off
    fixture.runLua(R"(
        grid = navigation2d.newGrid(7, 5)
        for y = 0, 3 do grid:setWalkable({3, y}, false) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return grid.width .. 'x' .. grid.height .. ' ' .. tostring(grid:walkable({3, 0})) .. tostring(grid:contains({6, 4})) .. tostring(grid:contains({7, 0}))"), "7x5 falsetruefalse");
    EXPECT_EQ(fixture.lua("return cells(grid:findPath({0, 4}, {6, 4}))"), "0:4 1:4 2:4 3:4 4:4 5:4 6:4");
    EXPECT_EQ(fixture.lua("return cells(grid:findPath({0, 0}, {2, 0}, {diagonal = false}))"), "0:0 1:0 2:0");
    EXPECT_EQ(fixture.lua("local path = grid:findPath({0, 0}, {6, 0}, {smooth = true}) return path[1].x .. ':' .. path[#path].x .. ' ' .. tostring(#path < 9)"), "0:6 true");
    EXPECT_EQ(fixture.lua("return cells(grid:smoothPath({{0, 4}, {1, 4}, {2, 4}}))"), "0:4 2:4");
    EXPECT_EQ(fixture.lua("return tostring(grid:lineOfSight({0, 0}, {6, 0})) .. tostring(grid:lineOfSight({0, 4}, {6, 4}))"), "falsetrue");
    EXPECT_EQ(fixture.lua("grid:setWalkable({3, 4}, false) return tostring(grid:findPath({0, 0}, {6, 0}))"), "nil");
    EXPECT_EQ(fixture.lua("grid:setCost({1, 1}, 4) return grid:cost({1, 1}) .. ' ' .. grid:cost({0, 0})"), "4.0 1.0");

    // clang-format off
    fixture.runLua(R"(
        agent = navigation2d.newSteeringAgent({position = {0, 0}, maxSpeed = 100, maxForce = 50, seed = 3, wanderJitter = 2})
        twin = navigation2d.newSteeringAgent({position = {0, 0}, maxSpeed = 100, maxForce = 50, seed = 3, wanderJitter = 2})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("local force = agent:seek({10, 0}) return force.x .. ',' .. force.y"), "100.0,0.0");
    EXPECT_EQ(fixture.lua("return agent:flee(navigation2d.newSteeringAgent({position = {5, 0}}).position).x .. ' ' .. agent:arrive({50, 0}, 100).x"), "-100.0 50.0");
    EXPECT_EQ(fixture.lua("return agent:separation({{5, 0}, {0, 0}}, 10).x"), "-50.0");
    EXPECT_EQ(fixture.lua("agent:apply({100, 0}, 1) return agent.position.x .. ' ' .. agent.velocity.x"), "50.0 50.0");
    EXPECT_EQ(fixture.lua("agent.position = {0, 0} agent.velocity = {0, 0} agent.maxSpeed = 20 return agent.maxSpeed .. ' ' .. agent.maxForce"), "20.0 50.0");
    EXPECT_EQ(fixture.lua("twin.maxSpeed = 20 local a = agent:wander(0.1) local b = twin:wander(0.1) return a.x == b.x and a.y == b.y"), "true");
    EXPECT_EQ(fixture.lua("return agent.wanderDistance .. ' ' .. agent.wanderRadius .. ' ' .. agent.wanderJitter"), "60.0 30.0 2.0");

    // Changing the wander settings of one twin makes it steer differently from the other.
    EXPECT_EQ(fixture.lua("twin.wanderDistance = 10 twin.wanderRadius = 80 twin.wanderJitter = 0 return twin.wanderDistance .. ' ' .. twin.wanderRadius .. ' ' .. twin.wanderJitter"), "10.0 80.0 0.0");
    EXPECT_EQ(fixture.lua("local a = agent:wander(0.1) local b = twin:wander(0.1) return a.x == b.x and a.y == b.y"), "false");
    EXPECT_NE(fixture.lua("twin.wanderRadius = 'wide'").find("number expected"), std::string::npos);
    EXPECT_NE(fixture.lua("twin.position = {0 / 0, 0} return twin:wander(0.1)").find("The vector has no direction"), std::string::npos);

    EXPECT_NE(fixture.lua("grid:findPath({0, 0}, {1, 1}, {cheap = true})").find("Unknown option \"cheap\""), std::string::npos);
    EXPECT_NE(fixture.lua("grid:setWalkable({9, 9}, true)").find("outside the navigation grid"), std::string::npos);
    EXPECT_NE(fixture.lua("grid:setCost({0, 0}, 0)").find("at least 1"), std::string::npos);
    EXPECT_NE(fixture.lua("navigation2d.newSteeringAgent({speed = 3})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(fixture.lua("grid:smoothPath({{x = 'a'}})").find("The field \"[1]\" of \"smoothPath\" is invalid: number expected, got string."), std::string::npos);
}

TEST_F(Navigation2DTest, SearchesGridsOfEveryLayout) {
    // clang-format off
    fixture.runLua(R"(
        grid = navigation2d.newGrid(12, 8)
        for y = 0, 6 do grid:setWalkable({5, y}, false) end
        hexes = navigation2d.newGrid(6, 6, {topology = 'hexagonal', staggerAxis = 'x', staggerIndex = 'even'})
    )");
    // clang-format on

    EXPECT_EQ(lua("return grid.topology .. ' ' .. hexes.topology .. ' ' .. hexes.staggerAxis .. ' ' .. hexes.staggerIndex .. ' ' .. grid.staggerAxis"), "square hexagonal x even y");
    EXPECT_EQ(lua("local path, cost = grid:findPath({0, 7}, {4, 7}) return #path .. ' ' .. cost"), "5 4.0");
    EXPECT_EQ(lua("local _, a = grid:findPath({0, 0}, {11, 0}) local _, b = grid:findPath({0, 0}, {11, 0}, {jumpPoint = true}) return tostring(math.abs(a - b) < 1e-4)"), "true");
    EXPECT_EQ(lua("local _, a = grid:findPath({0, 0}, {11, 0}) local _, b = grid:findPath({0, 0}, {11, 0}, {heuristic = 'euclidean'}) return tostring(math.abs(a - b) < 1e-4)"), "true");
    EXPECT_EQ(lua("local _, a = grid:findPath({0, 0}, {11, 0}) local _, b = grid:findPath({0, 0}, {11, 0}, {weight = 2}) return tostring(b >= a - 1e-4 and b <= a * 2)"), "true");
    EXPECT_EQ(lua("local path, cost = hexes:findPath({0, 0}, {4, 0}) return #path .. ' ' .. cost"), "5 4.0");
    EXPECT_EQ(lua("grid:findPath({0, 0}, {11, 0}) local plain = grid.expandedCount grid:findPath({0, 0}, {11, 0}, {jumpPoint = true}) return tostring(grid.expandedCount > 0 and grid.expandedCount < plain)"), "true");
    EXPECT_EQ(lua("return grid:estimate({0, 0}, {3, 4}, 'manhattan') .. ' ' .. grid:estimate({0, 0}, {3, 4}, 'chebyshev') .. ' ' .. hexes:estimate({0, 0}, {4, 0}, 'octile')"), "7.0 4.0 4.0");

    EXPECT_EQ(lua("local hit = grid:raycast({8, 40}, {600, 40}, 32) return hit.column .. ' ' .. hit.row .. ' ' .. hit.point.x .. ' ' .. hit.normal.x"), "5 1 160.0 -1.0");
    EXPECT_EQ(lua("return tostring(grid:raycast({8, 250}, {300, 250}, {32, 32}))"), "nil");

    EXPECT_EQ(lua("grid:setCost({0, 0}, 3) return tostring(grid.uniformCost)"), "false");
    EXPECT_NE(lua("grid:findPath({0, 0}, {11, 0}, {jumpPoint = true})").find("every cell costs 1"), std::string::npos);
    EXPECT_EQ(lua("grid:findPathAsync({0, 0}, {11, 0}, {jumpPoint = true})"), "error: test:1: Jump point search needs a grid where every cell costs 1.");
    EXPECT_EQ(lua("grid:findPathAsync({0, 0}, {11, 0}, {weight = 0.5})"), "error: test:1: A search weight must be finite and at least 1.");
    EXPECT_NE(lua("hexes:findPath({0, 0}, {4, 0}, {heuristic = 'octile'})").find("take no heuristic"), std::string::npos);
    EXPECT_NE(lua("grid:findPath({0, 0}, {11, 0}, {weight = 0.5})").find("at least 1"), std::string::npos);
    EXPECT_NE(lua("grid:findPath({0, 0}, {11, 0}, {heuristic = 'taxicab'})").find("unknown value 'taxicab'"), std::string::npos);
    EXPECT_NE(lua("navigation2d.newGrid(4, 4, {topology = 'triangle'})").find("unknown value 'triangle'"), std::string::npos);
    EXPECT_NE(lua("hexes:raycast({0, 0}, {10, 0}, 8)").find("need a square grid"), std::string::npos);

    await("grid:findPathAsync({0, 7}, {4, 7})");
    EXPECT_EQ(lua("return cells(done[1])"), "0:7 1:7 2:7 3:7 4:7");
    await("grid:findPathAsync({0, 0}, {5, 0})");
    EXPECT_EQ(lua("return tostring(done[1])"), "nil");

    // Background searches share one copy of the grid, which every change replaces.
    fixture.runLua("grid:setWalkable({2, 7}, false)");
    await("grid:findPathAsync({0, 7}, {4, 7})");
    EXPECT_EQ(lua("return tostring(cells(done[1]):find('2:7') == nil) .. ' ' .. #done[1]"), "true 5");
}

TEST_F(Navigation2DTest, BuildsDijkstraMapsFlowFieldsAndHierarchies) {
    fixture.runLua("corridor = navigation2d.newGrid(10, 1)");

    EXPECT_EQ(lua("local map = corridor:dijkstraMap({{0, 0}}) local x, y = map:next({3, 0}) return map:value({3, 0}) .. ' ' .. x .. ':' .. y .. ' ' .. tostring(map:next({0, 0})) .. ' ' .. map.width .. 'x' .. map.height"), "3.0 2:0 nil 10x1");
    EXPECT_EQ(lua("local map = corridor:dijkstraMap({{0, 0, value = 5}, {x = 9, y = 0}}) return map:value({0, 0}) .. ' ' .. map:value({4, 0})"), "5.0 5.0");
    EXPECT_EQ(lua("local values = corridor:dijkstraMap({{0, 0}}):values() return #values .. ' ' .. values[1] .. ' ' .. values[10]"), "10 0.0 9.0");
    EXPECT_NE(lua("corridor:dijkstraMap({{4294967296, 0}})").find("integer out of range"), std::string::npos);
    EXPECT_EQ(lua("local map = corridor:dijkstraMap({{0, 0}}) map:flee() local x = map:next({1, 0}) return x"), "2");
    EXPECT_EQ(lua("corridor:setWalkable({5, 0}, false) local map = corridor:dijkstraMap({{0, 0}}) return tostring(map:value({5, 0}) == math.huge) .. ' ' .. tostring(map:value({7, 0}) == math.huge)"), "true true");
    EXPECT_NE(lua("corridor:dijkstraMap({{0, 0}}):flee(0.5)").find("negative coefficient"), std::string::npos);
    EXPECT_NE(lua("corridor:dijkstraMap({{0, 0}}):value({20, 0})").find("outside the Dijkstra map"), std::string::npos);
    fixture.runLua("corridor:setWalkable({5, 0}, true)");

    EXPECT_EQ(lua("local field = corridor:flowField({{9, 0}}) local x, y = field:next({0, 0}) return x .. ':' .. y .. ' ' .. field:direction({0, 0}).x .. ' ' .. field:distance({0, 0}) .. ' ' .. tostring(field:next({9, 0})) .. ' ' .. field.width"), "1:0 1.0 9.0 nil 10");
    EXPECT_NE(lua("corridor:flowField({{9, 0}}):distance({0, 3})").find("outside the flow field"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        big = navigation2d.newGrid(64, 64)
        for y = 0, 63 do big:setWalkable({32, y}, y == 60) end
        router = big:hierarchicalPathfinder({clusterSize = 16})
    )");
    // clang-format on
    EXPECT_EQ(lua("local path, cost = router:findPath({0, 0}, {63, 0}) local _, best = big:findPath({0, 0}, {63, 0}) return path[1].x .. ':' .. path[#path].x .. ' ' .. tostring(cost >= best - 1e-3 and cost <= best * 1.25 + 2)"), "0:63 true");
    EXPECT_EQ(lua("return router.clusterSize .. ' ' .. tostring(router.nodeCount > 0) .. ' ' .. tostring(router.diagonal) .. ' ' .. tostring(big:hierarchicalPathfinder({diagonal = false}).diagonal)"), "16 true true false");
    EXPECT_EQ(lua("big:setWalkable({32, 60}, false) router:update({32, 60}) return tostring(router:findPath({0, 0}, {63, 0}))"), "nil");
    EXPECT_EQ(lua("big:setWalkable({32, 10}, true) router:update({32, 0}, {32, 63}) return tostring(router:findPath({0, 0}, {63, 0}) ~= nil)"), "true");
    EXPECT_EQ(lua("router:rebuild() return tostring(router:findPath({0, 0}, {63, 0}) ~= nil)"), "true");
    // A cluster larger than the grid covers all of it, with search buffers no larger than the grid.
    EXPECT_EQ(lua("local whole = big:hierarchicalPathfinder({clusterSize = 2147483647}) return whole.clusterSize .. ' ' .. whole.nodeCount .. ' ' .. tostring(whole:findPath({0, 0}, {63, 0}) ~= nil)"), "2147483647 0 true");
    EXPECT_NE(lua("big:hierarchicalPathfinder({clusterSize = 1})").find("at least 2 cells"), std::string::npos);
    EXPECT_NE(lua("local update = router.update update(big, {0, 0})").find("haylen.HierarchicalPathfinder2D expected, got haylen.NavGrid2D"), std::string::npos);
    EXPECT_EQ(lua("navigation2d.newGrid(8, 8, {topology = 'staggered'}):hierarchicalPathfinder()"), "error: test:1: Hierarchical path finding needs a square grid.");

    EXPECT_EQ(lua("corridor:dijkstraMapAsync({{0, 0, value = math.huge}})"), "error: test:1: A Dijkstra map source needs a finite value.");
    await("corridor:dijkstraMapAsync({{0, 0}})");
    EXPECT_EQ(lua("return done[1]:value({9, 0}) .. ' ' .. done[1]:next({9, 0})"), "9.0 8");
    await("corridor:flowFieldAsync({{9, 0}}, {diagonal = false})");
    EXPECT_EQ(lua("return done[1]:distance({0, 0})"), "9.0");

    // A hierarchy built in the background from a copy of the grid reads the grid itself once it arrives.
    fixture.runLua("pending = big:hierarchicalPathfinderAsync({clusterSize = 16})");
    await("pending");
    EXPECT_EQ(lua("background = done[1] return background.clusterSize .. ' ' .. tostring(background.nodeCount == router.nodeCount) .. ' ' .. tostring(background:findPath({0, 0}, {63, 0}) ~= nil)"), "16 true true");

    // Every coroutine that awaits the promise gets a path finder of its own.
    await("pending");
    EXPECT_EQ(lua("return tostring(rawequal(done[1], background)) .. ' ' .. tostring(done[1].nodeCount == background.nodeCount)"), "false true");
    EXPECT_EQ(lua("return tostring(done[1]:findPath({0, 0}, {63, 0}) ~= nil)"), "true");

    EXPECT_EQ(lua("big:setWalkable({32, 10}, false) background:update({32, 10}) return tostring(background:findPath({0, 0}, {63, 0}))"), "nil");
    EXPECT_EQ(lua("navigation2d.newGrid(8, 8, {topology = 'staggered'}):hierarchicalPathfinderAsync()"), "error: test:1: Hierarchical path finding needs a square grid.");
    EXPECT_EQ(lua("big:hierarchicalPathfinderAsync({clusterSize = 1})"), "error: test:1: Hierarchical path finding needs clusters of at least 2 cells.");
    EXPECT_NE(lua("big:hierarchicalPathfinderAsync({size = 8})").find("Unknown option \"size\""), std::string::npos);
}

// The searches of a grid and the build of a navigation mesh give their call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST_F(Navigation2DTest, GivesUpSearchesAndBuildsWhenTheOwnerOrTheCancellationEndsFirst) {
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        corridor = navigation2d.newGrid(16, 16)
        room = navigation2d.newSourceGeometry()
        room:addPolygon({{0, 0}, {100, 0}, {100, 100}, {0, 100}})
        giveUp('grid:findPathAsync', 'owner', corridor:findPathAsync({0, 0}, {15, 15}, {owner = owner}))
        giveUp('grid:findPathAsync', 'cancel', corridor:findPathAsync({0, 0}, {15, 15}, {cancel = cancellation}))
        giveUp('grid:dijkstraMapAsync', 'owner', corridor:dijkstraMapAsync({{0, 0}}, {owner = owner}))
        giveUp('grid:dijkstraMapAsync', 'cancel', corridor:dijkstraMapAsync({{0, 0}}, {cancel = cancellation}))
        giveUp('grid:flowFieldAsync', 'owner', corridor:flowFieldAsync({{0, 0}}, {owner = owner}))
        giveUp('grid:flowFieldAsync', 'cancel', corridor:flowFieldAsync({{0, 0}}, {cancel = cancellation}))
        giveUp('grid:hierarchicalPathfinderAsync', 'owner', corridor:hierarchicalPathfinderAsync({owner = owner}))
        giveUp('grid:hierarchicalPathfinderAsync', 'cancel', corridor:hierarchicalPathfinderAsync({cancel = cancellation}))
        giveUp('navigation2d.buildNavMeshAsync', 'owner', navigation2d.buildNavMeshAsync(room, {owner = owner}))
        giveUp('navigation2d.buildNavMeshAsync', 'cancel', navigation2d.buildNavMeshAsync(room, {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(lua("corridor:findPathAsync({0, 0}, {1, 1}, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(lua("corridor:flowFieldAsync({{0, 0}}, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
    EXPECT_NE(lua("navigation2d.buildNavMeshAsync(room, {owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

TEST_F(Navigation2DTest, FindsGraphPathsAroundDisabledPoints) {
    // clang-format off
    fixture.runLua(R"(
        roads = navigation2d.newGraph()
        roads:addPoint(1, {0, 0})
        roads:addPoint(2, {100, 0})
        roads:addPoint(3, {100, 100})
        roads:addPoint(4, {0, 100}, 3)
        roads:connect(1, 2)
        roads:connect(2, 3)
        roads:connect(1, 4)
        roads:connect(4, 3)
    )");
    // clang-format on

    EXPECT_EQ(lua("local route, cost = roads:findPath(1, 3) return table.concat(route, ' ') .. ' ' .. cost"), "1 2 3 200.0");
    EXPECT_EQ(lua("roads:setEnabled(2, false) local route, cost = roads:findPath(1, 3) return table.concat(route, ' ') .. ' ' .. cost .. ' ' .. tostring(roads:enabled(2))"), "1 4 3 400.0 false");
    EXPECT_EQ(lua("return roads:closestPoint({90, 10}) .. ' ' .. roads:closestPoint({90, 10}, {includeDisabled = true})"), "1 2");
    EXPECT_EQ(lua("local costs = roads:distances(1) return costs[4] .. ' ' .. costs[3] .. ' ' .. tostring(costs[2])"), "300.0 400.0 nil");
    EXPECT_EQ(lua("return table.concat(roads:neighbors(1), ' ') .. ' ' .. table.concat(roads:points(), ' ') .. ' ' .. roads.size"), "2 4 1 2 3 4 4");
    EXPECT_EQ(lua("roads:disconnect(1, 2) roads:connect(1, 2, {bidirectional = false}) return tostring(roads:connected(1, 2)) .. tostring(roads:connected(2, 1))"), "truefalse");
    EXPECT_NE(lua("roads:connect(1, 2, {oneWay = true})").find("Unknown option \"oneWay\"."), std::string::npos);
    EXPECT_EQ(lua("roads:setPosition(4, {0, 50}) roads:setWeight(4, 2) return roads:position(4).y .. ' ' .. roads:weight(4)"), "50.0 2.0");
    EXPECT_EQ(lua("return tostring(roads:removePoint(4)) .. tostring(roads:removePoint(4)) .. tostring(roads:hasPoint(4)) .. ' ' .. tostring(roads:findPath(1, 3))"), "truefalsefalse nil");
    EXPECT_EQ(lua("roads:clear() return roads.size .. ' ' .. tostring(roads:closestPoint({0, 0}))"), "0 nil");
    EXPECT_EQ(lua("local far = navigation2d.newGraph() far:addPoint(7, {3e38, 0}) far:addPoint(3, {3e38, 1}) return far:closestPoint({-3e38, 0})"), "3");

    EXPECT_NE(lua("roads:addPoint(1, {0, 0}, 0.5)").find("at least 1"), std::string::npos);
    EXPECT_NE(lua("roads:addPoint(1, {0, 0}) roads:connect(1, 1)").find("cannot connect to itself"), std::string::npos);
    EXPECT_NE(lua("roads:position(99)").find("Point 99 is not in the graph."), std::string::npos);
}

TEST_F(Navigation2DTest, BuildsMeshesWhosePathsKeepTheRadiusFromTheWalls) {
    // clang-format off
    fixture.runLua(R"(
        room = navigation2d.newSourceGeometry()
        room:addPolygon({{0, 0}, {400, 0}, {400, 300}, {0, 300}})
        room:addBox({200, 115}, {10, 125}, {area = 'none'})
        room:addPolygon({{20, 260}, {120, 260}, {120, 290}, {20, 290}}, {area = 'road'})
        mesh = navigation2d.buildNavMesh(room, {tileSize = 128})
    )");
    // clang-format on

    EXPECT_EQ(lua("return mesh.tileCount .. ' ' .. table.concat(mesh.areas, ' ') .. ' ' .. mesh.settings.tileSize .. ' ' .. tostring(mesh.upToDate) .. ' ' .. room.polygonCount"), "12 ground road 128.0 true 3");
    EXPECT_EQ(lua("return tostring(mesh.capabilities.walls and navigation2d.capabilities().crowds and navigation2d.capabilities('delaunay').files)"), "true");
    EXPECT_EQ(lua("local path = mesh:findPath({20, 150}, {380, 150}) local links = 0 for _, link in ipairs(path.links) do if link ~= 0 then links = links + 1 end end return path.status .. ' ' .. tostring(#path.points >= 3) .. ' ' .. tostring(#path.links == #path.points) .. ' ' .. links .. ' ' .. tostring(path.length > 360)"), "complete true true 0 true");
    EXPECT_EQ(lua("local thin = mesh:findPath({20, 150}, {380, 150}) local wide = mesh:findPath({20, 150}, {380, 150}, {radius = 10}) return tostring(wide.length > thin.length)"), "true");
    EXPECT_EQ(lua("return mesh:findPath({20, 150}, {380, 150}, {radius = 40}).status .. ' ' .. mesh:findPath({-100, 150}, {380, 150}).status .. ' ' .. #mesh:findPath({-100, 150}, {380, 150}).points"), "partial outside 0");
    EXPECT_EQ(lua("local near = mesh:findNearest({50, 270}) return near.area .. ' ' .. tostring(near.polygon > 0) .. ' ' .. tostring(mesh:findNearest({600, 150}))"), "road true nil");
    EXPECT_EQ(lua("local hit = mesh:raycast({20, 150}, {380, 150}) return string.format('%.1f %.1f %.3f', hit.point.x, hit.normal.x, hit.fraction) .. ' ' .. tostring(mesh:raycast({20, 270}, {380, 270}))"), "190.0 -1.0 0.472 nil");
    EXPECT_EQ(lua("local triangles = mesh:triangles() return tostring(#triangles > 0 and #triangles % 6 == 0)"), "true");

    // A move that meets the wall slides along it and stays on its side, even where the end of the wall lies close.
    EXPECT_EQ(lua("local moved = mesh:moveAlongSurface({185, 230}, {215, 235}) return string.format('%.1f %.1f', moved.position.x, moved.position.y) .. ' ' .. moved.area"), "190.0 235.0 ground");
    EXPECT_EQ(lua("local moved = mesh:moveAlongSurface({20, 150}, {60, 160}) return string.format('%.1f %.1f', moved.position.x, moved.position.y) .. ' ' .. tostring(mesh:moveAlongSurface({-100, 150}, {20, 150}))"), "60.0 160.0 nil");

    // A filter that makes the road dear or closes it keeps the paths that would cross it on the ground, and a point of a closed road snaps to the ground beside it.
    EXPECT_EQ(lua("local closed = mesh:newFilter({excluded = {'road'}}) local path = mesh:findPath({50, 270}, {90, 270}, {filter = closed}) return tostring(closed:excluded('road')) .. ' ' .. path.status .. string.format(' %.0f %.0f ', path.points[1].y, path.points[#path.points].y) .. mesh:area('road')"), "true complete 260 260 2");
    EXPECT_EQ(lua("local dear = mesh:newFilter({costs = {road = 4}}) return dear:cost('road') .. ' ' .. dear:cost('ground')"), "4.0 1.0");

    // Random points come back the same for the same seed and always lie on the mesh.
    EXPECT_EQ(lua("local a = mesh:findRandomPoint({seed = 7}) local b = mesh:findRandomPoint({seed = 7}) return tostring(a.position == b.position) .. ' ' .. tostring(mesh:findNearest(a.position).position == a.position)"), "true true");

    EXPECT_NE(lua("mesh:findPath({0, 0}, {1, 1}, {radius = -1})").find("The radius of a path search must be a finite number of at least zero."), std::string::npos);
    EXPECT_NE(lua("mesh:findPath({0, 0}, {1, 1}, {agentRadius = 1})").find("Unknown option \"agentRadius\"."), std::string::npos);
    EXPECT_NE(lua("navigation2d.buildNavMesh(room, {tileSize = 0})").find("The setting \"tileSize\" of a navigation mesh must be a finite number above zero."), std::string::npos);
    EXPECT_NE(lua("room:addPolygon({{0, 0}, {1, 1}})").find("needs at least three points"), std::string::npos);
    EXPECT_NE(lua("mesh:newFilter({costs = {lava = 3}})").find("lava"), std::string::npos);
}

TEST_F(Navigation2DTest, CarvesObstaclesAndCrossesLinksThatChangeTheMesh) {
    // clang-format off
    fixture.runLua(R"(
        yard = navigation2d.newSourceGeometry()
        yard:addPolygon({{0, 0}, {400, 0}, {400, 300}, {0, 300}})
        yard:addBox({200, 150}, {20, 160}, {area = 'none'})
        carved = navigation2d.buildNavMesh(yard, {tileSize = 128, maxObstacles = 4})
    )");
    // clang-format on

    EXPECT_EQ(lua("return carved:findPath({50, 150}, {350, 150}).status"), "partial");
    fixture.runLua("bridge = carved:addLink({170, 150}, {230, 150}, {kind = 'jump', bidirectional = false})");
    await("carved:updatedAsync()");
    EXPECT_EQ(lua("local path = carved:findPath({50, 150}, {350, 150}) local link = carved:link(bridge) local crossed = 0 for _, id in ipairs(path.links) do if id == bridge then crossed = crossed + 1 end end return path.status .. ' ' .. crossed .. ' ' .. link.kind .. ' ' .. tostring(link.bidirectional) .. ' ' .. carved.linkCount"), "complete 1 jump false 1");
    EXPECT_EQ(lua("return carved:findPath({350, 150}, {50, 150}).status"), "partial");

    fixture.runLua("crate = carved:addObstacle({shape = 'box', position = {100, 150}, halfExtents = {40, 200}})");
    EXPECT_EQ(lua("return tostring(carved.upToDate) .. ' ' .. tostring(carved.pendingTiles > 0) .. ' ' .. carved:obstacle(crate).shape .. ' ' .. carved.obstacleCount"), "false true box 1");
    await("carved:updatedAsync()");
    EXPECT_EQ(lua("return carved:findPath({20, 150}, {350, 150}).status"), "partial");
    EXPECT_EQ(lua("return tostring(carved:removeObstacle(crate)) .. ' ' .. tostring(carved:removeObstacle(crate))"), "true false");
    await("carved:updatedAsync()");
    EXPECT_EQ(lua("return carved:findPath({20, 150}, {350, 150}).status .. ' ' .. tostring(carved:removeLink(bridge))"), "complete true");

    EXPECT_NE(lua("carved:addObstacle({shape = 'circle', position = {0, 0}, radius = 1, size = 2})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(lua("carved:setObstacle(99, {shape = 'circle', position = {0, 0}, radius = 1})").find("The navigation mesh has no obstacle 99."), std::string::npos);
}

TEST_F(Navigation2DTest, SettlesTheRebuildOfAMeshThatTheAppLetGo) {
    // clang-format off
    fixture.runLua(R"(
        field = navigation2d.newSourceGeometry()
        field:addPolygon({{0, 0}, {400, 0}, {400, 300}, {0, 300}})
        dropped = navigation2d.buildNavMesh(field, {tileSize = 128}):rebuildAsync(field, {0, 0, 400, 300})
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on

    await("dropped");
    EXPECT_EQ(lua("return tostring(done[1])"), "true");
}

TEST_F(Navigation2DTest, WritesBytesThatDecodeIntoTheSameMeshAndBuildsInTheBackground) {
    // clang-format off
    fixture.runLua(R"(
        room = navigation2d.newSourceGeometry()
        room:addPolygon({{0, 0}, {200, 0}, {200, 200}, {0, 200}})
        room:addCircle({center = {100, 100}, radius = 30}, {area = 'none'})
        mesh = navigation2d.buildNavMesh(room, {tileSize = 100})
        bytes = mesh:encode()
        copy = navigation2d.decodeNavMesh(bytes, 'room.navmesh2d')
    )");
    // clang-format on

    EXPECT_EQ(lua("return tostring(copy:encode() == bytes) .. ' ' .. tostring(copy.polygonCount == mesh.polygonCount) .. ' ' .. copy.tileCount"), "true true 4");
    EXPECT_NE(lua("navigation2d.decodeNavMesh(bytes:sub(1, 12), 'cut.navmesh2d')").find("cut.navmesh2d"), std::string::npos);

    await("navigation2d.buildNavMeshAsync(room, {tileSize = 100})");
    EXPECT_EQ(lua("return tostring(done[1].polygonCount == mesh.polygonCount) .. ' ' .. tostring(done[1]:encode() == bytes)"), "true true");
}

TEST_F(Navigation2DTest, StepsACrowdOnAMeshAndReadsEveryAgentInOneCall) {
    // clang-format off
    fixture.runLua(R"(
        collections = require('haylen.collections')
        plaza = navigation2d.newSourceGeometry()
        plaza:addPolygon({{-200, -200}, {200, -200}, {200, 200}, {-200, 200}})
        mesh = navigation2d.buildNavMesh(plaza, {tileSize = 100})
        crowd = navigation2d.newCrowd(mesh, {maxAgents = 8})
        for index = 1, 6 do
            crowd:addAgent({position = {-150, -120 + index * 30}, radius = 5, maxSpeed = 60})
        end
        targets = collections.newFloatBuffer(6 * 2)
        for index = 1, 6 do
            targets:set(index * 2 - 1, {150, -120 + index * 30})
        end
        crowd:setTargets(targets)
        positions = collections.newFloatBuffer(6 * 2)
        for frame = 1, 200 do crowd:step(0.1) end
        crowd:readPositions(positions)
    )");
    // clang-format on

    EXPECT_EQ(lua("return crowd.count .. ' ' .. #crowd.agents"), "6 6");
    EXPECT_EQ(lua("local arrived = 0 for index = 1, 6 do if math.abs(positions[index * 2 - 1] - 150) < 5 then arrived = arrived + 1 end end return arrived"), "6");
    EXPECT_EQ(lua("local id = crowd.agents[1] return crowd:state(id) .. ' ' .. tostring(crowd:partial(id)) .. ' ' .. crowd:target(id).x .. ' ' .. crowd:target(id).y"), "walking false 150.0 -90.0");
    EXPECT_NE(lua("crowd:addAgent({position = {0, 0}, speed = 3})").find("Unknown option \"speed\"."), std::string::npos);

    // Two agents placed over each other without avoidance push apart until they only touch.
    fixture.runLua("pile = navigation2d.newCrowd(mesh, {maxAgents = 2, maxAgentRadius = 5}) first = pile:addAgent({position = {0, 0}, radius = 5, avoidance = 'none'}) second = pile:addAgent({position = {2, 1}, radius = 5, avoidance = 'none'}) for frame = 1, 20 do pile:step(0.1) end");
    EXPECT_EQ(lua("local a, b = pile:position(first), pile:position(second) return tostring(math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) >= 9.9)"), "true");
    EXPECT_NE(lua("crowd:readPositions(collections.newFloatBuffer(2))").find("The positions of 6 agents need 12 numbers, but there is room for 2."), std::string::npos);

    // Only the values that the table names change.
    EXPECT_EQ(lua("local id = crowd.agents[1] local before = crowd:agentOptions(id) crowd:setAgent(id, {maxSpeed = 2, avoidance = 'low'}) local after = crowd:agentOptions(id) return after.maxSpeed .. ' ' .. after.avoidance .. ' ' .. tostring(after.radius == before.radius) .. ' ' .. tostring(crowd:target(id) ~= nil)"), "2.0 low true true");
    EXPECT_NE(lua("crowd:setAgent(crowd.agents[1], {position = {0, 0, 0}})").find("Unknown option \"position\"."), std::string::npos);
}

// Agents of a crowd cross the links of their mesh by their kind, the crowd lists each entry of a step, and a manual crossing waits until the app lets it go.
TEST_F(Navigation2DTest, CrossesLinksAndListsEachEntryOfAStep) {
    // clang-format off
    fixture.runLua(R"(
        gap = navigation2d.newSourceGeometry()
        gap:addBox({-110, 0}, {100, 200})
        gap:addBox({110, 0}, {100, 200})
        gap:addLink({-15, -100}, {15, -100}, {kind = 'teleport'})
        gap:addLink({-15, 100}, {15, 100}, {kind = 'jump'})
        crowd = navigation2d.newCrowd(navigation2d.buildNavMesh(gap, {}))
        teleporting = crowd:addAgent({position = {-60, -100}, radius = 4})
        waiting = crowd:addAgent({position = {-60, 100}, radius = 4, linkTraversal = 'manual'})
        crowd:setTarget(teleporting, {60, -100})
        crowd:setTarget(waiting, {60, 100})
        entries = {}
        for step = 1, 100 do
            crowd:step(0.1)
            for _, entry in ipairs(crowd:linkEntries()) do entries[entry.kind] = entry end
        end
    )");
    // clang-format on

    EXPECT_EQ(lua("local jump, teleport = entries.jump, entries.teleport return tostring(teleport.agent == teleporting) .. ' ' .. tostring(jump.agent == waiting) .. ' ' .. tostring(jump.from.x < 0 and jump.to.x > 0) .. ' ' .. tostring(jump.link ~= teleport.link)"), "true true true true");
    EXPECT_EQ(lua("return tostring(crowd:position(teleporting).x > 50) .. ' ' .. crowd:state(waiting) .. ' ' .. tostring(crowd:position(waiting).x < 0)"), "true onLink true");
    EXPECT_EQ(lua("return tostring(crowd:completeLink(teleporting)) .. ' ' .. tostring(crowd:completeLink(waiting))"), "false true");
    EXPECT_EQ(lua("for step = 1, 60 do crowd:step(0.1) end return tostring(crowd:position(waiting).x > 50)"), "true");
}

// The nodes of a world walk and carve the mesh that a script gave it: a guard goes around a cart that rolls into its way, tells its arrival, and its listener may remove it.
TEST_F(Navigation2DTest, WalksAroundAnObstacleThatMovesWithComponentsOfNodes) {
    // clang-format off
    fixture.runLua(R"(
        local m = require('haylen.math')
        world = require('haylen.nodes').newWorld()
        tree = require('haylen.nodes2d').tree(world)
        source = navigation2d.newSourceGeometry()
        source:addBox({0, 0}, {300, 200})
        mesh = navigation2d.buildNavMesh(source, {tileSize = 160})
        crowd = navigation2d.setMesh(world, mesh, {maxAgents = 8})
        cart = tree:add({x = 0, y = -160})
        cart:addComponent('obstacle2d', {shape = 'box', halfExtents = m.vec2(20, 60)})
        guard = tree:add({x = -200, y = 0})
        agent = navigation2d.agent(guard:addComponent('agent2d', {maxSpeed = 200}))
        agent:on('arrive', function(event) arrival = event guard:destroy() end)
        sent = agent:walkTo(m.vec2(200, 0))
        aside = 0
    )");
    // clang-format on

    fixture.frames(5);
    EXPECT_EQ(lua("return tostring(sent) .. ' ' .. tostring(agent.crowd == crowd) .. ' ' .. tostring(agent.mesh == mesh) .. ' ' .. tostring(navigation2d.crowd(world) == crowd) .. ' ' .. agent.state .. ' ' .. agent.target.x"), "true true true true walking 200.0");
    fixture.runLua("cart.y = 0");
    ASSERT_TRUE(fixture.frameWithin(900, [this] { return lua("if guard.valid then aside = math.max(aside, math.abs(guard.y)) end return arrival ~= nil") == "true"; }));
    EXPECT_EQ(lua("return tostring(aside > 60) .. ' ' .. tostring(math.abs(arrival.position.x - 200) < 4) .. ' ' .. tostring(arrival.partial) .. ' ' .. crowd.count"), "true true false 0");
    EXPECT_NE(lua("navigation2d.agent(cart:component('obstacle2d'))").find("An agent needs a component of the type \"agent2d\"."), std::string::npos);
    EXPECT_EQ(lua("navigation2d.setMesh(world, nil) return tostring(navigation2d.mesh(world))"), "nil");
}

TEST_F(Navigation2DTest, MovesAvoidingAgentsWithoutOverlaps) {
    // clang-format off
    fixture.runLua(R"(
        avoidance = navigation2d.newAvoidance({separation = 0.25})
        a = avoidance:addAgent({position = {0, 0}, radius = 5, maxSpeed = 50})
        b = avoidance:addAgent({position = {200, 4}, radius = 5, maxSpeed = 50})
        avoidance:setTarget(a, {200, 0})
        avoidance:setTarget(b, {0, 4})
        closest = math.huge
        for _ = 1, 300 do
            avoidance:step(1 / 30)
            closest = math.min(closest, (avoidance:position(a) - avoidance:position(b)):length())
        end
    )");
    // clang-format on

    EXPECT_EQ(lua("return tostring(closest >= 9.5) .. ' ' .. tostring((avoidance:position(a) - avoidance:target(a)):length() < 2) .. ' ' .. tostring((avoidance:position(b) - avoidance:target(b)):length() < 2)"), "true true true");
    EXPECT_EQ(lua("return avoidance.agentCount .. ' ' .. avoidance:radius(a) .. ' ' .. avoidance:maxSpeed(a) .. ' ' .. avoidance.separation .. ' ' .. avoidance.alignment"), "2 5.0 50.0 0.25 0.0");
    EXPECT_EQ(lua("avoidance.alignment = 0.5 avoidance.cohesion = 0.25 return avoidance.alignment .. ' ' .. avoidance.cohesion"), "0.5 0.25");

    EXPECT_EQ(lua("avoidance:clearTarget(a) avoidance:step(1) avoidance:step(1) return tostring(avoidance:target(a)) .. ' ' .. avoidance:velocity(a):length()"), "nil 0.0");
    EXPECT_EQ(lua("avoidance:setPreferredVelocity(a, {0, 20}) avoidance:step(0.5) return avoidance:velocity(a).y .. ' ' .. avoidance:preferredVelocity(a).y .. ' ' .. tostring(avoidance:target(a))"), "20.0 20.0 nil");
    EXPECT_EQ(lua("avoidance:setPosition(a, {500, 500}) return avoidance:position(a).x"), "500.0");

    // A wall between an agent and its target makes it walk around the wall instead of through it.
    // clang-format off
    fixture.runLua(R"(
        avoidance.separation, avoidance.alignment, avoidance.cohesion = 0, 0, 0
        avoidance:addObstacle({{-50, 100}, {50, 100}})
        avoidance:setPosition(a, {0, 60})
        avoidance:setTarget(a, {0, 140})
        crossed = false
        for _ = 1, 120 do
            local before = avoidance:position(a)
            avoidance:step(1 / 30)
            local after = avoidance:position(a)
            if before.y < 100 and after.y >= 100 and math.abs(after.x) < 50 then crossed = true end
        end
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(crossed)"), "false");
    EXPECT_EQ(lua("avoidance:clearObstacles() return tostring(avoidance:removeAgent(b)) .. tostring(avoidance:removeAgent(b)) .. tostring(avoidance:hasAgent(b)) .. ' ' .. avoidance.agentCount"), "truefalsefalse 1");
    EXPECT_EQ(lua("c = avoidance:addAgent() return tostring(c ~= b) .. ' ' .. tostring(avoidance:hasAgent(b)) .. ' ' .. tostring(avoidance:hasAgent(c))"), "true false true");
    EXPECT_NE(lua("avoidance:position(b)").find("is not in the avoidance."), std::string::npos);

    EXPECT_NE(lua("avoidance:addObstacle({{0, 0}})").find("at least two points"), std::string::npos);
    EXPECT_NE(lua("avoidance:step(0)").find("positive and finite time"), std::string::npos);
    EXPECT_NE(lua("avoidance:position(99)").find("Agent 99 is not in the avoidance."), std::string::npos);
    EXPECT_NE(lua("avoidance:addAgent({speed = 1})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(lua("avoidance:addAgent({radius = -1})").find("positive and finite time horizons"), std::string::npos);

    // Values that are not finite never reach the step, and targets far across the float range still pull at full speed.
    EXPECT_EQ(lua("avoidance:addAgent({velocity = {0 / 0, 0}})"), "error: test:1: An agent of an avoidance needs a finite position, velocity, radius, speed and neighbor distance and positive and finite time horizons.");
    EXPECT_EQ(lua("avoidance:addAgent({obstacleTimeHorizon = math.huge})"), "error: test:1: An agent of an avoidance needs a finite position, velocity, radius, speed and neighbor distance and positive and finite time horizons.");
    EXPECT_EQ(lua("avoidance.cohesion = 0 / 0"), "error: test:1: The flocking weights of an avoidance must be finite numbers.");
    EXPECT_EQ(lua("avoidance:addObstacle({{0, 0}, {math.huge, 0}})"), "error: test:1: An obstacle of an avoidance needs finite points.");
    EXPECT_EQ(lua("avoidance:setPosition(a, {0 / 0, 0})"), "error: test:1: The positions, targets and velocities of an avoidance must be finite.");
    EXPECT_EQ(lua("avoidance:setTarget(a, {math.huge, 0})"), "error: test:1: The positions, targets and velocities of an avoidance must be finite.");
    EXPECT_EQ(lua("avoidance:setPreferredVelocity(a, {0, -math.huge})"), "error: test:1: The positions, targets and velocities of an avoidance must be finite.");
    EXPECT_EQ(lua("avoidance:setPosition(a, {-3e38, 0}) avoidance:setTarget(a, {3e38, 0}) avoidance:step(0.5) return avoidance:velocity(a).x"), "50.0");
}

TEST_F(Navigation2DTest, SteersWithFlockingAndAvoidance) {
    fixture.runLua("agent = navigation2d.newSteeringAgent({maxSpeed = 100})");

    EXPECT_EQ(lua("local force = agent:alignment({{0, 10}, {0, 30}}) return force.x .. ' ' .. force.y"), "0.0 100.0");
    EXPECT_EQ(lua("local force = agent:cohesion({{10, 0}, {30, 0}}) return force.x .. ' ' .. force.y"), "100.0 0.0");
    EXPECT_EQ(lua("return agent:alignment({}):length() .. ' ' .. agent:cohesion({}):length()"), "0.0 0.0");

    EXPECT_EQ(lua("return agent:avoid({{center = {50, 5}, radius = 10}}, 100):length()"), "0.0");
    EXPECT_EQ(lua("agent.velocity = {100, 0} local force = agent:avoid({{center = {50, 5}, radius = 10}}, 100) return tostring(force.x == 0 and force.y < -50 and force.y > -60)"), "true");
    EXPECT_EQ(lua("return agent:avoid({{{50, 50}, 10}}, 100):length() .. ' ' .. agent:avoid({{center = {150, 0}, radius = 10}}, 100):length()"), "0.0 0.0");
}

} // namespace haylen::lua::navigation2d
