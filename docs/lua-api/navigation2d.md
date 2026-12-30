# 📖 `haylen.navigation2d`

The module `haylen.navigation2d` moves characters through the world. Navigation grids plan routes over square, isometric, staggered and hexagonal tile maps with A\*, weighted A\*, jump point search and hierarchical path finding. They also build Dijkstra maps and flow fields, which guide any number of units at once. Waypoint graphs find routes between points that the app places. Navigation meshes cover open levels with triangles in tiles, with areas and filters, links across gaps, obstacles that rebuild only the tiles they touch and files of their own, and find smooth routes for agents of any size. Crowds walk many agents on a mesh together, two components of 2D nodes walk and carve the mesh of a world by themselves, steering agents move one character smoothly, and an avoidance moves thousands of agents without overlaps where no mesh is needed. Long searches and builds run in the background and return promises. The [navigation guide](../2d/navigation.md) explains how to pick a method, how the parts combine and what each one costs.

```lua
local navigation2d = require('haylen.navigation2d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`navigation2d.newGrid(width, height, layout)`](#navigation2dnewgridwidth-height-layout) | A grid of walkable cells | [NavGrid](#navgrid2d) |
| [`navigation2d.newGraph()`](#navigation2dnewgraph) | An empty waypoint graph | [NavGraph2D](#navgraph2d) |
| [`navigation2d.newSourceGeometry()`](#navigation2dnewsourcegeometry) | An empty source geometry | [SourceGeometry2D](#sourcegeometry2d) |
| [`navigation2d.buildNavMesh(geometry, settings)`](#navigation2dbuildnavmeshgeometry-settings) | A built navigation mesh | [NavMesh2D](#navmesh2d) |
| [`navigation2d.buildNavMeshAsync(geometry, settings)`](#navigation2dbuildnavmeshasyncgeometry-settings) | A promise of a built navigation mesh | [NavMesh2D](#navmesh2d) |
| [`navigation2d.decodeNavMesh(bytes, name)`](#navigation2ddecodenavmeshbytes-name) | The navigation mesh of the bytes of a `.navmesh2d` file | [NavMesh2D](#navmesh2d) |
| [`navigation2d.capabilities(backend)`](#navigation2dcapabilitiesbackend) | What a backend offers besides paths | [NavMesh2D](#navmesh2d) |
| [`navigation2d.newCrowd(mesh, options)`](#navigation2dnewcrowdmesh-options) | A crowd of agents on a mesh | [Crowd2D](#crowd2d) |
| [`navigation2d.setMesh(world, mesh, options)`](#navigation2dsetmeshworld-mesh-options) | The crowd of the mesh in the world | [Agent2D](#agent2d) |
| [`navigation2d.mesh(world, name)`](#navigation2dmeshworld-name-and-navigation2dcrowdworld-name) | The mesh of the world with that name, or `nil` | [Agent2D](#agent2d) |
| [`navigation2d.crowd(world, name)`](#navigation2dmeshworld-name-and-navigation2dcrowdworld-name) | The crowd of that mesh, or `nil` | [Agent2D](#agent2d) |
| [`navigation2d.agent(component)`](#navigation2dagentcomponent) | The agent of an `agent2d` component | [Agent2D](#agent2d) |
| [`navigation2d.newSteeringAgent(options)`](#navigation2dnewsteeringagentoptions) | A steering agent | [SteeringAgent2D](#steeringagent2d) |
| [`navigation2d.newAvoidance(flocking)`](#navigation2dnewavoidanceflocking) | A group of agents that avoid each other | [Avoidance2D](#avoidance2d) |

### Cells

Grid cells are addressed by column and row, counting from 0 like the cells of Tiled. Every function takes a cell as one table, `{x = column, y = row}` or `{column, row}`, so the `column, row` that [`map:worldToCell`](tiled.md#mapworldtocellx-y) of `haylen.tiled` returns make the cell `{column, row}`. Hexagonal and staggered grids use the same offset coordinates as Tiled. Paths come back as lists of cell tables `{x = column, y = row}`.

### Background work

Functions whose names end in `Async` copy what they need, run on a worker thread and return a promise of the `async` module of Varn. Call `:await()` on it inside a coroutine that `async.spawn` starts. It returns the result on success, and `nil` and the error message on failure. Wrong arguments still raise at once, in the call. Every coroutine that waits for the same promise gets its own copy of the result.

A grid keeps one copy of its cells for background work, and it shares that copy between calls until one of its cells changes. So many background searches on a grid that does not change copy it once.

### Settings

The table of [`navigation2d.buildNavMesh`](#navigation2dbuildnavmeshgeometry-settings) and [`navigation2d.buildNavMeshAsync`](#navigation2dbuildnavmeshasyncgeometry-settings) takes these keys, and an unknown key raises `Unknown option "<key>".`. A value out of its range raises a sentence that names the setting, such as `The setting "tileSize" of a navigation mesh must be a finite number above zero.`.

| Key | Default | Meaning |
| --- | --- | --- |
| `tileSize` | `512` | The side of a square tile. Each tile triangulates on its own, so an obstacle rebuilds only the tiles it touches. A mesh holds at most 65536 tiles. |
| `maxObstacles` | `256` | How many obstacles the mesh holds at once, from 1 to 65536. |
| `bounds` | the geometry | A `Rect2D` of [`haylen.math`](math.md#rect2d), the part of the world to build. |

### Links

A link crosses a gap that the mesh does not cover, such as a jump over a river, a ladder or a teleporter. Each end joins the mesh within its radius. The options of a link are:

| Option | Default | Meaning |
| --- | --- | --- |
| `radius` | `16` | How far from each end the link joins the mesh. |
| `bidirectional` | `true` | Whether agents cross it both ways or from its start to its end only. |
| `kind` | `'jump'` | How a crowd crosses it: `'jump'`, `'ladder'` or `'teleport'`. |
| `area` | `'ground'` | The area whose cost a filter gives the crossing. |

## NavGrid2D

A `NavGrid2D` is a grid of walkable cells with costs, which [`navigation2d.newGrid`](#navigation2dnewgridwidth-height-layout) returns. The methods `grid:setWalkable`, `grid:setCost` and `grid:cost` raise an error such as `Cell 9,9 is outside the navigation grid.` for a cell outside the grid.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width` | integer | read | The number of columns. |
| `height` | integer | read | The number of rows. |
| `topology` | string | read | `'square'`, `'hexagonal'` or `'staggered'`. |
| `staggerAxis` | string | read | What shifts, `'x'` for every other column and `'y'` for every other row. |
| `staggerIndex` | string | read | The columns or rows that shift, `'odd'` or `'even'`. |
| `uniformCost` | boolean | read | The value is `true` when every cell costs 1, which jump point search needs. |
| `expandedCount` | integer | read | The cells that the last `grid:findPath` expanded. It shows how much work a heuristic, a weight or jump point search saves. |

### navigation2d.newGrid(width, height, layout)

Returns a [`NavGrid2D`](#navgrid2d) of `width` columns and `height` rows. Every cell starts walkable with a cost of 1, and cells outside the grid count as blocked. A size that is not positive, or a grid of more than 16777216 cells, raises `A navigation grid needs a positive size of at most 16777216 cells.` The table `layout` is optional and follows the map properties of Tiled.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `topology` | string | `'square'` | The value `'square'` stands for orthogonal, isometric and oblique maps, `'hexagonal'` for hexagonal maps and `'staggered'` for staggered isometric maps. |
| `staggerAxis` | string | `'y'` | What hexagonal and staggered grids shift, `'x'` for every other column and `'y'` for every other row, as the stagger axis of Tiled. |
| `staggerIndex` | string | `'odd'` | The columns or rows that shift, `'odd'` or `'even'`, as the stagger index of Tiled. |

Square and staggered cells step through their four sides, and through their four corners when diagonal steps are on. Hexagonal cells step through their six sides. Every step costs the cost of the cell it enters.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(40, 30)
local hexes = navigation2d.newGrid(20, 20, {topology = 'hexagonal', staggerAxis = 'x'})
print(grid.width, grid.height, hexes.topology, hexes.staggerAxis) -- 40 30 hexagonal x
```

### grid:contains(cell)

Returns `true` when the cell lies inside the grid.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
print(grid:contains({9, 9}), grid:contains({10, 0})) -- true false
```

### grid:setWalkable(cell, walkable)

Marks the cell as walkable when `walkable` is `true`, or as blocked when it is `false`.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
for row = 0, 7 do
    grid:setWalkable({5, row}, false)
end
```

### grid:walkable(cell)

Returns `true` when the cell lies inside the grid and is walkable.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
grid:setWalkable({5, 3}, false)
print(grid:walkable({5, 3}), grid:walkable({5, 8}), grid:walkable({-1, 0})) -- false true false
```

### grid:setCost(cell, cost)

Sets the cost of entering the cell. A cost of 1 is plain ground, and larger costs make paths avoid the cell, such as a swamp. A cost below 1 or not finite raises `A navigation cost must be finite and at least 1.`

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(20, 12)
for column = 4, 15 do
    grid:setCost({column, 6}, 5)
end
print(grid.uniformCost) -- false
```

### grid:cost(cell)

Returns the cost of entering the cell.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(20, 12)
grid:setCost({8, 6}, 5)
print(grid:cost({8, 6}), grid:cost({8, 5})) -- 5.0 1.0
```

### grid:estimate(from, to, heuristic)

Returns how long the walk between two cells is by the guess that searches use, a heuristic, which ignores walls and costs. The argument `heuristic` is `'manhattan'`, `'octile'`, `'euclidean'` or `'chebyshev'`. Hexagonal grids always count hex steps, whatever the heuristic.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(20, 20)
print(grid:estimate({0, 0}, {3, 4}, 'manhattan'), grid:estimate({0, 0}, {3, 4}, 'octile'), grid:estimate({0, 0}, {3, 4}, 'euclidean'))
```

### grid:findPath(start, goal, options)

Finds the cheapest path from the start cell to the goal cell. It returns two values: the path, a list of cells with both ends, and its cost. It returns `nil` when either end is blocked or the goal cannot be reached. Diagonal steps never cut the corner of a blocked cell. Equal paths always resolve the same way, so the same grid gives the same path on every device. The grid keeps its search buffers, so repeated searches allocate nothing once the buffers have grown. The table `options` is optional.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `diagonal` | boolean | `true` | Allows diagonal steps, which cost the square root of 2 times the cost of the cell. Hexagonal grids ignore it. |
| `smooth` | boolean | `false` | Returns the path after [`grid:smoothPath`](#gridsmoothpathpath), with only the cells where it turns. The cost stays the cost of the path before smoothing. |
| `heuristic` | string | `'octile'` or `'manhattan'` | How the search guesses the distance left: `'manhattan'`, `'octile'`, `'euclidean'` or `'chebyshev'`. The default is `'octile'` with diagonal steps and `'manhattan'` without them, which are exact on open ground. With diagonal steps, `'manhattan'` guesses too long, so it can return a path that is not the cheapest. Hexagonal grids always count hex steps and refuse this option. |
| `weight` | number | `1` | Weighted A\*. A weight above 1 explores fewer cells and returns a path that costs at most `weight` times the cheapest one. |
| `jumpPoint` | boolean | `false` | Jump point search, which skips over runs of open ground. It returns paths as cheap as A\* while it expands far fewer cells, most of all on large open maps. It needs a square or staggered grid where every cell costs 1. |

These errors come from wrong options:

- An unknown key raises `Unknown option "<key>".`
- A weight below 1 or not finite raises `A search weight must be finite and at least 1.`
- A heuristic on a hexagonal grid raises `Hexagonal grids count hex steps and take no heuristic.`
- Jump point search raises `Jump point search needs a square or staggered grid.` on a hexagonal grid, and `Jump point search needs a grid where every cell costs 1.` on a grid with costs.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(9, 5)
for row = 0, 3 do
    grid:setWalkable({4, row}, false)
end

local path, cost = grid:findPath({0, 0}, {8, 0})
for _, cell in ipairs(path) do
    print(cell.x, cell.y)
end
print('Cost', cost)

local corners = grid:findPath({0, 0}, {8, 0}, {smooth = true})
local manhattan = grid:findPath({0, 0}, {3, 3}, {diagonal = false})
local jumped = grid:findPath({0, 0}, {8, 0}, {jumpPoint = true})
local rough = grid:findPath({0, 0}, {8, 0}, {weight = 2, heuristic = 'euclidean'})
print(#corners, #manhattan, #jumped, #rough, grid:findPath({0, 0}, {20, 20}))

grid:findPath({0, 0}, {8, 0})
local plain = grid.expandedCount
grid:findPath({0, 0}, {8, 0}, {jumpPoint = true})
print(plain, grid.expandedCount)
```

### grid:findPathAsync(start, goal, options)

Searches like [`grid:findPath`](#gridfindpathstart-goal-options) on a copy of the grid on a worker thread. It returns a promise that resolves with the path, or with `nil` when there is none. Changes to the grid after the call do not affect the search. Wrong options, such as jump point search on a grid with costs, raise at once.

The options also take two keys of the call, which `grid:findPath` does not take:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(512, 512)
async.spawn(function()
    local path = grid:findPathAsync({0, 0}, {511, 511}, {jumpPoint = true}):await()
    print(#path)
end)
```

### grid:lineOfSight(from, to)

Returns `true` when the straight line between the centers of two cells crosses only walkable cells. A line that passes exactly through a corner needs both cells beside the corner to be walkable. On hexagonal grids, it checks the cells along the line between the centers of both hexagons.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(8, 8)
grid:setWalkable({3, 1}, false)
print(grid:lineOfSight({0, 1}, {7, 1}), grid:lineOfSight({0, 0}, {7, 0})) -- false true
```

### grid:smoothPath(path)

Returns a shorter copy of `path`. It keeps the start, the goal and every cell where a straight walk would leave walkable ground. Smoothing looks at walkability only, so the result may cross costly cells.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
local path = grid:findPath({0, 0}, {9, 3}, {diagonal = false})
local waypoints = grid:smoothPath(path)
print(#path, #waypoints)
print(#grid:smoothPath({{0, 4}, {1, 4}, {2, 4}})) -- 2
```

### grid:raycast(from, to, cellSize)

Casts a ray in world units from the point `from` to the point `to` over a square grid whose cells are `cellSize` units wide, with the first cell at the origin. The cell size is a number, or a `{width, height}` pair. It returns the hit on the first blocked cell, or `nil`. The hit is a table like the hits of [`haylen.math`](math.md#hit-tables), with the fields `column` and `row` of the cell. Cells outside the grid block the ray like any blocked cell. Other topologies raise `Grid ray casts need a square grid.`

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(20, 12)
grid:setWalkable({10, 2}, false)
local hit = grid:raycast({8, 80}, {600, 80}, 32)
print(hit.column, hit.row, hit.point.x, hit.normal.x) -- 10 2 320.0 -1.0
```

### grid:dijkstraMap(sources, options)

Returns a [`DijkstraMap2D`](#dijkstramap2d). For every cell, it stores the cost of the cheapest walk to the nearest source, plus the value of that source. The argument `sources` is a list of cells, and each may have a `value` field, `0` by default. Lower values attract more, so a treasure can pull harder than a lever. The table `options` is optional and takes `diagonal`, `true` by default. Blocked and unreachable cells get `math.huge`. The map keeps its grid alive, and it reads the walkability of the grid as it is when it steps. A source value that is not finite raises `A Dijkstra map source needs a finite value.`

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(30, 20)
local player = {x = 5, y = 5}
local gold = {x = 25, y = 15, value = -4}
local chase = grid:dijkstraMap({player, gold})
print(chase:value({5, 5}), chase:value({25, 15}), chase:value({6, 5})) -- 0.0 -4.0 1.0
```

### grid:dijkstraMapAsync(sources, options)

Computes a Dijkstra map like [`grid:dijkstraMap`](#griddijkstramapsources-options) on a copy of the grid on a worker thread, and returns a promise that resolves with the map. A source value that is not finite raises `A Dijkstra map source needs a finite value.` at once.

The options also take two keys of the call, which `grid:dijkstraMap` does not take:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(256, 256)
async.spawn(function()
    local chase = grid:dijkstraMapAsync({{128, 128}}):await()
    print(chase:value({0, 0}))
end)
```

### grid:flowField(goals, options)

Returns a [`FlowField2D`](#flowfield2d). For every cell, it stores the step toward the nearest goal, so any number of units move by reading the step of their cell. The argument `goals` is a list of cells. The table `options` is optional and takes `diagonal`, `true` by default. The field is a snapshot of the grid when it was computed.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(40, 30)
local field = grid:flowField({{39, 15}})
print(field:next({0, 15})) -- 1 15
print(field:direction({0, 0}), field:distance({0, 15}))
```

### grid:flowFieldAsync(goals, options)

Computes a flow field like [`grid:flowField`](#gridflowfieldgoals-options) on a copy of the grid on a worker thread, and returns a promise that resolves with the field.

The options also take two keys of the call, which `grid:flowField` does not take:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(256, 256)
async.spawn(function()
    local field = grid:flowFieldAsync({{128, 128}}):await()
    print(field:distance({0, 0}))
end)
```

### grid:hierarchicalPathfinder(options)

Returns a [`HierarchicalPathfinder2D`](#hierarchicalpathfinder2d) over a square grid, the HPA\* of Botea, Müller and Schaeffer. It splits the grid into square clusters joined by entrances. A search first walks a small graph of the entrances, and then only the cells along the chosen route. That makes long searches on large grids much faster than A\*. Paths are near the cheapest, usually within a few percent. The path finder keeps its grid alive and reads it on every search. Other topologies raise `Hierarchical path finding needs a square grid.` The table `options` is optional.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `clusterSize` | integer | `16` | The width and height of a cluster in cells, at least 2. Larger clusters make fewer entrances and slower searches inside a cluster. A size above the grid makes one cluster that covers it. A smaller size raises `Hierarchical path finding needs clusters of at least 2 cells.` |
| `diagonal` | boolean | `true` | Allows diagonal steps. |

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(256, 256)
for row = 0, 200 do
    grid:setWalkable({128, row}, false)
end
local router = grid:hierarchicalPathfinder({clusterSize = 32})
local path, cost = router:findPath({0, 0}, {255, 0})
print(#path, cost, router.nodeCount)
```

### grid:hierarchicalPathfinderAsync(options)

Builds a `HierarchicalPathfinder2D` like [`grid:hierarchicalPathfinder`](#gridhierarchicalpathfinderoptions) from a copy of the grid on a worker thread, so building one over a large map never stalls a frame. It returns a promise that resolves with the path finder. The path finder reads the grid itself once it arrives, so cells that changed after the call need [`router:update`](#routerupdatefirst-last). Wrong options and grids that are not square raise at once.

The options also take two keys of the call, which `grid:hierarchicalPathfinder` does not take:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(1024, 1024)
async.spawn(function()
    local router = grid:hierarchicalPathfinderAsync({clusterSize = 32}):await()
    print(#router:findPath({0, 0}, {1023, 1023}), router.nodeCount)
end)
```

## DijkstraMap2D

A `DijkstraMap2D` is a map of distances, which [`grid:dijkstraMap`](#griddijkstramapsources-options) returns. A unit walks downhill on it, toward lower values, to reach the nearest source. The method `map:value` raises `The cell is outside the Dijkstra map.` for a cell outside the map, and `map:next` returns `nil` there.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width` | integer | read | The number of columns. |
| `height` | integer | read | The number of rows. |

### map:value(cell)

Returns the value of the cell, or `math.huge` for a blocked or unreachable cell.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
local map = grid:dijkstraMap({{0, 0}})
print(map:value({3, 0}), map.width, map.height) -- 3.0 10 10
```

### map:next(cell)

Returns the column and row of the neighbor that leads downhill along a cheapest path. It reads the walkability of the grid as it is now. It returns `nil` at a lowest point, at a blocked cell, at an unreachable one and outside the map.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
local map = grid:dijkstraMap({{0, 0}})
local x, y = map:next({3, 0})
print(x, y, map:next({0, 0})) -- 2 0 nil
```

### map:values()

Returns every value row by row, from the top left cell, which suits drawing the map. Blocked and unreachable cells hold `math.huge`.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(4, 3)
local values = grid:dijkstraMap({{0, 0}}):values()
print(#values, values[1], values[2], values[5]) -- 12 0.0 1.0 1.0
```

### map:flee(coefficient)

Turns the map into a flee map. It multiplies every value by `coefficient`, `-1.2` by default, and walks the map again. The cells farthest from the sources become the lowest, while dead ends stay higher. So a unit that walks downhill runs away along open escape routes instead of into corners. A coefficient that is not negative and finite raises `A flee map needs a finite negative coefficient.`

```lua
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local grid = navigation2d.newGrid(30, 20)
local monster = {x = 12, y = 10}
local player = {x = 10, y = 10}

scene.push({
    update = function(self, dt)
        local fear = grid:dijkstraMap({player})
        fear:flee()
        local x, y = fear:next({monster.x, monster.y})
        if x then
            monster.x, monster.y = x, y
        end
    end,
})
```

## FlowField2D

A `FlowField2D` stores the step toward the nearest goal for every cell, which [`grid:flowField`](#gridflowfieldgoals-options) returns. A cell outside the field raises `The cell is outside the flow field.`

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width` | integer | read | The number of columns. |
| `height` | integer | read | The number of rows. |

### field:next(cell)

Returns the column and row of the cell to step into. It returns `nil` at a goal, at a blocked cell and at an unreachable one.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
local field = grid:flowField({{9, 0}})
local x, y = field:next({5, 0})
print(x, y, field:next({9, 0})) -- 6 0 nil
```

### field:direction(cell)

Returns the unit `Vec2` from the cell toward its next cell, in grid coordinates, which is the world direction on square grids. It returns a zero vector where there is no next cell.

```lua
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local tileSize = 32
local grid = navigation2d.newGrid(40, 30)
local field = grid:flowField({{20, 15}})
local units = {}
for index = 1, 500 do
    units[index] = {x = (index % 40) * tileSize + 16, y = (index % 30) * tileSize + 16}
end

scene.push({
    update = function(self, dt)
        for _, unit in ipairs(units) do
            local direction = field:direction({unit.x // tileSize, unit.y // tileSize})
            unit.x = unit.x + direction.x * 80 * dt
            unit.y = unit.y + direction.y * 80 * dt
        end
    end,
})
```

### field:distance(cell)

Returns the cost of the cheapest walk from the cell to a goal, or `math.huge` when no goal can be reached.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(10, 10)
local field = grid:flowField({{9, 0}}, {diagonal = false})
print(field:distance({0, 0}), field.width) -- 9.0 10
```

## HierarchicalPathfinder2D

A `HierarchicalPathfinder2D` plans long paths over clusters of a square grid, which [`grid:hierarchicalPathfinder`](#gridhierarchicalpathfinderoptions) returns. It reads its grid on every search, so after cells change, `router:update` must rebuild the clusters around them. Until then, a search whose route crosses the changed cells finds no path.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `clusterSize` | integer | read | The width and height of a cluster in cells. |
| `diagonal` | boolean | read | Whether paths take diagonal steps. |
| `nodeCount` | integer | read | The number of entrance cells in the graph of entrances. |

### router:findPath(start, goal)

Returns the cells from the start to the goal, both included, and the cost of the path. It returns `nil` when either end is blocked, the goal cannot be reached or the route crosses cells that changed since the last `router:update`.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(128, 128)
local router = grid:hierarchicalPathfinder({diagonal = false})
local path, cost = router:findPath({0, 64}, {127, 64})
print(#path, cost)
print(router.clusterSize, router.diagonal) -- 16 false
```

### router:update(first, last)

Rebuilds the clusters that hold the cells from the cell `first` to the cell `last` after their walkability or costs changed. With one cell, `router:update(cell)` rebuilds the cluster of that cell. Only the changed clusters and their neighbors are rebuilt.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(128, 128)
local router = grid:hierarchicalPathfinder({diagonal = false})
for row = 0, 127 do
    grid:setWalkable({64, row}, row == 100)
end
router:update({64, 0}, {64, 127})
print(#router:findPath({0, 64}, {127, 64}))
```

### router:rebuild()

Rebuilds every cluster, such as after a large part of the grid changed.

```lua
local navigation2d = require('haylen.navigation2d')

local grid = navigation2d.newGrid(64, 64)
local router = grid:hierarchicalPathfinder()
for column = 0, 63 do
    grid:setCost({column, 32}, 4)
end
router:rebuild()
print(router.nodeCount)
```

## NavGraph2D

A `NavGraph2D` finds paths through waypoints, which [`navigation2d.newGraph`](#navigation2dnewgraph) returns. The app picks the integer id of every point. Each point has a position, a weight and an enabled flag, and connections join points in one or both directions. Stepping into a point costs the distance to it times its weight. Paths use A\* and never pass through a disabled point. An unknown id raises an error such as `Point 7 is not in the graph.`

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `size` | integer | read | The number of points. |

### navigation2d.newGraph()

Returns an empty [`NavGraph2D`](#navgraph2d).

```lua
local navigation2d = require('haylen.navigation2d')

local roads = navigation2d.newGraph()
print(roads.size) -- 0
```

### graph:addPoint(id, position, weight)

Adds a point at the `Vec2` `position`. When the point exists, it moves and takes the new weight, and it keeps its connections. The argument `weight` scales the cost of stepping into the point, `1` by default. A weight below 1 or not finite raises `A graph point weight must be finite and at least 1.`

```lua
local navigation2d = require('haylen.navigation2d')

local rooms = navigation2d.newGraph()
rooms:addPoint(1, {0, 0})
rooms:addPoint(2, {50, 0}, 3)
print(rooms.size) -- 2
```

### graph:removePoint(id)

Removes the point and its connections and returns `true`, or returns `false` when it was not in the graph.

```lua
local navigation2d = require('haylen.navigation2d')

local rooms = navigation2d.newGraph()
rooms:addPoint(2, {50, 0})
print(rooms:removePoint(2), rooms:removePoint(2)) -- true false
```

### graph:hasPoint(id)

Returns `true` when the point is in the graph.

```lua
local navigation2d = require('haylen.navigation2d')

local rooms = navigation2d.newGraph()
rooms:addPoint(1, {0, 0})
print(rooms:hasPoint(1), rooms:hasPoint(2)) -- true false
```

### graph:position(id)

Returns the position of the point as a `Vec2`.

```lua
local navigation2d = require('haylen.navigation2d')

local stops = navigation2d.newGraph()
stops:addPoint(1, {40, 30})
print(stops:position(1)) -- Vec2(40.0, 30.0)
```

### graph:setPosition(id, position)

Moves the point.

```lua
local navigation2d = require('haylen.navigation2d')

local stops = navigation2d.newGraph()
stops:addPoint(1, {0, 0})
stops:setPosition(1, {40, 30})
print(stops:position(1).x) -- 40.0
```

### graph:weight(id)

Returns the weight of the point.

```lua
local navigation2d = require('haylen.navigation2d')

local stops = navigation2d.newGraph()
stops:addPoint(1, {0, 0}, 2.5)
print(stops:weight(1)) -- 2.5
```

### graph:setWeight(id, weight)

Changes the weight of the point, with the same rule as `graph:addPoint`.

```lua
local navigation2d = require('haylen.navigation2d')

local stops = navigation2d.newGraph()
stops:addPoint(1, {0, 0})
stops:setWeight(1, 4)
print(stops:weight(1)) -- 4.0
```

### graph:enabled(id)

Returns `true` when paths may pass through the point.

```lua
local navigation2d = require('haylen.navigation2d')

local stops = navigation2d.newGraph()
stops:addPoint(1, {0, 0})
print(stops:enabled(1)) -- true
```

### graph:setEnabled(id, enabled)

Enables or disables the point. A disabled point keeps its connections, so a door can close and open again.

```lua
local navigation2d = require('haylen.navigation2d')

local stops = navigation2d.newGraph()
stops:addPoint(1, {0, 0})
stops:setEnabled(1, false)
print(stops:enabled(1)) -- false
```

### graph:connect(from, to, options)

Connects two points, both ways unless the option `bidirectional` is `false`, which then connects the first to the second only. Connecting a point to itself raises `A graph point cannot connect to itself.`

```lua
local navigation2d = require('haylen.navigation2d')

local rails = navigation2d.newGraph()
rails:addPoint(1, {0, 0})
rails:addPoint(2, {100, 0})
rails:addPoint(3, {200, 0})
rails:connect(1, 2)
rails:connect(2, 3, {bidirectional = false})
print(rails:connected(2, 1), rails:connected(3, 2)) -- true false
```

### graph:disconnect(from, to, options)

Removes the connection, both ways unless the option `bidirectional` is `false`, which then removes the one from the first to the second only.

```lua
local navigation2d = require('haylen.navigation2d')

local rails = navigation2d.newGraph()
rails:addPoint(1, {0, 0})
rails:addPoint(2, {100, 0})
rails:connect(1, 2)
rails:disconnect(2, 1, {bidirectional = false})
print(rails:connected(1, 2), rails:connected(2, 1)) -- true false
```

### graph:connected(from, to)

Returns `true` when a path may step from the first point into the second.

```lua
local navigation2d = require('haylen.navigation2d')

local rails = navigation2d.newGraph()
rails:addPoint(1, {0, 0})
rails:addPoint(2, {100, 0})
rails:connect(1, 2, {bidirectional = false})
print(rails:connected(1, 2), rails:connected(2, 1)) -- true false
```

### graph:neighbors(id)

Returns the list of the points that one step reaches from the point, in the order they were connected.

```lua
local navigation2d = require('haylen.navigation2d')

local rails = navigation2d.newGraph()
for id = 1, 3 do
    rails:addPoint(id, {id * 100, 0})
end
rails:connect(1, 3)
rails:connect(1, 2)
print(table.concat(rails:neighbors(1), ' ')) -- 3 2
```

### graph:points()

Returns the list of every point id in increasing order.

```lua
local navigation2d = require('haylen.navigation2d')

local rails = navigation2d.newGraph()
for id = 3, 1, -1 do
    rails:addPoint(id, {id * 100, 0})
end
print(table.concat(rails:points(), ' ')) -- 1 2 3
```

### graph:closestPoint(position, options)

Returns the id of the enabled point closest to the `Vec2` `position`, or of any point when the option `includeDisabled` is `true`. A tie goes to the smaller id. It returns `nil` for an empty graph. It checks every point, so its cost grows with the size of the graph.

```lua
local navigation2d = require('haylen.navigation2d')

local roads = navigation2d.newGraph()
roads:addPoint(1, {0, 0})
roads:addPoint(2, {100, 0})
roads:setEnabled(2, false)
print(roads:closestPoint({90, 10}), roads:closestPoint({90, 10}, {includeDisabled = true})) -- 1 2
```

### graph:findPath(from, to)

Returns the list of point ids from `from` to `to`, both included, and the cost of the path. It returns `nil` when either end is disabled or `to` cannot be reached.

```lua
local navigation2d = require('haylen.navigation2d')

local roads = navigation2d.newGraph()
roads:addPoint(1, {0, 0})
roads:addPoint(2, {100, 0})
roads:addPoint(3, {100, 100})
roads:addPoint(4, {0, 100}, 3)
roads:connect(1, 2)
roads:connect(2, 3)
roads:connect(1, 4)
roads:connect(4, 3)

local route, cost = roads:findPath(1, 3)
print(table.concat(route, ' > '), cost) -- 1 > 2 > 3 200.0

roads:setEnabled(2, false)
route, cost = roads:findPath(1, 3)
print(table.concat(route, ' > '), cost) -- 1 > 4 > 3 400.0
```

### graph:distances(source)

Returns a table from point id to the cost of the cheapest path from `source`, computed with Dijkstra's algorithm. It holds only the points that can be reached.

```lua
local navigation2d = require('haylen.navigation2d')

local roads = navigation2d.newGraph()
roads:addPoint(1, {0, 0})
roads:addPoint(2, {100, 0})
roads:addPoint(3, {500, 500})
roads:connect(1, 2)
local costs = roads:distances(1)
print(costs[2], costs[3]) -- 100.0 nil
```

### graph:clear()

Removes every point.

```lua
local navigation2d = require('haylen.navigation2d')

local roads = navigation2d.newGraph()
roads:addPoint(1, {0, 0})
roads:clear()
print(roads.size, roads:closestPoint({0, 0})) -- 0 nil
```

## SourceGeometry2D

A `SourceGeometry2D` collects the world that a mesh builds from, in the units of the world. Each polygon names its area in the option `area`: `'ground'` by default, `'none'` for a hole, such as a wall, a pillar or a pond that agents never cross, or any other name, which takes the next free area as it first appears. Polygons paint their areas in the order they are added, so a later polygon wins where two overlap, and a hole cuts every polygon added before it. A geometry holds up to 63 areas besides `'none'`, and a 64th raises `A navigation mesh holds at most 63 areas besides "none", so the area "<name>" does not fit.`. A point that is not finite or lies more than 1e12 units from the origin raises `A point of the geometry of a navigation mesh must be finite and lie within 1e12 units of the origin.`. A call that raises leaves the geometry as it was.

### navigation2d.newSourceGeometry()

Returns an empty [`SourceGeometry2D`](#sourcegeometry2d), the world that a mesh builds from.

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addPolygon({{0, 0}, {1200, 0}, {1200, 800}, {0, 800}})
level:addBox({600, 400}, {80, 40}, {area = 'none'})
print(level.polygonCount) -- 2
```

### geometry:addPolygon(points, options)

Adds a polygon, a list of at least three `Vec2` points in either winding, such as the floor of a room or the outline of a Tiled object that [`map:objectOutlines`](tiled.md#mapobjectoutlineslayer) returns. The option is `area`. Fewer points raise `A polygon of the geometry of a navigation mesh needs at least three points.`.

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addPolygon({{0, 0}, {800, 0}, {800, 600}, {0, 600}})
level:addPolygon({{0, 280}, {800, 280}, {800, 320}, {0, 320}}, {area = 'road'})
print(level.areas[2]) -- road
```

### geometry:addBox(center, halfExtents, options) and geometry:addCircle(circle, options)

Add a box around its center, turned by the option `rotation` in radians, and a circle, a table such as `{center = {400, 300}, radius = 40}`, cut into 16 sides. The option of both is `area`. A box with half extents that are not finite numbers above zero raises `A box of the geometry of a navigation mesh needs half extents of finite numbers above zero and a finite rotation.`, and a circle without a finite radius above zero raises `A circle of the geometry of a navigation mesh needs a radius that is a finite number above zero.`.

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addBox({400, 300}, {400, 300})
level:addBox({200, 200}, {60, 20}, {rotation = 0.5, area = 'none'})
level:addCircle({center = {600, 400}, radius = 50}, {area = 'water'})
```

### geometry:addLink(from, to, options)

Adds a [link](#links) that the build places in the tile of its start.

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addLink({380, 300}, {420, 300}, {kind = 'jump', bidirectional = false})
```

### geometry.areas, geometry.bounds and geometry.polygonCount

The names of the areas from area 1 on, where `'ground'` comes first, the `Rect2D` around every polygon, or `nil` without polygons, and the count of polygons.

### Reading the geometry

These methods read back what the geometry holds, such as for a tool that draws the world the mesh builds from:

| Method | Returns |
| --- | --- |
| `geometry:polygons()` | A new list of the polygons, each `{points, area}`, in the order they were added. |
| `geometry:links()` | A new list of the links, each `{from, to, radius, bidirectional, kind, area}`. |

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addBox({0, 0}, {100, 100})
for _, polygon in ipairs(level:polygons()) do
    print(#polygon.points, polygon.area) -- 4 ground
end
```

## NavMesh2D

A `NavMesh2D` covers the walkable area of a level with triangles in square tiles. Each tile is a constrained Delaunay triangulation of the polygons and obstacles that touch it, so tiles build side by side on the job system and an obstacle rebuilds only the tiles it touches. Paths walk the triangles with A\*, pull tight around the corners with the funnel algorithm and keep the radius of their agent away from every wall. Its queries run on the frame thread, and every query takes an optional table of these options, whose unknown keys raise `Unknown option "<key>".`:

| Option | Default | Meaning |
| --- | --- | --- |
| `filter` | every area at cost 1 | A [`NavQueryFilter2D`](#navqueryfilter2d) made by this mesh. |
| `searchExtents` | `{32, 32}` | Half the size of the box around a point in which the point snaps to the mesh. A point farther than that from every triangle is off the mesh. |
| `maxNodes` | `4096` | How many triangles a search visits at most. |
| `maxPolygons` | `1024` | How many triangles a path keeps at most. |
| `maxPoints` | `256` | How many points a path keeps at most. |
| `radius` | `0` | The radius of the agent. A path keeps that far from every wall and takes only the gaps an agent of that size fits through. |

A search that runs out of nodes, polygons or points answers with the partial path it found. The [navigation guide](../2d/navigation.md#navigation-meshes) explains how the parts fit together.

### navigation2d.buildNavMesh(geometry, settings)

Builds the [`SourceGeometry2D`](#sourcegeometry2d) `geometry` on the calling thread and returns a [`NavMesh2D`](#navmesh2d). The table `settings` is optional, with the keys that [settings](#settings) lists. A geometry without polygons raises `The geometry of a navigation mesh holds no polygons, so there is nothing to build.`. A large world builds with `buildNavMeshAsync` instead.

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addPolygon({{0, 0}, {1200, 0}, {1200, 800}, {0, 800}})
level:addBox({600, 400}, {80, 300}, {area = 'none'})
local mesh = navigation2d.buildNavMesh(level, {tileSize = 256})
print(mesh.tileCount) -- 20
```

### navigation2d.buildNavMeshAsync(geometry, settings)

Builds a copy of the geometry with every tile in a job of its own on the task pool, and returns a promise that resolves with the [`NavMesh2D`](#navmesh2d) or rejects with the error of the build. The geometry may change while the build runs. Settings out of their range raise at once.

The settings also take two keys of the call, which `navigation2d.buildNavMesh` does not take:

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | the [default owner](events.md#owners) | A table or userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` of [`haylen.newCancellation`](haylen.md#haylennewcancellation) that gives the call up when it is cancelled first, as the owner does. |

```lua
local haylen = require('haylen')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local level = {}

function level:enter()
    local geometry = navigation2d.newSourceGeometry()
    geometry:addPolygon({{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}})
    haylen.spawn(function()
        self.mesh = navigation2d.buildNavMeshAsync(geometry, {tileSize = 512}):await()
        print(self.mesh.tileCount)
    end, {owner = self})
end

scene.push(level)
```

### navigation2d.decodeNavMesh(bytes, name)

Reads the bytes of a `.navmesh2d` file, a Lua string that [`mesh:encode`](#meshencode) wrote, such as one read from the storage of the app, and returns a [`NavMesh2D`](#navmesh2d). The optional `name` names the file in errors. Bytes that are damaged raise `The navigation mesh "<name>" is damaged or was not made by this version of Haylen.`. A `.navmesh2d` file of the package loads with `assets.load` of [`haylen.assets`](assets.md), as the asset type `navMesh2d`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
print(mesh.polygonCount)
```

### navigation2d.capabilities(backend)

Returns a table that says what the meshes of a backend offer besides the nearest point and the paths. The argument is the name of a backend, or nothing for the selected one. The property `mesh.capabilities` returns the same table for the backend of the mesh. The backend `delaunay` offers everything. A call that needs what the backend does not offer raises an error, such as `The backend of the navigation mesh finds no walls.`.

| Field | Type | Meaning |
| --- | --- | --- |
| `files` | boolean | Files of meshes: `mesh:encode`, [`navigation2d.decodeNavMesh`](#navigation2ddecodenavmeshbytes-name) and the asset type `navMesh2d`. |
| `walls` | boolean | `mesh:raycast`, `mesh:moveAlongSurface` and `mesh:findDistanceToWall`. |
| `randomPoints` | boolean | `mesh:findRandomPoint` and `mesh:findRandomPointAround`. |
| `obstacles` | boolean | Obstacles. |
| `links` | boolean | Links, in the geometry and on the mesh. |
| `rebuilds` | boolean | `mesh:rebuildAsync`. |
| `triangles` | boolean | `mesh:triangles`. |
| `crowds` | boolean | Crowds. |
| `debugDrawing` | boolean | The debug drawing `navigation2d`. |

```lua
if mesh.capabilities.randomPoints then
    spawn = mesh:findRandomPoint()
end
```

### mesh:findPath(start, goal, options)

Returns the path from the start to the goal as `{points, links, status, length}`. The list `points` holds `Vec2` values from the start, where the path turns around corners the `radius` of the options away from them, to the end. The item of `links` at a point is the id of the link that starts there, or `0`. The `status` is `'complete'`, `'partial'` when the path ends at the point closest to the goal that the start reaches, because the goal is cut off, such as behind a closed gate, or the search ran out, or `'outside'` with no points when the start or the goal is off the mesh or has no room for the radius. A start or a goal closer than the radius to a wall steps into the room first.

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addPolygon({{0, 0}, {800, 0}, {800, 600}, {0, 600}})
level:addBox({400, 250}, {20, 250}, {area = 'none'})
local mesh = navigation2d.buildNavMesh(level)
local path = mesh:findPath({100, 300}, {700, 300}, {radius = 16})
if path.status == 'complete' then
    print(#path.points .. ' points over ' .. path.length .. ' units')
end
```

### mesh:findNearest(point, options)

Returns the point of the mesh closest to `point` within the search extents as `{position, polygon, area}`, with the name of its area, or `nil`. A polygon is a whole number that stays valid until its tile rebuilds.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local spot = mesh:findNearest({400, 380}, {searchExtents = {100, 100}})
print(spot and spot.area)
```

### mesh:raycast(start, end, options)

Casts a ray along the mesh from the start toward the end, and returns `nil` when it reaches its end, or the hit `{point, normal, distance, fraction, polygon}` where it met a wall, with the `normal` of the wall and the polygon it stopped in. A start that is off the mesh is a hit at the start with the polygon `0`. Use it to tell whether an agent sees its goal across the mesh.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local wall = mesh:raycast({100, 300}, {700, 300})
print(wall and wall.point)
```

### mesh:moveAlongSurface(start, end, options)

Moves from the start toward the end through the triangles along the way, sliding along the walls it meets, and returns where it stopped as `{position, polygon, area}`, or `nil` when the start is off the mesh. It suits a character that the player steers and that must stay on the mesh.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local moved = mesh:moveAlongSurface({100, 300}, {104, 302})
print(moved and moved.position)
```

### mesh:findDistanceToWall(point, radius, options)

Returns the closest wall within `radius` of the point as `{distance, position, normal}`, where `normal` points from the wall toward the point, or `nil` when no wall is that close. A radius that is not a finite number above zero raises `The radius of a search for walls must be a finite number above zero.`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local wall = mesh:findDistanceToWall({120, 300}, 64)
print(wall and wall.distance)
```

### mesh:findRandomPoint(options) and mesh:findRandomPointAround(center, radius, options)

Return a random point of the mesh as `{position, polygon, area}`, where every unit of area is as likely as any other, or `nil` for a mesh without triangles that the filter passes. The second one picks within `radius` of the center, among the triangles that the center reaches, so the point never lies across a wall. The options also take the generator: a `Random` of [`haylen.math`](math.md#random) in `random`, which advances, or a `seed`, which gives the same point again. Without either, every call picks another point, which differs in each run.

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')

local mesh = assets.load('levels/castle.navmesh2d')
local random = m.random(7)
for index = 1, 10 do
    local spawn = mesh:findRandomPoint({random = random})
    print(spawn.position)
end
local nearby = mesh:findRandomPointAround({400, 300}, 120, {seed = 3})
print(nearby and nearby.position)
```

### mesh:newFilter(options)

Returns a [`NavQueryFilter2D`](#navqueryfilter2d) for this mesh. The option `costs` maps the names of areas to costs of at least 1, and the option `excluded` lists the areas a query never crosses. A name that the mesh does not hold raises `The navigation mesh has no area "<name>". Name it in the geometry that the mesh builds from.`, and a cost below 1 raises `The cost of an area of a query filter must be a finite number of at least 1.`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local wader = mesh:newFilter({costs = {water = 4}, excluded = {'lava'}})
local path = mesh:findPath({100, 300}, {700, 300}, {filter = wader})
print(path.length)
```

### mesh:area(name)

Returns the number of an area, from 1 to 63, or 0 for `'none'`.

### mesh:addObstacle(obstacle), mesh:setObstacle(id, obstacle) and mesh:removeObstacle(id)

Add, move and remove an obstacle that carves the mesh while it stands, such as a crate, a cart or a closed gate. An obstacle is a table: `{shape = 'circle', position, radius}` stands around its position, `{shape = 'box', position, halfExtents, rotation}` around it, turned by `rotation` radians, and `{shape = 'polygon', position, points, rotation}` holds 3 to 256 points around its position. Paths keep the radius of their agent away from an obstacle as from every wall. `addObstacle` returns the id of the obstacle, and `removeObstacle` returns whether the mesh held it. The tiles that an obstacle touches rebuild on the task pool, and take their place at the start of a later frame. A mesh with all of its obstacles raises `The navigation mesh holds at most <count> obstacles, the "maxObstacles" of its settings.`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local cart = mesh:addObstacle({shape = 'box', position = {300, 200}, halfExtents = {40, 20}, rotation = 0.4})
mesh:setObstacle(cart, {shape = 'box', position = {360, 200}, halfExtents = {40, 20}, rotation = 0.4})
mesh:removeObstacle(cart)
```

### mesh:obstacle(id)

Returns the table of an obstacle, or `nil` for an id that the mesh does not hold.

### mesh:addLink(from, to, options), mesh:removeLink(id) and mesh:link(id)

Add a [link](#links) and return its id, remove one, and return the table of one as `{from, to, radius, bidirectional, kind, area}`, or `nil`. The links of the geometry of the build keep the ids from 1 on, in their order. A link takes effect at the next update of the mesh and rebuilds no tile.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local rope = mesh:addLink({380, 300}, {420, 300}, {kind = 'ladder'})
print(mesh:link(rope).kind) -- ladder
```

### mesh:rebuildAsync(geometry, rect, options)

Builds the tiles that touch the `Rect2D` again from a copy of the geometry, such as after a wall fell, and returns a promise that resolves with `true` once every tile is in place. The mesh stays until then, also when the app holds only the promise. The links of the geometry stay out, since links belong to the mesh. A rectangle outside the bounds the mesh was built for raises `The area of a rebuild must touch the bounds that the navigation mesh was built for.`.

The optional table `options` takes:

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | the [default owner](events.md#owners) | A table or userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` of [`haylen.newCancellation`](haylen.md#haylennewcancellation) that gives the call up when it is cancelled first, as the owner does. |

```lua
local haylen = require('haylen')
local assets = require('haylen.assets')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local level = {}

function level:enter()
    self.mesh = assets.load('levels/castle.navmesh2d')
    self.geometry = navigation2d.newSourceGeometry()
    self.geometry:addPolygon({{0, 0}, {1200, 0}, {1200, 800}, {0, 800}})
end

function level:wallFell()
    haylen.spawn(function()
        self.mesh:rebuildAsync(self.geometry, {560, 0, 80, 800}):await()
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

Returns the bytes of the mesh as a Lua string in the `.navmesh2d` format, which [`navigation2d.decodeNavMesh`](#navigation2ddecodenavmeshbytes-name) reads back. Obstacles stay out, since they belong to the running app.

### mesh:triangles()

Returns a float buffer with six numbers for each triangle, its three corners, such as to draw the mesh.

### mesh.tileCount, mesh.polygonCount, mesh.obstacleCount and mesh.linkCount

The counts of the tiles in place, of the triangles of the mesh, of the obstacles and of the links.

### mesh.areas, mesh.bounds and mesh.settings

The names of the areas from area 1 on, the `Rect2D` the mesh was built over, and the table of its [settings](#settings).

### mesh.capabilities

What the backend of the mesh offers, as the table of [`navigation2d.capabilities`](#navigation2dcapabilitiesbackend).

### mesh.upToDate and mesh.pendingTiles

Whether no tile waits for its rebuild, and how many tiles wait.

## NavQueryFilter2D

A `NavQueryFilter2D` holds the cost of each area of one mesh and the areas its queries never cross, which [`mesh:newFilter`](#meshnewfilteroptions) makes. A path through an area costs its length times the cost of the area.

### filter:cost(area) and filter:excluded(area)

Return the cost of an area by its name and whether the filter skips it. A name that the mesh of the filter does not hold raises `The filter has no area "<name>", since the navigation mesh it was made for has none.`.

```lua
local assets = require('haylen.assets')

local mesh = assets.load('levels/castle.navmesh2d')
local filter = mesh:newFilter({costs = {water = 4}})
print(filter:cost('water'), filter:excluded('water')) -- 4.0 false
```

## Crowd2D

A `Crowd2D` moves many agents together on a mesh. Each agent follows a path for its radius toward its target, which the path requests of the crowd plan within a budget of each step, steers around the corners ahead, keeps clear of the other agents with optimal reciprocal collision avoidance, stays on the mesh, and crosses the links on its way by their kind. The work of each agent spreads over the job system, and a step gives the same result whatever the number of threads. Agents are named by whole numbers that are never reused while the crowd lives. A crowd without a mesh, which only keeps agents clear of each other and of the walls it holds, is an [`Avoidance2D`](#avoidance2d).

### navigation2d.newCrowd(mesh, options)

Returns a [`Crowd2D`](#crowd2d) of agents that walk the mesh. The table `options` is optional:

| Option | Default | Meaning |
| --- | --- | --- |
| `maxAgents` | `256` | How many agents the crowd holds at once, from 1 to 65535. The crowd allocates every agent when it is made. |
| `maxAgentRadius` | `32` | The largest radius of its agents, which sizes the grid that finds neighbors and how far an agent looks for the mesh. |
| `pathBudget` | `4096` | How many search steps the paths of all agents take in each step at most, so a crowd that plans long paths never stalls a frame. |

```lua
local navigation2d = require('haylen.navigation2d')

local level = navigation2d.newSourceGeometry()
level:addPolygon({{0, 0}, {1600, 0}, {1600, 900}, {0, 900}})
local crowd = navigation2d.newCrowd(navigation2d.buildNavMesh(level), {maxAgents = 500})
print(crowd.count) -- 0
```

### crowd:addAgent(options)

Adds an agent and returns its id. The agent starts at the point of the mesh closest to `position`, or in the state `'invalid'` when the mesh is not near. A full crowd raises `The crowd is full with its <count> agents, the "maxAgents" it was made with.`, and an unknown key raises `Unknown option "<key>".`.

| Option | Default | Meaning |
| --- | --- | --- |
| `position` | `{0, 0}` | Where the agent starts. |
| `radius` | `16` | Its radius, at most the `maxAgentRadius` of the crowd. |
| `maxSpeed` | `120` | Its top speed. |
| `maxAcceleration` | `600` | How fast its velocity changes, in units per second squared. |
| `collisionRange` | 12 times the radius | How far it looks for the agents it avoids and pushes apart. |
| `pathOptimizationRange` | 30 times the radius | How close to a corner it skips it, once a straight way to the next corner has room for its radius. |
| `separation` | `false` | Whether it also pushes away from close neighbors, with the weight `separationWeight`, `2` by default. |
| `avoidance` | `'high'` | How many of its closest neighbors it avoids: `'none'` walks straight at them, and `'low'`, `'medium'` and `'high'` avoid more of the closest ones. |
| `anticipateTurns` | `true` | Whether it rounds the next corner instead of walking to it. |
| `optimizeVisibility` | `true` | Whether it skips the corners that it can leave out with room for its radius. |
| `optimizeTopology` | `true` | Whether it looks for a shorter corridor now and then. An agent without it plans its path again only after the mesh changed. |
| `filter` | every area at cost 1 | A [`NavQueryFilter2D`](#navqueryfilter2d) of the mesh. |
| `linkTraversal` | `'auto'` | How it crosses a link: `'auto'` by the kind of the link, a teleport at once, a jump at the speed of the agent and a ladder at `climbSpeed`, or `'manual'`, which waits at the start of the link until [`crowd:completeLink`](#crowdcompletelinkid). |
| `climbSpeed` | `60` | The speed on a ladder. |

```lua
local assets = require('haylen.assets')
local navigation2d = require('haylen.navigation2d')

local mesh = assets.load('levels/castle.navmesh2d')
local crowd = navigation2d.newCrowd(mesh, {maxAgents = 64, maxAgentRadius = 20})
local guard = crowd:addAgent({position = {100, 300}, radius = 12, maxSpeed = 90, linkTraversal = 'manual'})
crowd:setTarget(guard, {700, 300})
```

### crowd:setAgent(id, options) and crowd:agentOptions(id)

The method `crowd:setAgent` changes the values of a living agent, such as its `maxSpeed` while it is hurt. It takes the options of [`crowd:addAgent`](#crowdaddagentoptions) without `position`, and an option that the table leaves out keeps its value. The agent keeps its position, its velocity, its target and its way, which it plans again only for another `filter` or `radius`. The method `crowd:agentOptions` returns every value of an agent under the same names. Values out of their range raise the sentence of `crowd:addAgent`.

```lua
crowd:setAgent(guard, {maxSpeed = 40, avoidance = 'low'})
print(crowd:agentOptions(guard).maxSpeed) -- 40.0
```

### crowd:setFilter(filter, replacement)

Gives every agent that walks with the [`NavQueryFilter2D`](#navqueryfilter2d) `filter` the filter `replacement` at once, such as when a bridge burns and every agent that crossed it must keep off its area. A `filter` of `nil` names the filter of the agents that name none, those that join later too. The agents of one crowd walk by at most 16 different filters at once, and a filter that no agent walks by any more leaves its place to a new one. A filter that no agent walks with raises `No agent of the crowd walks with this filter. Name a filter that "addAgent" or "setFilter" gave the agents.`.

```lua
local careful = mesh:newFilter({excluded = {'bridge'}})
crowd:setFilter(nil, careful)
```

### crowd:removeAgent(id) and crowd:hasAgent(id)

Remove an agent, returning whether the crowd held it, and tell whether it holds one. Every other method raises `The crowd has no agent <id>.` for an id that it does not hold.

### crowd:setTarget(id, point), crowd:setVelocity(id, velocity) and crowd:clearTarget(id)

Send an agent to a point of the mesh near `point`, returning `false` when no triangle is near it, make it walk at a velocity, such as from a flow field, or stop it.

### crowd:setTargets(buffer, first)

Sends every agent at once, with two numbers for each agent in the order of [`crowd.agents`](#crowdagents-and-crowdcount), from the value `first` of the float buffer on, `1` by default.

### crowd:setPosition(id, point)

Moves an agent to the point of the mesh near `point` at once. An agent that gets there over the mesh within its `pathOptimizationRange` keeps its velocity and its path, such as one that follows a character of physics in every frame. Any other one, such as after a teleport, starts from rest and plans its target again from there. It returns `false` when no triangle is near the point.

### crowd:completeLink(id)

Lets an agent that waits at the start of a link with `'manual'` traversal go on from its end, such as after the animation of a climb, and returns whether it waited.

### crowd:step(dt)

Moves every agent by `dt` seconds over the job system of the engine. Call it once a frame, in the update of the scene. A `dt` of 0, such as in a paused game, leaves every agent where it is.

```lua
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local mesh = assets.load('levels/castle.navmesh2d')
local crowd = navigation2d.newCrowd(mesh, {maxAgents = 1000})
for index = 1, 1000 do
    local id = crowd:addAgent({position = {index % 40 * 20, index // 40 * 20}})
    crowd:setTarget(id, {1200, 400})
end
local positions = collections.newFloatBuffer(1000 * 2)

scene.push({
    update = function(self, dt)
        crowd:step(dt)
        crowd:readPositions(positions)
    end,
})
```

### crowd:position(id), crowd:velocity(id) and crowd:target(id)

Return the position and the velocity of an agent as `Vec2` values, and its target, or `nil` when it has none or walks at a velocity.

### crowd:state(id) and crowd:partial(id)

Return the state of an agent, `'walking'`, `'onLink'` or `'invalid'` when the mesh is not under it, and whether its target is cut off from it, so it walks to the closest point it reaches.

### crowd:readPositions(buffer, first) and crowd:readVelocities(buffer, first)

Write two numbers for each agent in the order of [`crowd.agents`](#crowdagents-and-crowdcount) into the float buffer, from the value `first` on, `1` by default, so the positions of every agent reach Lua in one call. A buffer too short raises `The positions of <count> agents need <numbers> numbers, but there is room for <size>.`, and a `first` below 1 raises an argument error that says `the values of a buffer are numbered from one`.

### crowd:linkEntries()

Lists the agents that reached a link in the last step as `{agent, link, kind, from, to}`, such as to play the animation of a climb.

```lua
local assets = require('haylen.assets')
local navigation2d = require('haylen.navigation2d')

local mesh = assets.load('levels/castle.navmesh2d')
local crowd = navigation2d.newCrowd(mesh)
crowd:step(1 / 60)
for _, entry in ipairs(crowd:linkEntries()) do
    print(entry.agent .. ' takes the ' .. entry.kind .. ' ' .. entry.link)
end
```

### crowd.agents and crowd.count

The ids of the agents in the order that the bulk reads and writes use, which changes only when an agent is added or removed, and how many agents the crowd holds.

## Agent2D

An `Agent2D` is the agent of an `agent2d` component, which makes a [2D node](nodes.md#component) walk the navigation mesh of the [world](nodes.md#world) of its tree, as the guide of [navigation](../2d/navigation.md#agents-and-obstacles-on-nodes) explains. A world holds its meshes by name, each with a crowd of its own, which the engine steps in every update of the world, so an app never steps it.

### navigation2d.setMesh(world, mesh, options)

Gives a [`World`](nodes.md#world) a [`NavMesh2D`](#navmesh2d) for its `agent2d` and `obstacle2d` components, and returns the [`Crowd2D`](#crowd2d) of its agents. A mesh under a name that the world already has takes the place of the one there, and its agents join the new one. A `mesh` of `nil` takes the mesh of the name out and returns `nil`. The table `options` is optional and takes the options of [`navigation2d.newCrowd`](#navigation2dnewcrowdmesh-options) and one more:

| Option | Default | Meaning |
| --- | --- | --- |
| `name` | `''` | The name that the property `mesh` of an `agent2d` component picks the mesh by, such as `'water'` for the mesh of the boats. |

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')
local navigation2d = require('haylen.navigation2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local world = scene.world(self)
        navigation2d.setMesh(world, assets.load('levels/harbor.navmesh2d'), {maxAgents = 64})

        local guard = nodes2d.tree(world):add({name = 'guard', x = 0, y = 0})
        local agent = navigation2d.agent(guard:addComponent('agent2d', {maxSpeed = 90}))
        agent:on('arrive', function(event) print(event.partial and 'Blocked' or 'There') end, {owner = self})
        agent:walkTo(m.vec2(600, 300))
    end,
})
```

### navigation2d.mesh(world, name) and navigation2d.crowd(world, name)

Return the mesh that a world holds under `name`, `''` by default, and the crowd of its agents, or `nil` when it holds none. The crowd reads and changes its agents like any [`Crowd2D`](#crowd2d), while the engine alone steps it.

### navigation2d.agent(component)

Returns the `Agent2D` of a [`Component`](nodes.md#component) of the type `agent2d`. A component of another type raises `An agent needs a component of the type "agent2d".`.

### The agent component

An `agent2d` component joins the crowd of its mesh in the first update that finds the mesh near its node, and from then on the crowd moves the node. While the node is off, or no mesh is near it, the agent is out of the crowd and keeps its target. A node under a parent that is scaled to nothing has no place to take, so it waits and goes to its agent once the parent grows. An app that moves the node, such as after a cut scene, takes the agent along. With `movesNode` set to `false` the app alone moves and turns the node, and the agent follows it, as [characters](../2d/navigation.md#characters-that-follow-an-agent) do.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mesh` | string | `''` | The name of the mesh of the world that it walks. |
| `radius` | number | `16` | Its radius, at most the `maxAgentRadius` of the crowd. Its way keeps the radius from every wall, so agents of every size walk one mesh. |
| `maxSpeed` | number | `120` | Its top speed in units of the world per second. |
| `maxAcceleration` | number | `600` | How fast its velocity changes, in units of the world per second squared. |
| `collisionRange` | number or `nil` | `nil` | How far it looks for agents, or `nil` for 12 times the radius. |
| `pathOptimizationRange` | number or `nil` | `nil` | How far ahead it shortens its way when it sees past a corner, or `nil` for 30 times the radius. |
| `separation` | boolean | `false` | Whether it also pushes away from close neighbors. |
| `separationWeight` | number | `2` | How hard it pushes away. |
| `avoidance` | string | `'high'` | How carefully it picks a velocity that avoids others: `'none'`, `'low'`, `'medium'` or `'high'`. |
| `anticipateTurns` | boolean | `true` | Whether it rounds the next corner instead of walking to it. |
| `optimizeVisibility` | boolean | `true` | Whether it shortens its way to corners it sees. |
| `optimizeTopology` | boolean | `true` | Whether it looks for a shorter way now and then. |
| `linkTraversal` | string | `'auto'` | How it crosses a link: `'auto'` or `'manual'`, as [`crowd:addAgent`](#crowdaddagentoptions) says. |
| `climbSpeed` | number | `60` | The speed on a ladder in units of the world per second. |
| `movesNode` | boolean | `true` | Whether the agent moves and turns its node. With `false` it follows a node that the app moves, and keeps its target and its way. |
| `turnSpeed` | number | `0` | How fast the node turns its right side toward its way, in radians per second, or 0 for a node that keeps its rotation. |
| `stoppingDistance` | number | `2` | How close to its target it arrives. |

A node keeps its rotation by default, since a character is mostly painted upright and would lie on its side when it walks down. Such a character [shows its way](../2d/navigation.md#show-the-way-of-a-character) with the velocity of its agent. A tank, a car or a character seen from above sets a `turnSpeed`, such as 8.

### The obstacle component

An `obstacle2d` component carves the meshes of its world around its [2D node](nodes.md#component) while the node is on, so agents walk around it. The shape turns with the node, and the scale of the node does not change its size. The properties take the words of [`mesh:addObstacle`](#meshaddobstacleobstacle-meshsetobstacleid-obstacle-and-meshremoveobstacleid), so a box takes half of its size, while the component [`body2d`](physics2d.md) of physics takes the whole `size` of its box.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | string | `'circle'` | The shape around the node: `'circle'`, `'box'` or `'polygon'`. |
| `radius` | number | `16` | The radius of the circle. |
| `halfExtents` | `Vec2` | `(16, 16)` | Half of the size of the box. |
| `points` | list of `Vec2` | `{}` | The corners of the polygon around the node, from 3 to 256. |
| `moveThreshold` | number | `4` | How far the node moves or turns before the mesh is carved again, in units of the world, since each carving builds tiles again. |

```lua
local crate = nodes2d.tree(world):add({name = 'crate', x = 200, y = 0})
crate:addComponent('obstacle2d', {shape = 'box', halfExtents = m.vec2(32, 16)})
```

### agent:walkTo(point) and agent:stop()

The method `agent:walkTo` sends the agent to a point of the world, which snaps to the mesh near it. It returns `false`, and the agent goes on with what it does, when no triangle is near the point. An agent that has not joined a mesh yet keeps the point and goes once it joins. The method `agent:stop` ends the walk or the steering, without the event `arrive`.

### agent:steer(velocity)

Moves the agent at a velocity along the mesh instead of toward a target, such as by the stick of a player, until the next `agent:walkTo` or `agent:stop`.

### agent:completeLink()

Lets an agent that waits at the start of a link with `'manual'` traversal go on from its end, and returns whether it waited.

### agent:on(event, listener, options)

Calls `listener` when the agent ends a walk, `'arrive'`, or reaches a link, `'link'`, as [Events](#events) lists, and returns a `Connection`. The table `options` takes the `owner` that ends it.

### agent.target, agent.velocity, agent.state and agent.partial

The point that `agent:walkTo` sent the agent to, or `nil` once it arrived or stopped, its velocity, its state, `'walking'`, `'onLink'` or `'invalid'` while it is out of a crowd, and whether its way ends short of its target.

### agent.filter

The [`NavQueryFilter2D`](#navqueryfilter2d) of the areas that the agent walks, which an app also sets, such as `agent.filter = mesh:newFilter({costs = {mud = 4}})`. The agents of one crowd walk by at most 16 different filters at once.

### agent.component, agent.mesh, agent.crowd and agent.id

The component, the mesh that the agent walks or will join, the crowd that it is in and its id there. The crowd and the id are `nil` while it is in none, and the mesh is `nil` while its world has none of its name.

## SteeringAgent2D

A `SteeringAgent2D` is a moving body for steering behaviors, which [`navigation2d.newSteeringAgent`](#navigation2dnewsteeringagentoptions) returns. Each behavior returns the change of velocity it wants, as a `Vec2`. The app adds up the behaviors it uses, and `agent:apply` turns the velocity toward the sum within `maxForce` and moves the agent. Targets and neighbors are a `Vec2` or a table `{x, y}` or `{x = 0, y = 0}`. The [`SteeringAgent3D`](navigation3d.md#steeringagent3d) of `haylen.navigation3d` has the same behaviors in meters.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | read and write | The current position. Reading returns a copy. |
| `velocity` | Vec2 | read and write | The current velocity in units per second. Reading returns a copy. |
| `maxSpeed` | number | read and write | The speed limit. |
| `maxForce` | number | read and write | The largest change of velocity per second. |
| `wanderDistance` | number | read and write | How far ahead of the agent the circle of `agent:wander` lies. |
| `wanderRadius` | number | read and write | The radius of that circle. |
| `wanderJitter` | number | read and write | How fast the wander target drifts around the circle, in radians per second. |

```lua
local navigation2d = require('haylen.navigation2d')

local moth = navigation2d.newSteeringAgent({wanderJitter = 3})
moth.wanderRadius = 60
moth.wanderJitter = 8
moth.position = {200, 120}
print(moth.wanderDistance, moth.wanderRadius, moth.position.x) -- 60.0 60.0 200.0
```

### navigation2d.newSteeringAgent(options)

Returns a [`SteeringAgent2D`](#steeringagent2d). The table `options` is optional.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | `{0, 0}` | The starting position. |
| `velocity` | Vec2 | `{0, 0}` | The starting velocity. |
| `maxSpeed` | number | `120` | The speed limit in units per second. |
| `maxForce` | number | `600` | The largest change of velocity per second. Lower values turn and brake more slowly. |
| `wanderDistance` | number | `60` | How far ahead of the agent the circle of `agent:wander` lies. |
| `wanderRadius` | number | `30` | The radius of that circle. |
| `wanderJitter` | number | `4` | How fast the wander target drifts around the circle, in radians per second. |
| `seed` | integer | `1` | The seed of the wander randomness. Agents with the same seed and state wander the same way. |

```lua
local navigation2d = require('haylen.navigation2d')

local bat = navigation2d.newSteeringAgent({position = {100, 100}, maxSpeed = 90, maxForce = 300, wanderJitter = 6, seed = 42})
print(bat.position, bat.maxSpeed) -- Vec2(100.0, 100.0) 90.0
```

### agent:seek(target)

Returns the change that turns the velocity toward `target` at full speed. An agent already on the target wants to stop, so the change cancels its velocity.

```lua
local navigation2d = require('haylen.navigation2d')

local hound = navigation2d.newSteeringAgent()
hound:apply(hound:seek({300, 0}), 1 / 60)
print(hound.velocity.x > 0) -- true
```

### agent:flee(threat)

Returns the change that turns the velocity away from `threat` at full speed. An agent right on the threat has no way away from it, so the change cancels its velocity.

```lua
local navigation2d = require('haylen.navigation2d')

local rabbit = navigation2d.newSteeringAgent({position = {10, 0}})
rabbit:apply(rabbit:flee({0, 0}), 1 / 60)
print(rabbit.velocity.x > 0) -- true
```

### agent:arrive(target, slowingRadius)

Returns the change that moves toward `target` and slows down evenly inside `slowingRadius`, so the agent stops on the target.

```lua
local navigation2d = require('haylen.navigation2d')

local car = navigation2d.newSteeringAgent()
for _ = 1, 600 do
    car:apply(car:arrive({200, 0}, 80), 1 / 60)
end
print(car.position) -- close to Vec2(200.0, 0.0)
```

### agent:separation(neighbors, radius)

Returns a push away from every position of the list `neighbors` that is closer than `radius`, stronger the closer it is. A neighbor on the exact same spot gives no direction and is ignored.

```lua
local navigation2d = require('haylen.navigation2d')

local sheep = navigation2d.newSteeringAgent({position = {0, 0}})
print(sheep:separation({{10, 0}, {0, 10}}, 30))
```

### agent:alignment(velocities)

Returns the change that turns the velocity toward the average of the list of neighbor `velocities` at full speed, which keeps a flock heading the same way. An empty list returns a zero vector.

```lua
local navigation2d = require('haylen.navigation2d')

local bird = navigation2d.newSteeringAgent()
print(bird:alignment({{0, 50}, {10, 40}}), bird:alignment({}))
```

### agent:cohesion(positions)

Returns the change that seeks the center of the list of neighbor `positions`, which keeps a flock together. An empty list returns a zero vector.

```lua
local navigation2d = require('haylen.navigation2d')

local fish = navigation2d.newSteeringAgent()
print(fish:cohesion({{100, 0}, {100, 100}}))
```

### agent:avoid(circles, lookAhead)

Returns a sideways swerve around the closest circle that the path ahead of the agent enters within `lookAhead` units, stronger the closer it is. This is the obstacle avoidance of Reynolds. Circles are tables such as `{center = {100, 50}, radius = 20}` or `{{100, 50}, 20}`, and their radius should include the radius of the agent. It returns a zero vector when the way ahead is clear or the agent stands still.

```lua
local navigation2d = require('haylen.navigation2d')

local boat = navigation2d.newSteeringAgent()
boat.velocity = {100, 0}
print(boat:avoid({{center = {60, 5}, radius = 20}}, 120))
```

### agent:wander(dt)

Returns the change that follows a target drifting around a circle ahead of the agent, which gives smooth and unpredictable motion. Each agent keeps its own wander state, which moves on by `dt` seconds.

```lua
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local firefly = navigation2d.newSteeringAgent({maxSpeed = 40})

scene.push({
    update = function(self, dt)
        firefly:apply(firefly:wander(dt), dt)
    end,
})
```

### agent:apply(force, dt)

Changes the velocity by `force`, limited to `maxForce * dt`, caps the speed at `maxSpeed` and moves the position by the velocity over `dt` seconds.

```lua
local graphics2d = require('haylen.graphics2d')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local leader = navigation2d.newSteeringAgent({position = {-300, 0}, maxSpeed = 140})
local followers = {}
for index = 1, 5 do
    followers[index] = navigation2d.newSteeringAgent({position = {-300 - index * 20, index * 10}, maxSpeed = 120, seed = index})
end
local goal = {300, -100}
local rocks = {{center = {0, -40}, radius = 50}}

scene.push({
    update = function(self, dt)
        leader:apply(leader:arrive(goal, 120) + leader:avoid(rocks, 120), dt)

        local positions, velocities = {}, {}
        for index, follower in ipairs(followers) do
            positions[index] = follower.position
            velocities[index] = follower.velocity
        end
        for _, follower in ipairs(followers) do
            local force = follower:seek(leader.position) + follower:separation(positions, 40) * 1.5 + follower:alignment(velocities) * 0.3 + follower:cohesion(positions) * 0.2
            if (follower.position - leader.position):length() < 60 then
                force = follower:flee(leader.position)
            end
            follower:apply(force + follower:avoid(rocks, 80), dt)
        end
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawCircle(0, -40, 50, '#FF605040')
        graphics2d.drawCircle(leader.position.x, leader.position.y, 12, '#FFFFD040')
        for _, follower in ipairs(followers) do
            graphics2d.drawCircle(follower.position.x, follower.position.y, 8, '#FF60A0FF')
        end
    end,
})
```

## Avoidance2D

An `Avoidance2D` moves many agents at once with optimal reciprocal collision avoidance, ORCA, which [`navigation2d.newAvoidance`](#navigation2dnewavoidanceflocking) returns. It needs no mesh: agents head straight for their targets, or take the velocities the app gives them, such as from a flow field, and keep clear of each other and of the walls the avoidance holds. A [`Crowd2D`](#crowd2d) walks agents on a navigation mesh instead. Every step, each agent takes the velocity closest to the one it wants among the velocities that keep it clear of its neighbors for a time horizon, and clear of obstacles for a shorter one. Each agent of a pair takes half of the effort to avoid the other. Steps are deterministic, allocate nothing once the avoidance has grown, and spread over the job system of the engine.

Agents are known by the integer ids that `avoidance:addAgent` returns, which count from 0 while no agent has been removed. A later agent takes the place of a removed one with an id of its own, so an id that an app kept after the removal never names the new agent, and `avoidance:hasAgent` answers `false` for it. An unknown id raises an error such as `Agent 7 is not in the avoidance.`, and a position, target or velocity that is not finite raises `The positions, targets and velocities of an avoidance must be finite.`

Agents that all want the same spot, or that meet head on in a symmetric formation, can settle in a standoff where every agent keeps its neighbors clear. That is the correct ORCA answer. Break it by giving the targets a small spread, or by adding a little `separation`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `agentCount` | integer | read | The number of agents. |
| `separation` | number | read and write | The weight of the push away from close neighbors. |
| `alignment` | number | read and write | The weight of the turn toward the heading of neighbors. |
| `cohesion` | number | read and write | The weight of the pull toward the center of neighbors. |

A weight that is not finite raises `The flocking weights of an avoidance must be finite numbers.`

### navigation2d.newAvoidance(flocking)

Returns an [`Avoidance2D`](#avoidance2d). The table `flocking` is optional. It sets the weights of the flocking forces, which the avoidance adds to the velocity that every agent wants, from the neighbors that the agent avoids.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `separation` | number | `0` | Pushes agents apart before they get close. |
| `alignment` | number | `0` | Turns agents toward the heading of their neighbors. |
| `cohesion` | number | `0` | Pulls agents toward the center of their neighbors. |

```lua
local navigation2d = require('haylen.navigation2d')

local sheep = navigation2d.newAvoidance({separation = 0.5, alignment = 0.3, cohesion = 0.2})
print(sheep.agentCount, sheep.separation) -- 0 0.5
```

### avoidance:addAgent(options)

Adds an agent and returns its id. The table `options` is optional.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | `{0, 0}` | The starting position. |
| `velocity` | Vec2 | `{0, 0}` | The starting velocity. |
| `radius` | number | `16` | The radius that the agent keeps clear. |
| `maxSpeed` | number | `120` | The speed limit in units per second. |
| `neighborDistance` | number | `160` | How far the agent looks for neighbors to avoid. |
| `maxNeighbors` | integer | `10` | How many of the closest neighbors the agent avoids. |
| `timeHorizon` | number | `2` | How many seconds ahead the agent avoids other agents. Larger values react earlier and move more carefully. |
| `obstacleTimeHorizon` | number | `1` | How many seconds ahead the agent avoids obstacles. |

A negative size, a value that is not finite or a time horizon that is not positive and finite raises `An agent of an avoidance needs a finite position, velocity, radius, speed and neighbor distance and positive and finite time horizons.`

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local scout = avoidance:addAgent({position = {10, 20}, radius = 8, maxSpeed = 90})
print(scout, avoidance.agentCount) -- 0 1
```

### avoidance:removeAgent(id)

Removes the agent and returns `true`, or returns `false` when it was not in the avoidance.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local scout = avoidance:addAgent()
print(avoidance:removeAgent(scout), avoidance:removeAgent(scout), avoidance.agentCount) -- true false 0
```

### avoidance:hasAgent(id)

Returns `true` when the agent is in the avoidance.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local scout = avoidance:addAgent()
print(avoidance:hasAgent(scout), avoidance:hasAgent(99)) -- true false
```

### avoidance:addObstacle(polygon)

Adds a solid polygon, in either winding, that agents steer around. A list of two points makes a wall that blocks both sides. Fewer points raise `An obstacle of an avoidance needs at least two points.`, and a point that is not finite raises `An obstacle of an avoidance needs finite points.` A polygon that ends on its first point is the same outline without that last point. Any other point equal to the next one leaves an edge without a direction and raises `An obstacle of an avoidance needs every point apart from the next one, so each of its edges has a direction.`

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local runner = avoidance:addAgent({position = {0, 0}, radius = 8})
avoidance:addObstacle({{50, -400}, {50, 400}})
avoidance:setTarget(runner, {100, 0})
for _ = 1, 30 do
    avoidance:step(1 / 30)
end
print(avoidance:position(runner).x < 50) -- true
```

### avoidance:clearObstacles()

Removes every obstacle.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
avoidance:addObstacle({{50, -400}, {50, 400}})
avoidance:clearObstacles()
```

### avoidance:position(id)

Returns the position of the agent as a `Vec2`.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local guard = avoidance:addAgent({position = {30, 40}})
print(avoidance:position(guard)) -- Vec2(30.0, 40.0)
```

### avoidance:setPosition(id, position)

Moves the agent at once, such as after a teleport.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local guard = avoidance:addAgent()
avoidance:setPosition(guard, {200, 100})
print(avoidance:position(guard).x) -- 200.0
```

### avoidance:velocity(id)

Returns the velocity that the agent took in the last step, as a `Vec2`.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local guard = avoidance:addAgent({velocity = {30, 0}})
print(avoidance:velocity(guard).x) -- 30.0
```

### avoidance:radius(id)

Returns the radius of the agent.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local guard = avoidance:addAgent({radius = 12})
print(avoidance:radius(guard)) -- 12.0
```

### avoidance:maxSpeed(id)

Returns the speed limit of the agent.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local guard = avoidance:addAgent({maxSpeed = 60})
print(avoidance:maxSpeed(guard)) -- 60.0
```

### avoidance:setPreferredVelocity(id, velocity)

Sets the velocity that the agent wants, such as the direction of a flow field times its speed. It also drops the target of the agent.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local drone = avoidance:addAgent({maxSpeed = 80})
avoidance:setTarget(drone, {300, 0})
avoidance:setPreferredVelocity(drone, {0, 40})
print(avoidance:target(drone), avoidance:preferredVelocity(drone).y) -- nil 40.0
```

### avoidance:preferredVelocity(id)

Returns the velocity that the agent wants, as a `Vec2`. It is zero while the agent has a target.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local drone = avoidance:addAgent()
avoidance:setTarget(drone, {300, 0})
print(avoidance:preferredVelocity(drone).x) -- 0.0
```

### avoidance:setTarget(id, target)

Makes the agent head for the point at full speed every step, and slow down to stop on it.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local drone = avoidance:addAgent()
avoidance:setTarget(drone, {300, 0})
print(avoidance:target(drone).x) -- 300.0
```

### avoidance:clearTarget(id)

Drops the target of the agent, which then wants to stand still.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local drone = avoidance:addAgent()
avoidance:setTarget(drone, {0, 0})
avoidance:clearTarget(drone)
print(avoidance:target(drone)) -- nil
```

### avoidance:target(id)

Returns the target of the agent as a `Vec2`, or `nil` when it has none.

```lua
local navigation2d = require('haylen.navigation2d')

local avoidance = navigation2d.newAvoidance()
local drone = avoidance:addAgent()
print(avoidance:target(drone)) -- nil
```

### avoidance:step(dt)

Picks the new velocity of every agent from the state before the step, then moves them all by `dt` seconds. A time that is not positive and finite raises `A step of an avoidance needs a positive and finite time.`

```lua
local graphics2d = require('haylen.graphics2d')
local navigation2d = require('haylen.navigation2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local avoidance = navigation2d.newAvoidance({separation = 0.2})
avoidance:addObstacle({{-60, -60}, {60, -60}, {60, 60}, {-60, 60}})
avoidance:addObstacle({{-400, 250}, {400, 250}})

local soldiers = {}
for index = 0, 99 do
    local angle = index / 100 * math.pi * 2
    local id = avoidance:addAgent({position = {math.cos(angle) * 300, math.sin(angle) * 200}, radius = 8, maxSpeed = 90})
    avoidance:setTarget(id, {-math.cos(angle) * 300, -math.sin(angle) * 200})
    soldiers[#soldiers + 1] = id
end

scene.push({
    update = function(self, dt)
        avoidance:step(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-60, -60, 120, 120}, '#FF404040')
        for _, id in ipairs(soldiers) do
            local position = avoidance:position(id)
            graphics2d.drawCircle(position.x, position.y, avoidance:radius(id), '#FF60C0FF')
        end
    end,
})
```

## Events

An [`Agent2D`](#agent2d) sends these events after the update that causes them. A walk whose way is cut off ends with `partial` set to `true` once the agent stood at its closest point for half a second. A walk to a place that other agents hold ends with `partial` set to `false` once the agent stands beside them there and came no closer for half a second.

| Event | Sent when | Fields |
| --- | --- | --- |
| `arrive` | A walk ended. | `position`, where the agent stands, and `partial`, whether that is short of its target because no way leads there. |
| `link` | The agent reached a link. | `agent`, its id in its crowd, `link`, `kind`, `from` and `to`, as in [`crowd:linkEntries`](#crowdlinkentries). |

## Errors

These messages come from the functions and methods of the module. Messages that start with `bad argument` come from Lua, which adds the position and the name of the function.

| Message | Cause |
| --- | --- |
| `The backend of the navigation mesh finds no walls.` | A call needs a [capability](#navigation2dcapabilitiesbackend) that the backend of the mesh does not offer. The end of the sentence says what the backend lacks. |
| `The 2D navigation backend "<name>" crosses no links.` | The geometry or a file asks for a capability that the backend does not offer. |
| `Unknown option "<key>".` | An options table has a key that it does not take. |
| `The option "<option>" of "<function>" is invalid: <reason>.` | An option has the wrong type or an unknown name, such as `The option "heuristic" of "findPath" is invalid: unknown value 'taxi'.`. |
| `bad argument #4 to 'estimate' (unknown value '<name>')` | The heuristic of `grid:estimate` is not one of the four names. |
| `A navigation grid needs a positive size of at most 16777216 cells.` | The size of `navigation2d.newGrid` is out of range. |
| `Cell <x>,<y> is outside the navigation grid.` | The method `grid:setWalkable`, `grid:setCost` or `grid:cost` got a cell outside the grid. |
| `A navigation cost must be finite and at least 1.` | The cost of `grid:setCost` is out of range. |
| `A search weight must be finite and at least 1.` | The `weight` of a path search is below 1 or not finite. |
| `Hexagonal grids count hex steps and take no heuristic.` | A search on a hexagonal grid got a `heuristic`. |
| `Jump point search needs a square or staggered grid.` | A search with `jumpPoint` ran on a hexagonal grid. |
| `Jump point search needs a grid where every cell costs 1.` | A search with `jumpPoint` ran on a grid with costs. |
| `Grid ray casts need a square grid.` | The method `grid:raycast` ran on another topology. |
| `A Dijkstra map source needs a finite value.` | A source of a Dijkstra map has a `value` that is not finite. |
| `The cell is outside the Dijkstra map.` | The method `map:value` got a cell outside the map. |
| `A flee map needs a finite negative coefficient.` | The coefficient of `map:flee` is not negative and finite. |
| `The cell is outside the flow field.` | A method of a `FlowField2D` got a cell outside the field. |
| `Hierarchical path finding needs a square grid.` | A hierarchical path finder was made for another topology. |
| `Hierarchical path finding needs clusters of at least 2 cells.` | The `clusterSize` is below 2. |
| `A graph point weight must be finite and at least 1.` | The weight of a graph point is out of range. |
| `Point <id> is not in the graph.` | A method of a `NavGraph2D` got an unknown id. |
| `A graph point cannot connect to itself.` | The method `graph:connect` got the same point twice. |
| `The setting "<setting>" of a navigation mesh must be <range>.` | A setting of a build is out of its range. |
| `The geometry of a navigation mesh holds no polygons, so there is nothing to build.` | A build got a geometry without polygons. |
| `A navigation mesh holds at most 65536 tiles. Build it with a larger "tileSize" or smaller "bounds".` | The bounds of a build need too many tiles. |
| `A tile of a navigation mesh holds more than 16777216 triangles. Build the mesh with a smaller "tileSize".` | One tile holds more triangles than a tile keeps. |
| `A navigation mesh holds at most 63 areas besides "none", so the area "<name>" does not fit.` | A geometry names a 64th area. |
| `The name of an area of a navigation mesh cannot be empty.` | A polygon or a link of a geometry names the area `''`. |
| `A point of the geometry of a navigation mesh must be finite and lie within 1e12 units of the origin.` | A point of the geometry is not finite or lies too far away. |
| `A polygon of the geometry of a navigation mesh needs at least three points.` | The method `geometry:addPolygon` got fewer than three points. |
| `A box of the geometry of a navigation mesh needs half extents of finite numbers above zero and a finite rotation.` | The box of `geometry:addBox` is empty or not finite. |
| `A circle of the geometry of a navigation mesh needs a radius that is a finite number above zero.` | The circle of `geometry:addCircle` has no radius. |
| `The geometry of a navigation mesh holds at most 16777216 points.` | A geometry holds too many points. |
| `The radius of a link of a navigation mesh must be a finite number above zero.` | A link of a geometry or of a mesh has a radius of zero or less. |
| `The navigation mesh has no area "<name>". Name it in the geometry that the mesh builds from.` | A filter or a link names an area that the mesh does not hold. |
| `The navigation mesh "<name>" is damaged or was not made by this version of Haylen.` | The bytes of a `.navmesh2d` file break a rule of the format. |
| `The navigation mesh holds at most <count> obstacles, the "maxObstacles" of its settings.` | A mesh holds all of its obstacles. |
| `The navigation mesh has no obstacle <id>.` | The method `mesh:setObstacle` got an id that the mesh does not hold. |
| `The radius of a circle obstacle must be a finite number above zero.` | A circle obstacle has no radius. |
| `The half extents of a box obstacle must be finite numbers above zero.` | A box obstacle is empty. |
| `A polygon obstacle needs from 3 to 256 points.` | A polygon obstacle has too few or too many points. |
| `An agent needs a component of the type "agent2d".` | The function `navigation2d.agent` got a component of another type. |
| `An agent has no event "<event>". Listen to "arrive" or "link".` | The method `agent:on` got the name of another event. |
| `The agent of the node "<path>" does not join the crowd of its mesh. <reason>` | An `agent2d` component is larger than the `maxAgentRadius` of its crowd, or the crowd is full or has no room for its filter. |
| `The agent of the node "<path>" does not take its new values. <reason>` | A property of a walking `agent2d` component went out of the range of its crowd. |
| `The property "turnSpeed" of the "agent2d" component takes a finite number of radians per second of at least zero.` | The `turnSpeed` of an agent is out of range. |
| `The property "stoppingDistance" of the "agent2d" component takes a finite number above zero.` | The `stoppingDistance` of an agent is out of range. |
| `The obstacle of the node "<path>" does not carve the navigation. <reason>` | No mesh of the world of an `obstacle2d` component takes obstacles, or a mesh holds all of its obstacles. |
| `The property "moveThreshold" of the "obstacle2d" component takes a finite number above zero.` | The `moveThreshold` of an obstacle is out of range. |
| `The points of a polygon obstacle must be finite numbers.` | A point of a polygon obstacle is not finite. |
| `The position and the rotation of an obstacle must be finite numbers.` | An obstacle stands at a point or a turn that is not finite. |
| `The area of a rebuild must touch the bounds that the navigation mesh was built for.` | The rectangle of `mesh:rebuildAsync` lies outside the mesh. |
| `The option "searchExtents" of a query of a navigation mesh must be a vector of finite numbers of at least zero.` | The `searchExtents` of a query is negative or not finite. |
| `The points of a query of a navigation mesh must be finite numbers.` | A point of a query of a mesh, such as the goal of `mesh:findPath`, is not finite. |
| `The radius of a path search must be a finite number of at least zero.` | The `radius` of a query is negative or not finite. |
| `A path search keeps at least 1 polygon and 2 points.` | The `maxPolygons` or `maxPoints` of a query is too small. |
| `The radius of a search for walls must be a finite number above zero.` | The radius of `mesh:findDistanceToWall` is zero or less. |
| `The radius of a random point around a center must be a finite number above zero.` | The radius of `mesh:findRandomPointAround` is zero or less. |
| `The cost of an area of a query filter must be a finite number of at least 1.` | A cost of `mesh:newFilter` is below 1 or not finite. |
| `The filter has no area "<name>", since the navigation mesh it was made for has none.` | The method `filter:cost` or `filter:excluded` named an area that the mesh of the filter does not hold. |
| `The navigation mesh triangulation lost a constraint.` | A build could not keep a wall in the triangles, which only extreme or broken polygons cause. |
| `The navigation mesh triangulation did not converge.` | A build could not settle the triangles around a wall, which only extreme or broken polygons cause. |
| `A crowd holds from 1 to 65535 agents.` | The `maxAgents` of `navigation2d.newCrowd` is out of range. |
| `The largest radius of the agents of a crowd must be a finite number above zero.` | The `maxAgentRadius` of a crowd is zero or less. |
| `The path budget of a crowd must be at least 1.` | The `pathBudget` of a crowd is 0. |
| `The crowd is full with its <count> agents, the "maxAgents" it was made with.` | The method `crowd:addAgent` found no free slot. |
| `The crowd has no agent <id>.` | A method of a crowd got an id that it does not hold. |
| `The radius, speeds and acceleration of an agent must be finite numbers above zero, and its ranges and separation weight finite numbers of at least zero.` | An option of `crowd:addAgent` or a property of an agent is out of range. |
| `The radius of an agent cannot pass the largest radius of the agents of its crowd.` | The `radius` of an agent passes the `maxAgentRadius` of its crowd. |
| `The position of an agent must be a point of finite numbers.` | The position of an agent of a crowd is not finite. |
| `The target of an agent must be a point of finite numbers.` | The target of an agent of a crowd is not finite. |
| `The velocity of an agent must be a vector of finite numbers.` | The velocity of an agent of a crowd is not finite. |
| `The agents of a crowd walk by at most 16 different filters at once, the one of the agents that name none included.` | The agents of a crowd walk with more than 16 different filters at the same time. |
| `No agent of the crowd walks with this filter. Name a filter that "addAgent" or "setFilter" gave the agents.` | The method `crowd:setFilter` named a filter that no agent walks with. |
| `The positions of <count> agents need <numbers> numbers, but there is room for <size>.` | The buffer of `crowd:readPositions` is too short, and the same sentence names the velocities of `crowd:readVelocities`. |
| `The targets of <count> agents need <numbers> numbers, but there are <size>.` | The buffer of `crowd:setTargets` is too short. |
| `The step of a crowd takes a finite number of seconds of at least zero.` | The time of `crowd:step` is negative or not finite. |
| `An agent of an avoidance needs a finite position, velocity, radius, speed and neighbor distance and positive and finite time horizons.` | An option of `avoidance:addAgent` is out of range. |
| `The flocking weights of an avoidance must be finite numbers.` | A weight of `navigation2d.newAvoidance` or of an `Avoidance2D` is not finite. |
| `Agent <id> is not in the avoidance.` | A method of an `Avoidance2D` got an unknown id. |
| `The positions, targets and velocities of an avoidance must be finite.` | A position, target or velocity given to an `Avoidance2D` is not finite. |
| `An obstacle of an avoidance needs at least two points.` | The polygon of `avoidance:addObstacle` has fewer than two points. |
| `An obstacle of an avoidance needs every point apart from the next one, so each of its edges has a direction.` | The polygon of `avoidance:addObstacle` repeats a point right after itself. |
| `An obstacle of an avoidance needs finite points.` | A point of `avoidance:addObstacle` is not finite. |
| `A step of an avoidance needs a positive and finite time.` | The time of `avoidance:step` is not positive and finite. |
