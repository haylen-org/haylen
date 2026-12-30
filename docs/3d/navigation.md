# 🧭 3D navigation

This guide shows how characters find their way through 3D worlds with the module `haylen.navigation3d`. It explains what a navigation mesh is, how a world bakes into one, how areas and filters change the way paths choose, how obstacles and links change the mesh while the app runs, how crowds move many agents at once, how agents that fly or swim find their way through a navigation volume, how graphs of waypoints find paths over places that the app picks, how steering agents move one body smoothly and what each part costs. Read it before you add enemies that chase the player through a level, units that obey clicks, a town full of walkers, birds, drones or fish. The [reference of `haylen.navigation3d`](../lua-api/navigation3d.md) lists every function with its options and errors, and the [coordinates of 3D](coordinates.md) give the meters and axes it measures in.

## The navigation mesh

A navigation mesh covers the ground that an agent can walk with convex polygons. A path finds the polygons between two points and then pulls itself tight like a string, so it turns only at the corners of walls. The mesh knows the size of the agent it was baked for: it keeps the radius of the agent away from walls, ledges and obstacles, leaves out the ground under ceilings lower than the agent and joins steps no higher than the agent climbs. So an agent that walks a path never scrapes a wall or walks into a ceiling.

A mesh serves one size of agent. A game with people and trucks bakes one mesh for each, with the `agentRadius` and `agentHeight` of each.

The mesh is cut into tiles, squares of the ground of `tileSize` meters. Each tile bakes on its own, so tiles bake in parallel on the job system, one tile rebuilds without the others, and an obstacle that moves changes only the tiles around it.

## Baking a world

A [`SourceGeometry3D`](../lua-api/navigation3d.md#sourcegeometry3d) collects what the mesh bakes from: the triangles of meshes, the shapes that physics uses, such as boxes, spheres, capsules and cylinders, terrain as a grid of heights, volumes that mark areas and links across gaps. The bake turns the triangles into voxels, the small boxes of a grid, of `cellSize` by `cellHeight` meters, keeps the voxels an agent can stand on, joins them into regions and outlines the regions with polygons. Smaller voxels follow the geometry more closely and bake slower, and a voxel about half the radius of the agent is a good start.

Triangles whose corners run counter-clockwise seen from above face up, as every front face of the engine does, so the floors and ramps of a level face up when the level faces out.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-30, 0, -30}, spacing = 60})
for index = 1, 12 do
    local x, z = (index % 4) * 12 - 18, (index // 4) * 14 - 16
    level:addBox(m.obb3d(m.vec3(x, 1, z), nil, m.vec3(2, 1, 1)))
end

local mesh = navigation3d.buildNavMesh(level, {agentRadius = 0.4, agentHeight = 1.8, agentMaxClimb = 0.5, tileSize = 24})
local path = mesh:findPath({-28, 0, -28}, {28, 0, 28})
print(#path.points .. ' points, ' .. string.format('%.1f', path.length) .. ' meters')
```

The bake of a level of many tiles takes long, so [`navigation3d.buildNavMeshAsync`](../lua-api/navigation3d.md#navigation3dbuildnavmeshasyncgeometry-settings) bakes every tile in a job of its own on the task pool and hands the mesh to the frame thread whole. A query never waits for a bake and never sees half of one.

### A mesh in the content of the app

A mesh that a level always uses bakes once, before the app ships. The command [`haylen app bake navmesh`](../reference/commands.md#app-bake-navmesh) reads the glTF file of the level and writes its mesh into a `.navmesh3d` file of the content, beside the model unless `--output` names another place:

```sh
haylen app bake navmesh my-app --model levels/harbor.glb --agent-radius 0.4 --area Lake=water --moving Gate
```

The meshes that stand still make the ground, each in the area that `--area` gives its node or a node above it. What the file animates and what `--moving` names stay out, so a gate that opens leaves its way free in the mesh, and an [obstacle](#obstacles) of a mesh baked with `--obstacles` closes the way while the gate is shut. The app adds its [links](#links) after it loads the mesh. Run the command again whenever the model changes, since no build bakes it.

A level that the app makes itself, such as one of its generators, bakes in Lua instead: the bytes of [`mesh:encode`](../lua-api/navigation3d.md#meshencode) are the same file, which the app keeps in its storage and [`navigation3d.decodeNavMesh`](../lua-api/navigation3d.md#navigation3ddecodenavmeshbytes-name) reads back. The command and both functions use the format of the built-in backend `recast`, so an app whose plugin brings another backend bakes with that backend in Lua.

The function `assets.load` reads the file on a worker thread. The reader treats every byte as hostile: it checks every count, index, area and voxel of the file, that each tile sits on its own column, that every polygon is convex and meets its neighbors edge to edge, that every polygon marks the edges of its outline and that no point lies so far away that its distances overflow, before the mesh takes any of it. The polygons that the voxels of an obstacle layer make pass the same checks of shape and neighbors before they reach the mesh. A file that breaks a rule fails with the sentence that it is damaged, so no file makes a query run forever or read past the mesh.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
print(mesh.tileCount .. ' tiles, ' .. mesh.polygonCount .. ' polygons')
```

### Partitions

The ground of a tile splits into regions before it becomes polygons, in one of three ways. `watershed`, the default, makes the most even polygons and suits most levels. `monotone` bakes fastest, with long thin polygons, which suits meshes that rebuild often. `layers` sits between them, and a mesh with obstacles always splits its tiles into layers.

## Areas and filters

Each piece of the geometry names its area, such as `road`, `water` or `door`. The area `ground` is the default, and the area `none` marks ground that is never walked, such as a hole that a volume cuts. A [`NavQueryFilter3D`](../lua-api/navigation3d.md#navqueryfilter3d) gives each area a cost and skips the areas it excludes. A path through an area costs its length times the cost of the area, so a cost of 4 on water makes an agent walk four meters around before it wades one. A cost is at least 1, since a cheaper area would let the search guess the rest of a path too long and miss the cheapest one.

```lua
local navigation3d = require('haylen.navigation3d')

local field = navigation3d.newSourceGeometry()
field:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-15, 0, -15}, spacing = 30, area = 'grass'})
field:addVolume({{-15, 0, 6}, {-15, 0, 9}, {15, 0, 9}, {15, 0, 6}}, -1, 1, {area = 'road'})
local mesh = navigation3d.buildNavMesh(field, {tileSize = 12})

local walker = mesh:newFilter({costs = {grass = 10}})
local cart = mesh:newFilter({excluded = {'grass'}})
print(mesh:findPath({-12, 0, 0}, {12, 0, 0}, {filter = walker}).length > 24) -- true
print(mesh:findNearest({0, 0, 0}, {filter = cart, searchExtents = {1, 1, 1}})) -- nil
```

A door that closes is an excluded area: name the volume of the doorway `door`, and the filter of a locked door excludes it. A crowd gives each agent its own filter, so a guard with the key walks through while the others go around.

## Paths

A path answers one of three ways, so an app never mistakes a wrong path for a right one:

- A complete path reaches the goal, and its `status` is `'complete'`.
- A partial path ends at the point closest to the goal that the start reaches, because the goal is cut off, such as behind a closed door or on a ledge too high to climb. Its `status` is `'partial'`, so the app can show that the way is blocked.
- An outside path has no points, and its `status` is `'outside'`, when the start or the goal is not within the search extents of the mesh, such as a click on the sky.

The search steps from polygon to polygon and weighs each step by the middles of their edges, which would bend a path across wide polygons toward their corners. So it also casts rays across the polygons it reaches, and takes the straight way where a ray is clear and costs less than the way through the polygon before, as the patch of the build guide on [shortcuts](../tools/build.md#detour-any-angle-costspatch) explains. Paths across open ground stay straight, and a cheap road still wins over costly grass. Steps are weighed at the edges of polygons, so a path is the cheapest way through the polygons and close to the cheapest line, not always exactly that line.

Every other query works on the same polygons:

| Query | Answers |
| --- | --- |
| [`mesh:findNearest`](../lua-api/navigation3d.md#meshfindnearestpoint-options) | The point of the mesh closest to a point, within the search extents, with its area. Use it to snap a click to the ground. |
| [`mesh:raycast`](../lua-api/navigation3d.md#meshraycaststart-end-options) | Where a straight walk along the ground stops at a wall, or `nil` when it reaches its end. Use it to tell whether an agent sees its goal. |
| [`mesh:moveAlongSurface`](../lua-api/navigation3d.md#meshmovealongsurfacestart-end-options) | Where a short move slides to along the walls. Use it for a character that the player steers. |
| [`mesh:findDistanceToWall`](../lua-api/navigation3d.md#meshfinddistancetowallpoint-radius-options) | The closest wall and its normal, such as to keep a camera off walls. |
| [`mesh:findRandomPoint`](../lua-api/navigation3d.md#meshfindrandompointoptions-and-meshfindrandompointaroundcenter-radius-options) | A point where every square meter is as likely as any other, across the mesh or within a radius that the center reaches, such as for spawns and wandering. |

The search extents are an exact box: a point snaps only to the mesh inside it, even though the polygons are gathered by bounds a voxel coarser. And a random point around a center always lies within the radius, since each polygon counts with the part of it that the circle covers.

## Obstacles

A mesh baked with `obstacles` keeps its tiles as layers of voxels, and an obstacle carves the layers it stands on. A cylinder suits a barrel or a person who stands still, and a box turned by its yaw around the up axis suits a crate, a car or a closed gate. The mesh keeps every agent its radius away from an obstacle and its height below it, so an agent never walks into a crate.

A change of an obstacle marks the tiles around it, and the plugin of 3D navigation starts their rebuild on the task pool at the start of the next frame. The tiles take their place on the frame thread when they finish, and the agents whose corridors crossed them plan again. A tile that changes while its rebuild runs rebuilds again after it, so an obstacle that moves every frame costs one rebuild at a time for each of its tiles.

```lua
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local yard = navigation3d.newSourceGeometry()
yard:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-40, 0, -40}, spacing = 80})
local mesh = navigation3d.buildNavMesh(yard, {obstacles = true, tileSize = 16})
local truck = mesh:addObstacle({shape = 'box', position = {0, 1, 0}, halfExtents = {1.5, 1, 4}})

scene.push({
    time = 0,
    update = function(self, dt)
        self.time = self.time + dt
        mesh:setObstacle(truck, {shape = 'box', position = {math.sin(self.time) * 10, 1, 0}, halfExtents = {1.5, 1, 4}, yaw = self.time})
    end,
})
```

A change of the world that is not an obstacle, such as a wall that falls or a bridge that the player builds, bakes its tiles again from new geometry with [`mesh:rebuildAsync`](../lua-api/navigation3d.md#meshrebuildasyncgeometry-box-options), which rebuilds every tile whose border reaches the box, so the edges of neighboring tiles keep meeting.

## Links

A link joins two places that the mesh does not connect: a jump down a ledge, a ladder, a teleporter or a gap to leap. Paths use links like any polygon, at the cost of their area, and a link that is not bidirectional goes one way only, such as a drop that nobody climbs back up. The point of a path where a link starts carries the id of the link, so the app knows where an agent jumps.

```lua
local navigation3d = require('haylen.navigation3d')

local cliff = navigation3d.newSourceGeometry()
cliff:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-20, 0, -20}, spacing = 40})
cliff:addBox(require('haylen.math').obb3d({5, 1.5, 0}, nil, {5, 1.5, 20}))
cliff:addLink({0.5, 3, 0}, {-1.5, 0, 0}, {kind = 'jump', bidirectional = false})
local mesh = navigation3d.buildNavMesh(cliff, {agentRadius = 0.4})
local path = mesh:findPath({6, 3, 0}, {-10, 0, 0})
print(path.status) -- complete
```

## Crowds

A [`Crowd3D`](../lua-api/navigation3d.md#crowd3d) moves many agents on one mesh and keeps them clear of each other. Each agent follows a corridor of polygons toward its target, which grows as it walks, so a long path never stalls a frame: a new target gets a quick search, and the rest of its path waits in a queue that spends at most `pathBudget` search steps of every step on all agents. Each agent steers toward the corners ahead, rounding them, slows down before the end of its path so that its `maxAcceleration` stops it on the target, and picks the velocity closest to the one it wants among those that hit no neighbor and no wall soon, sampled on the plane of the mesh. On the last straight of its path, an agent with no neighbor near it goes right up to its target, also when a wall stands behind it. Agents that still overlap push each other apart, half of the way each, and every move slides along the mesh.

The work of each agent spreads over the job system, with a query of its own for each thread, and each agent reads only what the agents around it held before the phase of the step that it runs. So a step gives the same positions on one thread and on many, and a replay moves every agent the same way. Every agent and buffer is made with the crowd, so a step allocates nothing on its own as agents move.

Agents cross links by their kind: a teleport at once, a jump on an arc at the speed of the agent and a ladder at its climb speed. An agent with `linkTraversal = 'manual'` waits at the start of a link until the app calls `crowd:completeLink`, such as after the animation of a climb, and every step lists the agents that reached a link in `crowd:linkEntries()`.

The positions of every agent reach Lua in one call, [`crowd:readPositions`](../lua-api/navigation3d.md#crowdreadpositionsbuffer-first-and-crowdreadvelocitiesbuffer-first), into a float buffer in the order of `crowd.agents`, and `crowd:setTargets` sends every agent at once. So a crowd of thousands costs Lua two calls a frame.

```lua
local collections = require('haylen.collections')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local square = navigation3d.newSourceGeometry()
square:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-60, 0, -60}, spacing = 120})
local mesh = navigation3d.buildNavMesh(square, {agentRadius = 0.4, tileSize = 30})
local crowd = navigation3d.newCrowd(mesh, {maxAgents = 1000, maxAgentRadius = 0.4})
for index = 0, 999 do
    crowd:addAgent({position = {-50 + index % 32 * 1.3, 0, -20 + index // 32 * 1.3}, radius = 0.4})
end

local targets = collections.newFloatBuffer(1000 * 3)
for index = 0, 999 do
    targets:set(index * 3 + 1, {4 + index % 32 * 2, 0, -31 + index // 32 * 2})
end
crowd:setTargets(targets)

local positions = collections.newFloatBuffer(1000 * 3)
scene.push({
    update = function(self, dt)
        crowd:step(dt)
        crowd:readPositions(positions)
    end,
})
```

Agents that all want the same spot crowd around it, and an agent that arrived stands still, so the others go around it. Spread the targets of a group, such as with a formation, so the gaps between the agents that arrived stay wider than an agent.

## Agents and obstacles on nodes

Most apps never touch a crowd. A [world of nodes](nodes.md) holds its navigation meshes, and two components of its nodes do the rest: the `agent3d` walks its node over a mesh, and the `obstacle3d` carves the meshes around its node. The engine makes the crowd of each mesh and steps it in every update of the world, so agents stop with a paused world and leave with it.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local level = navigation3d.newSourceGeometry()
        level:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-20, 0, -20}, spacing = 40})

        local world = scene.world(self)
        navigation3d.setMesh(world, navigation3d.buildNavMesh(level, {obstacles = true}))

        local tree = nodes3d.tree(world)
        tree:add({name = 'crate', position = m.vec3(0, 0.5, 0)}):addComponent('obstacle3d', {shape = 'box', halfExtents = m.vec3(2, 0.5, 2)})
        local guard = tree:add({name = 'guard', position = m.vec3(-10, 0, 0)})
        local agent = navigation3d.agent(guard:addComponent('agent3d', {maxSpeed = 3}))
        agent:on('arrive', function() agent:walkTo(m.vec3(-guard.worldPosition.x, 0, 0)) end, {owner = self})
        agent:walkTo(m.vec3(10, 0, 0))
    end,
})
```

An agent tells the end of its walk with `arrive`. When no way leads to the target, the agent walks to the closest point it reaches, stands there for a moment and ends its walk with `partial`, so a script never waits for an arrival that cannot come. Agents that walk to one place stand around it: the first one arrives, and each one that the others hold off there arrives in the ring around it once it comes no closer for a moment, with its `position` where it stands. The method `agent:steer` moves it at a velocity instead, such as by a stick.

The event tells the three ends of a walk apart. With `partial` set to `true` no way led there. With `false` the agent arrived, and the distance from its `position` to the target says how: within its `stoppingDistance` it stands on the target, and farther away it stands beside the others that hold it.

```lua
local target = m.vec3(10, 0, 0)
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

The crowds step in the update of the world before its components run, and the agents place their nodes before the scene updates, so a script reads each node where it is in the frame. The node belongs to the agent while it walks: an app that sets its position moves the agent there, and an app that takes the direction of the node for itself sets `turnSpeed` to 0. An app that moves the node by itself sets `movesNode` to `false`.

Agents of several sizes take one mesh for each size, baked with its `agentRadius` and set under a name, such as `navigation3d.setMesh(world, large, {name = 'large', maxAgentRadius = 1.5})`, which the property `mesh` of the component picks. An obstacle carves every mesh of its world that was baked with `obstacles`. An obstacle that moves bakes the tiles around it again each time it travelled its `moveThreshold`, so keep crowds for what moves all the time and obstacles for what stands most of the time, such as a parked car or a closed gate.

The mesh of a world stays where it is when the [origin](world-cells.md) of the tree moves, and the agents and the obstacles of nodes go on without a jump and without a new bake. The option `origin` of `navigation3d.setMesh` names the place in the world that the zero of the mesh stands for, such as the place of the cell it was baked for, and `navigation3d.meshOrigin` returns it to an app that asks the mesh by itself.

### Characters that follow an agent

A character of [3D physics](physics.md) climbs stairs, falls and is pushed, so physics has the last word on where it stands. Its agent only tells it where to go. With `movesNode = false` the agent leaves the node to the app: the script moves the character by the velocity of the agent, puts the node where the character got to, and the agent follows the node. A character that a wall or a crowd holds back keeps its agent beside it, with its target and its way.

```lua
local function follow(self, seconds)
    local wanted = self.agent.velocity
    self.hero.velocity = m.vec3(wanted.x, self.hero.velocity.y, wanted.z)
    self.physics:step(seconds)
    self.node.worldPosition = self.hero.position
end

self.hero = self.physics:addCharacter({shape = standing, position = m.vec3(-10, 0, 0)})
self.node = nodes3d.tree(world):add({position = self.hero.position})
self.agent = navigation3d.agent(self.node:addComponent('agent3d', {maxSpeed = 4, movesNode = false}))
self.agent:walkTo(m.vec3(10, 0, 0))
```

The agent stays with a character that jumps up to the `height` of the agent above the mesh. One that falls off the mesh leaves the crowd and joins it again where it lands, still on its way to the target. An agent that crosses a [link](#links) goes over it by itself, so the script takes the character over it from the event `link`, whose `from` and `to` say where, and sets `linkTraversal` to `'manual'` to say with `agent:completeLink` when it is across.

The reference lists every property of [the agent component](../lua-api/navigation3d.md#the-agent-component) and of [the obstacle component](../lua-api/navigation3d.md#the-obstacle-component). In C++, the class `navigation3d::Agent3D` is the handle of an agent:

<!-- example
struct Harbor {
    void start(haylen::core::Engine& engine, haylen::nodes::World& world, std::shared_ptr<haylen::navigation3d::NavMesh3D> mesh);
};
-->
```cpp
#include <memory>

#include "haylen/3d/navigation/Agent3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/World.hpp"

void Harbor::start(haylen::core::Engine& engine, haylen::nodes::World& world, std::shared_ptr<haylen::navigation3d::NavMesh3D> mesh) {
    auto& navigation = engine.getService<haylen::navigation3d::Navigation3DPlugin>();
    navigation.setMesh(world, std::move(mesh));

    const haylen::nodes3d::Node3D guard = world.getTree<haylen::nodes3d::NodeTree3D>()->add({.name = "guard"});
    const haylen::navigation3d::Agent3D agent(guard.addComponent(navigation.getAgentType()));
    agent.walkTo({10.0F, 0.0F, 0.0F});
}
```

## Flying and swimming

A navigation mesh covers ground, so it cannot guide a bird, a drone or a fish, which move up and down as freely as sideways. A navigation volume covers the open space of a world instead. It bakes the same [`SourceGeometry3D`](../lua-api/navigation3d.md#sourcegeometry3d) into voxels of `cellSize` meters and keeps them in a sparse octree: a cube of space that nothing touches stays one large cell, and only the space near the geometry splits down to single voxels. So a sky of a kilometer costs a few thousand cells, and a cave costs what its walls need.

A voxel is closed when the geometry comes within `agentRadius` of it, so every open cell keeps an agent of that radius off the walls, by at least its radius and at most one voxel more. The volume fills the `bounds` of its settings, and the bounds of the geometry when it names none. Open sky above the ground holds no triangles, so a world of flying agents names the space they fly in with `bounds`. The inside of a closed shape stays open but cut off, so no path from outside reaches it.

A path searches the cells with A*, a search that looks first where the way promises to be shortest. Each step enters the next cell at the point of their shared face closest to where it entered the cell before, so a path through large cells runs as straight as through small ones. Then the path drops every corner that a straight line can skip through open space, so it turns only where a wall makes it turn. Set `smooth` to `false` to keep every corner, such as to see the cells a path crosses.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local canyon = navigation3d.newSourceGeometry()
canyon:addBox(m.obb3d({0, -0.5, 0}, nil, {100, 0.5, 100}))
canyon:addBox(m.obb3d({0, 15, 0}, nil, {2, 15, 60}))

local sky = navigation3d.buildVolume(canyon, {cellSize = 1, agentRadius = 1, bounds = m.box3d({-100, 0, -100}, {100, 60, 100})})
local path = sky:findPath({-50, 10, 0}, {50, 10, 0})
print(#path.points, path.status) -- the drone climbs over the ridge
```

The volumes of the geometry name the areas of the space inside them, such as the `water` of a lake from its floor to its surface, and the area `none` closes the space inside, such as a zone that nothing flies into. The rest of the open space is the area `open`. A filter of the volume, from [`volume:newFilter`](../lua-api/navigation3d.md#volumenewfilteroptions), then keeps each kind of agent in its element: a fish excludes `open`, so it stays in the water, and a bird excludes `water`, so it stays in the air. Costs work as on a mesh, so a cost of 3 on `water` makes a duck fly three meters around before it swims one, and a shortcut that skips corners never crosses an area that costs more than the corners it skips.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local lake = navigation3d.newSourceGeometry()
lake:addBox(m.obb3d({0, -0.5, 0}, nil, {40, 0.5, 40}))
lake:addVolume({m.vec3(-40, 0, -40), m.vec3(-40, 0, 40), m.vec3(40, 0, 40), m.vec3(40, 0, -40)}, 0, 6, {area = 'water'})

local space = navigation3d.buildVolume(lake, {cellSize = 0.5, agentRadius = 0.5, bounds = m.box3d({-40, 0, -40}, {40, 20, 40})})
local fish = space:newFilter({excluded = {'open'}})
local bird = space:newFilter({excluded = {'water'}})
print(space:findPath({-20, 3, 0}, {20, 3, 10}, {filter = fish}).length)
print(space:findPath({-20, 12, 0}, {20, 12, 10}, {filter = bird}).length)
```

A volume never changes once baked, so its queries also run on the task pool: [`navigation3d.buildVolumeAsync`](../lua-api/navigation3d.md#navigation3dbuildvolumeasyncgeometry-settings) bakes the parts of the space side by side, and [`volume:findPathAsync`](../lua-api/navigation3d.md#volumefindpathasyncstart-goal-options) searches a long path without holding a frame. A path answers like a path of a mesh: complete, partial when the goal is cut off, such as inside a sealed room, or outside, with no points, when the start or the goal is not near open space. [`volume:raycast`](../lua-api/navigation3d.md#volumeraycaststart-end-options) tells whether an agent flies straight to a point, and [`volume:findNearest`](../lua-api/navigation3d.md#volumefindnearestpoint-options) moves a point into open space.

## Waypoint graphs

A mesh and a volume find paths anywhere in a world. Some paths run only between places that the designer picks, such as the floors of a tower that an elevator joins, the stations of a cable car, the landing pads of drones or the handholds of a cliff. A [`NavGraph3D`](../lua-api/navigation3d.md#navgraph3d) holds those places as points in meters, with connections between the ones an agent may go between. The app picks the id of each point, so ids can match the nodes of a scene.

A step costs the distance between its two points, height included, times the weight of the point it enters, so a point with a weight of 3 counts as three times as far. A connection may go one way, such as a slide or a jump down. A point can be turned off with [`graph:setEnabled`](../lua-api/navigation3d.md#graphsetenabledid-enabled), and paths go around it until it is turned on again, which suits doors and elevators that stop.

```lua
local navigation3d = require('haylen.navigation3d')

-- A tower with a lobby, an elevator that goes straight up and a shorter way over the stairs.
local tower = navigation3d.newGraph()
tower:addPoint(1, {0, 0, 0})
tower:addPoint(2, {4, 0, 0})
tower:addPoint(3, {4, 12, 0})
tower:addPoint(4, {-6, 6, 4})
tower:addPoint(5, {0, 12, 0})
tower:connect(1, 2)
tower:connect(2, 3)
tower:connect(3, 5)
tower:connect(1, 4)
tower:connect(4, 5)

print(table.concat(tower:findPath(1, 5), ' > ')) -- 1 > 4 > 5, over the stairs

-- The stairs are crowded, so the elevator is the better way.
tower:setWeight(4, 3)
print(table.concat(tower:findPath(1, 5), ' > ')) -- 1 > 2 > 3 > 5
```

A character joins the graph at the point closest to it, which [`graph:closestPoint`](../lua-api/navigation3d.md#graphclosestpointposition-options) finds, and leaves it at the point closest to its goal. The method [`graph:distances`](../lua-api/navigation3d.md#graphdistancessource) gives the cost from one point to every other with Dijkstra's algorithm, such as to find the nearest free pad. A graph knows nothing of walls between its points, so the app connects only the ones with a clear way between them. The walk to each point then goes straight, through a [`SteeringAgent3D`](../lua-api/navigation3d.md#steeringagent3d) or along a path of the mesh.

The searches are C++ too. A `GraphSearch3D` keeps its buffers between searches, so a search allocates nothing once they grew:

```cpp
#include <cstdint>
#include <span>

#include "haylen/3d/navigation/Graph3D.hpp"
#include "haylen/3d/navigation/GraphSearch3D.hpp"

// The pads of a drone, whose path stays valid until the next search.
std::span<const std::int64_t> planFlight(const haylen::navigation3d::Graph3D& pads, haylen::navigation3d::GraphSearch3D& search, std::int64_t from, std::int64_t to) {
    return search.findPath(pads, from, to);
}
```

## Steering

A path is a list of points, and a [`SteeringAgent3D`](../lua-api/navigation3d.md#steeringagent3d) moves along it like a body with momentum, such as a bird, a fish or a drone that follows the points of a volume. Each behavior returns the change of velocity it wants in meters per second, the app adds the behaviors it uses, and `agent:apply` turns the velocity toward the sum, no faster than `maxForce` allows. The behaviors are those of the steering agents of 2D: seek, flee and arrive, separation, alignment and cohesion for flocks and schools, a swerve around spheres and a wander that drifts around a sphere ahead of the agent.

```lua
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local school = {}
for index = 1, 20 do
    school[index] = navigation3d.newSteeringAgent({position = {index % 5, 2 + index // 5, 0}, maxSpeed = 2, seed = index})
end
local reef = {20, 3, 0}

scene.push({
    update = function(self, dt)
        local positions = {}
        for index, fish in ipairs(school) do
            positions[index] = fish.position
        end
        for _, fish in ipairs(school) do
            fish:apply(fish:seek(reef) + fish:separation(positions, 1) * 1.5 + fish:cohesion(positions) * 0.2, dt)
        end
    end,
})
```

Each behavior is a call from Lua, so steering suits tens or a few hundred agents, and a crowd walks more of them on a mesh.

## Teleport arcs

A person in XR often moves by pointing where to go: a curve leaves the controller, bends down like a thrown ball and shows where the person will stand. A [`TeleportArc3D`](../lua-api/navigation3d.md#teleportarc3d) computes that curve. Its flight starts at the aim, falls under gravity and is cast in short straight segments into a world of physics or a render world, and the first surface it meets ends it. That surface takes the person only when it is level enough, so a wall or a steep roof refuses the teleport. With a navigation mesh, the landing snaps to the mesh, and a surface far from the mesh, such as the top of a shelf, refuses it, so people land only where agents walk. The arc keeps its points between traces, so tracing it in every frame allocates nothing once it grew.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local arc = navigation3d.newTeleportArc({speed = 7, maxSlope = 0.5})
local aim = m.ray3d(m.vec3(0, 1.4, 0), m.vec3(0, 0.3, -1):normalized())
if arc:trace(aim, physicsWorld, {navMesh = mesh}) then
    print('Land at', arc.landing, 'after', #arc.points, 'points')
end
```

The [guide of the rendering of XR](../xr/rendering.md#comfort-and-the-play-area) shows how a rig moves the person to the landing.

## Debug drawing

The debug drawing `navigation3d` shows what the navigation knows over every view of 3D, so a person sees at once why an agent takes a path or stops short. The edges of the polygons of every mesh draw a few centimeters above the surface, faint inside an area and in one color for each area, white along the walls and blue between tiles. Each link draws a circle of its radius at each end and an arc from its start to its end, flat for a ladder, with a head at every end that it leads to. Each obstacle draws its cylinder or its box in red. Each navigation volume draws the box it fills in blue with a label above it of the radius of its agent and its count of cells, and the edges of every open cell, faint in the area `open` and in the color of its area in the space of a marked volume, so the size of the cells shows where the open space comes close to the geometry. Each agent of a crowd draws as a cylinder of its radius and height, green while it walks, orange on a link and red when it is not on the mesh, with a line of its velocity, the corners of its path ahead of it in yellow and a cross at its target, which turns red when the path ends short of it.

The drawing shows the meshes that the app holds, the ones that `navigation3d.buildNavMesh`, `navigation3d.buildNavMeshAsync`, `navigation3d.decodeNavMesh` and the `navMesh3d` assets make, the volumes of `navigation3d.buildVolume` and `navigation3d.buildVolumeAsync`, and the crowds of `navigation3d.newCrowd`, for as long as the app keeps them. A volume draws twelve lines for each of its cells, so a large volume of small cells can reach the most lines that a view draws in a frame, which the log says once. The key of the drawings, the console and [`debug.setDrawing`](../lua-api/debug.md#drawings) turn it on, as every drawing of the engine.

```lua
local debugging = require('haylen.debug')
local navigation3d = require('haylen.navigation3d')

local mesh = navigation3d.buildNavMesh(level, {agentRadius = 0.4})
local crowd = navigation3d.newCrowd(mesh, {maxAgents = 50})
debugging.setDrawing('navigation3d', true)
```

A C++ app that makes its own meshes, volumes and crowds hands them to `Navigation3DPlugin::track` to draw them, and draws one into any debug drawing of a view with `NavMesh3D::debugDraw`, `NavVolume3D::debugDraw` and `Crowd3D::debugDraw`.

## Backends

A backend is the library that bakes the meshes, reads their files and answers their queries and crowds. The built-in backend is `recast`, which bakes with Recast, walks with Detour and carves obstacles with the tile cache of Detour. The [optional built-in plugin](../core/plugins.md#optional-built-in-plugins) `haylen.navigation3d.recast` adds it, and it is the only place of the engine that includes the headers of Recast and Detour. An app whose plugin brings another library removes `haylen.navigation3d.recast` in `engine.remove` and ships without Recast and Detour.

The plugin of 3D navigation keeps the backends in a `navigation3d::BackendRegistry3D`. Every bake, every decode of a `.navmesh3d` file and every crowd goes through the backend that the registry selects, so the Lua API stays the same whatever library answers. The key `backend` of the `navigation3d` section of `haylen.json` names the backend of the app, such as `{"navigation3d": {"backend": "recast"}}`, and without it the registry selects the first backend it gets. A mesh keeps the part that its backend made for it, so a mesh baked before a backend left keeps answering.

A C++ plugin brings a backend by deriving `navigation3d::Backend3D`, which bakes and decodes, `navigation3d::NavMeshBackend3D`, which holds one mesh and answers its queries, obstacles, links and rebuilds, and `navigation3d::CrowdBackend3D`, which moves the agents of one crowd. `NavMesh3D` and `Crowd3D` check every value before it reaches the backend, so a backend never repeats those checks. The plugin adds its backend in its `start`, which runs after the plugin of 3D navigation:

<!-- example
struct TownBackend : haylen::navigation3d::Backend3D {
    std::string_view getName() const noexcept override;
    std::unique_ptr<haylen::navigation3d::NavMeshBackend3D> bake(const haylen::navigation3d::SourceGeometry3D& source, const haylen::navigation3d::NavMeshSettings3D& settings) const override;
    std::unique_ptr<haylen::navigation3d::NavMeshBackend3D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override;
};
struct TownNavigationPlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"

void TownNavigationPlugin::start(haylen::core::Engine& engine) {
    haylen::navigation3d::BackendRegistry3D& backends = engine.getService<haylen::navigation3d::Navigation3DPlugin>().getBackends();
    backends.add(std::make_shared<TownBackend>(), getLifetime());
    backends.select("town");
}
```

The backend joins under an owner, here the plugin, and leaves the registry when the owner ends or when the `core::Connection` that `add` returns is disconnected. A selected backend that left stays selected by its name, so a new mesh fails with a sentence that lists the registered backends and never takes another one in silence.

A plugin of any language that calls C brings a backend through the registry `haylen.navigation3d.Backends3D` of the [plugin contract](../tools/contract.md), whose interfaces `Backend3D`, `NavMesh3D` and `Crowd3D` are the same three parts as tables of functions, so a plugin shipped as a prebuilt binary bakes and walks the meshes of an app too. The registry adds the backend under an owner, whose end removes it, and `find` lends the built-in `recast` to a backend that wraps it, such as one that counts its bakes. A part of the engine that a plugin calls checks every value as the scripts do and answers `invalid` with the sentence of the mistake, and the reference of every function is in [the contract reference](../reference/contract.md):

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
#include "haylen/3d/navigation/Backend3DProvider.hpp"
#include "haylen/3d/navigation/Backends3DClient.hpp"
#include "haylen/core/Engine.hpp"

class CountingBackend final : public haylen::navigation3d::Backend3DProvider {
  public:
    explicit CountingBackend(haylen::navigation3d::Backend3DClient inner) noexcept : Backend3DProvider(this), recast(inner) {}

    std::string_view getName() noexcept override {
        return "counting";
    }

    haylen::navigation3d::NavigationCapabilities3D getCapabilities() noexcept override {
        return recast.getCapabilities();
    }

    haylen::navigation3d::NavMesh3DClient bake(const haylen::navigation3d::NavGeometry3D& geometry, const haylen::navigation3d::BakeSettings3D& settings) override {
        ++bakes;
        return recast.bake(geometry, settings);
    }

    haylen::navigation3d::NavMesh3DClient decode(std::span<const std::byte> bytes, std::string_view file) override {
        return recast.decode(bytes, file);
    }

    int bakes = 0;

  private:
    haylen::navigation3d::Backend3DClient recast;
};

void CountingPlugin::start(haylen::core::Engine&) {
    const haylen::navigation3d::Backends3DClient backends(backendsObject);
    backend = std::make_unique<CountingBackend>(backends.find("recast"));
    backends.add(backend->getClient(), owner);
}
```

### Capabilities of a backend

Every backend bakes meshes that answer the nearest point and the paths. Everything else is a capability, which a backend names in `getCapabilities` and brings with its functions. The built-in `recast` names every one. A small path finder, such as the [backend of open fields](../core/extending.md#a-backend-of-3d-navigation) of the guide of plugins, names none and leaves their functions out.

| Capability | What it opens to the app | Functions |
| --- | --- | --- |
| `files` | `.navmesh3d` files, and the bytes of [`mesh:encode`](../lua-api/navigation3d.md#meshencode) | `encode` of the mesh, `decode` of the backend |
| `walls` | `mesh:raycast`, `mesh:moveAlongSurface` and `mesh:findDistanceToWall` | `raycast`, `moveAlongSurface`, `findDistanceToWall` |
| `randomPoints` | `mesh:findRandomPoint` and `mesh:findRandomPointAround` | `findRandomPoint`, `findRandomPointAround` |
| `obstacles` | Obstacles, with the setting `obstacles` and the nodes with `obstacle3d` | `addObstacle`, `setObstacle`, `removeObstacle`, `getObstacle` |
| `links` | Links, in the geometry and on the mesh, with the agents that cross them | `addLink`, `removeLink`, `getLink`, and `completeLink` and `readLinkEntries` of the crowd |
| `rebuilds` | `mesh:rebuildAsync` | `rebuild` |
| `triangles` | `mesh:triangles` | `readTriangles` |
| `crowds` | Crowds, with `navigation3d.setMesh` and the nodes with `agent3d` | `createCrowd`, with the crowd that it returns |
| `debugDrawing` | The debug drawing `navigation3d` | `debugDraw` of the mesh and of the crowd |

The functions `update` and `whenUpToDate` of a mesh belong to `obstacles`, `links` and `rebuilds` together, so a backend that names one of the three writes both, and a mesh of a backend that names none is always up to date.

An app that asks for a capability that its backend does not name gets the error `unsupported`, such as `The backend of the navigation mesh finds no walls.`. The links of a geometry and the setting `obstacles` ask for theirs before the bake starts. The app asks first with [`navigation3d.capabilities`](../lua-api/navigation3d.md#navigation3dcapabilitiesbackend) or `mesh.capabilities`, and C++ with `Backend3D::getCapabilities` or `NavMesh3D::getCapabilities`.

The engine compares the functions with the capabilities: those of the backend as it is added, those of a mesh once it is baked or read, and those of a crowd as it is made. A function that is missing for a named capability, or that is there for one without a name, fails with a sentence that names both.

## Meshes and agents of the app from plugins

A plugin reaches the navigation of the app too, such as one that sends the guards of a level to a noise. Three things cross the contract:

- The service `haylen.navigation3d.NavMeshes3D` finds the mesh that a world of nodes holds under a name, the crowd of its agents and its origin, by the key of the tree of the world. It also turns an object of the registered type `NavMesh3D` or `Crowd3D` into the interface of the same name, such as the asset of a `.navmesh3d` file that `getValue` of `haylen.assets.Assets` returns, or the mesh that a script passes to a method of the plugin.
- The interface `NavMesh3D` answers paths, rays and walls and takes obstacles and links, and the interface `Crowd3D` takes agents of the plugin, which keep clear of the agents of the app. A plugin shares the object until it calls `release`. Their points are measured from the origin of the mesh.
- The service `haylen.navigation3d.Agents3D` reaches the agent of a node by the keys of its tree and its node, as `haylen.nodes.Trees` names them. It sends the agent to a point of the tree, steers and stops it, sets its filter and tells what it does. The size, the speed and the mesh of an agent are properties of the component `agent3d`, which `haylen.nodes.Trees` sets, and `listenComponent` of that service calls a listener when the agent arrives or reaches a link.

The engine rebuilds the tiles that changed and steps the crowds of the worlds, so a plugin calls neither `update` nor `step` on them:

<!-- example
extern HaylenObject agentsObject;
extern HaylenObject treesObject;
extern HaylenOwner owner;
struct GuardsPlugin {
    void investigate(std::uint64_t tree, std::uint64_t guard, haylen::math::Vec3 noise);
    void lookAround(std::uint64_t guard, haylen::math::Vec3 position);
};
-->
```cpp
#include "haylen/3d/navigation/Agents3DClient.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/nodes/TreesClient.hpp"

void GuardsPlugin::investigate(std::uint64_t tree, std::uint64_t guard, haylen::math::Vec3 noise) {
    using Trees = haylen::nodes::TreesClient;
    const haylen::navigation3d::Agents3DClient agents(agentsObject);
    if (!agents.walkTo(tree, guard, noise)) {
        return;
    }

    Trees(treesObject).listenComponent(tree, guard, "agent3d", "arrive", haylen::core::ContractCallback::make<Trees::Told>([this, guard](const Trees::Told& told) {
        lookAround(guard, told.value.find("position")->getVec3());
    }), owner);
}
```

A plugin that makes its own world, such as a dungeon, bakes the mesh of it with a backend that `find` of `haylen.navigation3d.Backends3D` returns, and `setMesh` of `NavMeshes3D` gives it to the world, whose agents then walk it. The world shares the mesh, so the plugin releases its object once it needs it no more, and `setMesh` without a mesh takes the one of the name away:

<!-- example
extern HaylenObject backendsObject;
extern HaylenObject meshesObject;
struct DungeonPlugin {
    void openLevel(std::uint64_t tree, const haylen::navigation3d::NavGeometry3D& level, const haylen::navigation3d::BakeSettings3D& settings);
};
-->
```cpp
#include "haylen/3d/navigation/Backends3DClient.hpp"
#include "haylen/3d/navigation/NavMeshes3DClient.hpp"

void DungeonPlugin::openLevel(std::uint64_t tree, const haylen::navigation3d::NavGeometry3D& level, const haylen::navigation3d::BakeSettings3D& settings) {
    const haylen::navigation3d::Backend3DClient recast = haylen::navigation3d::Backends3DClient(backendsObject).find("recast");
    const haylen::navigation3d::NavMesh3DClient mesh = recast.bake(level, settings);
    const haylen::navigation3d::NavMeshes3DClient meshes(meshesObject);
    meshes.setMesh(tree, "", mesh, {.maxAgents = 64, .maxAgentRadius = 0.6F, .pathBudget = 100}, {});
    mesh.release();
}
```

The functions `getInstance` and `getCrowdInstance` return a mesh and a crowd as objects of the registered types `NavMesh3D` and `Crowd3D`, which a method, an event or an asset type of the plugin hands to scripts, where they are the mesh and the crowd of [`haylen.navigation3d`](../lua-api/navigation3d.md). A mesh that a backend of the plugin makes itself, without `recast` under it, first becomes a mesh of the engine through `fromBackend`, which wraps it the way the engine wraps every mesh of the backend that the app chose and takes the [capabilities](#capabilities-of-a-backend) of the mesh.

Every function is listed in [the contract reference](../reference/contract.md).

## Costs

The command `haylen engine bench --suite navigation3d` times the parts of 3D navigation on a yard of 200 by 200 meters with 300 boxes of crates and walls, baked with an agent of 0.4 meters and the other settings at their defaults. These are the times of a Release build on an x86-64 cloud machine with 16 threads:

| Work | Time | Grows with | Advice |
| --- | --- | --- | --- |
| The bake of the yard on one thread | 116 ms | The voxels of every tile, so the area of the world over the square of `cellSize`. | Bake levels ahead into `.navmesh3d` files, and bake in the background with `buildNavMeshAsync`, which bakes the tiles side by side. |
| A path across the yard | 0.07 ms | The polygons it visits, bounded by `maxNodes`. | Plan once when the goal changes, and walk the path every frame. |
| A crate that moves, with its tiles rebuilt | 0.65 ms | The voxels of the tiles around it, once for each tile at a time. | Keep tiles small for meshes with many obstacles. |
| A step of 2000 agents on one thread | 9.3 ms | The agents times their neighbors. | Lower `collisionRange` for dense crowds, and `avoidance = 'low'` for far agents. |
| A step of 2000 agents on the job system | 3.9 ms | The same work spread over the threads, besides the path requests and the links, which run on the frame thread. | Step the crowd once a frame, with the job system of the engine, as `crowd:step` does. |

## C++

The C++ types live in `haylen/3d/navigation/` in the namespace `haylen::navigation3d`: `SourceGeometry3D`, `NavMeshSettings3D`, `NavMesh3D` with its queries, obstacles, links, rebuilds and files, which `NavMesh3D::build` bakes with a `Backend3D` of the plugin, `NavQueryFilter3D`, `NavObstacle3D`, `NavLink3D`, `NavRayHit3D`, `Crowd3D`, `SteeringAgent3D`, `Wanderer3D`, `TeleportArc3D`, whose `trace` casts each segment through a function that the app gives, such as a raycast of `physics3d::PhysicsWorld3D` or of `graphics3d::RenderWorld3D`, `NavVolume3D` with its settings and queries, and `VolumeSearch3D`, which keeps its buffers between the searches of a volume, so a search on the frame thread allocates nothing once its buffers grew, and `Graph3D` with `GraphSearch3D`, the graphs of waypoints and their searches. The plugin `navigation3d::Navigation3DPlugin` holds the [backends](#backends), registers the asset type `navMesh3d` and starts the rebuilds of the tiles of the meshes that it follows at the start of every frame. A C++ app that keeps a mesh of its own calls `mesh.update(&engine.getJobs())` once a frame instead.

```cpp
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"

void walk(haylen::core::Engine& engine) {
    haylen::navigation3d::SourceGeometry3D level;
    level.addHeightfield({.origin = {-20.0F, 0.0F, -20.0F}, .columns = 2, .rows = 2, .spacing = 40.0F, .heights = {0.0F, 0.0F, 0.0F, 0.0F}});
    const std::shared_ptr<haylen::navigation3d::Backend3D> backend = engine.getService<haylen::navigation3d::Navigation3DPlugin>().getBackends().getSelected();
    const haylen::navigation3d::NavMesh3D mesh = haylen::navigation3d::NavMesh3D::build(*backend, level, {});

    haylen::navigation3d::Crowd3D crowd(mesh, {.maxAgents = 100});
    const haylen::navigation3d::Crowd3D::AgentId agent = crowd.addAgent({.position = {-10.0F, 0.0F, 0.0F}});
    crowd.setTarget(agent, {10.0F, 0.0F, 0.0F});
    crowd.step(1.0F / 60.0F, &engine.getJobs());
}
```
