# 📖 `haylen.lighting2d`

The module `haylen.lighting2d` holds the lights and occluders of lit 2D canvases, the helpers that build occluders from physics bodies and Tiled maps, and the light queries of gameplay. Canvases, draws and the draw options that shade them come from [`haylen.graphics2d`](graphics2d.md). The [lighting guide](../2d/lighting.md) explains lit canvases, light types, blend modes, masks and shadows.

```lua
local lighting2d = require('haylen.lighting2d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes or does.

| Function | Returns | Section |
| --- | --- | --- |
| [`lighting2d.newLight(properties)`](#lighting2dnewlightproperties) | A light | [Light](#light2d) |
| [`lighting2d.newOccluder(properties)`](#lighting2dnewoccluderproperties) | An occluder | [Occluder](#occluder2d) |
| [`lighting2d.occludersFromMap(map, layer)`](#lighting2doccludersfrommapmap-layer) | The occluders of the objects of a map | [Occluder](#occluder2d) |
| [`lighting2d.illuminate(ambient, lights, x, y, options)`](#lighting2dilluminateambient-lights-x-y-options) | The color of the light map at a point | [Light queries](#light-queries) |
| [`lighting2d.illuminateNodes(ambient, tree, x, y, options)`](#lighting2dilluminatenodesambient-tree-x-y-options) | The color of the light map at a point among the lights of 2D nodes | [Light queries](#light-queries) |
| [`lighting2d.falloff(distance)`](#lighting2dfalloffdistance) | The radial falloff of a light | [Light queries](#light-queries) |
| [`lighting2d.flicker(time, options)`](#lighting2dflickertime-options) | An intensity multiplier that wavers like a flame | [Light queries](#light-queries) |

### Light queries

These functions measure and shape light for gameplay the way the light pass draws it.

#### lighting2d.illuminate(ambient, lights, x, y, options)

Returns the `Color` of the light map at a point, after the ambient color and a list of lights, in order and with their blend modes. It works as the light pass does, without normal maps. The list `lights` holds `Light2D` objects or tables with their properties. The table `options` is optional:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `lightMask` | integer | `1` | The light mask of the draw at the point. |
| `layer` | integer | `0` | The layer of the draw at the point. |
| `occluders` | list | none | The `Occluder2D` objects, or tables with their properties, that block the lights with `castsShadows`. A shadowed point gets the `shadowColor` of the light. |

```lua
local lighting2d = require('haylen.lighting2d')

local torches = {lighting2d.newLight({x = 0, y = 0, radius = 200, castsShadows = true}), {x = 150, y = 0, radius = 120, color = '#FFFF8040'}}
local wall = lighting2d.newOccluder({points = {40, -20, 40, 20}, closed = false})
local seen = lighting2d.illuminate('#FF101020', torches, 60, 0, {layer = 2, occluders = {wall}})
print(seen.r > 0.5 and 'visible' or 'hidden')
```

#### lighting2d.illuminateNodes(ambient, tree, x, y, options)

Returns the `Color` of the light map at a point of the world, after the ambient color and every [`light2d`](nodes2d.md#light2d) component of the nodes of a [`NodeTree2D`](nodes2d.md#nodetree2d) that show, in the order of the tree. The [`occluder2d`](nodes2d.md#occluder2d) components of the tree shade it. It answers as `lighting2d.illuminate` does for the same lights and occluders. The table `options` is optional:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `lightMask` | integer | `1` | The light mask of the draw at the point. |
| `layer` | integer | `0` | The layer of the draw at the point. |
| `shadows` | boolean | `true` | Whether the occluders of the tree shade the point. |

```lua
local lighting2d = require('haylen.lighting2d')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
tree:add({name = 'torch', x = 100, components = {light2d = {radius = 200, castsShadows = true}}})
tree:add({name = 'wall', x = 160, components = {occluder2d = {points = {{0, -40}, {0, 40}}, closed = false}}})
local seen = lighting2d.illuminateNodes('#FF101020', tree, 200, 0)
print(seen.r > 0.5 and 'visible' or 'hidden')
```

#### lighting2d.falloff(distance)

Returns the radial falloff of lights without a texture, the curve of `graphics2d.lightTexture()`. The `distance` is a fraction of the radius. The result is 1 at the center and fades smoothly to 0 at the radius and beyond. Gameplay code uses it to weigh light the way the light pass does.

```lua
local lighting2d = require('haylen.lighting2d')

local lamp = lighting2d.newLight({x = 0, y = 0, radius = 200})
local distance = 80
print(lighting2d.falloff(distance / lamp.radius), lamp:strengthAt(distance, 0))
```

#### lighting2d.flicker(time, options)

Returns an intensity multiplier that wavers like a flame, between `1 - amount` and 1, from smooth noise. The same time, options and seed always give the same value. Unknown keys raise `Unknown option "<key>".` The table `options` is optional:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `speed` | number | `8` | How fast the value changes. |
| `amount` | number | `0.15` | How far the value can dim below 1. With 0 it always returns 1. |
| `seed` | integer | `0` | The seed of the noise. Give each light its own seed so they do not flicker in step. |

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF101830'})
        local wave = lighting2d.flicker(haylen.elapsed(), {speed = 6, amount = 0.2, seed = 4})
        graphics2d.drawLight({x = 0, y = 0, radius = 140 * wave, color = '#FFFF9040', intensity = 0.8 * wave})
    end,
})
```

## Light2D

A `Light2D` holds every setting of one light. Create it once with `lighting2d.newLight` and draw it in every frame with [`graphics2d.drawLight`](graphics2d.md), which also takes a table with the same keys. Its properties read and write straight into the light.

### lighting2d.newLight(properties)

Creates a [`Light2D`](#light2d) with the [properties](#properties) of the table over the defaults. The table is optional, and a `Light2D` in its place makes a copy. Unknown keys raise `Unknown option "<key>".`

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local sun = lighting2d.newLight({type = 'directional', rotation = 0.6, color = '#FFFFF0D8', castsShadows = true, shadowColor = '#AA000000'})
local lamp = lighting2d.newLight({type = 'spot', x = -300, y = 0, radius = 700, innerConeAngle = 0.15, outerConeAngle = 0.35, intensity = 2, blend = 'add'})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF303848'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF4E7A3A')
        graphics2d.drawLight(sun)
        graphics2d.drawLight(lamp)
    end,
})
```

### Properties

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'point'` | `'point'`, `'spot'` or `'directional'`. |
| `x`, `y`, `position` | number, Vec2 | `0` | The center of point and spot lights. |
| `radius` | number | `160` | The reach of point and spot lights. It must be positive. |
| `color` | Color | `'#FFFFFFFF'` | The color of the light. Its alpha scales the light like the intensity. |
| `intensity` | number | `1` | Multiplies the color. It must be zero or positive and may go above 1. |
| `rotation` | number | `0` | Turns the texture of point lights and points spot and directional lights. 0 points right and a quarter turn points down. |
| `scaleX`, `scaleY` | number | `1` | Stretch the texture of point and spot lights. They must be positive. |
| `texture` | Texture or nil | `nil` | The shape of point and spot lights. Its colors tint the light and its alpha is the strength. With `nil` the light uses the radial falloff. |
| `innerConeAngle`, `outerConeAngle` | number | `0.25`, `0.5` | The angles in radians from the direction of a spot light where its light starts to fade and where it ends, so the cone spans twice the outer one. The inner angle may not exceed the outer one, and the outer one may not exceed half a turn. |
| `height` | number | `0` | The height above the canvas, which sets the angle light reaches normal-mapped draws at. It must be zero or positive. |
| `visible` | boolean | `true` | Whether the light shines. A light that is not visible draws nothing. |
| `blend` | string | `'add'` | `'add'`, `'subtract'`, `'mix'` or `'max'`. |
| `itemMask` | integer | `1` | The bits of the light masks of the draws the light reaches, from 0 to 255. |
| `layerMin`, `layerMax` | integer | all layers | The layers of the draws the light reaches. |
| `castsShadows` | boolean | `false` | Whether occluders block the light. |
| `shadowFilter` | string | `'none'` | How wide the edge of a shadow fades: over 1 texel of the shadow map with `'none'`, over 5 with `'pcf5'` and over 13 with `'pcf13'`, and never over less than a pixel. |
| `shadowColor` | Color | `'#FF000000'` | The light that shadowed pixels still receive. Its alpha sets how dark shadows are. |
| `shadowSmoothness` | number | `0` | Widens the window of the shadow filter by this many times its width more, so `'pcf5'` with a smoothness of 1 fades the edge over 10 texels of the shadow map. It must be zero or positive. |
| `shadowMask` | integer | `1` | The bits of the masks of the occluders that cast the shadows of the light. |

```lua
local assets = require('haylen.assets')
local lighting2d = require('haylen.lighting2d')

local window = lighting2d.newLight({texture = assets.texture('lights/window.png'), radius = 240, scaleX = 1.5, scaleY = 0.8, height = 30})
window.position = {320, 180}
window.layerMax = 4
window.castsShadows = true
window.shadowSmoothness = 2
window.shadowMask = 3
window.visible = false
print(window.type, window.texture, window.layerMin)
```

### Errors

The function `graphics2d.drawLight` checks a light before it draws it, and so do `light:strengthAt`, `light:apply`, `light:shadowedAt` and `lighting2d.illuminate`. A value out of its range raises one of these errors, and so does a number that is not finite:

- `A light position and rotation must be finite numbers.`
- `A light radius must be positive.`
- `A light intensity must be zero or positive.`
- `A light scale must be positive.`
- `A spot light needs an outer angle of at most half a turn from its direction and an inner angle from 0 to the outer angle.`
- `A light height must be zero or positive.`
- `A light layer range needs "layerMin" at most "layerMax".`
- `A light shadow smoothness must be zero or positive.`
- `The "<property>" of a light must be a color of finite numbers.`

### light:affects(lightMask, layer)

Returns whether the light reaches draws with the light mask and the layer.

```lua
local lighting2d = require('haylen.lighting2d')

local lamp = lighting2d.newLight({itemMask = 6, layerMin = 1})
print(lamp:affects(2, 1), lamp:affects(1, 1), lamp:affects(2, 0))
```

### light:strengthAt(x, y)

Returns how strongly the light reaches a point, from 0 to 1, through the radial falloff and the cone of point and spot lights. A directional light reaches every point fully, and a textured light counts with the radial falloff.

```lua
local lighting2d = require('haylen.lighting2d')

local spot = lighting2d.newLight({type = 'spot', x = 0, y = 0, radius = 300, rotation = 0, innerConeAngle = 0.2, outerConeAngle = 0.4})
print(spot:strengthAt(100, 0), spot:strengthAt(0, 100))
```

### light:apply(color, x, y, options)

Returns the light map value after the light draws over `color` at a point, with its blend mode and its falloff, without normal maps. The optional table `options` takes `shadowed`, which is `false` by default. With `true` the point lies in a shadow of the light and gets its `shadowColor` instead, by the alpha of that color, while a light with the blend `'mix'` mixes in that much less and gives no `shadowColor`.

```lua
local lighting2d = require('haylen.lighting2d')

local sun = lighting2d.newLight({type = 'directional', intensity = 0.5})
print(sun:apply('#FF404040', 0, 0))
print(sun:apply('#FF404040', 0, 0, {shadowed = true})) -- the light in the shadow of a wall
```

### light:shadowedAt(x, y, occluders)

Returns whether one of the occluders stands between the light and a point, with the cull modes and masks of the shadow map. The list `occluders` holds `Occluder2D` objects or tables with their properties. A light without shadows never shadows a point. An occluder with too few points raises `An occluder needs at least 2 points, and 3 when it is closed.`

```lua
local lighting2d = require('haylen.lighting2d')

local lamp = lighting2d.newLight({x = 0, y = 0, radius = 300, castsShadows = true})
local wall = lighting2d.newOccluder({points = {100, -50, 100, 50}, closed = false})
print(lamp:shadowedAt(200, 0, {wall}), lamp:shadowedAt(50, 0, {wall}))
```

## Occluder2D

An `Occluder2D` is an outline that blocks the lights with shadows. Its points are local to its position, rotation and scale. The function [`graphics2d.drawOccluder`](graphics2d.md) draws it in a lit canvas, and also takes a table with the same keys. A body of [`haylen.physics2d`](physics2d.md) gives the occluders of its shapes with [`body:occluders()`](physics2d.md#bodyoccluders). Drawing an occluder with too few points raises `An occluder needs at least 2 points, and 3 when it is closed.`, and one with a number that is not finite raises `The points, the position, the rotation and the scale of an occluder must be finite numbers.`

### lighting2d.newOccluder(properties)

Creates an [`Occluder2D`](#occluder2d) with the [properties](#properties-1) of the table over the defaults. The table is optional, and an `Occluder2D` in its place makes a copy. Unknown keys raise `Unknown option "<key>".`, and a flat list of points with an odd count or a value that is not a number raises `A flat list of points needs two numbers per point.`

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local pillar = lighting2d.newOccluder({points = {{-15, -15}, {15, -15}, {15, 15}, {-15, 15}}, cull = 'counterClockwise'})
local lamp = lighting2d.newLight({x = -200, y = 0, radius = 500, castsShadows = true})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF101018'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF707070')
        for index = 0, 3 do
            pillar.x, pillar.y = index * 90, (index % 2) * 120 - 60
            graphics2d.drawRect({pillar.x - 15, pillar.y - 15, 30, 30}, '#FF303030', {layer = 1})
            graphics2d.drawOccluder(pillar)
        end
        graphics2d.drawLight(lamp)
    end,
})
```

### lighting2d.occludersFromMap(map, layer)

Returns a list of occluders, one for each object of the named object layer of a [Tiled](tiled.md#map2d) map, or of every object layer when `layer` is `nil`. The occluders are in world coordinates, with the offsets of the layer and its groups. Rectangles, tile objects, ellipses, capsules and polygons make closed occluders, and polylines open ones. A tile object outlines its image where it draws. Points and text have no outline and make no occluder. A name that is not an object layer raises `The map has no object layer named "<name>".`

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/level.tmj'))
local renderer = graphics2d.newTileMapRenderer(map)
local walls = lighting2d.occludersFromMap(map, 'walls')
local camera = graphics2d.newCamera()
local lamp = lighting2d.newLight({x = 200, y = 150, radius = 500, castsShadows = true})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF101018'})
        renderer:draw(camera)
        for _, wall in ipairs(walls) do
            graphics2d.drawOccluder(wall)
        end
        graphics2d.drawLight(lamp)
    end,
})
```

### Properties

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of Vec2 | empty | The outline, as a list of vectors or as a flat list of numbers, two per point. Reading it returns a list of vectors. |
| `closed` | boolean | `true` | Joins the last point to the first. A closed occluder needs 3 points and an open one 2. |
| `cull` | string | `'disabled'` | `'disabled'`, `'clockwise'` or `'counterClockwise'`: the edges that the light sees wound that way on the screen cast no shadow, where an occluder that a negative scale mirrors counts as before its mirroring. |
| `mask` | integer | `1` | The bits that the shadow masks of lights test. |
| `x`, `y`, `position` | number, Vec2 | `0` | Where the points go. |
| `rotation` | number | `0` | Turns the points, in radians. |
| `scaleX`, `scaleY` | number | `1` | Scale the points. |

```lua
local lighting2d = require('haylen.lighting2d')

local gate = lighting2d.newOccluder({points = {{0, 0}, {60, 0}, {60, 10}, {0, 10}}, mask = 2})
gate.position = {200, 100}
gate.scaleX, gate.scaleY = 2, 1
gate.cull = 'clockwise'
print(#gate.points, gate.closed, gate.mask)
```

### occluder:worldPoints()

Returns the points in world coordinates, through the scale, the rotation and the position.

```lua
local lighting2d = require('haylen.lighting2d')

local door = lighting2d.newOccluder({points = {0, 0, 40, 0}, closed = false, x = 100, y = 50, rotation = math.pi / 2})
for _, point in ipairs(door:worldPoints()) do
    print(point.x, point.y)
end
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | Raised by `lighting2d.newLight`, as its section explains. |
| `An occluder needs at least 2 points, and 3 when it is closed.` | Raised by `light:shadowedAt`, as its section explains. |
| `The points, the position, the rotation and the scale of an occluder must be finite numbers.` | An occluder that `graphics2d.drawOccluder`, `light:shadowedAt` or `lighting2d.illuminate` takes holds a number that is not finite. |
| `A flat list of points needs two numbers per point.` | Raised by `lighting2d.newOccluder`, as its section explains. |
| `The map has no object layer named "<name>".` | Raised by `lighting2d.occludersFromMap`, as its section explains. |
