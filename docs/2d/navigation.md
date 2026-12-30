# 🧭 Navigation

This guide shows how characters find their way and move through the world with the module `haylen.navigation2d`. It covers paths over tile grids, waypoint graphs and navigation meshes, the fields that guide many units at once, steering that makes motion smooth, crowds that walk a mesh together, nodes that walk and carve the mesh of their world and agents that avoid each other without one. It explains how to pick a method, how the parts combine, how to keep long searches off the frame and what each part costs. Read it before you add enemies that chase, units that obey clicks or crowds that walk a town. The [`haylen.navigation2d` reference](../lua-api/navigation2d.md) lists every function, option and error.

## Planning and moving

Navigation has two jobs:

- Planning decides where to go: a route around walls from here to there. Grids, graphs and meshes plan routes, and Dijkstra maps and flow fields plan for many units at once.
- Moving decides how to go: speeding up, turning smoothly, slowing down at the goal and keeping clear of others. Steering agents move one character, crowds move many together on a mesh, and an avoidance keeps many apart without one.

A unit usually does both. It plans a route once, when its goal changes, and it moves along the route every frame. Planning is the expensive part, so it happens rarely. Moving is cheap, so it happens every frame.

## Pick a method

| The game has | Use |
| --- | --- |
| A tile map and one unit at a time that plans a route, with terrain costs | [`grid:findPath`](../lua-api/navigation2d.md#gridfindpathstart-goal-options) of a `NavGrid2D`, with [A\*](#how-a-search-works), the usual path search, by default and weighted A\* to trade length for speed. |
| Large open grids where every cell costs the same | `grid:findPath` with [jump point search](#how-a-search-works). |
| Many long searches on a large grid that changes a little at a time | [`grid:hierarchicalPathfinder`](../lua-api/navigation2d.md#gridhierarchicalpathfinderoptions), which plans over clusters and updates only the clusters that changed. |
| Many units that head to the same goals, as in strategy and tower defense games | [`grid:flowField`](../lua-api/navigation2d.md#gridflowfieldgoals-options), which every unit reads in constant time. |
| Monsters that chase or flee the player and weigh several goals | [`grid:dijkstraMap`](../lua-api/navigation2d.md#griddijkstramapsources-options), whose `map:flee` turns a chase into an escape. |
| Waypoints that a designer places, roads, and doors that open and close | A [`NavGraph2D`](../lua-api/navigation2d.md#navgraph2d). |
| Open levels without a grid, with paths that hug corners and keep a radius clear, areas that cost more and obstacles that move | A [`NavMesh2D`](../lua-api/navigation2d.md#navmesh2d). |
| Characters of a level that walk by themselves and go around what stands in their way | The components [`agent2d` and `obstacle2d`](#agents-and-obstacles-on-nodes) of the nodes of the level. |
| Smooth motion of one character toward a target | A [`SteeringAgent2D`](../lua-api/navigation2d.md#steeringagent2d), with seek, flee, arrive, flocking, obstacle avoidance and wander. |
| Hundreds or thousands of agents that walk a level together | A [`Crowd2D`](../lua-api/navigation2d.md#crowd2d) on a navigation mesh, which plans the path of every agent and keeps the agents apart. |
| Hundreds or thousands of agents that must not overlap, guided by targets or a flow field | An [`Avoidance2D`](../lua-api/navigation2d.md#avoidance2d), which picks for every agent in each step a velocity that hits no neighbor. |

The choice between a grid, a graph and a mesh follows the shape of the world. A world made of tiles fits a grid, since its cells are the cells of the map. A world where only a few places matter, such as the stops of a bus line or the rooms of a house, fits a graph. A world of free shapes, such as a field with rocks and buildings, fits a mesh, whose paths are short and straight and keep large agents away from walls.

## Grids

A [`NavGrid2D`](../lua-api/navigation2d.md#navgrid2d) has one cell per tile. Each cell is walkable or blocked and has a cost, the price of entering it. A cost of 1 is plain ground, and higher costs make paths go around, such as a swamp of cost 4 next to a road of cost 1. A path never enters a blocked cell, and cells outside the grid count as blocked.

Cells count from 0 by column and row, like the cells of Tiled. Hexagonal and staggered grids use the same offset coordinates as the hexagonal and staggered maps of Tiled. So `map:worldToCell` of [`haylen.tiled`](../lua-api/tiled.md#mapworldtocellx-y) gives the cell of any world point.

```lua
local assets = require('haylen.assets')
local navigation2d = require('haylen.navigation2d')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/island.tmj'))
local grid = navigation2d.newGrid(map.width, map.height)

-- Every cell of the water layer is blocked, and every cell of the sand layer is slow.
for row = 0, map.height - 1 do
    for column = 0, map.width - 1 do
        if map:tile('water', column, row) ~= 0 then
            grid:setWalkable({column, row}, false)
        elseif map:tile('sand', column, row) ~= 0 then
            grid:setCost({column, row}, 2)
        end
    end
end

local hero = {x = 100, y = 140}
local column, row = map:worldToCell(hero.x, hero.y)
local path, cost = grid:findPath({column, row}, {40, 25})
print(path and #path, cost)
```

### How a search works

A path search starts at the start cell and grows outward, always from the cell whose path so far plus its guess of the distance left is lowest. This is A\*. The guess is called the heuristic. A heuristic that never guesses too long finds the cheapest path. The default heuristic is exact on open ground, so A\* finds the cheapest path and visits few cells.

Three options trade the quality of the path for speed:

- A `weight` above 1 makes the search trust its guess more. It visits fewer cells, and the path costs at most `weight` times the cheapest one.
- Jump point search, `jumpPoint = true`, skips over runs of open ground. It finds paths as cheap as A\* and visits far fewer cells on large open maps. It needs a square or staggered grid where every cell costs 1.
- A hierarchical path finder, described below, plans over large blocks of the grid first.

The property `grid.expandedCount` tells how many cells the last search visited, so the app can measure what an option saves.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(256, 256)
for row = 0, 200 do
    grid:setWalkable({128, row}, false)
end

grid:findPath({0, 0}, {255, 0})
local plain = grid.expandedCount
grid:findPath({0, 0}, {255, 0}, {jumpPoint = true})
print('A* visited ' .. plain .. ' cells, jump point search ' .. grid.expandedCount .. '.')
```

### Smooth paths

A grid path walks from cell to cell, so it zigzags on diagonals. The option `smooth = true` keeps only the cells where the path must turn, and a unit walks straight between them. The method [`grid:lineOfSight`](../lua-api/navigation2d.md#gridlineofsightfrom-to) tells whether a straight walk between two cells is clear, such as to skip the path entirely when the goal is in view. Smoothing looks at walls only, so a smoothed path may cross costly cells that the search avoided.

### Large grids that change

A [hierarchical path finder](../lua-api/navigation2d.md#hierarchicalpathfinder2d) splits the grid into square clusters, such as 16 by 16 cells, and finds the entrances between them. A search first plans over the small graph of entrances, and then finds the cells only along the chosen clusters. Long searches on large grids get much faster, and the paths stay within a few percent of the cheapest one.

When cells change, such as a wall that the player builds, call `router:update` with the cells that changed. It rebuilds only the clusters around them, so a change costs little however large the grid is.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(512, 512)
local router = grid:hierarchicalPathfinder({clusterSize = 32})

-- The player builds a wall, and only the clusters around it rebuild.
for column = 100, 140 do
    grid:setWalkable({column, 300}, false)
end
router:update({100, 300}, {140, 300})

local path = router:findPath({0, 0}, {511, 511})
print(path and #path)
```

## Many units, one goal

A path search answers one unit. When many units head to the same place, as the enemies of a tower defense game do, one search per unit wastes work. A field answers every unit at once: it is computed once for the whole grid, and each unit reads its own cell.

- A [flow field](../lua-api/navigation2d.md#flowfield2d) stores, for every cell, the step toward the nearest goal. A unit reads the direction of its cell and moves that way. A thousand units cost one field and a thousand reads.
- A [Dijkstra map](../lua-api/navigation2d.md#dijkstramap2d) stores, for every cell, the cost of the walk to the nearest source. A unit steps downhill, toward lower values. Each source can carry a value, so a pile of gold that should pull harder than a lever gets a lower value.

Compute a field when the goals or the walls change, not every frame.

```lua
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local tile = 32
local grid = navigation2d.newGrid(40, 30)
for row = 5, 25 do
    grid:setWalkable({20, row}, false)
end
local base = {39, 15}
local field = grid:flowField({base})

local creeps = {}
for index = 1, 300 do
    creeps[index] = {x = 16 + (index % 5) * 8, y = 16 + index % 30 * tile}
end

scene.push({
    update = function(self, dt)
        for _, creep in ipairs(creeps) do
            local direction = field:direction({creep.x // tile, creep.y // tile})
            creep.x = creep.x + direction.x * 60 * dt
            creep.y = creep.y + direction.y * 60 * dt
        end
    end,
})
```

### Chase and flee

Dijkstra maps suit the monsters of a roguelike. A map whose source is the player makes a monster chase: it steps downhill. A flee map makes it run away. A flee map is not just the chase map turned upside down, which would send a monster into the nearest corner. The method [`map:flee`](../lua-api/navigation2d.md#mapfleecoefficient) scales the values and walks the map again, so the lowest cells are the far ones with open space beyond, and a fleeing monster runs along escape routes instead.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(30, 20)
local player = {x = 10, y = 10}
local goblin = {x = 14, y = 10, scared = true}

local danger = grid:dijkstraMap({player})
if goblin.scared then
    danger:flee()
end
local x, y = danger:next({goblin.x, goblin.y})
if x then
    goblin.x, goblin.y = x, y
end
print(goblin.x, goblin.y)
```

## Waypoint graphs

A [`NavGraph2D`](../lua-api/navigation2d.md#navgraph2d) is a set of points with connections between them. The designer places the points, such as the doors of a building, the stops of a train or the corners of a race track, and connects the ones a character may walk between. The app picks the id of each point, so ids can match the objects of a map.

A connection may go one way, such as a ledge to jump down from. A point has a weight that makes it costlier to pass, such as a guarded door. A point can be turned off with `graph:setEnabled`, and paths avoid it until it is turned on again, which suits doors and bridges that open and close.

```lua
local navigation2d = require('haylen.navigation2d')

local house = navigation2d.newGraph()
house:addPoint(1, {0, 0})
house:addPoint(2, {200, 0})
house:addPoint(3, {200, 150})
house:addPoint(4, {0, 150})
house:addPoint(5, {100, 75}, 4)
house:connect(1, 2)
house:connect(2, 3)
house:connect(3, 4)
house:connect(4, 1)
house:connect(1, 5)
house:connect(5, 3)

-- The hall through point 5 is shorter, but its weight makes the walk around cheaper.
local route = house:findPath(1, 3)
print(table.concat(route, ' > '))

-- A locked door takes point 2 out until it opens again.
house:setEnabled(2, false)
route = house:findPath(1, 3)
print(table.concat(route, ' > '))
```

A character joins the graph at the point closest to it, which [`graph:closestPoint`](../lua-api/navigation2d.md#graphclosestpointposition-options) finds. It leaves the graph at the point closest to its goal. The method [`graph:distances`](../lua-api/navigation2d.md#graphdistancessource) gives the cost from one point to every other, such as to find the nearest open shop.

## Navigation meshes

A [`NavMesh2D`](../lua-api/navigation2d.md#navmesh2d) covers the walkable area of a level with triangles. It builds from a [`SourceGeometry2D`](../lua-api/navigation2d.md#sourcegeometry2d), the polygons, boxes and circles of the level, each with its area. The area `ground` is the default, the area `none` cuts a hole, such as a wall, a rock or a pond, and any other name, such as `road` or `swamp`, marks ground that a filter gives a cost. Polygons paint their areas in the order they are added, so a road added after the ground wins where they overlap, and a hole cuts every polygon added before it. The outlines come from anywhere: the collision objects of a Tiled map through [`map:objectOutlines`](../lua-api/tiled.md#mapobjectoutlineslayer), the shapes of physics bodies, or polygons that code makes.

The mesh lies in square tiles of `tileSize` units. Each tile is a triangulation of its own, so tiles build side by side on the job system, the worker threads of the engine, and a change rebuilds only the tiles it touches. A large level builds in the background with [`navigation2d.buildNavMeshAsync`](../lua-api/navigation2d.md#navigation2dbuildnavmeshasyncgeometry-settings), and [`mesh:encode`](../lua-api/navigation2d.md#meshencode) writes the mesh into the bytes of a `.navmesh2d` file, which the asset type `navMesh2d` loads with the package, so a level that never changes ships its mesh instead of building it. The file keeps the triangles of every tile, so reading it triangulates nothing, and the reader checks every count, index, neighbor and area before it uses them.

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addPolygon({{0, 0}, {1200, 0}, {1200, 800}, {0, 800}})
level:addPolygon({{0, 380}, {1200, 380}, {1200, 420}, {0, 420}}, {area = 'road'})
level:addBox({400, 300}, {100, 150}, {area = 'none'})
level:addCircle({center = {800, 450}, radius = 120}, {area = 'none'})
local mesh = navigation2d.buildNavMesh(level, {tileSize = 256})
print(mesh.tileCount, mesh.polygonCount, mesh.areas[2]) -- road is area 2
```

A path through a mesh goes from triangle to triangle and is then pulled tight like a string, so it turns only at corners. Its points are world positions, not cells, so units walk straight lines between them. A path answers one of three ways, so an app never mistakes a wrong path for a right one: its `status` is `'complete'` when it reaches the goal, `'partial'` when it ends at the point closest to the goal that the start reaches, such as when the goal lies behind a closed gate, and `'outside'`, with no points, when the start or the goal is off the mesh.

A mesh path also knows the size of the agent. Give `mesh:findPath` the option `radius`, and the path keeps that far from every wall. It skips passages narrower than the agent, and it turns a little away from each corner, so a large unit never scrapes along a wall. An agent pressed against a wall, or sent to a point on one, first steps to a place where it has room, so a click next to a wall still gives a path.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local level = navigation2d.newSourceGeometry()
level:addPolygon({{0, 0}, {1200, 0}, {1200, 800}, {0, 800}})
level:addPolygon({{300, 150}, {500, 150}, {500, 450}, {300, 450}}, {area = 'none'})
level:addPolygon({{700, 300}, {900, 250}, {950, 600}, {650, 650}}, {area = 'none'})
local mesh = navigation2d.buildNavMesh(level)

local ogre = navigation2d.newSteeringAgent({position = {100, 100}, maxSpeed = 140})
local radius = 24

scene.push({
    update = function(self, dt)
        if input.mousePressed() then
            -- A click on an obstacle moves to the closest walkable point instead.
            local x, y = camera:screenToWorld(input.mousePosition())
            local goal = mesh:findNearest({x, y}, {searchExtents = {200, 200}})
            local path = goal and mesh:findPath(ogre.position, goal.position, {radius = radius})
            self.route = path and path.status ~= 'outside' and path.points or nil
            self.next = 2
        end
        local point = self.route and self.route[self.next]
        if point then
            local last = self.next == #self.route
            ogre:apply(last and ogre:arrive(point, 80) or ogre:seek(point), dt)
            if not last and (ogre.position - point):length() < 12 then
                self.next = self.next + 1
            end
        end
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawCircle(ogre.position.x, ogre.position.y, radius, '#FFB06040')
    end,
})
```

Every other query works on the same triangles:

| Query | Answers |
| --- | --- |
| [`mesh:findNearest`](../lua-api/navigation2d.md#meshfindnearestpoint-options) | The point of the mesh closest to a point, within the search extents, with its area. Use it to snap a click to the ground. |
| [`mesh:raycast`](../lua-api/navigation2d.md#meshraycaststart-end-options) | Where a straight walk stops at a wall, or `nil` when it reaches its end. Use it to tell whether an agent sees its goal. |
| [`mesh:moveAlongSurface`](../lua-api/navigation2d.md#meshmovealongsurfacestart-end-options) | Where a move stops on the mesh as it slides along the walls it meets. Use it for a character that the player steers. |
| [`mesh:findDistanceToWall`](../lua-api/navigation2d.md#meshfinddistancetowallpoint-radius-options) | The closest wall and its normal, such as to keep a camera off walls. |
| [`mesh:findRandomPoint`](../lua-api/navigation2d.md#meshfindrandompointoptions-and-meshfindrandompointaroundcenter-radius-options) | A point where every unit of area is as likely as any other, across the mesh or within a radius that the center reaches, such as for spawns and wandering. |

### Areas and filters

A [`NavQueryFilter2D`](../lua-api/navigation2d.md#navqueryfilter2d) that [`mesh:newFilter`](../lua-api/navigation2d.md#meshnewfilteroptions) makes gives each area a cost and keeps the queries off the areas it excludes. A path through an area costs its length times the cost of the area, so a cost of 4 on `swamp` makes a unit walk four units around before it wades one. Each query and each agent of a crowd takes its own filter, so a boat and a soldier share one mesh.

```lua
local navigation2d = require('haylen.navigation2d')

local valley = navigation2d.newSourceGeometry()
valley:addPolygon({{0, 0}, {800, 0}, {800, 600}, {0, 600}})
valley:addBox({400, 300}, {60, 300}, {area = 'swamp'})
local mesh = navigation2d.buildNavMesh(valley)
local wader = mesh:newFilter({costs = {swamp = 4}})
local walker = mesh:newFilter({excluded = {'swamp'}})
print(mesh:findPath({100, 300}, {700, 300}, {filter = wader}).status) -- complete
print(mesh:findPath({100, 300}, {700, 300}, {filter = walker}).status) -- partial
```

### Obstacles and links

An obstacle carves the mesh while it stands, such as a crate, a cart or a closed gate. A circle, a box or a polygon of [`mesh:addObstacle`](../lua-api/navigation2d.md#meshaddobstacleobstacle-meshsetobstacleid-obstacle-and-meshremoveobstacleid) cuts the tiles that it touches, and those tiles rebuild on the task pool and take their place at the start of a later frame, while the rest of the mesh keeps answering. Paths keep the radius of their agent away from an obstacle as from every wall. [`mesh:updatedAsync`](../lua-api/navigation2d.md#meshupdatedasyncoptions) answers once every tile is in place. A change of the world that is not an obstacle, such as a wall that falls, builds its tiles again from new geometry with [`mesh:rebuildAsync`](../lua-api/navigation2d.md#meshrebuildasyncgeometry-rect-options).

A link joins two places that the mesh does not connect: a jump over a river, a ladder or a teleporter. Paths use links like any triangle, at the cost of their area, and a link that is not bidirectional goes one way only, such as a drop that nobody climbs back up. The item of `links` at a point of a path is the id of the link that starts there, so the app knows where an agent jumps.

```lua
local haylen = require('haylen')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local yard = navigation2d.newSourceGeometry()
yard:addPolygon({{0, 0}, {800, 0}, {800, 400}, {0, 400}})
yard:addBox({400, 200}, {20, 220}, {area = 'none'})
local mesh = navigation2d.buildNavMesh(yard, {tileSize = 200})
local jump = mesh:addLink({370, 200}, {430, 200}, {kind = 'jump', bidirectional = false})

local level = {}

function level:enter()
    local crate = mesh:addObstacle({shape = 'box', position = {200, 200}, halfExtents = {40, 180}})
    haylen.spawn(function()
        mesh:updatedAsync():await()
        local path = mesh:findPath({100, 200}, {700, 200}, {radius = 8})
        for index, link in ipairs(path.links) do
            if link == jump then
                print(path.status .. ' path jumps at point ' .. index)
            end
        end
        mesh:removeObstacle(crate)
    end, {owner = self})
end

scene.push(level)
```

### Backends

A backend is the code that builds the meshes, reads their files and answers their queries and crowds. The built-in backend is `delaunay`, which triangulates the walkable polygons of every tile with a constrained Delaunay triangulation and finds paths for agents of any radius through the triangles. The [optional built-in plugin](../core/plugins.md#optional-built-in-plugins) `haylen.navigation2d.delaunay` adds it, so an app whose plugin brings another backend removes `haylen.navigation2d.delaunay` in `engine.remove` and ships without it.

The plugin of 2D navigation keeps the backends in a `navigation2d::BackendRegistry2D`. Every build, every decode of a `.navmesh2d` file and every crowd goes through the backend that the registry selects, so the Lua API stays the same whatever backend answers. The key `backend` of the `navigation2d` section of `haylen.json` names the backend of the app, such as `{"navigation2d": {"backend": "delaunay"}}`, and without it the registry selects the first backend it gets. A mesh keeps the part that its backend made for it, so a mesh built before a backend left keeps answering.

A C++ plugin brings a backend by deriving `navigation2d::Backend2D`, which builds and decodes, `navigation2d::NavMeshBackend2D`, which holds one mesh and answers its queries, obstacles, links and rebuilds, and `navigation2d::CrowdBackend2D`, which moves the agents of one crowd. These are the same three parts as the backends of [3D navigation](../3d/navigation.md#backends). `NavMesh2D` and `Crowd2D` check every value before it reaches the backend, so a backend never repeats those checks. The plugin adds its backend in its `start`, which runs after the plugin of 2D navigation:

<!-- example
struct SquareCellBackend : haylen::navigation2d::Backend2D {
    std::string_view getName() const noexcept override;
    std::unique_ptr<haylen::navigation2d::NavMeshBackend2D> bake(const haylen::navigation2d::SourceGeometry2D& source, const haylen::navigation2d::NavMeshSettings2D& settings) const override;
    std::unique_ptr<haylen::navigation2d::NavMeshBackend2D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;
};
struct GridNavigationPlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/core/Engine.hpp"

void GridNavigationPlugin::start(haylen::core::Engine& engine) {
    haylen::navigation2d::BackendRegistry2D& backends = engine.getService<haylen::navigation2d::Navigation2DPlugin>().getBackends();
    backends.add(std::make_shared<SquareCellBackend>(), getLifetime());
    backends.select("squareCells");
}
```

The backend joins under an owner, here the plugin, and leaves the registry when the owner ends or when the `core::Connection` that `add` returns is disconnected. A selected backend that left stays selected by its name, so a new mesh fails with a sentence that lists the registered backends and never takes another one in silence.

Plugins written in C, or in any language that reaches C, and plugins that ship prebuilt binaries add their backends through the registry `haylen.navigation2d.Backends2D` of the [plugin contract](../tools/contract.md). Its interfaces `Backend2D`, `NavMesh2D` and `Crowd2D` hold the same three parts as tables of functions. Each backend joins under an owner and leaves when the owner ends, and `find` hands a plugin the built-in `delaunay`, so a backend can wrap it, such as to count its builds. When a plugin calls a mesh or a crowd of the engine, the engine checks each value the way it checks the values of scripts and answers `invalid` with a sentence that names the mistake. Every function is listed in [the contract reference](../reference/contract.md):

<!-- example
class CountingBackend;
extern std::unique_ptr<CountingBackend> backend;
extern HaylenObject backendsObject;
extern HaylenOwner owner;
struct CountingPlugin {
    void start(haylen::core::Engine& engine);
};
-->
```cpp
#include "haylen/2d/navigation/Backend2DProvider.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/core/Engine.hpp"

class CountingBackend final : public haylen::navigation2d::Backend2DProvider {
  public:
    explicit CountingBackend(haylen::navigation2d::Backend2DClient inner) noexcept : Backend2DProvider(this), delaunay(inner) {}

    std::string_view getName() noexcept override {
        return "counting";
    }

    haylen::navigation2d::NavigationCapabilities2D getCapabilities() noexcept override {
        return delaunay.getCapabilities();
    }

    haylen::navigation2d::NavMesh2DClient bake(const haylen::navigation2d::NavGeometry2D& geometry, const haylen::navigation2d::BakeSettings2D& settings) override {
        ++builds;
        return delaunay.bake(geometry, settings);
    }

    haylen::navigation2d::NavMesh2DClient decode(std::span<const std::byte> bytes, std::string_view file) override {
        return delaunay.decode(bytes, file);
    }

    int builds = 0;

  private:
    haylen::navigation2d::Backend2DClient delaunay;
};

void CountingPlugin::start(haylen::core::Engine&) {
    const haylen::navigation2d::Backends2DClient backends(backendsObject);
    backend = std::make_unique<CountingBackend>(backends.find("delaunay"));
    backends.add(backend->getClient(), owner);
}
```

#### Capabilities of a backend

Every backend builds meshes that answer the nearest point and the paths. Everything else is a capability, which a backend names in `getCapabilities` and brings with its functions. The built-in `delaunay` names every one. A small path finder, such as the [backend of open fields](../core/extending.md#a-backend-of-2d-navigation) of the guide of plugins, names none and leaves their functions out.

| Capability | What it opens to the app | Functions |
| --- | --- | --- |
| `files` | `.navmesh2d` files, and the bytes of [`mesh:encode`](../lua-api/navigation2d.md#meshencode) | `encode` of the mesh, `decode` of the backend |
| `walls` | `mesh:raycast`, `mesh:moveAlongSurface` and `mesh:findDistanceToWall` | `raycast`, `moveAlongSurface`, `findDistanceToWall` |
| `randomPoints` | `mesh:findRandomPoint` and `mesh:findRandomPointAround` | `findRandomPoint`, `findRandomPointAround` |
| `obstacles` | Obstacles | `addObstacle`, `setObstacle`, `removeObstacle`, `getObstacle` |
| `links` | Links, in the geometry and on the mesh, with the agents that cross them | `addLink`, `removeLink`, `getLink`, and `completeLink` and `readLinkEntries` of the crowd |
| `rebuilds` | `mesh:rebuildAsync` | `rebuild` |
| `triangles` | `mesh:triangles` | `readTriangles` |
| `crowds` | Crowds | `createCrowd`, with the crowd that it returns |
| `debugDrawing` | The debug drawing `navigation2d` | `debugDraw` of the mesh and of the crowd |

The functions `update` and `whenUpToDate` of a mesh belong to `obstacles`, `links` and `rebuilds` together, so a backend that names one of the three writes both, and a mesh of a backend that names none is always up to date.

An app that asks for a capability that its backend does not name gets the error `unsupported`, such as `The backend of the navigation mesh finds no walls.`. The links of a geometry ask for theirs before the build starts. The app asks first with [`navigation2d.capabilities`](../lua-api/navigation2d.md#navigation2dcapabilitiesbackend) or `mesh.capabilities`, and C++ with `Backend2D::getCapabilities` or `NavMesh2D::getCapabilities`.

The engine compares the functions with the capabilities: those of the backend as it is added, those of a mesh once it is built or read, and those of a crowd as it is made. A function that is missing for a named capability, or that is there for one without a name, fails with a sentence that names both.

### Meshes of the app from plugins

A plugin asks the meshes of the app for paths too, such as one that marks the way of a unit, and puts agents of its own into a crowd of the app. The service `haylen.navigation2d.NavMeshes2D` turns an object of the registered type `NavMesh2D` or `Crowd2D` into the interface of the same name. The object comes from an asset, as `getValue` of `haylen.assets.Assets` returns it for a `.navmesh2d` file, or from a script that passes its mesh or its crowd to a method of the plugin.

The plugin shares the object until it calls `release`, whatever the app does with its own reference. The engine rebuilds the tiles that changed, so a plugin that adds an obstacle calls nothing more. Whoever made a crowd steps it, while the engine steps the crowds of the worlds:

<!-- example
extern HaylenSink points;
extern HaylenObject assetsObject;
extern HaylenObject meshesObject;
extern HaylenOwner owner;
struct WayPlugin {
    float measure(haylen::math::Vec2 start, haylen::math::Vec2 goal);
};
-->
```cpp
#include "haylen/2d/navigation/NavMeshes2DClient.hpp"
#include "haylen/assets/AssetsClient.hpp"

float WayPlugin::measure(haylen::math::Vec2 start, haylen::math::Vec2 goal) {
    const haylen::assets::AssetsClient assets(assetsObject);
    const haylen::navigation2d::NavMeshes2DClient meshes(meshesObject);
    const HaylenHandle room = assets.load("navMesh2d", "levels/room.navmesh2d", {}, owner);
    const haylen::navigation2d::NavMesh2DClient mesh = meshes.fromInstance(assets.getValue(room));

    // Every area costs the same.
    std::array<float, 64> costs{};
    costs.fill(1.0F);
    const haylen::navigation2d::NavMesh2DClient::Query query{.filter = {.costs = costs}, .searchExtents = {20.0F, 20.0F}, .maxNodes = 4096, .maxPolygons = 1024, .maxPoints = 256, .radius = 8.0F};
    const float length = mesh.findPath(start, goal, query, points).length;
    mesh.release();
    assets.release(room);
    return length;
}
```

The call `preload` of `haylen.assets.Assets` loads the file in the background, which keeps a large mesh from holding a frame up. The sink `points` receives the corners of the path.

A plugin that makes its own rooms hands their mesh to scripts. It bakes the mesh with a backend that `find` of `haylen.navigation2d.Backends2D` returns, and `getInstance` returns it as an object of the registered type `NavMesh2D`, which a method, an event or an asset type of the plugin gives to a script, where it is the mesh of [`haylen.navigation2d`](../lua-api/navigation2d.md). The function `getCrowdInstance` does the same for a crowd:

```cpp
HaylenInstance RoomsPlugin::makeRoom(const haylen::navigation2d::NavGeometry2D& room) {
    const haylen::navigation2d::Backend2DClient delaunay = haylen::navigation2d::Backends2DClient(backendsObject).find("delaunay");
    mesh = delaunay.bake(room, {.tileSize = 512.0F, .maxObstacles = 32});
    return haylen::navigation2d::NavMeshes2DClient(meshesObject).getInstance(mesh);
}
```

The object is valid while the plugin holds the mesh, and the script that receives it keeps the mesh itself. A mesh that a backend of the plugin makes itself, without `delaunay` under it, first becomes a mesh of the engine through `fromBackend`, which wraps it the way the engine wraps every mesh of the backend that the app chose and takes the [capabilities](#capabilities-of-a-backend) of the mesh.

The meshes and the agents of a [world of nodes](#agents-and-obstacles-on-nodes) answer by the keys of their tree and node. The functions `setMesh`, `find` and `findCrowd` of the service give a world its mesh and return its mesh and its crowd by name, and `haylen.navigation2d.Agents2D` sends an agent on its way and tells what it does:

```cpp
// Returns false when no ground lies near the post.
bool PatrolPlugin::send(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 post) {
    return haylen::navigation2d::Agents2DClient(agentsObject).walkTo(tree, node, post);
}
```

## Steering

A path is a list of points. Walking it with fixed steps looks stiff: the unit turns sharply and stops at once. A [`SteeringAgent2D`](../lua-api/navigation2d.md#steeringagent2d) moves like a body with momentum. Each behavior returns the change of velocity it wants, the app adds the behaviors it uses, and `agent:apply` turns the velocity toward the sum, no faster than `maxForce` allows.

| Behavior | Use |
| --- | --- |
| `agent:seek` | Head for a point at full speed, such as the next point of a path. |
| `agent:arrive` | Head for a point and slow down to stop on it, such as the end of a path. |
| `agent:flee` | Run from a point. |
| `agent:separation`, `agent:alignment` and `agent:cohesion` | Flocking: keep apart, head the same way and stay together. |
| `agent:avoid` | Swerve around circles in the way, such as rocks. |
| `agent:wander` | Drift around smoothly with no goal, such as a fly or an idle animal. |

Weights mix the behaviors. A bird that seeks food with weight 1, keeps apart with weight 1.5 and follows the flock with weight 0.3 stays in its flock without bumping into the others.

```lua
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local birds = {}
for index = 1, 30 do
    birds[index] = navigation2d.newSteeringAgent({position = {index * 13 % 200, index * 29 % 200}, maxSpeed = 110, seed = index})
end
local food = {600, 300}

scene.push({
    update = function(self, dt)
        local positions, velocities = {}, {}
        for index, bird in ipairs(birds) do
            positions[index] = bird.position
            velocities[index] = bird.velocity
        end
        for _, bird in ipairs(birds) do
            local force = bird:seek(food) + bird:separation(positions, 30) * 1.5 + bird:alignment(velocities) * 0.3 + bird:cohesion(positions) * 0.2
            bird:apply(force, dt)
        end
    end,
})
```

Each behavior is a call from Lua, so steering suits tens or a few hundred agents. Larger groups belong in a crowd or an avoidance, which move every agent in C++.

## Crowds

A [`Crowd2D`](../lua-api/navigation2d.md#crowd2d) moves many agents on one mesh and keeps them clear of each other. Each agent plans a path for its radius toward its target, and the path requests of all agents share a budget of search steps in every step, so many new targets never stall a frame. Each agent steers toward the corners ahead, rounding them, slows down before the end of its path so that its `maxAcceleration` stops it on the target, and picks the velocity closest to the one it wants among those that hit no neighbor soon, through optimal reciprocal collision avoidance. Agents that still overlap after their move push each other apart, half of the way each, and the walls of the mesh stop every move, which then slides along them. Agents cross links by their kind: a teleport at once, a jump at the speed of the agent and a ladder at its climb speed, and an agent with `linkTraversal = 'manual'` waits at the start of a link until the app calls `crowd:completeLink`, such as after the animation of a climb.

Each agent finds its neighbors in a grid of cells as wide as three times the `maxAgentRadius` of the crowd, so a step grows with the agents times their neighbors and never with every pair of agents. The work of the agents spreads over the job system, and a step gives the same positions on one thread and on many, so a replay moves every agent the same way. The positions of every agent reach Lua in one call, [`crowd:readPositions`](../lua-api/navigation2d.md#crowdreadpositionsbuffer-first-and-crowdreadvelocitiesbuffer-first), into a float buffer in the order of `crowd.agents`, and `crowd:setTargets` sends every agent at once. So a crowd of thousands costs Lua two calls a frame.

```lua
local collections = require('haylen.collections')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local plaza = navigation2d.newSourceGeometry()
plaza:addPolygon({{0, 0}, {1600, 0}, {1600, 900}, {0, 900}})
plaza:addCircle({center = {800, 450}, radius = 120}, {area = 'none'})
local mesh = navigation2d.buildNavMesh(plaza, {tileSize = 400})
local crowd = navigation2d.newCrowd(mesh, {maxAgents = 1000, maxAgentRadius = 8})
for index = 0, 999 do
    crowd:addAgent({position = {40 + index % 25 * 20, 60 + index // 25 * 20}, radius = 6})
end

local targets = collections.newFloatBuffer(1000 * 2)
for index = 0, 999 do
    targets:set(index * 2 + 1, {1100 + index % 25 * 18, 60 + index // 25 * 20})
end
crowd:setTargets(targets)

local positions = collections.newFloatBuffer(1000 * 2)
scene.push({
    update = function(self, dt)
        crowd:step(dt)
        crowd:readPositions(positions)
    end,
})
```

A crowd sent to one point piles up around it, since the agents that arrived stand still and the rest walk around them. Give each agent of a group its own target, such as a place in a formation, and leave more than an agent of room between the targets.

## Agents and obstacles on nodes

Most apps never touch a crowd. A [world of nodes](nodes.md) holds its navigation meshes, and two components of its nodes do the rest: the `agent2d` walks its node over a mesh, and the `obstacle2d` carves the meshes around its node. The engine makes the crowd of each mesh and steps it in every update of the world, so agents stop with a paused world and leave with it.

```lua
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local level = navigation2d.newSourceGeometry()
        level:addBox({0, 0}, {600, 300})

        local world = scene.world(self)
        navigation2d.setMesh(world, navigation2d.buildNavMesh(level))

        local tree = nodes2d.tree(world)
        tree:add({name = 'crate', x = 0, y = 0}):addComponent('obstacle2d', {shape = 'box', halfExtents = m.vec2(40, 80)})
        local guard = tree:add({name = 'guard', x = -400, y = 0})
        local agent = navigation2d.agent(guard:addComponent('agent2d', {maxSpeed = 90}))
        agent:on('arrive', function() agent:walkTo(m.vec2(-guard.worldPosition.x, 0)) end, {owner = self})
        agent:walkTo(m.vec2(400, 0))
    end,
})
```

An agent tells the end of its walk with `arrive`. When no way leads to the target, the agent walks to the closest point it reaches, stands there for a moment and ends its walk with `partial`, so a script never waits for an arrival that cannot come. Agents that walk to one place stand around it: the first one arrives, and each one that the others hold off there arrives in the ring around it once it comes no closer for a moment, with its `position` where it stands. The method `agent:steer` moves it at a velocity instead, such as by a stick.

The event tells the three ends of a walk apart. With `partial` set to `true` no way led there. With `false` the agent arrived, and the distance from its `position` to the target says how: within its `stoppingDistance` it stands on the target, and farther away it stands beside the others that hold it.

```lua
local target = m.vec2(400, 0)
agent:on('arrive', function(event)
    if event.partial then
        print('No way leads there.')
    elseif (event.position - target):length() <= agent.component:get('stoppingDistance') then
        print('There.')
    else
        print('Beside the others that are there.')
    end
end, {owner = self})
agent:walkTo(target)
```

An agent that arrived beside the others stays there and never pushes on by itself. Once the place is free, such as after the first ones left, another `agent:walkTo` with the same target lets it go on to it. A game whose agents should wait for the place itself, such as a queue at a shop, asks again after a while for as long as the event tells of a place beside the others.

The crowds step in the update of the world before its components run, and the agents place their nodes before the scene updates, so a script reads each node where it is in the frame. The node belongs to the agent while it walks: an app that sets its position moves the agent there. An app that moves the node by itself sets `movesNode` to `false`.

A way keeps the radius of its agent from every wall, so agents of every size walk one mesh. A world holds several meshes under names of their own where the ground itself differs, such as `navigation2d.setMesh(world, sea, {name = 'water'})` for boats, which the property `mesh` of the component picks. An obstacle carves every mesh of its world. An obstacle that moves builds the tiles around it again each time it travelled its `moveThreshold`, so keep crowds for what moves all the time and obstacles for what stands most of the time, such as a parked cart or a closed gate.

### Show the way of a character

A painted character stands upright whichever way it walks, so an agent leaves the rotation of its node alone. The velocity of the agent tells the way: a character seen from the side flips its sprite, and one with a picture for each direction picks it by the angle.

```lua
function level:update()
    local velocity = self.agent.velocity
    if math.abs(velocity.x) > 10 then
        self.guard:component('sprite2d'):set('flipHorizontal', velocity.x < 0)
    end
end
```

A tank, a car or a character seen from above turns with its way. Paint it with its front to the right and give the component a `turnSpeed` in radians per second, such as 8.

### Characters that follow an agent

A character of [2D physics](physics.md) slides along walls and is pushed, so physics has the last word on where it stands. Its agent only tells it where to go. With `movesNode = false` the agent leaves the node to the app: the script moves the character by the velocity of the agent, puts the node where the character got to, and the agent follows the node. A character that a wall or a crowd holds back keeps its agent beside it, with its target and its way.

```lua
local function follow(self, seconds)
    self.hero:move(self.agent.velocity * seconds)
    self.node.worldPosition = self.hero.position
end

self.hero = self.physics:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12), position = m.vec2(-400, 0)})
self.node = nodes2d.tree(world):add({x = -400, y = 0})
self.agent = navigation2d.agent(self.node:addComponent('agent2d', {movesNode = false}))
self.agent:walkTo(m.vec2(400, 0))
```

An agent whose node leaves the mesh leaves the crowd too, and joins it again where the node comes back, still on its way to the target. An agent that crosses a [link](#obstacles-and-links) goes over it by itself, so the script takes the character over it from the event `link`, whose `from` and `to` say where, and sets `linkTraversal` to `'manual'` to say with `agent:completeLink` when it is across.

The reference lists every property of [the agent component](../lua-api/navigation2d.md#the-agent-component) and of [the obstacle component](../lua-api/navigation2d.md#the-obstacle-component). In C++, the class `navigation2d::Agent2D` is the handle of an agent:

<!-- example
struct Harbor {
    void start(haylen::core::Engine& engine, haylen::nodes::World& world, std::shared_ptr<haylen::navigation2d::NavMesh2D> mesh);
};
-->
```cpp
#include <memory>

#include "haylen/2d/navigation/Agent2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/World.hpp"

void Harbor::start(haylen::core::Engine& engine, haylen::nodes::World& world, std::shared_ptr<haylen::navigation2d::NavMesh2D> mesh) {
    auto& navigation = engine.getService<haylen::navigation2d::Navigation2DPlugin>();
    navigation.setMesh(world, std::move(mesh));

    const haylen::nodes2d::Node2D guard = world.getTree<haylen::nodes2d::NodeTree2D>()->add({.name = "guard"});
    const haylen::navigation2d::Agent2D agent(guard.addComponent(navigation.getAgentType()));
    agent.walkTo({400.0F, 0.0F});
}
```

## Avoidance without a mesh

An [`Avoidance2D`](../lua-api/navigation2d.md#avoidance2d) moves many agents and keeps them from overlapping where no mesh is needed, such as units that follow a grid path or a flow field. It uses optimal reciprocal collision avoidance, ORCA. Each step, every agent looks at its nearest neighbors and picks the velocity closest to the one it wants among those that will not hit a neighbor soon. Both agents of a pair share the effort, so they slide past each other without the jitter of agents that each dodge the whole way. Agents also keep clear of static obstacles, polygons or walls that `avoidance:addObstacle` adds.

The avoidance only avoids. Where an agent wants to go comes from the app, in one of two ways:

- The method `avoidance:setTarget` gives a point. The agent heads for it at full speed and stops on it.
- The method `avoidance:setPreferredVelocity` gives a velocity, such as the direction of a flow field times a speed, every frame.

An avoidance steps in C++ and spreads its work over the job system, so thousands of agents cost far less than steering them from Lua. Its steps are deterministic, so a replay moves every agent the same way.

Agents that all want the same spot, or that meet head on in a perfect circle, can stop in a standoff where each one politely waits for the others. ORCA allows it, because nobody collides. Give the targets a small random spread, or a little `separation`, and the standoff breaks.

### Recipe: a squad that follows a grid path

A squad of soldiers walks to a point that the player clicks. The grid plans one path for the whole squad. Each soldier walks the points of the path one by one, and the avoidance keeps the soldiers apart on the way. A small spread of each target keeps them from piling onto one spot.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local tile = 32
local grid = navigation2d.newGrid(50, 30)
for row = 0, 20 do
    grid:setWalkable({25, row}, false)
end

local camera = graphics2d.newCamera()
local avoidance = navigation2d.newAvoidance({separation = 0.2})
local squad = {}
for index = 1, 24 do
    local id = avoidance:addAgent({position = {64 + (index % 6) * 20, 64 + (index // 6) * 20}, radius = 8, maxSpeed = 100})
    squad[index] = {id = id, next = 1}
end

local function center(cell, index)
    -- Each soldier aims a little off the center of the cell, so they never all want one spot.
    local angle = index * 2.4
    return cell.x * tile + tile / 2 + math.cos(angle) * 6, cell.y * tile + tile / 2 + math.sin(angle) * 6
end

local route = nil

scene.push({
    update = function(self, dt)
        if input.mousePressed() then
            local x, y = camera:screenToWorld(input.mousePosition())
            local first = avoidance:position(squad[1].id)
            route = grid:findPath({first.x // tile, first.y // tile}, {x // tile, y // tile}, {smooth = true})
            for _, soldier in ipairs(squad) do
                soldier.next = 1
            end
        end

        if route then
            for index, soldier in ipairs(squad) do
                local cell = route[soldier.next]
                if cell then
                    local x, y = center(cell, index)
                    avoidance:setTarget(soldier.id, {x, y})
                    local position = avoidance:position(soldier.id)
                    local close = (position.x - x) ^ 2 + (position.y - y) ^ 2 < 24 * 24
                    if close and soldier.next < #route then
                        soldier.next = soldier.next + 1
                    end
                end
            end
        end

        avoidance:step(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        for _, soldier in ipairs(squad) do
            local position = avoidance:position(soldier.id)
            graphics2d.drawCircle(position.x, position.y, 8, '#FF60C0FF')
        end
    end,
})
```

When the units start in many places and head to one goal, a flow field fits better than one path. Each frame, set the preferred velocity of each agent to the direction of the field at its cell times its speed, and step the avoidance.

```lua
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local tile = 32
local grid = navigation2d.newGrid(40, 30)
local field = grid:flowField({{38, 15}})
local avoidance = navigation2d.newAvoidance()
local zombies = {}
for index = 1, 500 do
    zombies[index] = avoidance:addAgent({position = {20 + index % 25 * 24, 20 + index // 25 * 24}, radius = 6, maxSpeed = 40})
end

scene.push({
    update = function(self, dt)
        for _, id in ipairs(zombies) do
            local position = avoidance:position(id)
            local direction = field:direction({position.x // tile, position.y // tile})
            avoidance:setPreferredVelocity(id, {direction.x * 40, direction.y * 40})
        end
        avoidance:step(dt)
    end,
})
```

## Off the frame

A long search on a large map can take longer than a frame. Every expensive operation has a version whose name ends in `Async`: path searches, Dijkstra maps, flow fields, hierarchical path finders and the build and rebuilds of a navigation mesh. Each copies what it needs, runs on a worker thread and returns a promise. A wrong argument still raises at once, in the call, so mistakes show up where they happen.

A grid copies its cells once for background work and shares the copy between calls until a cell changes. So many units that ask for paths in the same frame copy the grid once.

Start the work with [`haylen.spawn`](../lua-api/haylen.md#haylenspawnfn-options) and the scene as its `owner`, and the task ends with the scene. A path that arrives after the scene left never touches a unit that is gone.

```lua
local haylen = require('haylen')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local level = {}

function level:enter()
    self.grid = navigation2d.newGrid(1024, 1024)
    self.unit = {x = 0, y = 0}
    haylen.spawn(function()
        local path = self.grid:findPathAsync({0, 0}, {1000, 900}, {jumpPoint = true}):await()
        self.unit.path = path
        print(path and #path or 'No path.')
    end, {owner = self})
end

scene.push(level)
```

The search works on a copy, so cells that change after the call do not affect it. A path can be stale when it arrives, and a unit that meets a new wall plans again.

## Debug drawing

The debug drawing `navigation2d` shows what the navigation knows over every canvas of the world, so a person sees at once why an agent takes a path or stops short. The edges of the triangles of every mesh draw in blue, the walls in white and the edges between tiles in a stronger blue. Each link draws an arrow from its start to its end in orange, with a head at every end that it leads to, and each obstacle draws its outline in red. Each agent of a crowd draws as a ring of its radius, green while it walks, orange on a link and red when it is not on the mesh, with a line of its velocity, the corners of its path ahead of it in yellow and a cross at its target, which turns red when the path ends short of it.

The drawing shows the meshes that the app holds, the ones that `navigation2d.buildNavMesh`, `navigation2d.buildNavMeshAsync`, `navigation2d.decodeNavMesh` and the `navMesh2d` assets make, and the crowds of `navigation2d.newCrowd` and of the worlds of nodes, for as long as the app keeps them. It turns on like every other drawing of the engine, with the key of the drawings, from the console or through [`debug.setDrawing`](../lua-api/debug.md#drawings).

```lua
local debugging = require('haylen.debug')

debugging.setDrawing('navigation2d', true)
```

A C++ app that makes its own meshes and crowds hands them to `Navigation2DPlugin::track` to draw them, and draws one into any debug drawing of a canvas with `NavMesh2D::debugDraw` and `Crowd2D::debugDraw`.

## Costs

Every algorithm runs in C++, so one call costs far less than the same work in Lua. What matters is how the cost grows:

| Method | Grows with | Advice |
| --- | --- | --- |
| `grid:findPath` | The cells it visits, which `grid.expandedCount` reports. The search buffers stay with the grid, so repeated searches allocate nothing. | Use jump point search on open grids with even costs, and a `weight` when a slightly longer path is fine. |
| Hierarchical path finder | Building: the whole grid. Each search: the entrances on the way plus the cells of the chosen clusters. `router:update`: the changed clusters and their neighbors. | Build it once, with the asynchronous version for large maps, and update it after changes. |
| `grid:flowField` and `grid:dijkstraMap` | Every reachable cell of the grid, once per computation. Reading a cell costs one call. | Compute again only when the goals or the walls change. |
| `NavGraph2D` searches | The points and connections it visits. `graph:closestPoint` checks every point. | Keep graphs to the places that matter. |
| `NavMesh2D` | Building: the polygons and their corners in every tile, side by side on the job system. An obstacle: the tiles it touches. Queries: the triangles along the way. | Ship `.navmesh2d` files for levels that never change, build the others in the background, and keep tiles small for meshes with many obstacles. |
| `SteeringAgent2D` | One Lua call per behavior per agent per frame. | Steer tens or hundreds of agents, and use a crowd or an avoidance for more. |
| `Crowd2D` | Paths: the triangles they visit, within the `pathBudget` of each step. Steps: the agents times their neighbors, which a grid of cells finds, spread over the job system. | Read every agent with `crowd:readPositions`, and lower `avoidance` for far agents. |
| `Avoidance2D` | The agents times their `maxNeighbors`, spread over the job system. | Lower `neighborDistance` and `maxNeighbors` for dense groups. |

The command `haylen engine bench --suite algorithms` times A\*, weighted A\*, jump point search, flow fields, hierarchical path finding, navigation mesh builds, paths and obstacles that move, and the steps of crowds and avoidances on the machine, as [the bench command](../tools/benchmarks.md) describes.

## C++

The C++ types live in `haylen/2d/navigation/` in the namespace `haylen::navigation2d`: `NavGrid2D` with `GridSearch2D`, `DijkstraMap2D`, `FlowField2D`, `HierarchicalPathfinder2D`, `Graph2D` with `GraphSearch2D`, `SourceGeometry2D`, `NavMeshSettings2D`, `NavMesh2D` with its queries, obstacles, links, rebuilds and files, the backends `Backend2D`, `NavMeshBackend2D` and `CrowdBackend2D` with their `BackendRegistry2D`, `NavQueryFilter2D`, `NavObstacle2D`, `NavLink2D`, `NavRayHit2D`, `Crowd2D`, `Agent2D`, `SteeringAgent2D`, `Wanderer2D` and `Avoidance2D`. The plugin `navigation2d::Navigation2DPlugin` keeps the backends, registers the asset type `navMesh2d` and the component types `agent2d` and `obstacle2d`, steps the crowds of the worlds of nodes and starts the rebuilds of the tiles of the meshes that it follows at the start of every frame. A C++ app that keeps a mesh of its own calls `mesh.update(&engine.getJobs())` once a frame instead.

The work that the `Async` functions of Lua run off the frame is C++ too, so a C++ app runs it the same way. `NavGrid2D::getSnapshot` gives the shared copy of the grid that background work reads, and `GridSearch2D::findPathAsync`, `DijkstraMap2D::computeAsync`, `FlowField2D::computeAsync`, `HierarchicalPathfinder2D::buildAsync` and `NavMesh2D::buildAsync` run on the task pool of the job system and call back on the frame thread with a [`core::Result`](../core/architecture.md#results-and-failures), which holds the value or the failure. A callback ends with its owner, so it never runs for an object that is gone.

```cpp
navigation2d::GridSearch2D::findPathAsync(engine.getJobs(), grid.getSnapshot(), {0, 0}, {120, 80}, {.jumpPoint = true}, [this](const core::Result<std::vector<spatial2d::Cell2D>>& result) {
    if (result.isOk()) {
        followPath(result.getValue());
    }
}, lifetimes.getLifetime());
```
