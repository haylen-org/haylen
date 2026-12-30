# 🏙️ World cells

This page explains how an app shows a world that is too large to load at once, such as a city. It covers what a cell is, when a cell loads and leaves, how a light far view stands in for a cell, how the changes of the player come back, how a scene waits for the cells it needs, and how a server runs the same world. The [reference](../lua-api/nodes3d.md#worldcells3d) lists every option, method and event.

## What a cell is

A cell is one part of a large world, such as a district, an island or a floor of a tower. It has a name, a place, a box around everything it holds and a [prefab](../2d/nodes.md#prefabs-and-descriptions) with its nodes. The app adds every cell when the world starts, which costs almost nothing, because a cell without nodes is only an entry in a list.

In every update the app says where its viewers are. A viewer is a point in the world, such as the camera or the player. The cells near a viewer build their nodes, and the cells far from every viewer let their nodes go. So the memory holds what surrounds the player, whatever the size of the world.

This is the whole pattern in one scene. The city loads around the camera, a listener keeps what the player changed in a cell that leaves, and the hook `unload` keeps the changes of the cells that still stand when the scene ends:

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local city = {changes = {}}

local districts = {
    {name = 'harbor', x = 0, z = 0},
    {name = 'market', x = 400, z = 0},
    {name = 'hill', x = 0, z = -400},
}

function city:load()
    self.eye = m.vec3(0, 2, 0)
    self.cells = nodes3d.newWorldCells(scene.world(self), {loadDistance = 250, owner = self})
    for _, district in ipairs(districts) do
        self.cells:add({
            name = district.name,
            prefab = 'city/' .. district.name .. '.prefab',
            farPrefab = 'city/' .. district.name .. '-far.prefab',
            position = m.vec3(district.x, 0, district.z),
            bounds = m.box3d(m.vec3(-200, 0, -200), m.vec3(200, 80, 200)),
            overrides = self.changes[district.name],
        })
    end

    self.cells:on('unloading', function(event)
        self.cells:saveOverrides(event.name)
        self.changes[event.name] = self.cells:overrides(event.name)
    end, {owner = self})
    self.cells:loadAsync(self.eye, {owner = self}):await()
end

function city:update(dt)
    self.cells:update(self.eye, dt)
end

function city:unload()
    -- Every cell leaves, so the listener above keeps the changes of the ones that still stand.
    self.cells:update({}, 0)
end

return city
```

The cells belong to the tree of the scene, so everything that works on nodes works on them: the bodies of a cell join the physics of the scene, its meshes and lights join the view, and `cells:node('harbor')` returns the root of its nodes.

## When a cell loads and leaves

The distance of a cell runs from a viewer to the nearest point of its `bounds`, so a viewer inside a cell is at distance `0`. Three numbers decide the rest:

- The nodes load once a viewer is within `loadDistance`, `256` meters by default. A cell takes its own `loadDistance` where it needs one, such as a small room that nobody sees from outside.
- The nodes leave once every viewer is farther than `loadDistance` and `unloadMargin` together. The margin, `64` meters by default, keeps a player who walks to and fro on the edge from loading the same cell again and again.
- At most `maxLoads` prefabs build at once, `2` by default, and the nearest one goes first.

A cell is always in one state, which `cells:state(name)` returns:

| State | What it means |
| --- | --- |
| `unloaded` | The cell has no nodes. A cell that waits for its turn to load is in this state too. |
| `loading` | The content and the nodes of the cell are on their way. |
| `loaded` | The nodes stand. |
| `unloading` | The nodes still stand while the far view takes their place. |
| `failed` | The cell did not load and tries again. |

A cell builds [over frames](../2d/nodes.md#large-prefabs-over-frames). The workers read the files, and the frame thread makes the nodes within a share of each frame, so a large district never holds a frame up. The cell turns on once its last node stands, so nobody sees half of it. A cell whose viewers leave before it finished gives its load up and leaves nothing behind.

A cell that fails, such as one whose download broke, writes the reason to the log and tries again every `retryDelay` seconds while a viewer is near. The event `failed` carries the reason in `event.error`.

## Far views

A cell that is not loaded shows nothing, which is fine in a dungeon and wrong in a city, where the player sees the towers of a district long before walking there. The option `farPrefab` gives a cell a second, light prefab: usually one joined mesh with few triangles, such as the coarsest [level of detail](performance.md#draw-distances-and-levels-of-detail) of its houses. The far view loads within `farDistance`, which has no end by default, and shows whenever the nodes do not.

The two change places through a [group of levels](performance.md#groups-of-levels) on the node of the cell, so they fade into each other as any other levels do:

1. The far view shows while the nodes load.
2. The nodes stand, and the far view fades into them.
3. The viewer goes away. The far view fades in first, and the nodes leave `fadeDuration` seconds later. Set it to at least the longest `lodFadeDuration` of the cameras.

The option `farScreenSize` also shows the far view while the nodes stand, once the cell covers less than that share of the view, such as `0.1`. So a cell that is loaded but small on the screen draws one mesh instead of hundreds.

The far view is only for the eyes. Give it no bodies and no lights, because it stays in the tree behind the nodes that it stands in for.

## Changes that come back

A cell that comes back builds from its prefab, so a door that the player opened would be closed again. The `overrides` of a cell hold what is different, in the same form that `tree:instantiate` takes. The method `cells:saveOverrides(name)` compares the nodes that stand with the prefab file and keeps the difference as the overrides of the cell. The listener of `unloading` in the example above is the right place for it, because the nodes still stand there.

The overrides are plain tables, so `cells:overrides(name)` goes into a save file, and `cells:setOverrides(name, changes)` brings it back. A prefab made in code has no file to compare with, so its cell takes overrides that the app writes itself.

The end of the cells emits nothing. When `cells:destroy()` runs, when the owner ends or when the scene unloads, the nodes go and no listener hears of it. So an app that keeps changes ends its cells with the line of the `unload` hook in the example: `self.cells:update({}, 0)` makes every cell leave, which emits `unloading` for each one that stands. Without that line, the changes of the cells around the player are lost.

## Waiting for the cells around a viewer

The method `cells:loadAsync(viewers)` updates the cells and returns a promise that resolves once everything in reach stands or failed. The `load` hook of a scene awaits it, so the player never starts in an empty street, and `cells.progress` runs from `0` to `1` for a loading view. A cell that failed does not hold the start: the promise resolves with a list of the reasons, which is empty when everything stands.

The same call prepares a place before the player gets there, such as the other end of a teleport. Both places are viewers, so the old one stays while the new one loads:

```lua
local haylen = require('haylen')

function city:teleport(place)
    haylen.spawn(function()
        self.travel = place
        self.cells:loadAsync({self.eye, place}, {owner = self}):await()
        self.eye = place
        self.travel = nil
    end, {owner = self})
end

function city:update(dt)
    self.cells:update(self.travel and {self.eye, self.travel} or self.eye, dt)
end
```

Far views count too. With a `farDistance` without an end, the promise waits for the far view of every cell of the world, so nothing pops in on the horizon. A world of thousands of cells gives `farDistance` a number instead.

## Content and memory

A cell brings the files that are not on the device by itself, so a district may download [on demand](../content/loading.md#delivery) and the code stays the same. The option `group` names an [asset group](../content/loading.md#preload-groups) that loads before the nodes, whose files come in one request instead of one after another.

A group belongs to the cells that name it, and the last cell that needs it unloads it. So give the cells groups of their own, and leave the groups that the app preloads itself out of them.

The cells decide which objects stand. How sharp the textures and meshes of those objects are is the work of the [streaming of textures and meshes](../graphics/rendering.md#streaming), which has one memory budget for the whole app, so the cells need no budget of their own.

## Servers and split screens

A game with several players passes one viewer for each, and a cell stays while any of them is near:

```lua
function match:update(dt)
    local viewers = {}
    for _, player in ipairs(self.players) do
        viewers[#viewers + 1] = player.node.worldPosition
    end
    self.cells:update(viewers, dt)
end
```

A dedicated server without the plugin of 3D graphics runs the same cells for its bodies and rules. The component type `lodGroup3d` that swaps the far views does not exist there, so the cells stand without far views and their nodes leave without waiting for a fade.

An empty list is not a pause. It puts every cell out of reach at once, as [the reference](../lua-api/nodes3d.md#cellsupdateviewers-dt) explains, so a match that waits for its player to come back keeps passing the last place of the player.

## Worlds of many kilometers

The positions of nodes, bodies and cameras are 32-bit numbers, which hold about seven digits. Ten kilometers from zero they move in steps of a millimeter, and a hundred kilometers from zero everything visibly shakes. So a large world has an origin: a place in the world, kept in 64 bits, that the zero of the tree of nodes stands for. The app keeps the origin near the player, and every position stays small.

One call does it for the whole world:

```lua
local tree = nodes3d.tree(scene.world(self))
tree:followOrigin(self.player)
```

From then on, whenever the player is more than a kilometer from the origin, the origin moves to the player at the start of a fixed step, by whole steps of 64 meters. Nothing moves on the screen: every node keeps its place in the world, and only the numbers change. A game that knows a better moment, such as a tunnel or a loading screen, calls `tree:shiftOrigin(offset)` itself.

The `position` of a cell is a place in the world, a [`DVec3`](../lua-api/math.md#dvec3), so a cell stands as exactly a thousand kilometers away as at zero:

```lua
self.cells:add({name = 'island', prefab = 'islands/north.prefab', position = m.dvec3(1500000, 0, -420000), bounds = bounds})
```

### What the app moves itself

What belongs to the world of nodes moves with the origin: the nodes, the cells, the physics world, the render world and the sound of the tree that holds the listener. What the app keeps itself does not, so the app moves it in a listener of `originShifted`. A camera and other objects that remember places take the offset of the event, and a plain position goes through `offset:rebase`:

```lua
events.on('originShifted', function(event)
    self.camera:shiftOrigin(event.offset)
    self.dunes.offset = event.offset:rebase(self.dunes.offset)
    self.target = event.offset:rebase(self.target)
end, {owner = self})
```

| What | How it moves |
| --- | --- |
| Nodes, bodies, joints, characters, vehicles, ray batches and senses | With the origin. |
| Instances, lights, decals, sprites, lines, splats and [clip groups](materials.md#clip-groups) of the render world, with the patterns of their caps, with a node or without one, and a pick or a capture that waits for its answer | With the origin. The motion vectors and the shadows of the sun see no motion. |
| The targets and the spring bones of an [`animator3d`](../lua-api/animation3d.md) component | With the origin. A modifier of a script that keeps places of its own moves them itself. |
| The listener, the voices and the zones of the space `'world'` | With the origin of the tree whose [`listener3d`](../lua-api/audio.md#the-listener3d-component) component places the listener. An app that calls `audio.setListener` calls [`audio.shiftOrigin`](../lua-api/audio.md#audioshiftoriginoffset). |
| Prefabs that `tree:instantiateAsync` and the cells still build | With the origin. They stand at the place that the app asked for. |
| The [clip planes](materials.md#cutting-surfaces-with-planes) of a material | The app sets the list again with `event.offset:rebase(plane)` for each plane. |
| A camera, a camera control and a transition of cameras | The app calls `camera:shiftOrigin`, `control:shiftOrigin`, which moves the camera of the control too, or `transition:shiftOrigin`. |
| Emitters, trails and particle systems of a render world, and those of a [`particles3d`](../lua-api/particles3d.md) component | With the origin, with the particles that fly, the attractors of the space `'world'` and the places of the distance fields and vector fields that they were given. The ground of [`particles3d.newHeightField`](../lua-api/particles3d.md#heightfield3d) stays, so the app sets its `offset` to `event.offset:rebase(offset)`. |
| A curve of [`math.spline3d`](../lua-api/math.md#splineshiftoriginoffset) that the app keeps, such as a rail | The app calls `spline:shiftOrigin`. |
| A [perception](../lua-api/ai.md#perceptionshiftoriginoffset) of `haylen.ai` that the app feeds with positions | The app calls `perception:shiftOrigin`. The perceptions of the senses of a physics world move with the origin. |
| The lines of `graphics3d.debugDraw` that stay for a while | The app calls [`draw:shiftOrigin`](../lua-api/graphics3d.md). |
| The [water](surfaces.md#water) of a render world | With the origin, with its crests, its foam, its pushers and its boxes. Water that the app adds after the origin moved takes the `origin` of the tree in its options. |
| The wind | The app calls [`graphics3d.shiftWind`](../lua-api/graphics3d.md#graphics3dshiftwindwind-offset), so the gusts stay where they are. |
| The terrain or the tiles of a [`terrain3d`](terrain.md#terrains-of-nodes) component | With the origin, with their collider and the pattern of their textures. |
| The `position` of a terrain and of a grid of terrain tiles without a component, of a rig of XR and of a gizmo, and a target or a waypoint that the app keeps | The app sets it to `event.offset:rebase(position)`. |
| A tween, a timeline or a behavior that drives the position of a root node to a fixed goal | The app starts it again with the new goal, or moves a child of a node that stands still. |
| The textures of a material along the world, the [projection](materials.md#textures-along-the-world) `'world'` | They stay where they are, with the random shifts of stochastic tiling. A texture whose repeats in each meter have more than three decimals, or that its transform turns by another angle than a quarter turn, jumps only where the origin crosses a whole kilometer. |
| A surface shader that reads places of the world | Its pattern stays where it is once it counts from [`haylen_world_start()`](surfaces.md#textures-along-the-world-in-a-surface-shader). |
| A [navigation mesh](navigation.md) of a world | It stays where it is. The components `agent3d` and `obstacle3d` convert by themselves, and an app that asks the mesh or its crowd converts with `navigation3d.meshOrigin`. |
| A navigation mesh, a crowd or a volume without a world and an index of `haylen.spatial3d` | They stay in a space of their own. The app keeps the place of their zero in the world and converts with `tree:toGlobal` and `tree:toLocal`. |
| A save, a map and a message to another player | They hold places in the world, from `tree:toGlobal(position)`, which `tree:toLocal(place)` turns back. |

Two players whose origins differ see the same world to a fraction of a millimeter and not to the last bit, so a game with [rollback](nodes.md#rolling-a-tree-back) shifts every player at the same step. It calls `tree:shiftOrigin` inside its step function, from the simulated position of the player, instead of `tree:followOrigin`, which runs once for each step of the engine and not again for the steps that the game plays again. A saved state of the tree and of its physics world knows its origin, so the game goes back over a shift.

One world has one origin. Players a hundred kilometers apart on one server need a world of nodes for each area, because the origin stands near one of them only.

A saved description of nodes holds the positions of its roots around the origin, so an app that saves roots writes `tree.origin` next to them and moves a new tree there before it loads them.

The app may move and turn the root of the cells, but not scale it, since the distances of the cells are meters of the world.

## What it costs

An update measures the distance of each cell to each viewer and allocates nothing while no cell changes. The command `haylen engine bench --suite nodes3d` times it for 65,536 cells, the most that one `WorldCells3D` holds, and whole frames of a viewer that flies at 100 meters a second while cells load before it and leave behind it. Cells of 100 to 500 meters suit most worlds: smaller ones load often, and larger ones hold much that the player never sees.

## From C++

The same cells are `haylen::nodes3d::WorldCells3D` in `haylen/3d/nodes/WorldCells3D.hpp`. `nodes::Prefab::of` names a prefab file that the cell reads as it loads, the signal `stateChanged` tells of every state, and `whenReady` calls back once what is in reach stands. The object emits on the frame thread, and only once its call finished its own work, so a listener may add cells, remove cells or call `destroy`.

<!-- example
extern std::unique_ptr<haylen::nodes3d::WorldCells3D> cells;
struct City {
    void load(haylen::core::Engine& engine, haylen::nodes3d::NodeTree3D& tree);
    void update(haylen::math::Vec3 eye, float deltaSeconds);
};
-->
```cpp
#include <array>
#include <memory>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/nodes/WorldCells3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"

void City::load(haylen::core::Engine& engine, haylen::nodes3d::NodeTree3D& tree) {
    using haylen::nodes3d::WorldCells3D;
    cells = std::make_unique<WorldCells3D>(engine.getService<haylen::nodes::NodesPlugin>(), engine.getAssets(), tree, WorldCells3D::Options{.loadDistance = 250.0F});
    cells->add({
        .name = "harbor",
        .prefab = std::make_shared<const haylen::nodes::Prefab>(haylen::nodes::Prefab::of("city/harbor.prefab", haylen::nodes::Dimension::ThreeD)),
        .bounds = {{-200.0F, 0.0F, -200.0F}, {200.0F, 80.0F, 200.0F}},
    });
}

void City::update(haylen::math::Vec3 eye, float deltaSeconds) {
    const std::array viewers{eye};
    cells->update(viewers, deltaSeconds);
}
```
