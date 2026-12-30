# 🗺️ Tiled maps

This guide shows how to make levels with the [Tiled](https://www.mapeditor.org) map editor and play them in Haylen. It is for developers and level designers who build 2D levels out of tiles and objects. It covers how to save maps for the engine, which features of Tiled work, and how to load, draw and read a map. It then covers collision, spawning objects, ray casts, maps built in code, automapping and worlds of many maps, and ends with the conventions of the Haylen Island map. The [`haylen.tiled` reference](../lua-api/tiled.md) lists every function, field and error.

## How the parts fit

The module `haylen.tiled` works with a few kinds of values:

- **A map asset**, a `MapAsset2D`, holds the parsed data of a `.tmj` file. Load it with [`haylen.assets`](../lua-api/assets.md), which caches it by path like any asset.
- **A map**, a `Map2D`, is what a game uses. Make one from a map asset with [`tiled.newMap`](../lua-api/tiled.md#tilednewmapasset). It answers questions about cells, layers, objects and tiles, spawns entities from objects and takes edits, each of which makes a [revision](../lua-api/tiled.md#revisions).
- **A renderer**, a [`TileMapRenderer2D`](../lua-api/graphics2d.md#tilemaprenderer2d) of `haylen.graphics2d`, draws a map and animates its tiles.
- **A tile collision**, a [`TileCollision2D`](../lua-api/physics2d.md#tilecollision2d) of `haylen.physics2d`, holds the static bodies of a map in a physics world.
- **A world** is the list of the maps of a `.world` file, with their places.
- **Automapping rules**, an `AutoMapper2D`, add borders, corners and decorations to a map the way the editor does.

Each map owns its own copy of the data. So `map:setTile` never changes the cached asset, and two maps made from the same asset are independent. The renderers and the collision of a map follow its revisions, so an edit of the map reaches what draws it and what collides with it, and only what the edit touched is built again.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/island.tmj'))
local renderer = graphics2d.newTileMapRenderer(map)
local camera = graphics2d.newCamera()

scene.push({
    update = function(self, dt)
        renderer:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        renderer:draw(camera)
    end,
})
```

## Authoring maps

### Files

Save maps in the Tiled JSON format, with the `.tmj` extension. Keep external tilesets in `.tsj` files and object templates in `.tj` files. The runtime targets the current JSON format, as Tiled 1.12 writes it. It does not read the XML formats (`.tmx`, `.tsx` and `.tx`), and it has no code for obsolete formats. Every layer needs the `id` that Tiled writes.

Every path inside a map is relative to the file that contains it. So a map, its tilesets, its templates and its images can live in any folders under the `content/` folder of the package. The relative paths that Tiled writes only need to stay inside that folder.

### Tiles painted in high definition

A game can paint its tiles larger than the grid it plays at, so they stay sharp on large screens. Keep the map grid at the size the game plays at. Give the tileset the size of the painted tiles, and set its tile render size to the map grid size in Tiled, which writes `"tilerendersize": "grid"`. Then every tile draws at the size of a cell, with its offset and its collision shapes scaled the same way. Such a map takes the `linear` filter, the default of an app that names none.

The linear filter reads the pixels around each point. So keep a gutter around each tile in the tileset image, made of copies of the edge pixels of the tile. Give the gutter to Tiled as the margin and twice the gutter as the spacing of the tileset. Then a tile never shows its neighbor along its edges.

A map drawn smaller than its tiles reads the mipmaps of the tileset, smaller copies whose pixels each mix a square of 2, 4, 8 or more pixels of the image. A square that reaches past the gutter mixes in the next tile, and its color shows as a thin line along the joints of the map. A gutter of 16 pixels on tiles whose sizes are multiples of 32 keeps every square inside one tile and its gutter until the map draws at a thirty-second of the size of its tiles. The tiles of the Tiled tests of the test project are painted at four times their grid this way.

A tileset without spacing, whose tiles touch each other, therefore keeps no mipmaps, and no tile takes the color of its neighbor at any zoom. Down to about half the size of the tiles nothing else changes. A map that draws much smaller, such as a whole world on a minimap, skips pixels of its tiles, so fine detail turns grainy and shimmers while the camera moves. The option `mipmaps` of the map asks for the smaller copies anyway. Ask for them when the tiles have a gutter that the tileset does not tell with its spacing, or when neighbors end in the same colors, such as ground that blends into ground, so a mixed pixel does not show.

```lua
local assets = require('haylen.assets')
local tiled = require('haylen.tiled')

local world = tiled.newMap(assets.load('maps/world.tmj', nil, {mipmaps = true}))
```

## Supported features

- **Orientations**: Orthogonal, isometric, staggered and hexagonal maps, with `staggeraxis`, `staggerindex` and `hexsidelength`. Oblique maps with the `skewx` and `skewy` of Tiled 1.12. Cells, objects, bounds and collision all follow the skew. A skew that folds the grid onto a line is refused.
- **Render orders**: `right-down`, `right-up`, `left-down` and `left-up`.
- **Tile data**: JSON arrays or base64, uncompressed or compressed with zlib, gzip or zstd.
- **Infinite maps**: Tile layers stored as chunks, with cells at negative coordinates.
- **Sizes**: A finite map and each tile layer hold up to 16777216 cells, and all the tile layers and chunks of a map hold up to 67108864 cells together, so a broken or hostile file never fills the memory.
- **Layer types**: Tile layers, object layers, image layers that repeat on x, y or both, and group layers nested up to 64 levels deep.
- **Layer attributes**: Visibility, opacity, offsets, tint colors, parallax factors, which say how fast a layer moves with the camera, with the parallax origin of the map, classes and custom properties. Groups pass their offset, parallax, tint, opacity and visibility on to their children, and tints and opacities multiply down the tree. Layer locking is a feature of the editor and does nothing at run time.
- **Blend modes**: Every mode that Tiled offers. The modes `normal`, `add`, `multiply` and `screen` draw each tile with the matching blend of the GPU. The other modes mix each color with the color below it: `overlay`, `darken`, `lighten`, `color-dodge`, `color-burn`, `hard-light`, `soft-light`, `difference` and `exclusion`. Such a layer draws into a [group](../lua-api/graphics2d.md#graphics2dbegingroupoptions) that blends with what the layers under it drew, as Tiled composites the layer. Tiled draws the children of a group with their own modes and never blends a group as a whole. So a group layer with any mode other than `normal` fails to load with an error, instead of being ignored.
- **Tilesets**: Embedded in the map or external. Image tilesets with margin, spacing and tile offsets. Image collection tilesets, whose tiles can use a part of their image and keep the ids of removed tiles unused. Transparent colors and object alignment. The `grid` tile render size with the `preserve-aspect-fit` fill mode, which scales the offsets and collision shapes of the tiles with their images, as Tiled does. The grid that Tiled places tile objects on, the flips and turns that Wang painting may apply, and tile classes, probabilities and properties.
- **Tile flips**: Horizontal, vertical and diagonal. The tiles of hexagonal maps turn in steps of 60 degrees instead of the diagonal flip, and their collision shapes turn with them.
- **Animated tiles**: Tile animations play on tile layers and on tile objects, driven by `renderer:update(dt)`.
- **Wang sets**: Corner, edge and mixed sets, with their colors and tiles, which `map:tilesets()` returns. A Wang set is the data of a terrain brush of the editor. Loading a map never repaints its tiles with it, but `map:paintTerrain` paints with it while the game runs.
- **Objects**: Rectangles, ellipses, capsules, points, polygons, polylines, text and tile objects, with rotation, visibility, opacity, classes and custom properties, and the color of each object layer. Text draws with its size, color, wrapping, alignment, bold, italic, underline and strikeout, in the font that the renderer holds. So its font family and its kerning switch are data for the app.
- **Templates**: The `.tj` object templates. Their fields and properties are defaults that each instance overrides one by one. A tile template maps its tile to the map's own copy of the tileset of the template.
- **Properties**: The `string`, `int`, `float`, `bool`, `color`, `file`, `object`, `class` and `list` values, with classes inside classes, and lists inside lists up to 64 levels deep. Colors become `Color` values, files become paths inside the `content/` folder, object references become object ids, class values become nested tables and lists become sequences. With the `project` option, the classes of the `.tiled-project` file fill in the members that Tiled leaves out because they keep their defaults.
- **Worlds**: `.world` files with listed maps and file name patterns.
- **Automapping**: Rules files and rule maps of the current rule system, applied at run time, as [Automapping](#automapping) describes. A rule map with `regions` layers fails with an error, because its rules follow the tiles of their input and output layers.

## Loading maps

Maps are assets of [`haylen.assets`](../lua-api/assets.md). The asset type `tiled` handles `.tmj` files and `tiledWorld` handles `.world` files, so `assets.load` finds the type from the extension. The type `tiledRules` loads automapping rules. Rules have no extension of their own, so pass that type by name. Loading a map also loads its external tilesets, its templates and its images.

The options of a map set the texture `filter`, `wrap` and `mipmaps` of all its images, and its `project` file. Without a filter the images take the one of the app, `'linear'`, for art painted in high definition. The filter `'nearest'` keeps pixel art sharp at whole scales, and `'pixelArt'` keeps it sharp and even at any zoom. The [reference](../lua-api/tiled.md#loading-maps-and-worlds) lists the options.

```lua
local assets = require('haylen.assets')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/island.tmj', nil, {filter = 'linear'}))
```

A large map loads in the background with `assets.loadAsync`, which parses the map and decodes its images on worker threads and returns a promise. A map can also be part of a preload group. Haylen Island loads its island this way while the boot screen shows progress:

```json
{
    "groups": {
        "menu": [{"path": "maps/island.tmj", "options": {"filter": "linear"}}, {"path": "world/props.json", "type": "spriteAtlas2d", "options": {"filter": "linear"}}]
    }
}
```

The [Lua guide](../core/lua.md) explains promises and coroutines, and the [loading guide](../content/loading.md) explains preload groups.

## Drawing

A [`TileMapRenderer2D`](../lua-api/graphics2d.md#tilemaprenderer2d) of `haylen.graphics2d` draws a map, which [`graphics2d.newTileMapRenderer(map)`](../lua-api/graphics2d.md#graphics2dnewtilemaprenderermap) makes. There are two ways to draw with it:

- [`renderer:draw(camera, options)`](../lua-api/graphics2d.md#rendererdrawcamera-options) draws every visible layer, in map order, into the active canvas.
- [`renderer:drawLayer(name, camera, options)`](../lua-api/graphics2d.md#rendererdrawlayername-camera-options) draws one layer, with the children of a group. The layer keeps the offset, parallax, tint and visibility it inherits from the groups above it.

Draw layer by layer to put the sprites of your game between map layers.

The `camera` gives the position for parallax. Culling, which skips what the view cannot show, uses [the area that the draw may show](../lua-api/graphics2d.md#graphics2ddrawbounds) in the active canvas. The `options` take a [draw order](../lua-api/graphics2d.md#draw-order), and each layer replaces the `blend` with its own blend mode. The options `x` and `y` place the origin of the map in the world, so the maps of a world share one camera.

### How a map draws fast

A tile layer bakes its tiles into static batches on the GPU, in blocks of 32 by 32 cells. A block bakes the first time the camera sees it, so a map of any size opens at the cost of what its first view shows, and the GPU holds only the blocks near the places that were seen. Each frame that bakes nothing for its view bakes one block close around it, so a camera that walks finds the next blocks ready and never bakes a whole column of them in one frame. A renderer that keeps more than about a thousand batches lets go of the blocks that left the view the longest ago, which bake again when the camera comes back. So a view that jumps between two places keeps both, while a jump to a place that it never showed, or that the renderer let go of long ago, bakes the blocks of that view in the frame of the jump. On a modest phone, a Moto G8, that frame costs about 21 milliseconds for a view over a map of three full layers, and 0.3 once the blocks are baked. A game that jumps far, such as through a portal, hides that frame behind its transition, and one whose map screen shows a whole large map draws a small picture of it instead. After that, only the blocks that the camera sees are drawn. Before each draw, the renderer reads the revisions of the map since its last draw, so a change of one cell bakes only its block again. Animated tiles are drawn every frame, with the frame that matches the time of the renderer. So call [`renderer:update(dt)`](../lua-api/graphics2d.md#rendererupdatedt) in the `update` of the scene to move that time on.

### Layers in front and behind

Haylen Island draws its ground layers under everything and its clouds over everything, with the sprites of the game in between. Its world canvas sorts by depth. The ground layers go on a low layer of the canvas, with growing depths. The entities go on a middle layer, with their y position as their depth. The clouds go on the highest layer. This code is trimmed from `systems/island.lua` and `systems/game.lua` of the sample:

```lua
local graphics2d = require('haylen.graphics2d')

local layers = {ground = 0, entities = 1, clouds = 2}
local groundLayers = {'foam', 'ground', 'shadow', 'cliffs', 'plateau'}
local island = {}

function island:drawGround(camera)
    for index, name in ipairs(groundLayers) do
        self.renderer:drawLayer(name, camera, {layer = layers.ground, depth = index})
    end
    self.renderer:drawLayer('decorations', camera, {layer = layers.ground, depth = #groundLayers + 1})
end

function island:drawClouds(camera)
    self.renderer:drawLayer('clouds', camera, {layer = layers.clouds})
end

function island:render(camera, player)
    graphics2d.beginWorld(camera, {sort = 'depth'})
    self:drawGround(camera)
    player:draw()
    self:drawClouds(camera)
end

return island
```

A layer whose parallax factor is below 1 moves slower than the camera, like a distant background. A factor above 1 makes a foreground that moves faster than the camera.

### Walking behind trees and walls

Drawing a layer with `{ySort = true}` sorts its rows and its objects by the y they stand on. Then entities in the same layer of a canvas that sorts by `'y'` or by depth walk behind and in front of trees and walls. The [drawing rules](../lua-api/graphics2d.md#drawing-rules) of the reference say exactly how rows and objects sort.

### Keeping the camera on the map

The property `map.pixelBounds` is the world area that the grid covers, which suits the limits of a camera. Haylen Island sets `camera.limits = map.pixelBounds`, so the camera never shows past the edge of the island. The [rendering guide](../graphics/rendering.md) explains canvases, cameras and batching.

## Reading the map

A map answers questions about its structure, so the code of the game can read everything the designer put in Tiled.

| Function | Returns |
| --- | --- |
| [`map:layers()`](../lua-api/tiled.md#maplayers) and `map:layer(name)` | Layer tables with their kind, visibility, opacity, blend, offset, parallax, tint and properties. Tile layers add their size, object layers their objects, image layers their image and group layers their children. |
| [`map:objects(layer)`](../lua-api/tiled.md#mapobjectslayer) | The objects of one object layer, or of every object layer, with their class in `type`, their shape, size, rotation, points and properties. |
| [`map:tile(layer, column, row)`](../lua-api/tiled.md#maptilelayer-column-row) and `map:setTile` | The global tile id of a cell, with its flip flags, and a way to change it. |
| [`map:tileInfo(gid)`](../lua-api/tiled.md#maptileinfogid) | The tileset, class, properties, collision shapes and animation of a tile. |
| [`map:tilesets()`](../lua-api/tiled.md#maptilesets) | Every tileset, with its Wang sets. |
| [`map:cellToWorld(column, row)`](../lua-api/tiled.md#mapcelltoworldcolumn-row) and `map:worldToCell(x, y)` | Conversions between cells and world positions, in every orientation. |
| [`map:objectToWorld(x, y)`](../lua-api/tiled.md#mapobjecttoworldx-y) | The world position of object coordinates of the map file. They differ on isometric maps and on skewed oblique maps. |

A global tile id, or gid, numbers a tile across all the tilesets of a map. Tiled stores the flips of a tile in the high bits of its gid, and [`tiled.tileId`](../lua-api/tiled.md#tiledtileidgid) removes them.

The method `map:objects()` returns the raw coordinates of the map file, without the offsets of the layers. The method `map:spawn` hands out world positions that include the offsets of layers and groups, as [spawning objects](#spawning-objects) describes.

The properties of the map are in `map.properties`, and its class is `map.type`. Haylen Island stores the seed that generated its island as the map property `seed`.

```lua
local assets = require('haylen.assets')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/island.tmj'))
print('Seed ' .. tostring(map.properties.seed))

-- Finds what lies under a world point: the cell, its tile and the class of that tile.
local column, row = map:worldToCell(900, 640)
local info = map:tileInfo(map:tile('grass', column, row))
print(column, row, info and info.tileset, info and info.type)

for _, layer in ipairs(map:layers()) do
    print(layer.name, layer.kind, layer.visible)
end
```

## Collision

The method [`world:addTileCollision(map, options)`](../lua-api/physics2d.md#worldaddtilecollisionmap-options) of `haylen.physics2d` adds static bodies to a world for the collision of the map, and returns a [`TileCollision2D`](../lua-api/physics2d.md#tilecollision2d) that holds them. A tile layer collides through the collision shapes that its tiles have in the collision editor of the tileset. An object layer collides through its objects of class `collision`. A layer whose `collision` property is `false` adds nothing, so a layer of art does not collide.

In every orientation, the solid shapes of touching tiles merge into chain loops around each solid region. A tile whose shape covers its whole cell, the square, the diamond or the hexagon that Tiled shows, merges the fastest, and other shapes, such as slopes, merge where they touch. A floor of square tiles, a wall and the slope up to it become one outline. Bodies slide along it without catching on the joints between tiles, which separate shapes per tile cause even when their edges line up. The [physics guide](physics.md#bodies-catch-on-the-joints-between-tiles) explains these ghost collisions.

A shape that does not cover its cell counts as two thousandths of a pixel wider on each side than it is drawn. Two such shapes that touch then overlap by a hair, so the rounding of numbers never has to decide whether a gap lies between them, which could open the ground or fill a hole. Nobody feels the hair: the edge of the ground moves by those two thousandths, and the physics itself merges what lies closer than 5 millimeters, a third of a pixel at 64 pixels to the meter. A gap that is thinner than the hair closes, and a wider one stays. Only the shapes of one layer overlap. Another layer, a sensor and a shape with a material of its own keep the shape that they were drawn with.

Tiled properties turn shapes into other kinds of collision. A shape whose `sensor` property is `true` becomes a sensor. A shape whose `oneWay` property is `true` becomes a one-way platform, which characters jump through from below and drop through with `body:dropThrough()` or `character:dropThrough()`. The layer properties `category` and `mask` set the collision filter of a layer. The [reference](../lua-api/physics2d.md#worldaddtilecollisionmap-options) lists every rule.

The collision follows the map as it changes. Before each step of the world, it reads the revisions of the map and traces the blocks of up to 32 by 32 cells that the changed cells touch once more, one time however many cells changed, so digging, building and breaking tiles change the collision at once, a blast of a hundred tiles costs as much as one tile, and neither costs more on a larger map. A layer that joins or leaves the map gains or loses its body. The collision ends with its owner, or with `collision:remove()`. Chain loops have no inside, so a point query inside a solid region finds nothing. A game that asks what fills a cell reads the tile with `map:tile` instead.

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/cave.tmj'))
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 980}, pixelsPerMeter = 64})
local walls = world:addTileCollision(map)
-- Digs one cell out of the ground, and the collision follows before the next step.
map:setTile('ground', 12, 9, 0)
print(#walls:bodies())
```

## Spawning objects

The method [`map:spawn(factories, layer)`](../lua-api/tiled.md#mapspawnfactories-layer) turns objects into the entities of the game. Give it a table that maps an object class to a function, a factory. It calls the factory of each object whose class has one, and collects what the factories make. Each object carries `worldX` and `worldY`, its origin in world coordinates with the offsets of its layer and groups. Objects without a factory stay as data, such as markers and collision shapes for other code.

With the object classes of the Haylen Island map, spawning looks like this:

```lua
local assets = require('haylen.assets')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/island.tmj'))
local spawned = map:spawn({
    campfire = function(object)
        return {kind = 'campfire', x = object.worldX, y = object.worldY}
    end,
    enemy_spawn = function(object)
        return {kind = 'spawn', x = object.worldX, y = object.worldY}
    end,
    wilds = function(object)
        return {kind = 'wilds', x = object.worldX, y = object.worldY, width = object.width, height = object.height}
    end,
}, 'gameplay')
print(#spawned)
```

Haylen Island itself reads its gameplay layer with `map:objects('gameplay')` and checks `object.type`, because it gathers the points into its own tables instead of creating entities one by one. Both ways read the same data. There the raw coordinates are world coordinates, because the object layers of the island have no offsets and the map is orthogonal.

## Ray casts and outlines

A game does not need a physics world to ask what a line hits on a map:

- [`map:raycastTiles`](../lua-api/tiled.md#mapraycasttileslayer-from-to-options) casts a ray over the cells of a tile layer, such as a bullet that stops at walls. The option `accept` is a function that tells which tiles the ray hits.
- [`map:raycastObjects`](../lua-api/tiled.md#mapraycastobjectslayer-from-to) casts a ray against the shapes of object layers.
- [`map:objectOutlines`](../lua-api/tiled.md#mapobjectoutlineslayer) lists the closed outlines of objects, ready to become the holes of the geometry of a navigation mesh of [`haylen.navigation2d`](../lua-api/navigation2d.md#sourcegeometry2d).

```lua
local assets = require('haylen.assets')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/island.tmj'))
local wall = map:raycastTiles('cliffs', {100, 100}, {900, 100})
local tree = map:raycastObjects('decorations', {100, 300}, {900, 300})
print(wall and wall.column, tree and tree.name)
```

## Building maps in code

A game can build a map in code, such as a generated dungeon or the map of a level editor. It can then save the map as Tiled JSON, which both the loader and the Tiled editor read back:

1. [`tiled.newMap`](../lua-api/tiled.md#tilednewmapoptions) creates an empty map.
2. [`map:addTileset`](../lua-api/tiled.md#mapaddtilesetoptions) adds a tileset cut from an image, with optional Wang sets.
3. [`map:addLayer`](../lua-api/tiled.md#mapaddlayeroptions) adds a tile or object layer.
4. [`map:fill`](../lua-api/tiled.md#mapfilllayer-column-row-grid-options) writes a whole grid of cells at once, from a `CellGrid2D` of [`haylen.spatial2d`](../lua-api/spatial2d.md). On infinite maps, `map:setChunk` and `map:removeChunk` stream chunks in and out.
5. [`map:paintTerrain`](../lua-api/tiled.md#mappaintterrainlayer-wangset-column-row-color-options) paints with a Wang set, like the terrain brush of the editor.
6. [`map:toJson`](../lua-api/tiled.md#maptojsonpath) returns the map as a table of Tiled JSON, which the `json` module of Varn turns into text.

Several tiles of a Wang set may show the same terrain, such as four floors with other stones. The method `map:paintTerrain` mixes them by the `Probability` that the author of the tileset gave each tile in the editor, 1 by default, so a tile with 3 comes three times as often as one with 1. Each cell picks by its place and the option `seed` alone, so the same map, cell and seed give the same tile on every machine, and the players of a match paint the same ground without sending it to each other. Another `seed` gives another mix. For one fixed tile, give the other tiles of that terrain the `Probability` 0, or write the cell with [`map:setTile`](../lua-api/tiled.md#mapsettilelayer-column-row-gid).

Every change makes a revision, so the renderers of the map bake the blocks it changed again once they show them, and its collision traces them again before the next step. For a grid that changes every frame and needs none of the features of Tiled, a [`TileLayer2D`](../lua-api/graphics2d.md#tilelayer2d) of `haylen.graphics2d` is lighter, because it bakes only the chunks that change.

```lua
local spatial2d = require('haylen.spatial2d')
local tiled = require('haylen.tiled')

local map = tiled.newMap({width = 40, height = 24, tileWidth = 16, tileHeight = 16})
local first = map:addTileset({name = 'cave', image = 'maps/images/cave.png', tileWidth = 16, tileHeight = 16})
map:addLayer({name = 'ground'})
local floor = spatial2d.newCellGrid(40, 1, 0)
map:fill('ground', 0, 23, floor, {firstGid = first})
```

## Automapping

Automapping applies rules to a map at run time, the way the Tiled editor does when it automaps. A level painted with plain tiles, or made by code, then gets its borders, corners, decorations and objects. Load the rules as an asset of the type `tiledRules` and apply them with [`map:automap(rules, options)`](../lua-api/tiled.md#mapautomaprules-options).

```lua
local assets = require('haylen.assets')
local tiled = require('haylen.tiled')

local rules = assets.load('maps/rules/rules.txt', 'tiledRules')
local map = tiled.newMap(assets.load('maps/cave.tmj'))
print(map:automap(rules, {seed = 42}) .. ' matches.')
```

### Rules files

Rules come from a rules file or from one rule map. A rules file is a text file with one entry per line:

- A line names a rule map, or another rules file, relative to the rules file.
- A line such as `[town*]` applies the lines after it only to maps whose file name matches, where `*` stands for any text.
- Comments start with `#` or `//`.

### Rule maps

A rule map is a Tiled map that holds the rules in special layers. A rule is each group of cells that touch, on a side or a corner, and hold a tile of an input or output layer, or the origin of an output object.

- **`input_<layer>` and `inputnot_<layer>`**, optionally with an index such as `input2_<layer>`, hold the tiles one of which the layer of the map must hold at each cell, and the tiles it may not hold. Input layers of the same index and layer are one condition, whose tiles are alternatives at each cell. A rule matches when the conditions of any one index hold. Empty cells add nothing, unless the layer property `AutoEmpty` or `StrictEmpty` asks for empty cells where other input layers have tiles. The properties `IgnoreHorizontalFlip`, `IgnoreVerticalFlip`, `IgnoreDiagonalFlip` and `IgnoreHexRotate120` let a layer match flipped and turned tiles too.
- **`output_<layer>`**, optionally with an index such as `output1_<layer>`, holds what a match writes onto the bottom-most layer of that name. That layer joins the map on top when the map lacks it. The outputs without an index always write. Among the others, one index is picked at random, weighted by the property `Probability` of its top layer. An output object layer places its objects with the rule. The other properties of an output layer join the layer it writes.
- **`rule_options`** holds rectangle objects. Their properties `ModX`, `ModY`, `OffsetX`, `OffsetY`, `Probability`, `Disabled` and `NoOverlappingOutput` apply to the rules inside them.

Some tiles have a special meaning through their property `MatchType`, such as the tiles of the automapping rules tileset of Tiled:

| `MatchType` | Matches |
| --- | --- |
| `Empty` | An empty cell. Where it outputs, it erases. |
| `Ignore` | Anything. |
| `NonEmpty` | Any tile. |
| `Other` | Any tile that the rule does not use on that layer. |
| `Negate` | It turns the conditions of its cell around. |

The properties of the rule map `DeleteTiles`, `MatchOutsideMap`, `OverflowBorder`, `WrapBorder`, `MatchInOrder` and `NoOverlappingOutput`, and rule options set on the map, act as in Tiled. Rules match the map as it was before the rule map. They write in the order of their place in the rule map, top to bottom and left to right. With `MatchInOrder`, each rule sees what the rules before it wrote. Each rule map sees what the rule maps before it wrote. A tile from a tileset that the map lacks brings that tileset to the map.

On an infinite map, rules match in the box around all of its chunks. A rule that empty cells alone meet, such as one that fills them with water, also fills the cells between the chunks. When the chunks lie so far apart that the box holds more cells than a map may have, such a rule raises an error before any rule writes, while every other rule still works.

## Worlds

A `.world` file of Tiled places several maps in one large space. It loads as a plain list with one table per map. Each table has the asset `path` of its map, and its `x`, `y`, `width` and `height` in world pixels. The maps that the file lists keep their order, and the maps that its patterns match follow them. The [reference](../lua-api/tiled.md#loading-maps-and-worlds) describes the patterns.

### Placing the maps of a world

Draw each map of a world through the same camera, with the position of the map as the `x` and `y` options of `renderer:draw`. Culling skips the maps that the camera does not see.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local camera = graphics2d.newCamera()
local placed = {}
for _, entry in ipairs(assets.load('maps/world/overworld.world')) do
    placed[#placed + 1] = {renderer = graphics2d.newTileMapRenderer(tiled.newMap(assets.load(entry.path))), x = entry.x, y = entry.y}
end

scene.push({
    update = function(self, dt)
        camera.x = camera.x + 100 * dt
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        for _, part in ipairs(placed) do
            part.renderer:draw(camera, {x = part.x, y = part.y})
        end
    end,
})
```

The cells and object positions of a placed map stay in map coordinates. So add the position of the map to what `map:cellToWorld` and `map:objectToWorld` return, and subtract it before `map:worldToCell`.

### Streaming a large world

A world larger than memory keeps only the maps near the camera. This works well for three reasons. The list of a `.world` file costs only a few numbers per map. The function `assets.loadAsync` parses a map and decodes its images on worker threads. A map that nothing refers to any more leaves the cache. So the frame never waits for the disk, and memory follows the camera.

Load a map when its area comes within a margin of the visible area. Forget it once it is farther than a larger margin. Then a camera that moves back and forth along an edge never loads the same map again and again.

```lua
local haylen = require('haylen')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local camera = graphics2d.newCamera()
local entries = assets.load('maps/world/overworld.world')
local loaded, loading = {}, {}

-- Whether the area of an entry overlaps the visible area grown by a margin.
local function near(entry, margin)
    return m.rect2d(entry.x, entry.y, entry.width, entry.height):intersects(camera:visibleBounds():expanded(margin))
end

scene.push({
    update = function(self, dt)
        camera.x = camera.x + 300 * dt
        for _, entry in ipairs(entries) do
            if not loaded[entry] and not loading[entry] and near(entry, 512) then
                loading[entry] = true
                haylen.spawn(function()
                    local data = assets.loadAsync(entry.path):await()
                    loading[entry] = nil
                    loaded[entry] = data and graphics2d.newTileMapRenderer(tiled.newMap(data))
                end, {owner = self})
            elseif loaded[entry] and not near(entry, 1024) then
                loaded[entry] = nil
            end
        end
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        for entry, renderer in pairs(loaded) do
            renderer:draw(camera, {x = entry.x, y = entry.y})
        end
    end,
})
```

The test Streamed map (`STR-003`) of the test project streams the chunks of one map of 16,384 by 16,384 tiles the same way, made from a seed instead of read from files. For each chunk, `procedural2d.scatterAsync` places the trees and rocks off the frame thread, a job of `haylen.jobs` makes the sprite fields of its 4,096 tiles within a time budget of each frame, and `batch:bake()` turns them into static batches that `graphics2d.drawStatic` draws. On an Apple M5 Pro, the Release desktop player draws about 400 chunks with a million tiles and 47,000 trees and rocks in an average frame of 3.8 milliseconds, at the 120 frames per second of the display, as [the numbers of the stress tests](../../samples/tests/README.md#numbers-of-the-stress-tests) show with how they were measured.

## The Haylen Island map

The island of the sample Haylen Island lives in `samples/games/tiny-island/content/maps/`, as `island.tmj` and three external tilesets. The tool `samples/games/tiny-island/tools/generate-island-map.py` writes all of them from seeded noise, and they open and edit in Tiled 1.12. The file `samples/games/tiny-island/source/systems/island.lua` loads the map with the `linear` filter, because the art is painted in high definition, and gives the rest of the game what it needs from it.

The map is orthogonal, 56 by 36 cells of 64 pixels. Its background color is the water color `#2fb3c4`, which matches the `clearColor` in `haylen.json`, so the sea fills the screen around the map.

| Layer | Kind | Content |
| --- | --- | --- |
| `water` | Image | The sea, a water image that repeats on both axes. |
| `foam` | Tile | Animated foam under every coast cell. |
| `sand` | Tile | The beach, corner tiles of the land, without those that a whole tile of the grass hides. |
| `grass` | Tile | The meadow, corner tiles of the land one cell in from the coast, without those that a whole tile of the high ground hides. |
| `path` | Tile | Worn dirt paths from a clearing around the fire to three beaches. |
| `shadow` | Tile | The shadow the high ground casts, the high ground shifted down and to the right. |
| `cliffs` | Tile | The stone face of the high ground, the high ground shifted one cell down so only its front shows. |
| `plateau` | Tile | The high ground in the north east, with a straight cliff along its south side. |
| `decorations` | Object | Bushes, rocks, grass, flowers, mushrooms, shells, driftwood and rocks in the water, as tile objects of class `decoration`. |
| `gameplay` | Object | Points and regions that the game reads by class. |
| `collision` | Object | Rectangles that block movement, in a hidden layer of class `collision`. |
| `clouds` | Object | Cloud tile objects of class `cloud`, with opacity 0.45 and parallax 1.25. |

The tilesets use the art in the `content/world/` folder of the sample:

- The file `terrain.tsj` is an image tileset of 64-pixel tiles made for corner layers. These layers sit half a tile right and down, so every tile takes the state of the four cells around its corners. Each material, sand, grass, high ground, path and the stone face, has the fifteen shapes of a corner tile in four copies. Its texture repeats every two tiles, and each copy holds the part of the texture of its position. The tileset holds four corner Wang sets, `Sand`, `Grass`, `High ground` and `Path`, so the island can be painted again by hand with the terrain brush of Tiled. It also holds a row of shadow shapes.
- The file `foam.tsj` holds 128-pixel tiles with a tile offset of `(-32, 32)`, which centers each large tile on its 64-pixel cell. The foam tile animates through four frames.
- The file `decorations.tsj` is an image collection whose tiles are regions of the atlases of the props and the clouds. Its `objectalignment` is `bottom`, so decorations stand on their point.

The game relies on these conventions:

- Every tile layer has the property `collision` set to `false`. So `world:addTileCollision` ignores the art and takes collision only from the `collision` layer. Those rectangles are merged from blocked cells, the water, the cliffs and the plateau. They collide with the default category 1, which is `config.category.world` in the game.
- The `gameplay` layer holds one point of class `campfire` and one point of class `player_start`. It holds twelve points of class `enemy_spawn` on walkable coast cells, at twelve bearings around the fire. It holds four rectangles of class `wilds`, one per quarter of the island, where trees grow and sheep graze.
- The `campfire` point sits on a walkable grass cell at or near the middle of the island, and the player starts two cells south of it.
- Trees and sheep stay off the paths, which the game finds with `map:tile` on the `path` layer.

The file `island.lua` uses these conventions in a few lines. It adds the physics collision with `world:addTileCollision`. It marks every cell under a `collision` rectangle as blocked in a [navigation grid](../lua-api/navigation2d.md) with `map:worldToCell`. It collects the gameplay points by class, and it scatters trees with Poisson disk sampling inside the wild regions, away from the fire.

```lua
local assets = require('haylen.assets')
local navigation2d = require('haylen.navigation2d')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local tiled = require('haylen.tiled')

local island = {spawns = {}}
island.map = tiled.newMap(assets.load('maps/island.tmj', nil, {filter = 'linear'}))
local nodesWorld = nodes.newWorld()
island.world = physics2d.world(nodesWorld, {gravity = {0, 0}, pixelsPerMeter = 64})
island.walls = island.world:addTileCollision(island.map)

island.grid = navigation2d.newGrid(island.map.width, island.map.height)
for _, wall in ipairs(island.map:objects('collision')) do
    local left, top = island.map:worldToCell(wall.x, wall.y)
    local right, bottom = island.map:worldToCell(wall.x + wall.width - 1, wall.y + wall.height - 1)
    for row = top, bottom do
        for column = left, right do
            island.grid:setWalkable({column, row}, false)
        end
    end
end

for _, object in ipairs(island.map:objects('gameplay')) do
    if object.type == 'campfire' then
        island.fire = {x = object.x, y = object.y}
    elseif object.type == 'enemy_spawn' then
        island.spawns[#island.spawns + 1] = {x = object.x, y = object.y}
    end
end
```

### Regenerating the map

```sh
uv run samples/games/tiny-island/tools/generate-island-map.py
```

The tool of the sample writes `island.tmj`, `terrain.tsj`, `foam.tsj` and `decorations.tsj` into the `content/maps` folder of the sample that holds it, with the default seed `20260927`. The option `--package` names another package to write into. The tilesets use the images and atlases in the `content/world/` folder of the package, and the tool stops with a message when one is missing. The same seed always gives the same island. Another island comes from a seed of its own:

```sh
uv run samples/games/tiny-island/tools/generate-island-map.py --seed 7
```

Regenerating overwrites the four files, with any edit made to them in Tiled. The game reads whatever `island.tmj` holds. So an island edited by hand works, as long as it keeps the layer names and object classes above.

## Maps from plugins

A plugin of any language reads and changes maps through the service `haylen.tiled.Maps2D` of the plugin contract, which the [contract reference](../reference/contract.md#haylentiledmaps2d) lists, such as an editor of levels written in another language or a plugin that spawns its own objects. The plugin hands `load` the path of a `.tmj` file and gets a handle of the map, which shares the cached asset with every other load of the file. The handle takes `getInfo`, `getTile`, `setTile`, `getObjects`, `getProperty`, `cellToWorld` and `worldToCell`, and a change of a cell reaches every view of the map from its next frame. A map stays loaded until `release` or the end of its owner. A file that is not on the device fails with `notFound`, a file that holds no map with `failed`, a layer that the map lacks with `notFound`, a tile of no tileset of the map with `invalid`, and a handle that was released or whose owner ended with `stale`.

```cpp
const auto maps = engine.getClient<haylen::tiled::Maps2DClient>();
const HaylenHandle map = maps.load("maps/island.tmj", 0);
const haylen::tiled::Maps2DClient::Info info = maps.getInfo(map);
haylen::core::Log::info("The island has {} by {} cells.", info.columns, info.rows);
maps.setTile(map, "ground", 2, 1, 5);
maps.release(map);
```

The service `haylen.graphics2d.TileMaps2D` draws such a map, as [drawing](#drawing) describes for scripts. The call `create` makes a drawing of the map, which holds it, and `draw` puts the whole map or one of its layers into the open canvas, such as one that a hook of the stage `haylen.stage.render` began with `Canvases2D.beginWorld`. The call `update` moves the animated tiles on, which a hook of the stage `haylen.stage.update` does with the time of the frame, so they stand still while the plugin does not call it. A change of a cell reaches the drawing by itself:

```c
static HaylenResult levelsRender(void* self, const HaylenStageContext* context, HaylenError* error) {
    const LevelsState* state = (const LevelsState*)self;
    const HaylenGraphics2DCanvases2DTable* canvases = (const HaylenGraphics2DCanvases2DTable*)state->canvases.table;
    const HaylenGraphics2DTileMaps2DTable* tileMaps = (const HaylenGraphics2DTileMaps2DTable*)state->tileMaps.table;
    const HaylenGraphics2DCanvases2DCamera camera = {.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE, .position = state->camera, .zoom = 1.0F};
    const HaylenGraphics2DCanvases2DCanvas canvas = {.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE};
    const HaylenGraphics2DTileMaps2DDraw ground = {.header.type = HAYLEN_GRAPHICS2D_TILE_MAPS2D_DRAW_TYPE, .mapLayer = {"ground", 6}};

    const HaylenResult result = canvases->beginWorld(state->canvases.self, &camera, &canvas, error);
    return result == HAYLEN_RESULT_OK ? tileMaps->draw(state->tileMaps.self, state->drawing, &ground, error) : result;
}
```

The `position` of a draw places the origin of the map, its `layer` and `depth` order it among the other draws of the canvas, and `ySort` sorts its rows and objects by the y they stand on. A layer that the map lacks fails with `notFound`, and a draw without an open canvas with `invalid`.

## From C++

The runtime is plain C++ under `haylen/2d/tiled/`, in the namespace `haylen::tiled`:

- The class `tiled::Map2D`, in `Map2D.hpp`, holds the parsed data, which its methods edit, such as `setTile`, `fill`, `addLayer` and `paintTerrain`. Every edit makes a revision with a `Map2D::Change`, and `Map2D::getChangesSince` hands the changes since a revision to whatever follows the map. Each part of the model has a header of its own, such as `Layer2D`, `Object2D`, `Tileset2D`, `Tile2D`, `WangSet2D` and `Properties2D`.
- The class `tiled::TiledWorld2D`, in `TiledWorld2D.hpp`, reads `.world` files.
- The class `graphics2d::TileMapRenderer2D`, in `haylen/2d/graphics/TileMapRenderer2D.hpp`, draws a map through a `graphics2d::Renderer2D` in blocks of cells that bake as they come into view, and bakes again the blocks of the cells that the revisions of its map changed. Its text objects draw in the `text::FontFamily` that it takes in its constructor and in `setFont`.
- The class `physics2d::TileCollision2D`, in `haylen/2d/physics/TileCollision2D.hpp`, holds the bodies of the collision of a map in a `physics2d::PhysicsWorld2D`. It merges the solid shapes of touching cells into chain loops, and before each step of its world traces the blocks around the cells that the revisions of its map changed again.
- The class `tiled::ObjectFactories2D`, in `ObjectFactories2D.hpp`, registers one factory per object class and spawns them, like `map:spawn` does in Lua.
- The class `tiled::AutoMapper2D`, in `AutoMapper2D.hpp`, applies automapping rules with `AutoMapper2D::apply`, like `map:automap` does in Lua.
- With a `.tiled-project` file, `tiled::PropertyTypes2D` and `Map2D::applyPropertyTypes` fill in the members of classes that a map leaves at their defaults.
