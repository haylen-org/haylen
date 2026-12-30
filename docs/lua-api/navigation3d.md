# 📖 `haylen.navigation3d`

The module `haylen.navigation3d` bakes navigation meshes of 3D worlds and walks them. It collects the geometry of a world, bakes it into a mesh of polygons in tiles, answers paths, nearest points, rays, walls and random points, carves the mesh around obstacles, crosses gaps through links and moves crowds of agents that keep clear of each other. It also bakes the open space of a world into a navigation volume, whose paths guide agents that fly or swim, finds paths through graphs of waypoints that the app places, and steering agents move one body smoothly. Every distance is in meters, every speed in meters per second and every angle in radians. The [navigation guide](../3d/navigation.md) explains how the parts fit together and what each one costs.

```lua
local navigation3d = require('haylen.navigation3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`navigation3d.newSourceGeometry()`](#navigation3dnewsourcegeometry) | An empty source geometry | [SourceGeometry3D](#sourcegeometry3d) |
| [`navigation3d.buildNavMesh(geometry, settings)`](#navigation3dbuildnavmeshgeometry-settings) | A baked navigation mesh | [NavMesh3D](#navmesh3d) |
| [`navigation3d.buildNavMeshAsync(geometry, settings)`](#navigation3dbuildnavmeshasyncgeometry-settings) | A promise of a baked navigation mesh | [NavMesh3D](#navmesh3d) |
| [`navigation3d.decodeNavMesh(bytes, name)`](#navigation3ddecodenavmeshbytes-name) | The navigation mesh of the bytes of a `.navmesh3d` file | [NavMesh3D](#navmesh3d) |
| [`navigation3d.capabilities(backend)`](#navigation3dcapabilitiesbackend) | What a backend offers besides paths | [NavMesh3D](#navmesh3d) |
| [`navigation3d.newCrowd(mesh, options)`](#navigation3dnewcrowdmesh-options) | A crowd of agents on a mesh | [Crowd3D](#crowd3d) |
| [`navigation3d.setMesh(world, mesh, options)`](#navigation3dsetmeshworld-mesh-options) | The crowd of the mesh in the world | [Agent3D](#agent3d) |
| [`navigation3d.mesh(world, name)`](#navigation3dmeshworld-name-and-navigation3dcrowdworld-name) | The mesh of the world with that name, or `nil` | [Agent3D](#agent3d) |
| [`navigation3d.crowd(world, name)`](#navigation3dmeshworld-name-and-navigation3dcrowdworld-name) | The crowd of that mesh, or `nil` | [Agent3D](#agent3d) |
| [`navigation3d.meshOrigin(world, name)`](#navigation3dmeshoriginworld-name) | The place in the world of the zero of that mesh, or `nil` | [Agent3D](#agent3d) |
| [`navigation3d.agent(component)`](#navigation3dagentcomponent) | The agent of an `agent3d` component | [Agent3D](#agent3d) |
| [`navigation3d.buildVolume(geometry, settings)`](#navigation3dbuildvolumegeometry-settings) | A baked navigation volume | [NavVolume3D](#navvolume3d) |
| [`navigation3d.buildVolumeAsync(geometry, settings)`](#navigation3dbuildvolumeasyncgeometry-settings) | A promise of a baked navigation volume | [NavVolume3D](#navvolume3d) |
| [`navigation3d.newGraph()`](#navigation3dnewgraph) | An empty waypoint graph | [NavGraph3D](#navgraph3d) |
| [`navigation3d.newSteeringAgent(options)`](#navigation3dnewsteeringagentoptions) | A steering agent | [SteeringAgent3D](#steeringagent3d) |
| [`navigation3d.newTeleportArc(options)`](#navigation3dnewteleportarcoptions) | The arc of a teleport | [TeleportArc3D](#teleportarc3d) |

### Settings

The table of [`navigation3d.buildNavMesh`](#navigation3dbuildnavmeshgeometry-settings) and [`navigation3d.buildNavMeshAsync`](#navigation3dbuildnavmeshasyncgeometry-settings) takes these keys, and an unknown key raises `Unknown option "<key>".`. A value out of its range raises a sentence that names the setting, such as `The setting "agentMaxSlope" of a navigation mesh must be an angle in radians from 0 up to, but not including, half of pi.`.

| Key | Default | Meaning |
| --- | --- | --- |
| `cellSize` | `0.3` | The side of a voxel on the ground, from 0.01 to 100. Smaller voxels follow the geometry closer and bake slower. |
| `cellHeight` | `0.2` | The height of a voxel, from 0.01 to 100. |
| `agentHeight` | `2` | The height the agent needs above the ground, at least three voxels. |
| `agentRadius` | `0.6` | The radius of the agent. The mesh keeps that far from walls and ledges. It holds at most 127 voxels of `cellSize`. |
| `agentMaxClimb` | `0.9` | The highest step the agent climbs. It also bounds the slopes, since ground that rises more than this over two cells of `cellSize` counts as a ledge: with cells of 0.4 meters, 0.9 lets slopes of about 40 degrees through, and 0.5 only those of about 25 degrees. |
| `agentMaxSlope` | `0.785398` | The steepest slope the agent walks, in radians from 0 up to half of pi. |
| `regionMinArea` | `6` | Islands of walkable ground smaller than this many square meters are removed. |
| `regionMergeArea` | `36` | Regions smaller than this many square meters merge into larger neighbors. |
| `edgeMaxLength` | `12` | The longest edge of a polygon along a wall, `0` for no limit. |
| `edgeMaxError` | `0.4` | How far the outline of a polygon may stray from the voxels. |
| `polygonMaxVertices` | `6` | The most corners of a polygon, from 3 to 6. |
| `detailSampleDistance` | `1.8` | The spacing of the samples of the detail mesh, which follows the height of the ground inside a polygon. A spacing below 0.9 voxels follows the polygons only. |
| `detailSampleMaxError` | `0.2` | How far the detail mesh may stray from the voxels in height. |
| `partition` | `'watershed'` | How the ground of a tile splits into regions: `'watershed'`, the most even polygons, `'monotone'`, the fastest bake, or `'layers'`. A mesh with obstacles always splits into layers. |
| `tileSize` | `32` | The side of a tile on the ground. A tile with obstacles holds at most 255 voxels on a side with its border. |
| `filterLowObstacles` | `true` | Walks over obstacles lower than the climb, such as curbs. |
| `filterLedges` | `true` | Removes the ground at ledges higher than the climb. |
| `filterLowCeilings` | `true` | Removes the ground under ceilings lower than the agent. |
| `obstacles` | `false` | Keeps the tiles as layers, so [obstacles](../3d/navigation.md#obstacles) carve the mesh while the app runs. |
| `maxObstacles` | `256` | How many obstacles the mesh holds at once, from 1 to 65536. |
| `bounds` | the geometry | A `Box3D` of [`haylen.math`](math.md#box3d), the part of the world to bake, such as one floor of a building. The ground above and below it stays out, and to the sides the bake fills whole tiles from its smallest corner on, so the last ones reach past it. |

### Links

A link crosses a gap that the mesh does not cover, such as a jump down a ledge, a ladder or a teleporter. Each end joins the mesh within its radius. The options of a link are:

| Option | Default | Meaning |
| --- | --- | --- |
| `radius` | `0.5` | How far from each end the link joins the mesh. |
| `bidirectional` | `true` | Whether agents cross it both ways or from its start to its end only. |
| `kind` | `'jump'` | How a crowd crosses it: `'jump'`, `'ladder'` or `'teleport'`. |
| `area` | `'ground'` | The area whose cost a filter gives the crossing. |

## SourceGeometry3D

A `SourceGeometry3D` collects the world that a mesh bakes from. Triangles whose corners run counter-clockwise seen from above face up and can be walked on, the front faces of the engine. Each piece names its area in the option `area`: `'ground'` by default, `'none'` for ground that is never walked, or any other name, which takes the next free area as it first appears. A geometry holds up to 63 areas besides `'none'`, and a 64th raises `A navigation mesh holds at most 63 areas besides "none", so the area "<name>" does not fit.`. Where two surfaces meet within a step, the area that appeared later wins. A number that is not finite or lies more than a trillion meters from the origin raises `Every <part> of the geometry of a navigation mesh must be a finite number within a trillion meters of the origin.`. A call that raises leaves the geometry as it was.

### navigation3d.newSourceGeometry()

Returns an empty [`SourceGeometry3D`](#sourcegeometry3d), the world that a mesh bakes from.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addMesh({m.vec3(-20, 0, -20), m.vec3(-20, 0, 20), m.vec3(20, 0, 20), m.vec3(20, 0, -20)}, {1, 2, 3, 1, 3, 4})
level:addBox(m.obb3d(m.vec3(0, 1, 0), nil, m.vec3(2, 1, 2)))
print(level.triangleCount) -- 14
```

### geometry:addMesh(positions, indices, options)

Adds the triangles of a mesh. The positions are a [float buffer](collections.md#float-buffers) with three numbers for each vertex or a list of `Vec3` values. The optional list `indices` names three vertices for each triangle, counted from 1, and without it the positions list every triangle in turn. The options are `transform`, a `Mat4` that places the mesh, and `area`. A transform that mirrors turns the triangles over, so they keep facing out. Wrong counts raise the errors of [`spatial3d.newMeshBvh`](spatial3d.md#spatial3dnewmeshbvhpositions-indices).

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
local ramp = {m.vec3(0, 0, 0), m.vec3(0, 0, 4), m.vec3(6, 2, 4), m.vec3(6, 2, 0)}
level:addMesh(ramp, {1, 2, 3, 1, 3, 4}, {transform = m.compose({10, 0, 0}, m.quat()), area = 'ramp'})
print(level.areas[2]) -- ramp
```

### geometry:addBox(box, options), geometry:addSphere(sphere, options) and geometry:addCapsule(capsule, options)

Add the surface of an `Obb3D`, a `Sphere3D` or a `Capsule3D` of [`haylen.math`](math.md), the shapes that bodies of physics use, cut into triangles. The option is `area`.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addBox(m.obb3d(m.vec3(0, 0.5, 0), m.fromAxisAngle(m.up(), 0.3), m.vec3(1, 0.5, 2)))
level:addSphere(m.sphere3d(m.vec3(5, 1, 0), 1))
level:addCapsule(m.capsule3d(m.vec3(-5, 0.5, 0), m.vec3(-5, 2, 0), 0.5))
```

### geometry:addCylinder(start, end, radius, options)

Adds a cylinder between the centers of its caps, such as a pillar or a barrel. The option is `area`. A radius that is not a finite number above zero raises `The radius of a cylinder of the geometry of a navigation mesh must be a finite number above zero.`.

```lua
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addCylinder({0, 0, 0}, {0, 4, 0}, 0.6)
```

### geometry:addHeightfield(heights, columns, rows, options)

Adds terrain as a grid of heights, `columns` along x and `rows` along z, row by row from the smallest z. The heights are a float buffer or a list of numbers. The options are `origin`, the point of the sample of the smallest x and z, whose height adds to every sample, `spacing`, the meters between samples, `1` by default, and `area`. A grid needs at least two columns and two rows and holds at most 67108864 samples, and a count of heights that does not match raises `A heightfield of <columns> columns and <rows> rows needs <count> heights, but it holds <count>.`.

```lua
local collections = require('haylen.collections')
local navigation3d = require('haylen.navigation3d')

local heights = collections.newFloatBuffer(64 * 64)
for index = 1, #heights do
    heights[index] = math.sin(index * 0.05)
end
local level = navigation3d.newSourceGeometry()
level:addHeightfield(heights, 64, 64, {origin = {-32, 0, -32}})
```

### geometry:addVolume(outline, bottom, top, options)

Marks its area on the walkable ground inside a convex outline, a list of 3 to 256 points whose heights are not used, from `bottom` to `top`, such as water, a road or, with the area `'none'`, a hole. The option is `area`.

```lua
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-10, 0, -10}, spacing = 20})
level:addVolume({{-10, 0, 2}, {-10, 0, 5}, {10, 0, 5}, {10, 0, 2}}, -1, 1, {area = 'water'})
```

### geometry:addLink(from, to, options)

Adds a [link](#links) that the bake places in the tile of its start.

```lua
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addLink({4, 3, 0}, {6, 0, 0}, {kind = 'jump', bidirectional = false})
```

### geometry.areas, geometry.bounds, geometry.triangleCount and geometry.vertexCount

The names of the areas from area 1 on, where `'ground'` comes first, the `Box3D` around every triangle, or `nil` without triangles, the count of triangles and the count of vertices.

### Reading the geometry

These methods read back what the geometry holds, such as for a tool that draws the world the mesh bakes from:

| Method | Returns |
| --- | --- |
| `geometry:readVertices(buffer, first)` | Nothing. It copies the vertices into the `FloatBuffer` `buffer`, three floats for each vertex, from the position `first`, 1 unless the call names another. A buffer without room for them raises `The vertices of the geometry take <count> floats, three for each vertex, and the values hold <count>.`. |
| `geometry:triangles()` | A new list with the three vertices of each triangle, counted from 1, one triangle after the other. |
| `geometry:triangleAreas()` | A new list with the name of the area of each triangle, `'none'` for a triangle that agents never walk. |
| `geometry:volumes()` | A new list of the volumes, each `{outline, bottom, top, area}`, whose outline holds its points at its bottom. |
| `geometry:links()` | A new list of the links, each `{from, to, radius, bidirectional, kind, area}`. |

```lua
local collections = require('haylen.collections')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addBox(m.obb3d({0, 0, 0}, nil, {5, 0.5, 5}))
local positions = collections.newFloatBuffer(level.vertexCount * 3)
level:readVertices(positions)
print(#level:triangles() / 3, level:triangleAreas()[1])
```

## NavMesh3D

A `NavMesh3D` is a baked navigation mesh. Its queries run on the frame thread, and every query takes an optional table of these options, whose unknown keys raise `Unknown option "<key>".`:

| Option | Default | Meaning |
| --- | --- | --- |
| `filter` | every area at cost 1 | A [`NavQueryFilter3D`](#navqueryfilter3d) made by this mesh. |
| `searchExtents` | `{2, 4, 2}` | Half the size of the box around a point in which the point snaps to the mesh. A point farther than that from every polygon is off the mesh. |
| `maxNodes` | `4096` | How many polygons a search visits at most, from 1 to 65534. |
| `maxPolygons` | `1024` | How many polygons a path keeps at most. |
| `maxPoints` | `256` | How many points a path keeps at most. |

A search that runs out of nodes, polygons or points answers with the partial path it found.

### navigation3d.buildNavMesh(geometry, settings)

Bakes the [`SourceGeometry3D`](#sourcegeometry3d) `geometry` on the calling thread and returns a [`NavMesh3D`](#navmesh3d). The table `settings` is optional, with the keys that [settings](#settings) lists. A geometry without triangles raises `The geometry of a navigation mesh holds no triangles, so there is nothing to bake.`, and a tile that holds more than it fits raises `The tile <x>, <z> of a navigation mesh holds more <regions, polygons, floors or vertices> than one tile fits. Bake it with a smaller "tileSize" or a larger "cellSize".`. A large world bakes with `buildAsync` instead.

```lua
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addHeightfield({0, 0, 0, 0.5, 1, 0.5, 0, 0, 0}, 3, 3, {origin = {-10, 0, -10}, spacing = 10})
local mesh = navigation3d.buildNavMesh(level, {agentRadius = 0.4, agentHeight = 1.8})
print(mesh.tileCount > 0) -- true
```

### navigation3d.buildNavMeshAsync(geometry, settings)

Bakes a copy of the geometry with every tile in a job of its own on the task pool, and returns a promise that resolves with the [`NavMesh3D`](#navmesh3d) or rejects with the error of the bake. The geometry may change while the bake runs. Settings out of their range raise at once.

The settings also take two keys of the call, which `navigation3d.buildNavMesh` does not take:

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | the [default owner](events.md#owners) | A table or userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` of [`haylen.newCancellation`](haylen.md#haylennewcancellation) that gives the call up when it is cancelled first, as the owner does. |

```lua
local haylen = require('haylen')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local level = {}

function level:enter()
    local geometry = navigation3d.newSourceGeometry()
    geometry:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-50, 0, -50}, spacing = 100})
    haylen.spawn(function()
        self.mesh = navigation3d.buildNavMeshAsync(geometry, {tileSize = 24}):await()
        print(self.mesh.tileCount)
    end, {owner = self})
end

scene.push(level)
```

### navigation3d.decodeNavMesh(bytes, name)

Reads the bytes of a `.navmesh3d` file, a Lua string that [`mesh:encode`](#meshencode) or the command [`haylen app bake navmesh`](../reference/commands.md#app-bake-navmesh) wrote, such as one read from the storage of the app, and returns a [`NavMesh3D`](#navmesh3d). The optional `name` names the file in errors. Bytes that are damaged raise `The navigation mesh "<name>" is damaged or was not made by this version of Haylen.`. A `.navmesh3d` file of the package loads with `assets.load` of [`haylen.assets`](assets.md), as the asset type `navMesh3d`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
print(mesh.polygonCount)
```

### navigation3d.capabilities(backend)

Returns a table that says what the meshes of a backend offer besides the nearest point and the paths. The argument is the name of a backend, or nothing for the selected one. The property `mesh.capabilities` returns the same table for the backend of the mesh. The backend `recast` offers everything. A call that needs what the backend does not offer raises an error, such as `The backend of the navigation mesh finds no walls.`.

| Field | Type | Meaning |
| --- | --- | --- |
| `files` | boolean | Files of meshes: `mesh:encode`, [`navigation3d.decodeNavMesh`](#navigation3ddecodenavmeshbytes-name) and the asset type `navMesh3d`. |
| `walls` | boolean | `mesh:raycast`, `mesh:moveAlongSurface` and `mesh:findDistanceToWall`. |
| `randomPoints` | boolean | `mesh:findRandomPoint` and `mesh:findRandomPointAround`. |
| `obstacles` | boolean | Obstacles, with the setting `obstacles` and the nodes with `obstacle3d`. |
| `links` | boolean | Links, in the geometry and on the mesh. |
| `rebuilds` | boolean | `mesh:rebuildAsync`. |
| `triangles` | boolean | `mesh:triangles`. |
| `crowds` | boolean | Crowds, with `navigation3d.setMesh` and the nodes with `agent3d`. |
| `debugDrawing` | boolean | The debug drawing `navigation3d`. |

```lua
if mesh.capabilities.randomPoints then
    spawn = mesh:findRandomPoint()
end
```

### mesh:findPath(start, goal, options)

Returns the straight path from the start to the goal along the corridor of polygons, as `{points, links, status, length}`. The list `points` holds `Vec3` values from the start, where the path turns at corners, to the end. The item of `links` at a point is the id of the link that starts there, or `0`. The `status` is `'complete'`, `'partial'` when the path ends at the point closest to the goal that the start reaches, because the goal is cut off, such as behind a closed door, or the search ran out, or `'outside'` with no points when the start or the goal is off the mesh. The search also casts rays across the polygons it reaches and takes the straight way where one is clear and costs less, so paths across wide polygons stay straight.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local path = mesh:findPath({-40, 0, 12}, {35, 4, -8})
if path.status == 'complete' then
    print(#path.points .. ' points over ' .. path.length .. ' meters')
end
```

### mesh:findNearest(point, options)

Returns the point of the mesh closest to `point` within the search extents as `{position, polygon, area}`, with the name of its area, or `nil`. A polygon is a whole number that stays valid until its tile rebuilds.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local spot = mesh:findNearest({3, 10, 4}, {searchExtents = {1, 20, 1}})
print(spot and spot.area)
```

### mesh:raycast(start, end, options)

Casts a ray along the surface from the start, which snaps to the mesh, toward the end seen from above, and returns `nil` when it reaches its end, or the hit `{point, normal, distance, fraction, polygon}` where it met a wall, with the point on the ground, the `normal` of the wall and the polygon it stopped in. A start that is off the mesh is a hit at the start with the polygon `0`. Use it to tell whether an agent sees its goal across the mesh.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local wall = mesh:raycast({0, 0, 0}, {20, 0, 0})
print(wall and wall.point)
```

### mesh:moveAlongSurface(start, end, options)

Moves from the start toward the end along the surface, sliding along the walls it meets, and returns where it stopped as `{position, polygon, area}`, or `nil` when the start is off the mesh. It suits a character that the player steers and that must stay on the mesh.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local moved = mesh:moveAlongSurface({0, 0, 0}, {0.5, 0, 0.2})
print(moved and moved.position)
```

### mesh:findDistanceToWall(point, radius, options)

Returns the closest wall within `radius` of the point as `{distance, position, normal}`, where `normal` points from the wall toward the point and is zero for a point on the wall itself, or `nil` when no wall is that close.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local wall = mesh:findDistanceToWall({2, 0, 2}, 3)
print(wall and wall.distance)
```

### mesh:findRandomPoint(options) and mesh:findRandomPointAround(center, radius, options)

Return a random point of the mesh as `{position, polygon, area}`, where every square meter of ground, seen from above, is as likely as any other, or `nil` for a mesh without polygons that the filter passes. The second one picks within `radius` of the center, among the polygons that the center reaches, so the point never lies across a wall. The options also take the generator: a `Random` of [`haylen.math`](math.md#random) in `random`, which advances, or a `seed`, which gives the same point again. Without either, every call picks another point, which differs in each run.

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')

local mesh = assets.load('levels/harbor.navmesh3d')
local random = m.random(7)
for index = 1, 10 do
    local spawn = mesh:findRandomPoint({random = random})
    print(spawn.position)
end
local nearby = mesh:findRandomPointAround({0, 0, 0}, 5, {seed = 3})
print(nearby and nearby.position)
```

### mesh:newFilter(options)

Returns a [`NavQueryFilter3D`](#navqueryfilter3d) for this mesh. The option `costs` maps the names of areas to costs of at least 1, and the option `excluded` lists the areas a query never crosses. A name that the mesh does not hold raises `The navigation mesh has no area "<name>". Name it in the geometry that the mesh bakes from.`, and a cost below 1 raises `The cost of an area of a query filter must be a finite number of at least 1.`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local wader = mesh:newFilter({costs = {water = 4}, excluded = {'door'}})
local path = mesh:findPath({-40, 0, 12}, {35, 0, -8}, {filter = wader})
print(path.status, path.length)
```

### mesh:area(name)

Returns the number of an area, from 1 to 63, or 0 for `'none'`.

### mesh:addObstacle(obstacle), mesh:setObstacle(id, obstacle) and mesh:removeObstacle(id)

Add, move and remove an obstacle that carves the mesh while it stands, on a mesh baked with `obstacles`. An obstacle is a table: `{shape = 'cylinder', position, radius, height}` stands on its position, and `{shape = 'box', position, halfExtents, yaw}` stands around it, turned by `yaw` radians around the up axis. The mesh keeps every agent its radius away from an obstacle. `addObstacle` returns the id of the obstacle, and `removeObstacle` returns whether the mesh held it. The tiles of an obstacle rebuild on the task pool, and take their place at the start of a later frame. A mesh without obstacles raises `This navigation mesh was baked without obstacles. Bake it with the setting "obstacles" to add them.`, and one with all of its obstacles raises `The navigation mesh holds at most <count> obstacles, the "maxObstacles" it was baked with.`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/yard.navmesh3d')
local truck = mesh:addObstacle({shape = 'box', position = {0, 1, 0}, halfExtents = {1.5, 1, 4}, yaw = 0.4})
mesh:setObstacle(truck, {shape = 'box', position = {6, 1, 0}, halfExtents = {1.5, 1, 4}, yaw = 0.4})
mesh:removeObstacle(truck)
```

### mesh:obstacle(id)

Returns the table of an obstacle, or `nil` for an id that the mesh does not hold.

### mesh:addLink(from, to, options), mesh:removeLink(id) and mesh:link(id)

Add a [link](#links) and return its id, remove one, and return the table of one as `{from, to, radius, bidirectional, kind, area}`, or `nil`. The links of the geometry of the bake keep the ids from 1 on, in their order. A change rebuilds the tile of the start of the link.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local ladder = mesh:addLink({10, 0, 4}, {10, 6, 5}, {kind = 'ladder'})
print(mesh:link(ladder).kind) -- ladder
```

### mesh:rebuildAsync(geometry, box, options)

Bakes the tiles that touch the `Box3D` again from a copy of the geometry, such as after a wall fell, and returns a promise that resolves with `true` once every tile is in place. The mesh stays until then, also when the app holds only the promise. The links of the geometry stay out, since links belong to the mesh. A box outside the bounds the mesh was baked for raises `The area of a rebuild must touch the bounds that the navigation mesh was baked for.`.

The optional table `options` takes:

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | the [default owner](events.md#owners) | A table or userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` of [`haylen.newCancellation`](haylen.md#haylennewcancellation) that gives the call up when it is cancelled first, as the owner does. |

```lua
local haylen = require('haylen')
local assets = require('haylen.assets')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local level = {}

function level:enter()
    self.mesh = assets.load('levels/harbor.navmesh3d')
    self.geometry = navigation3d.newSourceGeometry()
    self.geometry:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-50, 0, -50}, spacing = 100})
end

function level:wallFell()
    haylen.spawn(function()
        self.mesh:rebuildAsync(self.geometry, m.box3d({-2, -1, -10}, {2, 4, 10})):await()
    end, {owner = self})
end

scene.push(level)
```

### mesh:updatedAsync(options)

Returns a promise that resolves with `true` once no tile waits for its rebuild, or rejects with the error of a rebuild that failed. The mesh stays until then, also when the app holds only the promise.

The optional table `options` takes:

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | the [default owner](events.md#owners) | A table or userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` of [`haylen.newCancellation`](haylen.md#haylennewcancellation) that gives the call up when it is cancelled first, as the owner does. |

### mesh:encode()

Returns the bytes of the mesh as a Lua string in the `.navmesh3d` format, which [`navigation3d.decodeNavMesh`](#navigation3ddecodenavmeshbytes-name) reads back. Obstacles stay out, since they belong to the running app.

### mesh:triangles()

Returns a float buffer with nine numbers for each triangle of the surface, its three corners, such as to draw the mesh.

### mesh.tileCount, mesh.polygonCount, mesh.obstacleCount and mesh.linkCount

The counts of the tiles in place, of the polygons of the ground, of the obstacles and of the links.

### mesh.areas, mesh.bounds and mesh.settings

The names of the areas from area 1 on, the `Box3D` the mesh was baked over, and the table of its [settings](#settings).

### mesh.capabilities

What the backend of the mesh offers, as the table of [`navigation3d.capabilities`](#navigation3dcapabilitiesbackend).

### mesh.upToDate and mesh.pendingTiles

Whether no tile waits for its rebuild, and how many columns of tiles wait.

## NavQueryFilter3D

A `NavQueryFilter3D` holds the cost of each area of one mesh or volume and the areas its queries never cross, which [`mesh:newFilter`](#meshnewfilteroptions) and [`volume:newFilter`](#volumenewfilteroptions) make. A path through an area costs its length times the cost of the area.

### filter:cost(area) and filter:excluded(area)

Return the cost of an area by its name and whether the filter skips it. A name that the mesh or the volume of the filter does not hold raises `The filter has no area "<name>", since the navigation mesh or volume it was made for has none.`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/harbor.navmesh3d')
local filter = mesh:newFilter({costs = {water = 4}})
print(filter:cost('water'), filter:excluded('water')) -- 4.0 false
```

## Crowd3D

A `Crowd3D` moves many agents together on a mesh. Each agent follows a corridor of polygons toward its target, steers around the corners ahead, keeps clear of walls and of the other agents on the plane of the mesh, and crosses the links on its way by their kind. The work of each agent spreads over the job system, and a step gives the same result whatever the number of threads. Agents are named by whole numbers that are never reused while the crowd lives.

### navigation3d.newCrowd(mesh, options)

Returns a [`Crowd3D`](#crowd3d) of agents that walk the mesh. The table `options` is optional:

| Option | Default | Meaning |
| --- | --- | --- |
| `maxAgents` | `256` | How many agents the crowd holds at once, from 1 to 65535. The crowd allocates every agent when it is made. |
| `maxAgentRadius` | `0.6` | The largest radius of its agents, which sizes the grid that finds neighbors and how far an agent looks for the mesh. |
| `pathBudget` | `100` | How many search steps the paths of all agents take in each step at most, so a crowd that plans long paths never stalls a frame. |

```lua
local navigation3d = require('haylen.navigation3d')

local level = navigation3d.newSourceGeometry()
level:addHeightfield({0, 0, 0, 0}, 2, 2, {origin = {-20, 0, -20}, spacing = 40})
local crowd = navigation3d.newCrowd(navigation3d.buildNavMesh(level), {maxAgents = 500})
print(crowd.count) -- 0
```

### crowd:addAgent(options)

Adds an agent and returns its id. The agent starts at the point of the mesh closest to `position`, or in the state `'invalid'` when the mesh is not near. A full crowd raises `The crowd is full with its <count> agents, the "maxAgents" it was made with.`, and an unknown key raises `Unknown option "<key>".`.

| Option | Default | Meaning |
| --- | --- | --- |
| `position` | `{0, 0, 0}` | Where the agent starts. |
| `radius` | `0.6` | Its radius, at most the `maxAgentRadius` of the crowd. |
| `height` | `2` | Its height. |
| `maxSpeed` | `3.5` | Its top speed. |
| `maxAcceleration` | `8` | How fast its velocity changes, in meters per second squared. |
| `collisionRange` | 12 times the radius | How far it looks for walls and agents. |
| `pathOptimizationRange` | 30 times the radius | How far ahead it shortens its corridor when it sees past a corner. |
| `separation` | `false` | Whether it also pushes away from close neighbors, with the weight `separationWeight`, `2` by default. |
| `avoidance` | `'high'` | How carefully it picks a velocity that avoids others: `'none'`, `'low'`, `'medium'` or `'high'`. |
| `anticipateTurns` | `true` | Whether it rounds the next corner instead of walking to it. |
| `optimizeVisibility` | `true` | Whether it shortens its corridor to corners it sees. |
| `optimizeTopology` | `true` | Whether it looks for a shorter corridor now and then. |
| `filter` | every area at cost 1 | A [`NavQueryFilter3D`](#navqueryfilter3d) of the mesh. |
| `linkTraversal` | `'auto'` | How it crosses a link: `'auto'` by the kind of the link, a teleport at once, a jump on an arc of `jumpHeight` at its speed and a ladder at `climbSpeed`, or `'manual'`, which waits at the start of the link until [`crowd:completeLink`](#crowdcompletelinkid). |
| `jumpHeight` | `1` | The height of the arc of a jump above the line between its ends. |
| `climbSpeed` | `1.5` | The speed on a ladder. |

```lua
local assets = require('haylen.assets')
local navigation3d = require('haylen.navigation3d')

local mesh = assets.load('levels/harbor.navmesh3d')
local crowd = navigation3d.newCrowd(mesh, {maxAgents = 64, maxAgentRadius = 0.5})
local guard = crowd:addAgent({position = {0, 0, 0}, radius = 0.5, maxSpeed = 2.5, linkTraversal = 'manual'})
crowd:setTarget(guard, {20, 0, 10})
```

### crowd:setAgent(id, options) and crowd:agentOptions(id)

The method `crowd:setAgent` changes the values of a living agent, such as its `maxSpeed` while it is hurt. It takes the options of [`crowd:addAgent`](#crowdaddagentoptions) without `position`, and an option that the table leaves out keeps its value. The agent keeps its position, its velocity, its target and its way, which it plans again only for another `filter`. The method `crowd:agentOptions` returns every value of an agent under the same names. Values out of their range raise the sentence of `crowd:addAgent`.

```lua
crowd:setAgent(guard, {maxSpeed = 1.5, avoidance = 'low'})
print(crowd:agentOptions(guard).maxSpeed) -- 1.5
```

### crowd:setFilter(filter, replacement)

Gives every agent that walks with the [`NavQueryFilter3D`](#navqueryfilter3d) `filter` the filter `replacement` at once, such as when a bridge burns and every agent that crossed it must keep off its area. A `filter` of `nil` names the filter of the agents that name none, those that join later too. The agents of one crowd walk by at most 16 different filters at once, and a filter that no agent walks by any more leaves its place to a new one. A filter that no agent walks with raises `No agent of the crowd walks with this filter. Name a filter that "addAgent" or "setFilter" gave the agents.`.

```lua
local careful = mesh:newFilter({excluded = {'bridge'}})
crowd:setFilter(nil, careful)
```

### crowd:removeAgent(id) and crowd:hasAgent(id)

Remove an agent, returning whether the crowd held it, and tell whether it holds one. Every other method raises `The crowd has no agent <id>.` for an id that it does not hold.

### crowd:setTarget(id, point), crowd:setVelocity(id, velocity) and crowd:clearTarget(id)

Send an agent to a point of the mesh near `point`, returning `false` when no polygon is near it, make it walk at a velocity, such as from a flow of its own, or stop it.

### crowd:setTargets(buffer, first)

Sends every agent at once, with three numbers for each agent in the order of [`crowd.agents`](#crowdagents-and-crowdcount), from the value `first` of the float buffer on, `1` by default.

### crowd:setPosition(id, point)

Moves an agent to the point of the mesh near `point` at once. An agent that gets there over the mesh within its `pathOptimizationRange` keeps its velocity and its path, such as one that follows a character of physics in every frame. Any other one, such as after a cut scene, starts from rest and plans its target again from there. It returns `false` when no polygon is near the point.

### crowd:completeLink(id)

Lets an agent that waits at the start of a link with `'manual'` traversal go on from its end, such as after the animation of a climb, and returns whether it waited.

### crowd:step(dt)

Moves every agent by `dt` seconds over the job system of the engine. Call it once a frame, in the update of the scene.

```lua
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local mesh = assets.load('levels/harbor.navmesh3d')
local crowd = navigation3d.newCrowd(mesh, {maxAgents = 1000})
for index = 1, 1000 do
    local id = crowd:addAgent({position = {index % 40 - 20, 0, index // 40 - 12}})
    crowd:setTarget(id, {30, 0, 0})
end
local positions = collections.newFloatBuffer(1000 * 3)

scene.push({
    update = function(self, dt)
        crowd:step(dt)
        crowd:readPositions(positions)
    end,
})
```

### crowd:position(id), crowd:velocity(id) and crowd:target(id)

Return the position and the velocity of an agent as `Vec3` values, and its target, or `nil` when it has none or walks at a velocity.

### crowd:state(id) and crowd:partial(id)

Return the state of an agent, `'walking'`, `'onLink'` or `'invalid'` when the mesh is not under it, and whether its target is cut off from it, so it walks to the closest point it reaches.

### crowd:readPositions(buffer, first) and crowd:readVelocities(buffer, first)

Write three numbers for each agent in the order of [`crowd.agents`](#crowdagents-and-crowdcount) into the float buffer, from the value `first` on, `1` by default, so the positions of every agent reach Lua in one call. A buffer too short raises `The positions of <count> agents need <numbers> numbers, but there is room for <size>.`, and a `first` below 1 raises an argument error that says `the values of a buffer are numbered from one`.

### crowd:linkEntries()

Lists the agents that reached a link in the last step as `{agent, link, kind, from, to}`, such as to play the animation of a climb.

```lua
local assets = require('haylen.assets')
local navigation3d = require('haylen.navigation3d')

local mesh = assets.load('levels/harbor.navmesh3d')
local crowd = navigation3d.newCrowd(mesh)
crowd:step(1 / 60)
for _, entry in ipairs(crowd:linkEntries()) do
    print(entry.agent .. ' takes the ' .. entry.kind .. ' ' .. entry.link)
end
```

### crowd.agents and crowd.count

The ids of the agents in the order that the bulk reads and writes use, which changes only when an agent is added or removed, and how many agents the crowd holds.

## Agent3D

An `Agent3D` is the agent of an `agent3d` component, which makes a [3D node](nodes.md#component) walk the navigation mesh of the [world](nodes.md#world) of its tree, as the guide of [navigation](../3d/navigation.md#agents-and-obstacles-on-nodes) explains. A world holds its meshes by name, each with a crowd of its own, which the engine steps in every update of the world, so an app never steps it.

### navigation3d.setMesh(world, mesh, options)

Gives a [`World`](nodes.md#world) a [`NavMesh3D`](#navmesh3d) for its `agent3d` and `obstacle3d` components, and returns the [`Crowd3D`](#crowd3d) of its agents. A mesh under a name that the world already has takes the place of the one there, and its agents join the new one. A `mesh` of `nil` takes the mesh of the name out and returns `nil`. The table `options` is optional and takes the options of [`navigation3d.newCrowd`](#navigation3dnewcrowdmesh-options) and two more:

| Option | Default | Meaning |
| --- | --- | --- |
| `name` | `''` | The name that the property `mesh` of an `agent3d` component picks the mesh by, such as `'large'` for a mesh baked for larger agents. |
| `origin` | The origin of the tree at the call | The place in the world, a [`DVec3`](math.md#dvec3), that the zero of the mesh stands for. It stays there as the [origin](nodes3d.md#treeorigin) of the tree moves. |

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local world = scene.world(self)
        navigation3d.setMesh(world, assets.load('levels/harbor.navmesh3d'), {maxAgents = 64})

        local guard = nodes3d.tree(world):add({name = 'guard', position = m.vec3(0, 0, 0)})
        local agent = navigation3d.agent(guard:addComponent('agent3d', {maxSpeed = 2.5}))
        agent:on('arrive', function(event) print(event.partial and 'Blocked' or 'There') end, {owner = self})
        agent:walkTo(m.vec3(20, 0, 10))
    end,
})
```

### navigation3d.mesh(world, name) and navigation3d.crowd(world, name)

Return the mesh that a world holds under `name`, `''` by default, and the crowd of its agents, or `nil` when it holds none. The crowd reads and changes its agents like any [`Crowd3D`](#crowd3d), while the engine alone steps it. Both speak in points of the mesh, which are the positions of the tree until its origin moves.

### navigation3d.meshOrigin(world, name)

Returns the place in the world, a [`DVec3`](math.md#dvec3), that the zero of the mesh under `name`, `''` by default, stands for, or `nil` when the world holds no such mesh. An app that asks the mesh or its crowd by itself in a world whose origin moves converts with it. The agents and the obstacles of nodes convert by themselves.

```lua
local origin = navigation3d.meshOrigin(world)
local point = (tree:toGlobal(node.worldPosition) - origin):toVec3()
local nearest = navigation3d.mesh(world):findNearest(point)
```

### navigation3d.agent(component)

Returns the `Agent3D` of a [`Component`](nodes.md#component) of the type `agent3d`. A component of another type raises `An agent needs a component of the type "agent3d".`.

### The agent component

An `agent3d` component joins the crowd of its mesh in the first update that finds the mesh near its node, and from then on the crowd moves the node. While the node is off, or no mesh is near it, the agent is out of the crowd and keeps its target. A node under a parent that is scaled to nothing has no place to take, so it waits and goes to its agent once the parent grows. An app that moves the node, such as after a cut scene, takes the agent along. With `movesNode` set to `false` the app alone moves and turns the node, and the agent follows it, as [characters](../3d/navigation.md#characters-that-follow-an-agent) do.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mesh` | string | `''` | The name of the mesh of the world that it walks. |
| `radius` | number | `0.6` | Its radius in meters, at most the `maxAgentRadius` of the crowd. |
| `height` | number | `2` | Its height in meters. |
| `maxSpeed` | number | `3.5` | Its top speed in meters per second. |
| `maxAcceleration` | number | `8` | How fast its velocity changes, in meters per second squared. |
| `collisionRange` | number or `nil` | `nil` | How far it looks for walls and agents, or `nil` for 12 times the radius. |
| `pathOptimizationRange` | number or `nil` | `nil` | How far ahead it shortens its way when it sees past a corner, or `nil` for 30 times the radius. |
| `separation` | boolean | `false` | Whether it also pushes away from close neighbors. |
| `separationWeight` | number | `2` | How hard it pushes away. |
| `avoidance` | string | `'high'` | How carefully it picks a velocity that avoids others: `'none'`, `'low'`, `'medium'` or `'high'`. |
| `anticipateTurns` | boolean | `true` | Whether it rounds the next corner instead of walking to it. |
| `optimizeVisibility` | boolean | `true` | Whether it shortens its way to corners it sees. |
| `optimizeTopology` | boolean | `true` | Whether it looks for a shorter way now and then. |
| `linkTraversal` | string | `'auto'` | How it crosses a link: `'auto'` or `'manual'`, as [`crowd:addAgent`](#crowdaddagentoptions) says. |
| `jumpHeight` | number | `1` | The height of the arc of a jump in meters. |
| `climbSpeed` | number | `1.5` | The speed on a ladder in meters per second. |
| `movesNode` | boolean | `true` | Whether the agent moves and turns its node. With `false` it follows a node that the app moves, up to its `height` above the mesh, and keeps its target and its way. |
| `turnSpeed` | number | `8` | How fast the node turns its negative z axis toward its way, in radians per second, or 0 for a node that the app turns. |
| `stoppingDistance` | number | `0.1` | How close to its target it arrives, in meters. |

### The obstacle component

An `obstacle3d` component carves the meshes of its world around its [3D node](nodes.md#component) while the node is on, so agents walk around it. It needs a mesh baked with the [setting](#settings) `obstacles`, and a world whose meshes all lack it raises an error that names the node. The shape stands upright and turns with the node, and the scale of the node does not change its size.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | string | `'cylinder'` | The shape: `'cylinder'`, which stands on the node, or `'box'`, which lies around it. |
| `radius` | number | `0.5` | The radius of the cylinder in meters. |
| `height` | number | `2` | The height of the cylinder in meters. |
| `halfExtents` | `Vec3` | `(0.5, 1, 0.5)` | Half of the size of the box in meters. |
| `moveThreshold` | number | `0.1` | How far the node moves or turns before the mesh is carved again, in meters, since each carving bakes tiles again. |

```lua
local crate = nodes3d.tree(world):add({name = 'crate', position = m.vec3(4, 0.5, 0)})
crate:addComponent('obstacle3d', {shape = 'box', halfExtents = m.vec3(1, 0.5, 1)})
```

### agent:walkTo(point) and agent:stop()

The method `agent:walkTo` sends the agent to a point of the world, which snaps to the mesh near it. It returns `false`, and the agent goes on with what it does, when no polygon is near the point. An agent that has not joined a mesh yet keeps the point and goes once it joins. The method `agent:stop` ends the walk or the steering, without the event `arrive`.

### agent:steer(velocity)

Moves the agent at a velocity along the mesh instead of toward a target, such as by the stick of a player, until the next `agent:walkTo` or `agent:stop`.

### agent:completeLink()

Lets an agent that waits at the start of a link with `'manual'` traversal go on from its end, and returns whether it waited.

### agent:on(event, listener, options)

Calls `listener` when the agent ends a walk, `'arrive'`, or reaches a link, `'link'`, as [Events](#events) lists, and returns a `Connection`. The table `options` takes the `owner` that ends it.

### agent.target, agent.velocity, agent.state and agent.partial

The point that `agent:walkTo` sent the agent to, or `nil` once it arrived or stopped, its velocity, its state, `'walking'`, `'onLink'` or `'invalid'` while it is out of a crowd, and whether its way ends short of its target.

### agent.filter

The [`NavQueryFilter3D`](#navqueryfilter3d) of the areas that the agent walks, which an app also sets, such as `agent.filter = mesh:newFilter({costs = {mud = 4}})`. The agents of one crowd walk by at most 16 different filters at once.

### agent.component, agent.mesh, agent.crowd and agent.id

The component, the mesh that the agent walks or will join, the crowd that it is in and its id there. The crowd and the id are `nil` while it is in none, and the mesh is `nil` while its world has none of its name.

## NavVolume3D

A `NavVolume3D` is the open space of a world for agents that fly or swim, baked from a [`SourceGeometry3D`](#sourcegeometry3d) into a sparse octree of voxels. Open space far from the geometry stays in large cells, and the space near it splits down to voxels of `cellSize`. Every open cell lies at least `agentRadius` from the geometry. The volumes of the geometry name the areas of the space inside them, the area `none` closes the space inside, and the rest of the space is the area `'open'`. The [navigation guide](../3d/navigation.md#flying-and-swimming) explains how the parts fit together.

The table `settings` of [`navigation3d.buildVolume`](#navigation3dbuildvolumegeometry-settings) and [`navigation3d.buildVolumeAsync`](#navigation3dbuildvolumeasyncgeometry-settings) takes these keys, and an unknown key raises `Unknown option "<key>".`:

| Key | Default | Meaning |
| --- | --- | --- |
| `cellSize` | `0.5` | The side of the smallest voxel, from 0.01 to 100. Smaller voxels follow the geometry closer and bake slower. |
| `agentRadius` | `0.5` | The radius of the agent. Every open cell keeps at least that far from the geometry, and at most one voxel farther. |
| `bounds` | the geometry | A `Box3D` of [`haylen.math`](math.md#box3d), the space the volume fills, which holds at most 16384 voxels on a side. Open sky holds no triangles, so a volume of flying agents names it. |

Every query takes an optional table of these options, whose unknown keys raise `Unknown option "<key>".`:

| Option | Default | Meaning |
| --- | --- | --- |
| `filter` | every area at cost 1 | A [`NavQueryFilter3D`](#navqueryfilter3d) made by this volume. |
| `searchExtents` | `{2, 2, 2}` | Half the size of the box around a point in which the point snaps to the closest open point. |
| `maxNodes` | `65536` | How many cells a search visits at most, at least 1. A search that runs out answers with the partial path it found. |
| `smooth` | `true` | Drops every corner of a path that a straight line skips through open space and areas that cost no more. |

### navigation3d.buildVolume(geometry, settings)

Bakes the [`SourceGeometry3D`](#sourcegeometry3d) `geometry` into a [`NavVolume3D`](#navvolume3d) on the calling thread. A geometry without triangles and settings without `bounds` raise `A navigation volume fills the bounds of its geometry, which holds no triangles, so give it the setting "bounds".`, and bounds of more than 16384 voxels on a side raise `The bounds of a navigation volume hold more than 16384 voxels of its "cellSize" on a side. Give it larger cells or smaller bounds.`.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local hangar = navigation3d.newSourceGeometry()
hangar:addBox(m.obb3d({0, -0.5, 0}, nil, {30, 0.5, 30}))
hangar:addBox(m.obb3d({0, 4, 0}, nil, {6, 4, 6}))
local volume = navigation3d.buildVolume(hangar, {cellSize = 0.5, agentRadius = 0.6, bounds = m.box3d({-30, 0, -30}, {30, 15, 30})})
print(volume.cellCount > 0) -- true
```

### navigation3d.buildVolumeAsync(geometry, settings)

Bakes a copy of the geometry on the task pool, with the parts of the space side by side, and returns a promise that resolves with the [`NavVolume3D`](#navvolume3d) or rejects with the error of the bake. The geometry may change while the bake runs. Settings out of their range raise at once.

The settings also take two keys of the call, which `navigation3d.buildVolume` does not take:

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | the [default owner](events.md#owners) | A table or userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` of [`haylen.newCancellation`](haylen.md#haylennewcancellation) that gives the call up when it is cancelled first, as the owner does. |

```lua
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local reef = {}

function reef:enter()
    local geometry = navigation3d.newSourceGeometry()
    geometry:addBox(m.obb3d({0, -0.5, 0}, nil, {80, 0.5, 80}))
    geometry:addVolume({m.vec3(-80, 0, -80), m.vec3(-80, 0, 80), m.vec3(80, 0, 80), m.vec3(80, 0, -80)}, 0, 20, {area = 'water'})
    haylen.spawn(function()
        self.water = navigation3d.buildVolumeAsync(geometry, {bounds = m.box3d({-80, 0, -80}, {80, 20, 80})}):await()
        print(self.water.cellCount)
    end, {owner = self})
end

scene.push(reef)
```

### volume:findPath(start, goal, options)

Returns the path from the start to the goal through open space as `{points, status, length}`. The list `points` holds `Vec3` values from the start, where the path turns at corners, to the end. The `status` is `'complete'`, `'partial'` when the path ends at the open point closest to the goal that the start reaches, because the goal is cut off, such as inside a sealed room, or the search ran out of nodes, or `'outside'` with no points when the start or the goal is not within the search extents of open space that the filter passes.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local ridge = navigation3d.newSourceGeometry()
ridge:addBox(m.obb3d({0, -0.5, 0}, nil, {50, 0.5, 50}))
ridge:addBox(m.obb3d({0, 10, 0}, nil, {1, 10, 50}))
local sky = navigation3d.buildVolume(ridge, {cellSize = 1, agentRadius = 1, bounds = m.box3d({-50, 0, -50}, {50, 40, 50})})
local path = sky:findPath({-30, 5, 0}, {30, 5, 0})
print(path.status, #path.points) -- complete, with corners over the ridge
```

### volume:findPathAsync(start, goal, options)

Searches on the task pool with a copy of the filter and returns a promise that resolves with what [`volume:findPath`](#volumefindpathstart-goal-options) returns, so a long search never holds a frame. Options out of their range raise at once.

The options also take two keys of the call, which `volume:findPath` does not take:

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | the [default owner](events.md#owners) | A table or userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` of [`haylen.newCancellation`](haylen.md#haylennewcancellation) that gives the call up when it is cancelled first, as the owner does. |

```lua
local haylen = require('haylen')
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local hills = navigation3d.newSourceGeometry()
hills:addBox(m.obb3d({0, -0.5, 0}, nil, {200, 0.5, 200}))
local sky = navigation3d.buildVolume(hills, {cellSize = 1, bounds = m.box3d({-200, 0, -200}, {200, 60, 200})})

local flight = {}

function flight:enter()
    haylen.spawn(function()
        local path = sky:findPathAsync({-150, 20, -150}, {150, 30, 150}):await()
        print(path.status, path.length)
    end, {owner = self})
end

scene.push(flight)
```

### volume:findNearest(point, options)

Returns `point` itself in open space that the filter passes, or the closest such point within the search extents, as `{position, area}` with the name of its area, or `nil`. Use it to move a spawn point or a click into open space.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local room = navigation3d.newSourceGeometry()
room:addBox(m.obb3d({0, -0.5, 0}, nil, {10, 0.5, 10}))
local volume = navigation3d.buildVolume(room, {bounds = m.box3d({-10, 0, -10}, {10, 6, 10})})
local spot = volume:findNearest({0, 0.2, 0})
print(spot.area, spot.position.y >= 1) -- open true
```

### volume:raycast(start, end, options)

Casts a straight line from the start toward the end, and returns `nil` when it reaches its end, or the hit `{point, normal, distance, fraction}` where it met closed space or an area the filter excludes, with the `normal` of the face it met. A start on a face belongs to the open space that it touches, so a line from there into closed space is a hit at the start with the normal of that face. A start outside open space that the filter passes is a hit at the start with a `normal` of zero. Use it to tell whether an agent flies straight to a point.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local yard = navigation3d.newSourceGeometry()
yard:addBox(m.obb3d({0, -0.5, 0}, nil, {20, 0.5, 20}))
yard:addBox(m.obb3d({0, 3, 0}, nil, {1, 3, 20}))
local volume = navigation3d.buildVolume(yard, {bounds = m.box3d({-20, 0, -20}, {20, 12, 20})})
print(volume:raycast({-10, 2, 0}, {10, 2, 0}) ~= nil, volume:raycast({-10, 9, 0}, {10, 9, 0})) -- true nil
```

### volume:newFilter(options)

Returns a [`NavQueryFilter3D`](#navqueryfilter3d) for the areas of this volume. The table `options` takes `costs`, which maps the names of areas to costs of at least 1, and `excluded`, a list of the names of areas that queries never cross. A name that the volume does not hold raises `The navigation volume has no area "<name>". Name it in a volume of the geometry that it bakes from.`.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local pond = navigation3d.newSourceGeometry()
pond:addBox(m.obb3d({0, -0.5, 0}, nil, {20, 0.5, 20}))
pond:addVolume({m.vec3(-20, 0, -20), m.vec3(-20, 0, 20), m.vec3(20, 0, 20), m.vec3(20, 0, -20)}, 0, 3, {area = 'water'})
local volume = navigation3d.buildVolume(pond, {bounds = m.box3d({-20, 0, -20}, {20, 10, 20})})
local fish = volume:newFilter({excluded = {'open'}})
local duck = volume:newFilter({costs = {water = 3}})
print(volume:findPath({-10, 1.5, 0}, {10, 1.5, 0}, {filter = fish}).length, duck:cost('water'))
```

### volume:area(name)

Returns the number of an area, from 1 for `'open'` on.

### volume:cells()

Returns a float buffer with seven numbers for each open cell: its smallest corner, its largest corner and the number of its area, such as to draw the volume.

### volume.cellCount, volume.areas, volume.bounds and volume.settings

The count of the open cells, the names of the areas from area 1 on, where `'open'` comes first, the `Box3D` the voxels fill, which holds the bounds of the settings, and the table of its settings.

## NavGraph3D

A `NavGraph3D` finds paths through waypoints with places in the world, which [`navigation3d.newGraph`](#navigation3dnewgraph) returns, such as the rooms and stairs of a house, the stations of a space or the landing pads of drones. The app picks the integer id of every point. Each point has a position, a weight and an enabled flag, and connections join points in one or both directions. Stepping into a point costs the distance to it in meters, height included, times its weight. Paths use A\* and never pass through a disabled point. The [navigation guide](../3d/navigation.md#waypoint-graphs) tells when a graph fits better than a mesh. An unknown id raises an error such as `Point 7 is not in the graph.`

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `size` | integer | read | The number of points. |

### navigation3d.newGraph()

Returns an empty [`NavGraph3D`](#navgraph3d).

```lua
local navigation3d = require('haylen.navigation3d')

local roads = navigation3d.newGraph()
print(roads.size) -- 0
```

### graph:addPoint(id, position, weight)

Adds a point at the `Vec3` `position`. When the point exists, it moves and takes the new weight, and it keeps its connections. The argument `weight` scales the cost of stepping into the point, `1` by default. A weight below 1 or not finite raises `A graph point weight must be finite and at least 1.`

```lua
local navigation3d = require('haylen.navigation3d')

local rooms = navigation3d.newGraph()
rooms:addPoint(1, {0, 0, 0})
rooms:addPoint(2, {5, 3, 0}, 3)
print(rooms.size) -- 2
```

### graph:removePoint(id)

Removes the point and its connections and returns `true`, or returns `false` when it was not in the graph.

```lua
local navigation3d = require('haylen.navigation3d')

local rooms = navigation3d.newGraph()
rooms:addPoint(2, {5, 3, 0})
print(rooms:removePoint(2), rooms:removePoint(2)) -- true false
```

### graph:hasPoint(id)

Returns `true` when the point is in the graph.

```lua
local navigation3d = require('haylen.navigation3d')

local rooms = navigation3d.newGraph()
rooms:addPoint(1, {0, 0, 0})
print(rooms:hasPoint(1), rooms:hasPoint(2)) -- true false
```

### graph:position(id)

Returns the position of the point as a `Vec3`.

```lua
local navigation3d = require('haylen.navigation3d')

local stops = navigation3d.newGraph()
stops:addPoint(1, {4, 2, 3})
print(stops:position(1)) -- Vec3(4.0, 2.0, 3.0)
```

### graph:setPosition(id, position)

Moves the point.

```lua
local navigation3d = require('haylen.navigation3d')

local stops = navigation3d.newGraph()
stops:addPoint(1, {0, 0, 0})
stops:setPosition(1, {4, 2, 3})
print(stops:position(1).y) -- 2.0
```

### graph:weight(id)

Returns the weight of the point.

```lua
local navigation3d = require('haylen.navigation3d')

local stops = navigation3d.newGraph()
stops:addPoint(1, {0, 0, 0}, 2.5)
print(stops:weight(1)) -- 2.5
```

### graph:setWeight(id, weight)

Changes the weight of the point, with the same rule as `graph:addPoint`.

```lua
local navigation3d = require('haylen.navigation3d')

local stops = navigation3d.newGraph()
stops:addPoint(1, {0, 0, 0})
stops:setWeight(1, 4)
print(stops:weight(1)) -- 4.0
```

### graph:enabled(id)

Returns `true` when paths may pass through the point.

```lua
local navigation3d = require('haylen.navigation3d')

local stops = navigation3d.newGraph()
stops:addPoint(1, {0, 0, 0})
print(stops:enabled(1)) -- true
```

### graph:setEnabled(id, enabled)

Enables or disables the point. A disabled point keeps its connections, so a door can close and open again.

```lua
local navigation3d = require('haylen.navigation3d')

local stops = navigation3d.newGraph()
stops:addPoint(1, {0, 0, 0})
stops:setEnabled(1, false)
print(stops:enabled(1)) -- false
```

### graph:connect(from, to, options)

Connects two points, both ways unless the option `bidirectional` is `false`, which then connects the first to the second only. Connecting a point to itself raises `A graph point cannot connect to itself.`

```lua
local navigation3d = require('haylen.navigation3d')

local rails = navigation3d.newGraph()
rails:addPoint(1, {0, 0, 0})
rails:addPoint(2, {10, 0, 0})
rails:addPoint(3, {20, 4, 0})
rails:connect(1, 2)
rails:connect(2, 3, {bidirectional = false})
print(rails:connected(2, 1), rails:connected(3, 2)) -- true false
```

### graph:disconnect(from, to, options)

Removes the connection, both ways unless the option `bidirectional` is `false`, which then removes the one from the first to the second only.

```lua
local navigation3d = require('haylen.navigation3d')

local rails = navigation3d.newGraph()
rails:addPoint(1, {0, 0, 0})
rails:addPoint(2, {10, 0, 0})
rails:connect(1, 2)
rails:disconnect(2, 1, {bidirectional = false})
print(rails:connected(1, 2), rails:connected(2, 1)) -- true false
```

### graph:connected(from, to)

Returns `true` when a path may step from the first point into the second.

```lua
local navigation3d = require('haylen.navigation3d')

local rails = navigation3d.newGraph()
rails:addPoint(1, {0, 0, 0})
rails:addPoint(2, {10, 0, 0})
rails:connect(1, 2, {bidirectional = false})
print(rails:connected(1, 2), rails:connected(2, 1)) -- true false
```

### graph:neighbors(id)

Returns the list of the points that one step reaches from the point, in the order they were connected.

```lua
local navigation3d = require('haylen.navigation3d')

local rails = navigation3d.newGraph()
for id = 1, 3 do
    rails:addPoint(id, {id * 10, 0, 0})
end
rails:connect(1, 3)
rails:connect(1, 2)
print(table.concat(rails:neighbors(1), ' ')) -- 3 2
```

### graph:points()

Returns the list of every point id in increasing order.

```lua
local navigation3d = require('haylen.navigation3d')

local rails = navigation3d.newGraph()
for id = 3, 1, -1 do
    rails:addPoint(id, {id * 10, 0, 0})
end
print(table.concat(rails:points(), ' ')) -- 1 2 3
```

### graph:closestPoint(position, options)

Returns the id of the enabled point closest to the `Vec3` `position`, height included, or of any point when the option `includeDisabled` is `true`. A tie goes to the smaller id. It returns `nil` for an empty graph. It checks every point, so its cost grows with the size of the graph.

```lua
local navigation3d = require('haylen.navigation3d')

local roads = navigation3d.newGraph()
roads:addPoint(1, {0, 0, 0})
roads:addPoint(2, {10, 0, 0})
roads:setEnabled(2, false)
print(roads:closestPoint({9, 1, 0}), roads:closestPoint({9, 1, 0}, {includeDisabled = true})) -- 1 2
```

### graph:findPath(from, to)

Returns the list of point ids from `from` to `to`, both included, and the cost of the path. It returns `nil` when either end is disabled or `to` cannot be reached.

```lua
local navigation3d = require('haylen.navigation3d')

local roads = navigation3d.newGraph()
roads:addPoint(1, {0, 0, 0})
roads:addPoint(2, {10, 0, 0})
roads:addPoint(3, {10, 10, 0})
roads:addPoint(4, {0, 10, 0}, 3)
roads:connect(1, 2)
roads:connect(2, 3)
roads:connect(1, 4)
roads:connect(4, 3)

local route, cost = roads:findPath(1, 3)
print(table.concat(route, ' > '), cost) -- 1 > 2 > 3 20.0

roads:setEnabled(2, false)
route, cost = roads:findPath(1, 3)
print(table.concat(route, ' > '), cost) -- 1 > 4 > 3 40.0
```

### graph:distances(source)

Returns a table from point id to the cost of the cheapest path from `source`, computed with Dijkstra's algorithm. It holds only the points that can be reached.

```lua
local navigation3d = require('haylen.navigation3d')

local roads = navigation3d.newGraph()
roads:addPoint(1, {0, 0, 0})
roads:addPoint(2, {10, 0, 0})
roads:addPoint(3, {50, 0, 50})
roads:connect(1, 2)
local costs = roads:distances(1)
print(costs[2], costs[3]) -- 10.0 nil
```

### graph:clear()

Removes every point.

```lua
local navigation3d = require('haylen.navigation3d')

local roads = navigation3d.newGraph()
roads:addPoint(1, {0, 0, 0})
roads:clear()
print(roads.size, roads:closestPoint({0, 0, 0})) -- 0 nil
```

## SteeringAgent3D

A `SteeringAgent3D` is a moving body for steering behaviors in meters, such as a bird, a fish or a drone, which [`navigation3d.newSteeringAgent`](#navigation3dnewsteeringagentoptions) returns. Each behavior returns the change of velocity it wants, as a `Vec3`. The app adds up the behaviors it uses, and `agent:apply` turns the velocity toward the sum within `maxForce` and moves the agent. The [`SteeringAgent2D`](navigation2d.md#steeringagent2d) of `haylen.navigation2d` has the same behaviors in the units of 2D.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `position` | Vec3 | read and write | The current position. Reading returns a copy. |
| `velocity` | Vec3 | read and write | The current velocity in meters per second. Reading returns a copy. |
| `maxSpeed` | number | read and write | The speed limit. |
| `maxForce` | number | read and write | The largest change of velocity per second. |
| `wanderDistance` | number | read and write | How far ahead of the agent the sphere of `agent:wander` lies. |
| `wanderRadius` | number | read and write | The radius of that sphere. |
| `wanderJitter` | number | read and write | How fast the wander target drifts around the sphere, in radians per second. |

### navigation3d.newSteeringAgent(options)

Returns a [`SteeringAgent3D`](#steeringagent3d). The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec3 | `{0, 0, 0}` | The starting position. |
| `velocity` | Vec3 | `{0, 0, 0}` | The starting velocity. |
| `maxSpeed` | number | `3.5` | The speed limit in meters per second. |
| `maxForce` | number | `8` | The largest change of velocity per second. Lower values turn and brake more slowly. |
| `wanderDistance` | number | `2` | How far ahead of the agent the sphere of `agent:wander` lies. |
| `wanderRadius` | number | `1` | The radius of that sphere. |
| `wanderJitter` | number | `4` | How fast the wander target drifts around the sphere, in radians per second. |
| `seed` | integer | `1` | The seed of the wander randomness. Agents with the same seed and state wander the same way. |

```lua
local navigation3d = require('haylen.navigation3d')

local gull = navigation3d.newSteeringAgent({position = {0, 12, 0}, maxSpeed = 6, seed = 7})
print(gull.position.y, gull.maxSpeed) -- 12.0 6.0
```

### agent:seek(target), agent:flee(threat) and agent:arrive(target, slowingRadius)

Return the change that turns the velocity toward `target` at full speed, away from `threat` at full speed, or toward `target` while it slows down evenly inside `slowingRadius`, so the agent stops on the target. An agent already on its target, or right on its threat, wants to stop.

```lua
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local drone = navigation3d.newSteeringAgent({position = {-10, 5, 0}})

scene.push({
    update = function(self, dt)
        drone:apply(drone:arrive({10, 5, 0}, 4), dt)
    end,
})
```

### agent:separation(neighbors, radius), agent:alignment(velocities) and agent:cohesion(positions)

Return the push away from every position of `neighbors` closer than `radius`, stronger the closer it is, the turn toward the average of the neighbor `velocities` at full speed, and the change that seeks the center of the neighbor `positions`, which together keep a flock or a school together. An empty list returns a zero vector.

```lua
local navigation3d = require('haylen.navigation3d')

local fish = navigation3d.newSteeringAgent()
local neighbors = {{1, 0, 0}, {0, 1, 0}}
fish:apply(fish:separation(neighbors, 2) + fish:cohesion(neighbors) * 0.2, 1 / 60)
```

### agent:avoid(spheres, lookAhead)

Returns a sideways swerve around the closest `Sphere3D` that the path ahead of the agent enters within `lookAhead` meters, stronger the closer it is. Spheres should include the radius of the agent. It returns a zero vector when the way ahead is clear or the agent stands still.

```lua
local m = require('haylen.math')
local navigation3d = require('haylen.navigation3d')

local bird = navigation3d.newSteeringAgent({velocity = {3, 0, 0}})
print(bird:avoid({m.sphere3d({4, 0.2, 0}, 1)}, 6))
```

### agent:wander(dt) and agent:apply(force, dt)

The method `wander` returns the change that follows a target drifting around a sphere ahead of the agent, which gives smooth and unpredictable motion, and moves its state on by `dt` seconds. The method `apply` changes the velocity by `force`, limited to `maxForce * dt`, caps the speed at `maxSpeed` and moves the position by the velocity over `dt` seconds.

```lua
local navigation3d = require('haylen.navigation3d')
local scene = require('haylen.scene')

local moth = navigation3d.newSteeringAgent({position = {0, 2, 0}, maxSpeed = 1.5, seed = 3})

scene.push({
    update = function(self, dt)
        moth:apply(moth:wander(dt), dt)
    end,
})
```

## TeleportArc3D

A `TeleportArc3D` is the arc of a teleport, which a person aims with a controller of XR, a hand, a gamepad or the camera, and which [`navigation3d.newTeleportArc`](#navigation3dnewteleportarcoptions) returns. It throws a point along the aim that falls under gravity, casts each segment of its flight into a world of physics or a render world until one meets a surface, and lands there when the surface is level enough to stand on. With a navigation mesh, the landing moves to the nearest point of the mesh and is refused where the mesh holds no point near it, so the person lands only where an agent could walk. The arc keeps its points for the app to draw, such as a line of `haylen.graphics3d` with a marker at the landing, and a [rig of XR](xr.md#xrrig) moves the person there with `rig:teleport`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `speed` | number | read and write | The speed of the throw in meters per second. |
| `gravity` | number | read and write | The gravity that pulls the throw down in meters per second squared. |
| `maxSeconds` | number | read and write | The longest flight in seconds. |
| `segments` | integer | read and write | The segments that the flight casts, from 1 to 256. |
| `maxSlope` | number | read and write | The steepest surface in radians from level that the person stands on. |
| `meshDistance` | number | read and write | The farthest in meters that the landing may lie from the nearest point of the navigation mesh. |
| `points` | table | read | The points of the last trace as a list of `Vec3`, from the start of the aim to where it met the world or ended its flight. |
| `hit` | table or nil | read | Where the last trace met the world, `{point, normal, distance, fraction}` with the distance and the fraction along the segment that met it, or `nil`. |
| `landing` | Vec3 or nil | read | Where the person lands after the last trace, or `nil` when it found no valid landing. |

### navigation3d.newTeleportArc(options)

Creates an arc. Every option is a property of the same name.

| Option | Default | Meaning |
| --- | --- | --- |
| `speed` | `8` | The speed of the throw in meters per second, above 0. |
| `gravity` | `m.standardGravity` | The gravity in meters per second squared, 0 or more, [standard gravity](math.md#mstandardgravity) by default. |
| `maxSeconds` | `2` | The longest flight in seconds, above 0. |
| `segments` | `32` | The segments of the flight, from 1 to 256. |
| `maxSlope` | `0.7` | The steepest surface that the person stands on, in radians from 0 to a right angle. |
| `meshDistance` | `0.5` | The farthest that the landing lies from the navigation mesh in meters, above 0. |

### arc:trace(aim, world, options)

Throws the arc along the `Ray3D` of the aim, casts it into `world`, a `PhysicsWorld3D`, a `RenderWorld3D` or a [world of a plugin](../core/extending.md#a-world-that-arcs-meet), and returns `true` when it found a landing. The options take `navMesh`, the `NavMesh3D` that the landing must stand on within its `meshDistance`, with the `filter` of the areas that the person lands on, and the filter of the world: `mask`, `sensors` and `ignore` for a world of physics, as its `raycast` takes them, or `layers` and `hidden` for a render world.

```lua
local arc = navigation3d.newTeleportArc({speed = 7})

function Scene:update(dt)
    local source = self.session.inputSources[1]
    if not source or not source.aim.tracked then
        return
    end

    local aim = self.rig:toWorld(source.aim)
    local ray = m.ray3d(aim.position, aim.orientation:rotate(m.forward()))
    if arc:trace(ray, self.physics, {navMesh = self.mesh}) and input.pressed('teleport') then
        self.rig:teleport(self.session, arc.landing)
    end
end
```

## Events

An [`Agent3D`](#agent3d) sends these events after the update that causes them. A walk whose way is cut off ends with `partial` set to `true` once the agent stood at its closest point for half a second. A walk to a place that other agents hold ends with `partial` set to `false` once the agent stands beside them there and came no closer for half a second.

| Event | Sent when | Fields |
| --- | --- | --- |
| `arrive` | A walk ended. | `position`, where the agent stands, and `partial`, whether that is short of its target because no way leads there. |
| `link` | The agent reached a link. | `agent`, its id in its crowd, `link`, `kind`, `from` and `to`, as in [`crowd:linkEntries`](#crowdlinkentries). |

## Errors

| Message | Cause |
| --- | --- |
| `The backend of the navigation mesh finds no walls.` | A call needs a [capability](#navigation3dcapabilitiesbackend) that the backend of the mesh does not offer. The end of the sentence says what the backend lacks. |
| `The 3D navigation backend "<name>" crosses no links.` | The geometry, a setting or a file asks for a capability that the backend does not offer. |
| `Unknown option "<key>".` | An option table holds a key that its function does not take. |
| `The "<option>" of the arc of a teleport is <range>.` | An option of `navigation3d.newTeleportArc` or a property of an arc is out of its range. |
| `The setting "<setting>" of a navigation mesh must be <range>.` | A setting of a bake is out of its range. |
| `The geometry of a navigation mesh holds no triangles, so there is nothing to bake.` | A bake got an empty geometry. |
| `The tile <x>, <z> of a navigation mesh holds more <part> than one tile fits. Bake it with a smaller "tileSize" or a larger "cellSize".` | A tile holds more regions, polygons, floors or vertices than one tile of the mesh keeps. |
| `The tile <x>, <z> of a navigation mesh spans more height than 8191 voxels of its "cellHeight" hold. Bake it with a larger "cellHeight".` | The geometry of a tile is taller than its voxels count. |
| `The tile <x>, <z> of a navigation mesh did not assemble, since its voxels split into more regions or corners than one tile holds or the system ran out of memory. Bake the mesh again with a smaller "tileSize".` | A tile of a mesh with obstacles or of a `.navmesh3d` file holds more than one tile of Detour keeps. |
| `A navigation mesh holds at most 65536 tiles on the ground, so bake a smaller world or a larger "tileSize".` | The bounds of a bake need too many tiles. |
| `A navigation mesh holds at most 63 areas besides "none", so the area "<name>" does not fit.` | A geometry names a 64th area. |
| `Every <part> of the geometry of a navigation mesh must be a finite number within a trillion meters of the origin.` | A point of the geometry is not finite or lies too far away. |
| `The radius of a link of a navigation mesh must be a finite number above zero.` | A link of a geometry or of a mesh has a radius of zero or less. |
| `The navigation mesh has no area "<name>". Name it in the geometry that the mesh bakes from.` | A filter or a link names an area that the mesh does not hold. |
| `The navigation mesh "<name>" is damaged or was not made by this version of Haylen.` | The bytes of a `.navmesh3d` file break a rule of the format. |
| `This navigation mesh was baked without obstacles. Bake it with the setting "obstacles" to add them.` | An obstacle went to a mesh baked without `obstacles`. |
| `The navigation mesh holds at most <count> obstacles, the "maxObstacles" it was baked with.` | A mesh holds all of its obstacles. |
| `The navigation mesh has no obstacle <id>.` | `mesh:setObstacle` got an id that the mesh does not hold. |
| `The area of a rebuild must touch the bounds that the navigation mesh was baked for.` | The box of `mesh:rebuildAsync` lies outside the mesh. |
| `The tile <x>, <z> of a navigation mesh has more floors than the mesh keeps room for. Bake the mesh again with the geometry that adds them.` | A rebuild stacked more floors in a tile than the bake left room for. |
| `A query of a navigation mesh visits from 1 to 65534 polygons, not <count>.` | The `maxNodes` of a query is out of range. |
| `The cost of an area of a query filter must be a finite number of at least 1.` | A cost of `mesh:newFilter` or `volume:newFilter` is below 1 or not finite. |
| `The filter has no area "<name>", since the navigation mesh or volume it was made for has none.` | `filter:cost` or `filter:excluded` named an area that the mesh or the volume of the filter does not hold. |
| `The setting "<setting>" of a navigation volume must be <range>.` | A setting of a volume is out of its range. |
| `A navigation volume fills the bounds of its geometry, which holds no triangles, so give it the setting "bounds".` | A volume without `bounds` got an empty geometry. |
| `The bounds of a navigation volume hold more than 16384 voxels of its "cellSize" on a side. Give it larger cells or smaller bounds.` | The bounds of a volume hold too many voxels. |
| `A navigation volume holds at most 63 areas besides "none", so the area "<name>" does not fit.` | The volumes of a geometry name a 64th area of a navigation volume. |
| `The navigation volume has no area "<name>". Name it in a volume of the geometry that it bakes from.` | A filter of a volume names an area that the volume does not hold. |
| `The option "searchExtents" of a query of a navigation mesh must be a vector of finite numbers of at least zero.` | The `searchExtents` of a query of a mesh is negative or not finite. |
| `The option "searchExtents" of a query of a navigation volume must be a vector of finite numbers of at least zero.` | The `searchExtents` of a query of a volume is negative or not finite. |
| `The option "maxNodes" of a query of a navigation volume must be at least 1.` | The `maxNodes` of a query of a volume is 0. |
| `The crowd is full with its <count> agents, the "maxAgents" it was made with.` | `crowd:addAgent` found no free slot. |
| `The crowd has no agent <id>.` | A method of a crowd got an id that it does not hold. |
| `The positions of <count> agents need <numbers> numbers, but there is room for <size>.` | The buffer of `crowd:readPositions` is too short, and the same sentence names the velocities of `crowd:readVelocities`. |
| `The targets of <count> agents need <numbers> numbers, but there are <size>.` | The buffer of `crowd:setTargets` is too short. |
| `No 3D navigation backend runs, so no 3D navigation mesh can bake. Take "haylen.navigation3d.recast" out of "engine.remove" in "haylen.json", or add a plugin with a backend of its own.` | The app removed the backend of the engine and brings no other. |
| `The 3D navigation backend "<name>" that new navigation meshes take is not registered. The registered backends are <names>.` | The `backend` of the `navigation3d` section of `haylen.json` names a backend that no plugin adds. |
| `The largest radius of the agents of a crowd must be a finite number of meters above zero.` | The `maxAgentRadius` of `navigation3d.newCrowd` is out of range. |
| `The crowd has no filter <index>.` | The filter of an agent is none of the filters of its crowd. |
| `The radius, height, speeds and acceleration of an agent must be finite numbers above zero, and its ranges, separation weight and jump height finite numbers of at least zero.` | An option of `crowd:addAgent` or a property of an agent is out of range. |
| `The velocities of <count> agents need <numbers> numbers, but there is room for <size>.` | The buffer of `crowd:readVelocities` is too short. |
| `A graph point weight must be finite and at least 1.` | The weight of a graph point is out of range. |
| `Point <id> is not in the graph.` | A method of a `NavGraph3D` got an unknown id. |
| `A graph point cannot connect to itself.` | The method `graph:connect` got the same point twice. |
| `An agent needs a component of the type "agent3d".` | The function `navigation3d.agent` got a component of another type. |
| `The radius of an agent cannot pass the largest radius of the agents of its crowd.` | The `radius` of an agent is above the `maxAgentRadius` of its crowd. |
| `The target of an agent must be a point of finite numbers.` | A target of `crowd:setTarget` or `agent:walkTo` is not finite. |
| `The velocity of an agent must be a vector of finite numbers.` | A velocity of `crowd:setVelocity` or `agent:steer` is not finite. |
| `The agents of a crowd walk by at most 16 different filters at once, the one of the agents that name none included.` | The agents of a crowd walk with more than 16 different filters at the same time. |
| `The agent of the node "<path>" does not join the crowd of its mesh. <reason>` | An `agent3d` component is larger than the `maxAgentRadius` of its crowd, or the crowd is full or has no room for its filter. |
| `The agent of the node "<path>" does not take its new values. <reason>` | A property of a walking `agent3d` component went out of the range of its crowd. |
| `The property "turnSpeed" of the "agent3d" component takes a finite number of radians per second of at least zero.` | The `turnSpeed` of an agent is out of range. |
| `The property "stoppingDistance" of the "agent3d" component takes a finite number of meters above zero.` | The `stoppingDistance` of an agent is out of range. |
| `The obstacle of the node "<path>" does not carve the navigation. <reason>` | No mesh of the world of an `obstacle3d` component takes obstacles, or a mesh holds all of its obstacles. |
| `The radius, the height and the half extents of the "obstacle3d" component must be finite numbers above zero.` | A size of an obstacle is out of range. |
| `The property "moveThreshold" of the "obstacle3d" component takes a finite number of meters above zero.` | The `moveThreshold` of an obstacle is out of range. |
| `An agent has no event "<event>". Listen to "arrive" or "link".` | The method `agent:on` got the name of another event. |
| `The radius of a search for walls must be a finite number of meters above zero.` | The distance of a search for the nearest wall is out of range. |
| `The radius of a random point around a center must be a finite number of meters above zero.` | The radius of a random point is out of range. |
| `The position and the yaw of an obstacle must be finite numbers.` | An obstacle got a place that is not finite. |
| `The radius and the height of a cylinder obstacle must be finite numbers above zero.` | A cylinder obstacle has no size. |
| `The setting "agentRadius" of a navigation mesh must hold at most 127 voxels of its "cellSize".` | The `cellSize` of a bake is too small for the radius of its agent. |
| `The setting "tileSize" of a navigation mesh must hold from 8 to <limit> voxels of its "cellSize" on a side, but it holds <count>.` | The `tileSize` of a bake is too small or too large for its `cellSize`. |
| `The geometry of a navigation mesh holds at most 268435456 vertices.` | A geometry took too many meshes. |
| `The placement of a mesh of the geometry of a navigation mesh must be an affine matrix.` | The matrix of a mesh of a geometry holds a projection or a number that is not finite. |
| `The radius of a sphere of the geometry of a navigation mesh must be a finite number above zero.` | A sphere of a geometry has no size. |
| `The radius of a capsule of the geometry of a navigation mesh must be a finite number above zero.` | A capsule of a geometry has no size. |
| `A heightfield of the geometry of a navigation mesh holds at most 67108864 samples.` | A heightfield of a geometry is too large. |
| `The spacing of a heightfield of the geometry of a navigation mesh must be a finite number above zero.` | The spacing of a heightfield is out of range. |
| `The top of a volume of the geometry of a navigation mesh must be a finite number at or above its finite bottom.` | The top of a volume lies below its bottom. |
| `Triangle <index> of the geometry of a navigation mesh names vertex <vertex>, but the vertex count of the geometry is <count>.` | The indices of a mesh of a geometry pass its vertices. |
| `A navigation mesh did not start, since the system ran out of memory.` | The system has no memory left. The same reason ends a crowd, a query or a tile that did not bake. |
