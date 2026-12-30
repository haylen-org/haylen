# 🎲 Procedural generation 3D

This guide shows how to build 3D content from rules instead of by hand with the module `haylen.procedural3d`: solids of any form that players dig, worlds of blocks, ground that rain wears, forests and meadows over any surface, trees that grow, buildings of tiles that fit together, cities of streets and houses, balls that melt into each other, meshes that cut and join each other, textures of noise that repeat without a seam, and the meshes that draw them. It explains how a seed makes every result repeat, how a world in regions changes while the app runs, how the results reach the renderer, the physics and the navigation, and what each generator costs. The [`haylen.procedural3d` reference](../lua-api/procedural3d.md) lists every function and option.

## What the generators give

A generator takes a few options and a seed and returns data, never something on the screen. The patterns of textures give images. Most of the others return a [`MeshData3D`](../lua-api/graphics3d.md#meshdata3d), the triangles in the memory of the app, which goes three ways:

- To the screen: `graphics3d.newMesh` puts it on the GPU, and a [render world](render-worlds.md) draws it with any [material](materials.md).
- To the physics: a [mesh shape](physics.md) of `haylen.physics3d` takes it as ground, and a convex hull makes a body that falls.
- To the navigation: the [geometry of a bake](navigation.md) takes it, so agents walk on ground that nobody modeled.

The [mesh tools](meshes.md) work on it as on any mesh. The table `graphics3d.meshTools` welds, simplifies, subdivides and makes the convex hull of a mesh and its levels of detail, so no generator repeats them.

## Seeds and repeatable results

The same options and the same seed give the same content to the bit on every platform. So a world fits in one number: players of one game send each other the seed and the edits, never the triangles, and a bug report with its seed shows the exact world again. The generators draw from the [noise](../core/math.md#noise-and-random-points) and the random numbers of `haylen.math`, which hold the same promise.

## Solids that players dig

A mesh is only a skin, so a hole in it shows its empty inside. A distance field stores the solid itself. It is a grid of samples, and each sample holds its distance to the surface in meters, below zero inside the solid. Digging is then a small sum on the samples around the hole, and the triangles follow from them.

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local rock = procedural3d.newDistanceField({width = 41, height = 41, depth = 41, spacing = 0.25, origin = {-5, -5, -5}})
rock:apply({shape = 'sphere', radius = 4, relief = {seed = 7, frequency = 0.3, amplitude = 0.6}})
rock:apply({operation = 'subtract', shape = 'capsule', radius = 0.8, height = 10})

local mesh = graphics3d.newMesh(procedural3d.surface(rock))
```

An edit is a shape and an operation. The operation `add` joins the shape to the solid, `subtract` cuts it out, `intersect` keeps only what both share and `paint` changes only colors. The shapes are a sphere, a box, a capsule, a cylinder, a torus, the half space under a plane and pure noise. Three options shape an edit further:

- The `relief` moves the surface of the shape in and out with noise, which turns a ball into a rock and a plane into hills. The noise is sampled at places of the world, so shapes side by side share one relief.
- The `blend` rounds the seam over as many meters, so a mound flows into the ground.
- The `color` paints the solid where the shape forms its surface. It is linear light, like every color of a vertex, so `m.color('#FF7BC74D'):linear()` turns a color that a person picked into it.

The spacing decides the detail. A part thinner than about one spacing disappears between the samples, so pick a spacing of half of the smallest thing that the game shows. The `band` is the farthest distance that a sample keeps. It bounds the samples that an edit touches, so an edit costs what its shape is large, whatever the size of the field, and a `blend` never goes past it.

A shape that a formula describes needs no edits. The method `field:fill` asks a function for the distance of every sample, and `field:setValues` takes them all from a float buffer, such as one that a file or a compute program filled.

A game that saves a solid keeps the distances of `field:values` and the paint of `field:colors`, and gives them back with `field:setValues` and `field:setColors`. Both are [float buffers](../lua-api/collections.md#floatbuffer), which every function that takes bytes writes as they are.

A model becomes a solid too. The option `mesh` takes the [`MeshBvh3D`](spatial.md) of a closed mesh, and the method `field:addMesh` joins one to a solid that exists, so a player digs into a statue that an artist made, and [particles](particles.md#distance-fields) bounce off it. The mesh must be closed, since a mesh with holes has no inside.

## From the solid to triangles

The function `procedural3d.surface` builds the triangles of the surface with smooth normals. It has two methods:

| Method | What it gives | Use it for |
| --- | --- | --- |
| `surfaceNets` | One vertex in each cell that the surface crosses, so even triangles with soft edges. | Ground, rocks, caves and everything organic. This is the default. |
| `marchingCubes` | Vertices on the lines between the samples, exactly where the distance is zero. | Solids whose flat sides and thin parts must keep their place, such as measured data. |

The option `level` moves the surface out or in by some meters without touching the field, such as a shell of snow around a rock.

A solid that reaches the edge of its field stays open there, because the field does not know what lies past it. Intersect the solid with a box inside the field to close it.

## Worlds in regions

One mesh for a whole world would build again with every stroke of a shovel. Cut the field into regions, keep one mesh for each, and build again only the regions that an edit touched. The meshes of neighboring regions share the vertices and the normals of their seam, so nobody sees where one ends.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local Digging = {side = 4}

-- Builds the meshes of the regions that the box touches.
function Digging.build(world, field, pieces, box)
    for index = 0, 7 do
        local low = field.origin + m.vec3(index % 2, index // 2 % 2, index // 4) * Digging.side
        local region = m.box3d(low, low + m.vec3(Digging.side, Digging.side, Digging.side))
        if region:intersects(box) then
            if pieces[index] then
                world:remove(pieces[index])
            end
            local mesh = procedural3d.surface(field, {region = region})
            pieces[index] = mesh and world:add({mesh = graphics3d.newMesh(mesh)})
        end
    end
end

-- Digs where the ray of the pointer meets the solid.
function Digging.dig(world, field, pieces, ray)
    local hit = field:raycast(ray)
    local changed = hit and field:apply({operation = 'subtract', shape = 'sphere', center = hit.point, radius = 0.6, blend = 0.2})
    if changed then
        Digging.build(world, field, pieces, changed)
    end
end
```

The method `field:apply` returns the box around the cells whose surface may have changed, or `nil` when the edit changed nothing. A region without a surface, such as one in the air or deep in the ground, gives `nil` instead of a mesh.

The function `procedural3d.surfaceAsync` builds the triangles on the worker threads. It copies the samples of its region first, so the game goes on digging while the mesh builds, and the new mesh takes the place of the old one when it arrives.

### Worlds larger than one field

A world larger than one field holds takes several fields side by side. The surface at the plane where two of them meet reads the samples on both sides of it, for its triangles and for its normals. So each field goes on for one cell past every plane where it meets another one, which makes the two overlap by two cells, and builds only its own side of the plane with the option `region`. This holds for both methods. Without the overlap, `surfaceNets` leaves a gap along the plane, and `marchingCubes` shows a line in the light.

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local Fields = {side = 8, spacing = 0.25}

-- Makes the field of a square of the world with one more cell on each side, and the region that it builds.
function Fields.new(column, row)
    local samples = Fields.side // Fields.spacing + 3
    local low = m.vec3(column * Fields.side, -4, row * Fields.side)
    local origin = low - m.vec3(Fields.spacing, 0, Fields.spacing)
    local field = procedural3d.newDistanceField({width = samples, height = 33, depth = samples, spacing = Fields.spacing, origin = origin})
    return {field = field, region = m.box3d(low, low + m.vec3(Fields.side, 8, Fields.side))}
end

-- Applies the edit to every field, and builds again the ones that it changed.
function Fields.apply(fields, edit)
    for _, part in ipairs(fields) do
        if part.field:apply(edit) then
            part.mesh = procedural3d.surface(part.field, {region = part.region})
        end
    end
end
```

Two rules keep the seam closed:

- An edit near a plane goes to both fields, so the samples that they share stay equal. A field that the edit does not reach returns `nil` at once, so a game gives every edit to all the fields around it.
- The shared samples lie at the same places to the bit. That holds when a float holds the spacing and the origins exactly, such as a spacing of `0.25` with origins that are multiples of it. A spacing of `0.1` rounds the places of each field in its own way, which can part two vertices of the seam by a hair.

## Worlds of blocks

A voxel volume is a world of blocks. Each voxel is a small cube that holds the number of its block, and zero is air. The volume keeps its voxels in chunks, cubes of 16 voxels on each side unless the option `chunkSize` says otherwise, and only chunks with a block take memory. So a world grows in every direction, also below zero.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local Blocks = {stone = 1, dirt = 2, grass = 3, ore = 4, side = 64}

-- What each block looks like. The materials count in the list that the instance of a mesh takes.
Blocks.looks = {kinds = {{material = 1}, {material = 2}, {top = 3, side = 4, bottom = 2}, {material = 5}}}

-- Makes the ground from noise, then digs caves out of it and puts ore in the stone.
function Blocks.newWorld(seed)
    local side = Blocks.side
    local world = procedural3d.newVoxelVolume()
    local heights = m.noise2d(seed):sampleGrid({columns = side, rows = side, step = 1 / 40})
    for index = 1, #heights do
        heights[index] = 24 + heights[index] * 10
    end
    world:fillGround({width = side, depth = side, heights = heights, layers = {
        {block = Blocks.grass}, {block = Blocks.dirt, thickness = 3}, {block = Blocks.stone},
    }})
    local low, high = m.vec3(0, 1, 0), m.vec3(side - 1, 40, side - 1)
    world:fillVeins({low = low, high = high, block = 0, level = 0.45, seed = seed + 1, frequency = 0.06})
    world:fillVeins({low = low, high = high, block = Blocks.ore, replaces = Blocks.stone, level = 0.6, seed = seed + 2, frequency = 0.15})
    return world
end

-- Builds the meshes of the chunks that changed since the last call.
function Blocks.build(world, renderWorld, pieces, materials)
    for _, chunk in ipairs(world:takeChanges()) do
        local key = string.format('%d:%d:%d', chunk.x, chunk.y, chunk.z)
        if pieces[key] then
            renderWorld:remove(pieces[key])
        end
        local mesh = procedural3d.voxelMesh(world, chunk, Blocks.looks)
        pieces[key] = mesh and renderWorld:add({mesh = graphics3d.newMesh(mesh), materials = materials})
    end
end
```

A world that grows while the game runs fills in the background with `world:fillGroundAsync` and `world:fillVeinsAsync`, whose promises resolve once the blocks are in the world. The player goes on building meanwhile, and a voxel that the player changed keeps its block.

Voxels and chunks are vectors of whole numbers. A ray finds the block that a player points at, and the voxel plus the `normal` of the face is the free voxel in front of it, where a new block goes:

```lua
local Hands = {}

function Hands.dig(world, ray)
    local hit = world:raycast(ray)
    if hit then
        world:setBlock(hit.cell, 0)
    end
end

function Hands.place(world, ray, block)
    local hit = world:raycast(ray)
    if hit then
        world:setBlock(hit.cell + hit.normal, block)
    end
end
```

### Meshes with few triangles

The function `procedural3d.voxelMesh` draws only the faces that a player can see, and joins equal faces side by side into one large rectangle. A flat field of 16 by 16 blocks takes two triangles instead of 512. A block at the side of a chunk hides the faces of the next chunk too, so nothing hidden is drawn between two chunks, and `world:takeChanges` lists both chunks when such a block changes.

The texture coordinates count voxels, so a texture that repeats shows once on every block, whatever the size of the rectangle. Blocks that need pictures of their own take a material each, or one material whose texture is an array.

Corners where blocks meet get darker, which gives the world depth without any light. The option `occlusion` sets how dark, and the shade travels in the vertex colors, so it needs no texture and no extra pass. A block with `transparent` set, such as water or glass, lets the blocks behind it show and hides only the faces between two blocks of its own kind.

Joined rectangles of different sizes meet along their sides, where a hair of the background can show through on some GPUs at far distances. The option `merge = false` draws one square for each face, which closes the hair and costs more triangles.

### Saving and sending a world

A world made from a seed needs only the seed and the chunks that a player changed. The method `world:chunkBlocks` returns the blocks of a chunk as bytes, which are the same on every platform, and `world:setChunkBlocks` takes them back.

## Ground that rain and slides wear

Noise gives hills without a history: every slope is as smooth as the next, and no valley leads anywhere. The function `procedural3d.erode` wears a grid of heights the way nature does:

- The `rain` sends drops down the slopes. Each one takes ground where it runs fast and leaves it where it slows down, which cuts gullies into the slopes and fills the hollows.
- The `slides` let ground fall where it stands steeper than its angle of rest, which turns cliffs into slopes of rubble.

```lua
local async = require('async')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')
local terrain3d = require('haylen.terrain3d')

async.spawn(function()
    local side = 257
    local heights = m.noise2d(11):sampleGridAsync({columns = side, rows = side, step = 1 / 90, octaves = 6}):await()
    for index = 1, #heights do
        heights[index] = 40 + heights[index] * 35
    end
    local ground = procedural3d.erodeAsync({
        heights = heights, width = side, depth = side, spacing = 2,
        rain = {seed = 11, drops = 120000},
        slides = {passes = 10, restAngle = math.rad(38)},
    }):await()
    local terrain = terrain3d.newTerrain({resolution = side, size = (side - 1) * 2, height = 80})
    terrain:setHeights(ground.heights)
end)
```

The number of `drops` decides how old the ground looks. Between one and three drops for each height suit most ground. The result also tells how many meters each height lost and gained, in `worn` and `settled`. They make good masks for the [paint layers](terrain.md) of a terrain: bare rock where the ground is worn, and sand or grass where it settled.

A drop never changes the outermost heights of the grid, so two grids that share a side still meet there after both were worn.

## Forests, stones and grass

The function `procedural3d.scatter` spreads things over the heights of a ground or over any mesh, such as a planet or a cave. It counts by the area of the surface, so a hill made of few large triangles carries as much as one made of many small ones. Each thing gets a turn, a scale and a type, and the result comes as batches, which a render world draws with one call each.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

local Forest = {}

-- Plants trees by height on the worn ground of a terrain and draws each kind in each region as one batch.
function Forest.plant(renderWorld, terrain, side, spacing, kinds)
    async.spawn(function()
        local half = (side - 1) * spacing / 2
        local batches = procedural3d.scatterAsync({
            ground = {heights = terrain:heights(), width = side, depth = side, spacing = spacing, origin = {-half, 0, -half}},
            method = 'poisson', spacing = 3, maxSpacing = 12, densityMap = {seed = 5, frequency = 0.02},
            layers = {{max = 25, weights = {3, 1}}, {min = 25, max = 45, weights = {0, 0, 1}}},
            maxSlope = math.rad(35), minScale = 0.8, maxScale = 1.3, regionSize = 64, seed = 5,
        }):await()
        for _, batch in ipairs(batches) do
            local kind = kinds[batch.type]
            renderWorld:setBatch(renderWorld:add({mesh = kind.mesh, materials = kind.materials}), batch.copies)
        end
    end)
end
```

- The method `'poisson'` keeps trunks apart and leaves no large gap, as a forest grows. The method `'random'` is faster and suits grass and gravel.
- The `densityMap` makes groves and clearings, the `mask` follows what a player or an artist painted, and `exclude` keeps houses and roads free.
- The `layers` give each height its own kinds: broad trees in the valley, pines above them and nothing on the peak.
- The option `regionSize` splits the batches, so the renderer skips the regions out of sight. Regions of 32 to 128 meters suit most worlds.

Grass that grows around the camera and never reaches the memory of the app as a list is the work of the [terrain](terrain.md), which scatters its own instances while the camera moves.

## Trees that grow

A scatter places trees, and these generators grow them. A tree is first its wood: a `TreeSkeleton3D` of points joined to the point they grew from, each with the radius of the wood there. The method `mesh` then wraps the wood in bark and gives it leaves. The two steps stay apart, so one skeleton gives the tree up close, the same tree with fewer triangles from far away and the shapes of its body.

The function `procedural3d.spaceColonization` grows a tree into the room of its crown. Points of light fill the crown, and every tip grows toward the points near it. A point goes out once wood came near, so the branches spread evenly and never bunch up. The box and the shape of the crown decide what stands there: a wide ellipsoid gives a broad tree, and a tall cone gives a fir.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local Tree = {}

-- Grows a tree on the worker threads, with a lighter mesh of the same wood for the distance.
function Tree.grow(world, bark, leaf, place, seed)
    async.spawn(function()
        local skeleton = procedural3d.spaceColonizationAsync({
            crown = m.box3d({-2, 1.5, -2}, {2, 6, 2}), pointCount = 1500, segmentLength = 0.15, seed = seed,
        }):await()
        local near = skeleton:meshAsync({sides = 10, leaves = {size = {0.12, 0.18}, cards = 2}, seed = seed}):await()
        local far = skeleton:meshAsync({sides = 4, minRadius = 0.02, leaves = {size = {0.4, 0.5}, spacing = 0.4, maxRadius = 0.05}, seed = seed}):await()

        local group = world:addLodGroup({screenSizes = {0.3}})
        for level, data in ipairs({near, far}) do
            world:add({mesh = graphics3d.newMesh(data), materials = {bark, leaf}, transform = m.compose(place), lodGroup = group, lodGroupLevel = level - 1})
        end
    end)
end
```

The first material takes the bark and the second one the leaves. The coordinates of the bark run along the wood and around it in meters, so a picture that repeats keeps its size on the trunk and on the twigs. A leaf is a flat card with its stem at the bottom of its picture, and its normals lean out of the crown, so thousands of cards take the light as one soft volume.

Plants that repeat themselves, such as ferns, bushes and young trees, come from rules. An L-system rewrites a text a few times, and a pen draws the last one: `F` grows wood, the signs turn the pen, the brackets hold a branch and `L` places a leaf. Rules with a `weight` take turns at random, so every seed gives another plant of one kind:

```lua
local procedural3d = require('haylen.procedural3d')

local bush = procedural3d.lSystem({
    axiom = 'X', rounds = 5, angle = math.rad(25), step = 0.025, lengthScale = 0.95, angleVariation = 0.15,
    rules = {X = {{text = 'F[+XL]F[-XL]/X', weight = 2}, {text = 'F[&XL]/[^XL]X'}}, F = 'FF'},
    seed = 12,
})
local data = bush:mesh({leaves = {size = {0.05, 0.08}, maxRadius = 0}})
```

Leaves stand on all wood that is thinner than their `maxRadius` and wherever a rule placed one, so a `maxRadius` of 0 leaves only those of the rules. A mesh with a `minRadius` leaves out the thin wood together with the leaves along it, while the leaves of rules stay. So keep `minRadius` below `maxRadius`, or a tree that grew into its crown stands bare.

- **Wind.** Draw the bark and the leaves with the [foliage surface](surfaces.md#foliage-and-wind) and give both materials the same `foliage_bend`, whose first number is about the height of the tree. The bend depends on the height alone, so the leaves stay on their twigs, and the trunk stands almost still at the ground.
- **Forests.** Grow a few trees from a few seeds and draw each one in a [batch](surfaces.md#batches) at the places of a [scatter](#forests-stones-and-grass), which turns and scales every copy. The far trees become [impostors baked while the app runs](surfaces.md#impostors-baked-while-the-app-runs), two triangles each, without a file.
- **Bodies.** The method `skeleton:segments({minRadius = 0.05})` lists the thick pieces of the wood. Each one becomes a capsule of a [compound shape](../lua-api/physics3d.md#physics3dnewcompoundchildren-options), while twigs and leaves let a player through:

```lua
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local capsules = {}
for _, piece in ipairs(skeleton:segments({minRadius = 0.05})) do
    local along = piece.to - piece.from
    local shape = physics3d.newCapsule(along:length() + 2 * piece.toRadius, piece.toRadius)
    capsules[#capsules + 1] = {shape = shape, position = (piece.from + piece.to) * 0.5, rotation = m.rotationBetween(m.up(), along)}
end
world:addBody({type = 'static', shape = physics3d.newCompound(capsules)})
```

## Buildings of tiles that fit together

An artist models a few pieces: a room, a stair, a straight road and a corner. Wave Function Collapse puts them together so that every piece fits its neighbors, and each seed gives another building or another town. The rules are names on the six sides of a piece. Two sides fit when they carry the same name, or when `connections` pairs their names. A name in `oneSided` fits only through such a pair, so the upper end of a stair meets a wall and never another stair.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local Town = {
    -- Tile 0 is a meadow, tile 1 a straight road along x and tile 2 a corner from the right to the back.
    tiles = {
        {weight = 4, sides = {right = 'grass', back = 'grass', left = 'grass', forward = 'grass', up = 'sky', down = 'ground'}},
        {turns = 2, sides = {right = 'road', back = 'grass', left = 'road', forward = 'grass', up = 'sky', down = 'ground'}},
        {turns = 4, sides = {right = 'road', back = 'road', left = 'grass', forward = 'grass', up = 'sky', down = 'ground'}},
    },
}

-- Fills a town and draws each kind of piece as one batch.
function Town.build(renderWorld, meshes, materials, seed)
    async.spawn(function()
        local town = procedural3d.waveFunctionCollapseAsync({
            tiles = Town.tiles, width = 24, height = 1, depth = 24, seed = seed,
            border = {right = 'grass', left = 'grass', back = 'grass', forward = 'grass'},
        }):await()
        for tile, mesh in ipairs(town and meshes or {}) do
            local copies = town:matrices(tile - 1, {cellSize = {4, 3, 4}})
            if #copies > 0 then
                renderWorld:setBatch(renderWorld:add({mesh = mesh, materials = materials}), copies)
            end
        end
    end)
end
```

Four things help to get good results:

- The option `turns` says in how many quarter turns a piece appears, so one model of a corner gives all four. The method `grid:tileAt` returns the turns of a cell, and `grid:matrices` turns the models. A level that people walk through or change takes the grid with [`map:setTiles`](../lua-api/terrain3d.md#mapsettilesgrid-corner) of a [tile map](tile-maps.md), which also collides and feeds the paths.
- The option `border` says what lies outside the box. The town above never cuts a road at its edge, and a building sets `down = 'ground'`, so nothing hangs in the air.
- The option `fixed` keeps the cells that the game decides, such as the gate of the town or the room of the boss, and the rest grows around them.
- The option `weight` says how often a piece appears.

A set of pieces can run into a corner where nothing fits. The generator then starts over, up to `attempts` times, and returns `nil` when none worked. A set that fails often needs one more piece for the case that is missing, such as a dead end for a road.

Names suit a set that an artist makes with rules in mind. The option `sample` suits a set that already has an example: paint a small [`TileGrid3D`](../lua-api/procedural3d.md#tilegrid3d), and the generator learns which pieces touch and how often each one appears. With `turned`, it also learns the sample as it looks from the other three sides.

## Cities of streets, lots and buildings

A city comes in two steps that also work alone. The function `procedural3d.cityLayout` plans the ground, and `procedural3d.buildingMesh` raises one building over a floor plan. Between the two the app decides what stands on each lot, so one plan gives a quiet suburb, a downtown of towers or a district with a park in it.

The plan starts from the convex outline of the city. Streets cut it into blocks, a sidewalk runs around each block, and the yard inside the sidewalk splits into lots. The first cuts are avenues, which are wider. The front of every lot lies on the sidewalk, so every house has a way to its door. An `irregularity` of 0 draws a strict grid, and a higher one bends the streets like those of an old town.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local District = {}

-- Puts a district into the world: the ground with materials for streets, sidewalks and yards, and a building on every lot with materials for walls, windows and roof.
function District.build(world, ground, facade, seed)
    local random = m.random(seed)
    local city = procedural3d.cityLayout({outline = {{-200, -150}, {220, -180}, {260, 140}, {-180, 170}}, irregularity = 0.4, random = random})
    world:add({mesh = graphics3d.newMesh(city:groundMesh({curb = 0.15})), materials = ground})

    local pool = graphics3d.newMeshPool({attributes = {'position', 'normal', 'uv0'}})
    for _, lot in ipairs(city:lots()) do
        local plan = m.polygon.offset(lot.outline, -2, {join = 'miter'})
        if #plan > 0 then
            local data = procedural3d.buildingMesh(plan, {
                floors = random:integer(2, 6), groundFloorHeight = 4, windows = {},
                roof = {shape = random:chance(0.5) and 'hip' or 'flat'},
            })
            world:add({mesh = graphics3d.newMesh(data, {pool = pool}), materials = facade, transform = m.compose({0, 0.15, 0})})
        end
    end
    return city
end
```

The polygon tools of `haylen.math` shape the plan of a building. Here `m.polygon.offset` keeps a garden of 2 meters around it. A plan may turn corners, and an outline inside another one is a courtyard. A roof that slopes needs a convex plan, so a building with corners takes a flat roof, or one building for each of its wings.

- **Walls.** Each wall takes as many windows as fit between its margins, on every floor. The coordinates of the walls and the roof count meters, so a picture of bricks keeps its size on every building, and the picture of a window covers each window once.
- **Distance.** A building without `windows` has a few plain walls. Use it as the far level of a [group of levels](../lua-api/graphics3d.md#worldaddlodgroupoptions), with a picture of windows on its walls.
- **Many buildings.** The [mesh pool](meshes.md#many-different-meshes) of the example lets the renderer draw the buildings that share their materials together.
- **Roads.** The list of `city:streets()` gives the middle line and the width of every street, such as for cars, lamps and names. The front of a lot is one side of its outline, where a door, a sign or a path belongs.
- **Larger cities.** The outline of a city counts as the side of a street, so districts whose outlines lie side by side join along a sidewalk. Leave the width of a street between them for a road.

## Balls that melt

Slime, lava, drops of water and soft monsters have no fixed form. Metaballs draw them as balls that pull at each other: a ball alone is a sphere, two balls that come near grow a bridge, and then they become one body. The engine walks through a grid of small cells and puts triangles where the pull of the balls reaches the surface.

The function `procedural3d.newMetaballMesh` makes a mesh for balls that move. Give it a box that holds them, and call `update` in each frame that moves them:

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local Lava = {}

function Lava.load(scene, world)
    scene.lava = procedural3d.newMetaballMesh({box = m.box3d({-2, 0, -2}, {2, 5, 2}), spacing = 0.08})
    local material = graphics3d.newMaterial({baseColor = '#FFFFFFFF', roughness = 0.25})
    world:add({mesh = scene.lava.mesh, materials = {material}})
    scene.time = 0
end

function Lava.update(scene, dt)
    scene.time = scene.time + dt
    local balls = {{position = {0, 0.4, 0}, radius = 1, color = m.color(1, 0.1, 0.01)}}
    for blob = 1, 5 do
        local height = 2.4 + 2 * math.sin(scene.time * 0.5 + blob * 1.3)
        balls[blob + 1] = {position = {math.sin(blob * 2) * 0.5, height, math.cos(blob * 2) * 0.5}, radius = 0.35, color = m.color(1, 0.6, 0.01)}
    end

    scene.lava:update(balls)
end
```

The colors of the balls blend where they melt, and a material multiplies its own color by them. A ball with a `strength` below 0 carves the others instead, such as a bubble that opens in slime.

A device with compute programs builds the surface on the GPU, so nothing but the balls travels there. Until those programs compiled, and on every other device, such as a browser with WebGL2, the worker threads build the same surface and upload it. The property `computed` tells whether the device has the programs. The mesh has room for `maxTriangles`, and triangles past it stay out, so raise it when parts of the surface are missing. The log says so once. Give each surface one instance of its own, since several copies of one mesh in a batch or a run draw the whole room of the mesh for each copy.

A shape that never moves needs no such mesh. The function `procedural3d.metaballs` returns its triangles once, for a mesh, a collision shape or a file. Those triangles are the same to the bit on every platform, while the ones of the GPU are only for the screen.

## Cutting and joining meshes

A level needs a window in a wall, a tunnel through a cliff or a column that grows out of the floor without a seam. A boolean makes them from meshes that already exist. The function `procedural3d.combine` joins two closed meshes with `'union'`, cuts one out of the other with `'subtract'` or keeps what both share with `'intersect'`.

Few apps cut meshes while they run, so the code lives in the optional plugin `haylen.procedural3d.manifold`, which is off by default. An app that needs it adds it in `haylen.json`:

```json
{
    "engine": {
        "add": ["haylen.procedural3d.manifold"]
    }
}
```

The call then works with the primitives, the surfaces of the generators and the closed meshes of a model:

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local House = {}

-- Cuts the openings into a wall one after the other, and gives their inner faces the second material.
function House.wall(size, openings, done)
    async.spawn(function()
        local wall = graphics3d.primitives.box({size = size})
        for _, opening in ipairs(openings) do
            local hole = graphics3d.primitives.box({size = {opening.width, opening.height, size[3] * 2}})
            wall = procedural3d.combineAsync(wall, hole, {operation = 'subtract', transform = m.compose({opening.x, opening.y, 0}), material = 2}):await()
        end

        done(graphics3d.newMesh(wall))
    end)
end
```

Each face of the result keeps the attributes of the triangle that it comes from, so the wall keeps its texture and its hard edges around the hole. The faces that the cut makes come from the second mesh. The option `material` gives them a slot of their own, such as raw brick inside a painted wall.

A boolean needs to know what is inside, so both meshes must be closed. An open mesh raises an error that says how many edges are open and where one of them is. The engine never closes a hole by itself, because it cannot know what the artist meant. A plane becomes a box with a small thickness, and a model with separate vertices at its seams counts as closed as long as the positions meet.

A boolean and a [distance field](#solids-that-players-dig) both cut holes, and each suits another job:

| Content | What suits it |
| --- | --- |
| Walls, doors, machines and other shapes with sharp edges, cut a few times | A boolean. It keeps the edges and the texture coordinates, and flat faces stay a few triangles. |
| Ground that players dig all the time | A distance field. Each edit costs the same however many came before, while every boolean adds triangles that the next one has to cut. |

### Shapes that never change

A wall whose door never moves needs no plugin in the app. Put the wall and the door into one glTF file as two nodes, and combine them on the machine that builds:

```sh
haylen app bake boolean my-game --model models/house.glb --node Wall --with Door --operation subtract --output models/house-open.glb
```

The node `Wall` takes the result, and the node `Door` no longer shows a mesh. Without `--output`, the command writes the model itself, so keep the source of a model that you want to change later. The command runs once for each pair of nodes, and the [reference of the command](../reference/commands.md#app-bake-boolean) lists what it refuses.

## Textures of noise

Most surfaces of nature look like noise with a few rules: stone, rust, bark, sand, marble or clouds. The function `procedural3d.texturePattern` paints such a pattern as one number for each texel, and the pattern then gives every image of the surface. The colors, the roughness and the normals come from the same numbers, so a groove that shows in the color is also a groove in the light.

A pattern is a list of layers, each blended over the ones before it. The `frequency` of a layer counts its features across the texture in whole numbers, so the left side meets the right one and the top meets the bottom without a seam, however often a floor repeats the texture.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local Stone = {}

-- Paints the three textures of a floor of stone on the worker threads.
function Stone.paint(seed)
    local pattern = procedural3d.texturePatternAsync({
        width = 512, height = 512, seed = seed,
        layers = {
            {kind = 'edges', frequency = 6, warp = 0.4},
            {kind = 'fractal', frequency = 8, amount = 0.5, blend = 'multiply'},
        },
    }):await()
    local colors = pattern:imageAsync({stops = {{0, '#FF2B2622'}, {0.3, '#FF7A7065'}, {1, '#FFB9AE9E'}}}):await()
    local roughness = pattern:imageAsync({colors = {'#FF00FF00', '#FF009900'}}):await()
    local normals = pattern:normalMapAsync({relief = 0.04}):await()

    local data = {filter = 'linear', wrap = 'repeat', colorSpace = 'linear'}
    return graphics3d.newMaterial({
        baseColorTexture = graphics.newTexture(colors, {filter = 'linear', wrap = 'repeat'}),
        metallicRoughnessTexture = graphics.newTexture(roughness, data),
        normalTexture = graphics.newTexture(normals, data),
    })
end

async.spawn(function()
    Stone.material = Stone.paint(7)
end)
```

Each `kind` of a layer gives another look:

| Kind | What it draws | Use it for |
| --- | --- | --- |
| `noise` | Soft spots of one size. | Large stains and slow changes of a color. |
| `fractal` | Noise with finer and finer detail. | Clouds, dirt and most uneven surfaces. |
| `billow` | Round lumps with sharp folds between them. | Smoke and worn rock. |
| `ridged` | Sharp bright lines, as the crests of mountains. | Veins, lightning and cracks. |
| `cells` | Flat patches, each with a number of its own. | Tiles, camouflage and scales. |
| `distance` | Dark points that brighten away from their middle. | Bubbles, pores and light on the floor of a pool. |
| `edges` | Dark lines between bright stones. | Cobbles, dry mud and leather. |

The `warp` of a layer bends it into swirls, which turns straight cells into river stones and lines into marble. A texture with a `depth` above 1 is a volume, such as the density of a cloud, which `pattern:pixels` hands to a [volume texture](../lua-api/graphics.md#kinds-of-textures). An app with numbers of its own, such as the heights that a rain wore, gives them to `procedural3d.newTexturePattern` and gets the same images from them.

A plain blend between colors needs no pattern, because [`image:fillGradient`](../lua-api/graphics.md#gradients) draws linear, radial and conic gradients. A pattern that moves in every frame belongs in a shader, where the [library `haylen/noise.glsl`](../graphics/shaders.md#noise-in-shaders) computes the same noises.

## Costs

| Work | What it costs |
| --- | --- |
| A distance field | 4 bytes for each sample, and 16 more once an edit paints it. |
| An edit | The samples of the box of its shape grown by the band. A relief adds its noise, one octave at a time. |
| A surface | Every cell of its region, and memory only for the triangles. |

Use `spacing` first when a distance field is too slow, because half of the spacing means eight times the samples. Then make the regions smaller, which makes each edit cheaper and the count of draws higher. Between 16 and 32 cells along each side suit most games.

The generators have their own costs. The times are those of a desktop processor, and a phone takes several times longer:

| Work | What it costs |
| --- | --- |
| A voxel volume | 2 bytes for each voxel of a chunk with a block, so 8 KB for a chunk of 16. |
| Caves and veins of ore | One noise for each voxel of the box, so a world of 256 by 60 by 256 voxels belongs in `fillVeinsAsync`. The frame that takes the result only moves the chunks that changed. |
| The mesh of a chunk | Its voxels, and triangles only for the outside of the world. |
| Rain | The drops times their steps, whatever the size of the grid, in one job, and more for a wide `radius`. A million drops of 32 steps took about 2 seconds on an Apple silicon Mac, and one call takes twice as many. |
| Slides | The heights of the grid times the passes. 20 passes over 1024 by 1024 heights took about 0.15 seconds. |
| A scatter | The draws, which are the things for `'random'` and the area over the square of the `spacing` times the `attempts` for `'poisson'`. Each thing takes 64 bytes. |
| A tree in its crown | The points of the crown times the wood near each one. A crown of 600 points took 1.5 milliseconds on an Apple silicon Mac, and one of 3000 points took 21. |
| An L-system | The length of its last text, which grows with every round as a power. |
| The mesh of a tree | The nodes of the wood times the sides, and 4 vertices for each card of a leaf. |
| A city | The blocks and the lots, whatever the size of the outline. About 500 lots took 1 millisecond on an Apple silicon Mac, and 150000 took about a second. |
| A building | The windows, each 20 vertices with its glass and the sides of its hole, and a few more in the wall around it. 500 buildings of 2 to 9 floors took about 0.5 seconds together. |
| Metaballs | The cells that the balls reach times the balls near each one, on the GPU and on the worker threads alike, so many balls that each fill the whole box cost the most. Without compute programs, on the 16 threads of an Apple silicon Mac that ran other work too, 16 balls in 64000 cells took 2 milliseconds, and 64 balls in 512000 cells took 16. |
| A boolean | The triangles of both meshes. Two meshes of 1000 triangles took 5 milliseconds on an Apple silicon Mac, and two of 16000 took 49. |
| A pattern of a texture | The texels times the layers and their octaves, on all worker threads. A fractal layer of 6 octaves over 1024 by 1024 texels took about 0.1 seconds on an Apple silicon Mac. |
| Wave Function Collapse | The cells times the tiles with their turns, and again for each start over. It also needs 25 bytes for each cell and tile. |

## From C++

The classes live in `haylen/3d/procedural/`: `DistanceField3D` with its edits, `SurfaceExtraction3D`, `VoxelVolume3D`, `VoxelMesher3D`, `Erosion3D`, `SurfaceScatter3D`, `TreeSkeleton3D` with the `LSystem3D` and the `SpaceColonization3D` that grow it and the `TreeMesher3D` that wraps it, `TileGrid3D`, `WaveFunctionCollapse3D`, `CityLayout3D`, `BuildingMesher3D`, `Metaballs3D`, `TexturePattern3D`, which gives images, and `Geometry3D`, the plain triangles that the generators of meshes return, which know nothing of the renderer. The function `graphics3d::MeshData3D::fromGeometry` turns them into the data of a mesh.

```cpp
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"

using haylen::procedural3d::DistanceField3D;
using haylen::procedural3d::SurfaceExtraction3D;

DistanceField3D rock({.width = 41, .height = 41, .depth = 41, .origin = {-5.0F, -5.0F, -5.0F}});
rock.apply({.shape = {.radius = 4.0F}});
const auto mesh = haylen::graphics3d::MeshData3D::fromGeometry(SurfaceExtraction3D::extract(rock, {}));
```

The class `graphics3d::MetaballMesh3D` keeps the surface of a `Metaballs3D` in a mesh on the GPU, as `procedural3d.newMetaballMesh` does.

The class `graphics3d::MeshBooleans3D` combines meshes through a boolean of the registry `haylen.procedural3d.Booleans3D`. The function `combine` takes the one that the engine picks:

<!-- example
void example(haylen::core::Engine& engine, const haylen::graphics3d::MeshData3D& wall, const haylen::graphics3d::MeshData3D& door)
-->
```cpp
#include "haylen/3d/graphics/MeshBooleans3D.hpp"
#include "haylen/3d/procedural/Booleans3DClient.hpp"
#include "haylen/core/Engine.hpp"

using haylen::graphics3d::MeshBooleans3D;

const auto boolean = engine.getClient<haylen::procedural3d::Booleans3DClient>().getLatest();
const auto open = MeshBooleans3D::combine(wall, door, {.operation = MeshBooleans3D::Operation::Subtract, .material = 1}, boolean);
```

### Booleans from plugins

A plugin that brings a boolean of its own implements the interface `Boolean3D` of the plugin contract and adds it to the registry `haylen.procedural3d.Booleans3D` under an owner. The one added last answers, and the one before it answers again once it leaves. The app then needs no `haylen.procedural3d.manifold`. The boolean takes the points and the corners of two closed solids and writes the points and the faces of the result, each face with the number of the triangle that it comes from. The engine checks both meshes before the call and carries over the attributes and the materials after it, so a plugin only cuts triangles. It runs on worker threads, as the [reference of the contract](../reference/contract.md) says.

### Generators from plugins

A plugin of any language makes worlds through the service `haylen.procedural3d.Generators3D` of the plugin contract, such as a level tool or a language runtime. Its calls take plain lists and give plain lists back. Three of them work on grids:

- The call `erode` wears a grid of heights, as [rain and slides](#ground-that-rain-and-slides-wear) describe. A count of 0 drops or 0 passes leaves a step out.
- The call `collapseTiles` fills a box with [tiles that fit together](#buildings-of-tiles-that-fit-together), by the names on their sides, by a sample or by single pairs.
- The call `fillBlocks` turns heights into a box of [blocks](#worlds-of-blocks), with the layers of the ground and the veins of ore or caves in it. Boxes next to each other continue one world, since each one names its place in it.

The others make buildings, cities, trees and solids:

- The call `meshBuilding` raises a [building](#cities-of-streets-lots-and-buildings) over the outlines of its plan. A window size of 0 by 0 leaves the walls plain.
- The call `planCity` cuts the land of a [city](#cities-of-streets-lots-and-buildings) into streets, blocks and lots, and builds its ground too when `ground` is set.
- The calls `growPlant` and `growTree` grow the wood of a [tree or a plant](#trees-that-grow), the first one from rules and the second one into the room of a crown. The call `meshTree` gives that wood, or a tree that the plugin made itself, its bark and its leaves. A count of 0 cards leaves it bare.
- The call `meshBlocks` builds the mesh of a box of [blocks](#meshes-with-few-triangles). A box with `bordered` brings the blocks around it as its outermost ones, so the meshes of boxes side by side meet without a face between them.
- The call `editField` joins shapes to a [solid](#solids-that-players-dig), cuts them out or paints with them, and tells the box that changed. The call `meshSurface` turns the surface of the solid, or the part of it in a box, into triangles.

A geometry holds its positions, normals, texture coordinates, colors and indices, with one group of indices for each material. It names nothing of the renderer, so a plugin hands it on as it likes, such as to a collider, to a file or to a mesh. To draw it, the plugin gives its lists to `create` of the service `haylen.graphics3d.Meshes3D`, with one submesh for each group, and places the mesh in a render world, as [scenes of plugins](rendering.md#scenes-of-plugins) shows.

The work runs on the workers, so a frame never waits for it. Each call copies what it takes, and its callback runs once on the frame thread with the outcome `completed`, `unsolved` when no attempt fit the tiles, or `failed` with the sentence that says why. The lists of an answer stay valid while the callback runs. A call whose owner ends before gets no answer. This plugin of C wears a hill of 129 by 129 samples:

```c
static HaylenResult hearGround(void* user, const HaylenStruct* arguments, HaylenError* error) {
    HillState* state = (HillState*)user;
    const HaylenProcedural3DGenerators3DEroded* eroded = (const HaylenProcedural3DGenerators3DEroded*)arguments;
    (void)error;
    if (eroded->outcome == HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTCOME_COMPLETED) {
        memcpy(state->heights, eroded->heights, eroded->heightsCount * sizeof(float));
        state->ready = true;
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult wearHill(HillState* state, HaylenError* error) {
    const HaylenProcedural3DGenerators3DTable* generators = (const HaylenProcedural3DGenerators3DTable*)state->generators.table;
    const HaylenCallback heard = {hearGround, state, NULL};
    const HaylenProcedural3DGenerators3DHeights ground = {
        .header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE,
        .width = 129,
        .depth = 129,
        .spacing = 2.0F,
        .heights = state->heights,
        .heightsCount = 129 * 129,
    };
    const HaylenProcedural3DGenerators3DErosionOptions options = {
        .header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE,
        .rain = {.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_RAIN_TYPE, .seed = 11, .drops = 40000, .steps = 32, .inertia = 0.05F, .capacity = 2.0F, .erosion = 0.3F, .deposition = 0.2F, .gravity = 1.0F, .radius = 3},
        .slides = {.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_SLIDES_TYPE, .passes = 10, .restAngle = 0.66F, .rate = 0.5F},
    };
    return generators->erode(state->generators.self, &ground, &options, state->owner, heard, error);
}
```

A mesh comes the same way. This plugin raises a house of two floors with a hip roof:

```c
static HaylenResult hearHouse(void* user, const HaylenStruct* arguments, HaylenError* error) {
    HouseState* state = (HouseState*)user;
    const HaylenProcedural3DGenerators3DBuilt* built = (const HaylenProcedural3DGenerators3DBuilt*)arguments;
    (void)error;
    if (built->outcome == HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTCOME_COMPLETED) {
        keepTriangles(state, built->geometry.positions, built->geometry.positionsCount, built->geometry.indices, built->geometry.indicesCount);
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult raiseHouse(HouseState* state, HaylenError* error) {
    static const HaylenVec2 corners[4] = {{0.0F, 0.0F}, {12.0F, 0.0F}, {12.0F, 8.0F}, {0.0F, 8.0F}};
    const HaylenProcedural3DGenerators3DTable* generators = (const HaylenProcedural3DGenerators3DTable*)state->generators.table;
    const HaylenCallback heard = {hearHouse, state, NULL};
    const HaylenProcedural3DGenerators3DOutline walls = {.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTLINE_TYPE, .points = corners, .pointsCount = 4};
    const HaylenProcedural3DGenerators3DBuildingOptions options = {
        .header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_BUILDING_OPTIONS_TYPE,
        .plan = &walls,
        .planCount = 1,
        .floors = 2,
        .floorHeight = 3.0F,
        .windows = {.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_WINDOWS_TYPE, .size = {1.2F, 1.5F}, .sill = 0.9F, .spacing = 2.4F, .margin = 0.6F, .depth = 0.15F, .groundFloor = true},
        .roof = {.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_ROOF_TYPE, .shape = HAYLEN_PROCEDURAL3D_GENERATORS3D_ROOF_SHAPE_HIP, .pitch = 0.6F, .overhang = 0.4F, .thickness = 0.15F},
    };
    return generators->meshBuilding(state->generators.self, &options, state->owner, heard, error);
}
```

In C++ the function `VoxelVolume3D::copySection` also takes a box of blocks that lives outside a volume, with the blocks around it when the box is bordered, and `VoxelMesher3D` builds its mesh. The class `TileRuleSet3D` holds the same description of the rules of tiles as values, and its `build` makes the rules on a worker.

The generators are the optional plugin `haylen.procedural3d`, which the `engine.remove` of `haylen.json` leaves out of an app that makes no content of its own, as the [plugins guide](../core/plugins.md) describes.
