# 💡 Lighting

This guide explains how to light a 2D scene with the module `haylen.lighting2d`. It is for developers who want night scenes, torches, flashlights, glowing magic or shadows behind walls. It covers lit canvases, the kinds of lights, how a light chooses what it reaches, how surfaces take light, shadows, the light questions that gameplay asks and what lighting costs. The [`haylen.lighting2d` reference](../lua-api/lighting2d.md) lists every function, property and error, and the [rendering guide](graphics.md#lighting) describes the passes on the GPU.

## A lit canvas

Lighting happens in a lit canvas. A world canvas or a render target canvas of [`haylen.graphics2d`](../lua-api/graphics2d.md) becomes lit when you give it an `ambientLight` color. Canvases without it draw as usual, so the score and the menus of the screen canvas stay unlit while the world behind it is dark.

The engine draws the lights into an image of their own, the light map, which starts at the ambient color, and then multiplies the colors of the scene by it. So a light brightens what is there and never draws over it.

So the ambient color sets the mood. White shows the scene as it is. A dark blue turns it into a night where only the lights show color.

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local lamp = lighting2d.newLight({x = 0, y = 0, radius = 300, color = '#FFFFD890'})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF182030'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF6A8A5A')
        graphics2d.drawLight(lamp)
    end,
})
```

## Lights

Create a light once with `lighting2d.newLight` and draw it in every frame with `graphics2d.drawLight`. A `Light2D` keeps all its settings, and you change them through its properties, such as `lamp.x` or `lamp.intensity`. The function `graphics2d.drawLight` also takes a plain table with the same keys, which suits a light that lives for one frame.

There are three types of light:

| Type | What it lights |
| --- | --- |
| `'point'` | A circle around its position, up to its `radius`. It fades from the center through its `texture`, or through a smooth radial falloff without one. |
| `'spot'` | The part of a point light inside a cone that points along its `rotation`. It is full inside `innerConeAngle` and fades out at `outerConeAngle`. Both are in radians from its direction, so the cone spans twice each, as those of the [spot lights of 3D](../3d/lighting.md) do. |
| `'directional'` | The whole canvas, like the sun. Its `rotation` is the direction the light travels. Position, radius, texture and scale do not apply. |

A light texture gives a point or spot light any shape, such as a window or a lantern pattern. Its colors tint the light and its alpha is the strength. Turn the shape with `rotation` and stretch it with `scaleX` and `scaleY`.

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local sun = lighting2d.newLight({type = 'directional', rotation = 0.6, color = '#FFFFF0D8', intensity = 0.4})
local flashlight = lighting2d.newLight({type = 'spot', x = -300, y = 0, radius = 700, innerConeAngle = 0.15, outerConeAngle = 0.35, intensity = 2})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF303848'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF4E7A3A')
        graphics2d.drawLight(sun)
        graphics2d.drawLight(flashlight)
    end,
})
```

## Blend modes

The `blend` of a light says how it changes the light map:

- `'add'` brightens the light map. It is the default and suits most lights.
- `'subtract'` darkens it, for a spot of darkness or a curse that eats light.
- `'mix'` replaces the light map by the strength of the light. It suits a colored pool of light over a room that is already lit.
- `'max'` keeps the brighter of the light map and the light in each color channel. Torches whose circles overlap then light the overlap no more than the brightest of them, which many tile games want.

## Light beyond white

The light map holds light in floating point when the graphics device can render and blend such images. The function `graphics2d.hdrLighting()` tells whether it can. It can on Metal, Direct3D, Vulkan, desktop OpenGL and WebGPU. On OpenGL ES and WebGL2 it needs an extension of the driver, `EXT_color_buffer_float` or `EXT_color_buffer_half_float`.

With floating point, light can go past 1. An `intensity` of 3, or lights that overlap, brighten the scene beyond its unlit colors. A subtracted light can also take the light map below 0. Without floating point, the light map stops at white.

## What a light reaches

By default every light reaches every draw. Masks and layers limit that, such as a lamp that lights the floor of its room but not the roof above it.

- Each draw has a `lightMask` and each light an `itemMask`. A light reaches a draw when the two masks share a bit. Both are 1 unless you change them, so masks only matter once you do.
- Each light has a layer range, from `layerMin` to `layerMax`. A light reaches a draw only when the layer of the draw lies in that range.

Light masks and item masks have 8 bits. Shadow masks and occluder masks, described below, have 32 bits. Layer ranges tell the layers from -128 to 127 apart, and count a layer beyond them as the nearest end.

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local roomLamp = lighting2d.newLight({x = 0, y = 0, radius = 400, itemMask = 2, layerMax = 4})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF101018'})
        graphics2d.drawRect({-300, -200, 600, 400}, '#FF806040', {lightMask = 2, layer = 1})
        graphics2d.drawRect({-300, -260, 600, 60}, '#FF404060', {lightMask = 1, layer = 5})
        graphics2d.drawLight(roomLamp)
    end,
})
```

## How surfaces take light

Draws take light through the draw options of [`haylen.graphics2d`](../lua-api/graphics2d.md#draw-order). Unlit canvases ignore these options.

- The option `normalMap` gives a sprite a second texture with the same layout as its texture. Its red and green hold the x and y of the surface normal, the direction the surface faces, with y pointing up the image. The values go from 0 for -1 to 255 for 1, and a map whose green points down [has to be turned first](../3d/coordinates.md#normal-textures). A normal-mapped sprite takes light by the angle the light reaches it at, so bricks and armor show their bumps.
- The `height` of a light lifts it above the canvas, which changes that angle.
- The option `specular` sets how shiny a surface is, scaled by the alpha of the normal map, and `shininess` how tight its highlights are.
- The option `unshaded` keeps the colors of a draw whatever the light.
- The option `emission` makes a draw glow by that strength on top of the light, for eyes, screens and fire. With `emission = 1` a draw shows its full colors even in the dark.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local wall = assets.texture('walls/bricks.png')
local bumps = assets.texture('walls/bricks-normal.png')
local torch = lighting2d.newLight({x = 120, y = -40, radius = 360, height = 40, color = '#FFFFC080'})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF141824'})
        graphics2d.draw(wall, 0, 0, {normalMap = bumps, specular = 0.6, shininess = 24})
        graphics2d.drawCircle(120, -40, 8, '#FFFFD060', {emission = 1})
        graphics2d.drawLight(torch)
    end,
})
```

## Shadows

A light with `castsShadows = true` is blocked by occluders. An occluder is an outline, a list of points, that you draw with `graphics2d.drawOccluder` in the same canvas as the light. Create it once with `lighting2d.newOccluder`. Its points are local to its position, rotation and scale, so the occluder of a moving object copies the place of the object in every frame.

For each shadowed light, the engine casts a shadow map in every frame. It is a row of 1024 texels. Around a point or spot light, each texel holds the distance to the nearest occluder in one direction. For a directional light, each texel holds the depth of the nearest occluder along the light at one point across the canvas, so its shadows run across the whole view. After the map come smaller copies of it, each half as wide as the one before, whose texels keep the nearest occluder of the two texels they cover.

These settings shape the shadows:

- The `shadowFilter` softens the edges. A pixel tests a window of texels centered on it, and counts every texel by how much of it the window covers. So the edge of a shadow fades smoothly, without stripes, and moves smoothly with the light instead of in steps of whole texels. With `'none'` the window is one texel wide, which still fades the edge over a texel, and `'pcf5'` and `'pcf13'` make it 5 and 13 texels wide. The `shadowSmoothness` widens the window by that many times its width more. The window is never narrower than one pixel, so a shadow edge near its light stays smooth too. A wide window reads a smaller copy of the map, so it costs no more than a narrow one.
- The `shadowColor` is the light that shadowed pixels still get. Its alpha sets how dark the shadows are.
- The `shadowMask` of a light and the `mask` of an occluder choose which occluders block which lights. An occluder casts the shadow of a light when the two masks share a bit.

Every edge of an occluder casts a shadow, unless its `cull` mode skips the edges that the light sees wound one way. Take a box whose points go clockwise on the screen. With `cull = 'counterClockwise'` it skips the edges that face the light, so the box stays lit and only what lies behind it is dark. Without culling, the box sits in its own shadow. An occluder that a negative scale mirrors, such as the one of a character that turns around, keeps the shadow it had, turned with it. Some edges have a line that passes through the light, such as the two edges of a corner the light sits on. Such an edge shows the light only its side and casts no shadow, while the other edges still do.

Occluders and lights belong to the canvas you draw them in. Each lit canvas casts the shadows of its own lights from its own occluders.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local torch = lighting2d.newLight({x = -150, y = 0, radius = 420, color = '#FFFFC080', intensity = 1.4, castsShadows = true, shadowFilter = 'pcf13', shadowSmoothness = 1})
local crate = lighting2d.newOccluder({points = {-20, -20, 20, -20, 20, 20, -20, 20}, cull = 'counterClockwise'})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF141824'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF6A6A62')
        graphics2d.drawRect({-20, -20, 40, 40}, '#FF5A4A3A', {layer = 1})
        graphics2d.drawOccluder(crate)
        torch.intensity = 1.4 * lighting2d.flicker(haylen.elapsed(), {seed = 2})
        graphics2d.drawLight(torch)
    end,
})
```

## Occluders from bodies and maps

Drawing the outline of every wall by hand is slow work. Two helpers build occluders from what the level already has:

- `body:occluders()` of [`haylen.physics2d`](physics.md) returns one occluder for each part of the shape of a body. For a body that moves, copy its position and rotation to the occluders in every frame.
- `lighting2d.occludersFromMap(map, layer)` returns one occluder for each object of an object layer of a map of [`haylen.tiled`](tiled.md). The tile collision of a map, which `world:addTileCollision(map)` turns into bodies, gives occluders through `body:occluders()` too.

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, crate, shadows, camera, lamp

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        crate = world:addBody({position = {0, -200}, shape = physics2d.newBox({40, 40})})
        shadows = crate:occluders()
        camera = graphics2d.newCamera()
        lamp = lighting2d.newLight({x = -250, y = 0, radius = 600, castsShadows = true})
    end,
    update = function(self, dt)
        world:step(dt)
        for _, shadow in ipairs(shadows) do
            shadow.x, shadow.y, shadow.rotation = crate.x, crate.y, crate.rotation
        end
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF181820'})
        for _, shadow in ipairs(shadows) do
            graphics2d.drawOccluder(shadow)
        end
        graphics2d.drawLight(lamp)
    end,
})
```

## Lights of nodes

A torch that a character carries has to follow the hand that holds it. In a [tree of 2D nodes](nodes.md), the component `light2d` is a light of its node and the component `occluder2d` an outline of its node. Both move, turn and scale with the node, so no code copies a place in every frame. They belong to no group of components, so one node can show a sprite, shine and cast a shadow at once.

When `tree:draw()` draws into a lit canvas, it draws the lights and the occluders of the visible nodes with everything else, in the order of the tree. In a canvas without lighting it leaves both out. Lights and occluders that you draw by hand with `graphics2d.drawLight` and `graphics2d.drawOccluder` join them in the same canvas, and each kind shades the other.

A light whose reach is outside the view does not draw. An occluder outside the view still draws, because a wall that you do not see can shade the floor that you do see, so the count of drawn occluders does not fall when the camera moves away from them. Each light leaves out the occluders past its reach, so a far wall costs little.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local tree, guard, flame

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        guard = tree:add({name = 'guard', x = -200, components = {sprite2d = {texture = 'units/guard.png'}}})
        flame = guard:add({name = 'flame', x = 16, y = -12, components = {light2d = {radius = 320, color = '#FFFFC080', castsShadows = true, shadowFilter = 'pcf13'}}}):component('light2d')
        tree:add({name = 'pillar', components = {occluder2d = {points = {{-20, -20}, {20, -20}, {20, 20}, {-20, 20}}, cull = 'counterClockwise'}}})
    end,
    update = function(self, dt)
        guard.x = guard.x + 30 * dt
        flame:set('intensity', 1.2 * lighting2d.flicker(haylen.elapsed(), {seed = 1}))
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF141824'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF6A6A62', {layer = -1})
        tree:draw()
    end,
})
```

## Light in gameplay

The same falloff, cones and shadows also answer questions on the CPU. A stealth game uses them to tell whether a guard can see the player in the dark.

- `light:strengthAt(x, y)` tells how strongly a light reaches a point, from 0 to 1.
- `light:shadowedAt(x, y, occluders)` tells whether occluders hide a point from a light.
- `lighting2d.illuminate(ambient, lights, x, y, {occluders = occluders})` returns the color that the ambient color and a list of lights leave at a point behind the occluders. It works as the light pass does, without normal maps. Compare it with a threshold to decide whether a character is visible.
- `lighting2d.illuminateNodes(ambient, tree, x, y)` returns the same color for the lights and the occluders of the nodes of a tree.
- `lighting2d.falloff(distance)` returns the radial falloff curve of lights without a texture, for a light meter that sums nearby lamps.

```lua
local lighting2d = require('haylen.lighting2d')

local lamps = {lighting2d.newLight({x = 0, y = 0, radius = 200, castsShadows = true}), lighting2d.newLight({x = 150, y = 0, radius = 120})}
local pillar = lighting2d.newOccluder({points = {40, -20, 60, -20, 60, 20, 40, 20}})
local playerX, playerY = 90, 0
local seen = lighting2d.illuminate('#FF101020', lamps, playerX, playerY, {occluders = {pillar}})
print(seen.r > 0.5 and 'The guard sees you.' or 'You are hidden.')
```

## Flickering flames

The function `lighting2d.flicker(time, options)` returns a number between `1 - amount` and 1 that wavers like a flame. Multiply the intensity or the radius of a torch by it. It comes from smooth noise and gives the same value for the same time, options and seed, so a replay shows the same flames. Give each torch its own `seed` so they do not flicker in step.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local candles = {lighting2d.newLight({x = -100, radius = 120, color = '#FFFF9040'}), lighting2d.newLight({x = 100, radius = 120, color = '#FFFF9040'})}

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF101830'})
        for index, candle in ipairs(candles) do
            candle.intensity = lighting2d.flicker(haylen.elapsed(), {speed = 6, amount = 0.2, seed = index})
            graphics2d.drawLight(candle)
        end
    end,
})
```

Particle emitters of [`haylen.particles2d`](particles.md) carry lights of their own, which flicker the same way and draw only in lit canvases.

## Performance

- Lights draw as instances of one buffer that the frame writes once. Neighbouring lights of one blend mode and texture cost one draw call, so hundreds of lights cost a few. Draw the lights of one kind together.
- Shadow maps are cast on the CPU, in parallel on the task pool, into one atlas that the frame uploads once. Their cost grows with the number of shadowed lights times the occluder edges within their reach. Leave `castsShadows` off for small lights that do not need them.
- Each lit canvas keeps its own render targets at the pixel size of the canvas. Light one world canvas and draw the HUD unlit.

### The images of a lit canvas

The draws of a lit canvas fill four images at once: their colors, their glow, the surface they show and the masks and layer that lights test, as the [rendering guide](graphics.md#lighting) describes. Every draw blends all four with its own blend mode, as OpenGL and WebGL2 must. A draw that covers what lies below, with the blend `'alpha'`, `'premultiplied'` or `'opaque'`, writes its surface, masks and layer where it covers more than half of a pixel. A draw that adds to, multiplies or screens what lies below writes nothing into them, so the lights still reach what it lies over, and an additive glow brightens a lit wall instead of darkening it. A multiplying draw also leaves the glow alone. A canvas whose draws need none of the glow, the surfaces and the masks fills only the colors: no draw emits light, is unshaded, has a normal map or a material, and every light reaches every draw as it reaches the background. Its lights then light every pixel alike, which gives the same image for less work. A lit canvas also keeps a light map, an image of how much light reaches each pixel. The light map starts at the ambient color. Every light you draw then changes it, in the order you draw them. At the end, the canvas multiplies the colors of the scene by the light map and adds the glow of the draws that emit light.

## From C++

The C++ types are `haylen::lighting2d::Light2D`, `Occluder2D` and `LightFlicker2D` in `haylen/2d/lighting/`. The methods `Renderer2D::drawLight` and `Renderer2D::drawOccluder` of `haylen::graphics2d` draw them into a lit canvas, `Light2D::isShadowedAt` answers the shadow question on the CPU, and `Light2D::illuminate` tells the light at a point. The class `Graphics2DPlugin` registers `light2d` and `occluder2d`, and its `illuminate` tells the light that the nodes of a tree leave at a point. A plugin that adds a light or an occluder of its own to nodes derives its pool from `graphics2d::LitPool2D`.

```cpp
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"

class Cellar final : public haylen::core::Scene {
  public:
    void render(haylen::core::Engine& engine) override {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera, {.ambientLight = haylen::math::Color::fromHex(0x141824FF)});
        renderer.drawLight(lamp);
    }

  private:
    haylen::graphics2d::Camera2D camera;
    haylen::lighting2d::Light2D lamp{.radius = 300.0F, .castsShadows = true};
};
```

## Lights from plugins

Plugins of every language that calls C light the game through three services of the plugin contract:

- The service `haylen.nodes.Trees` adds the components `light2d` and `occluder2d` to the nodes of the app, and changes and removes them. A light that a plugin hangs under a node of the app follows that node.
- The service `haylen.lighting2d.Lighting2D` answers how much light the nodes of a tree leave at a point, as `lighting2d.illuminateNodes` does.
- The service `haylen.graphics2d.Canvases2D` lights a canvas of the plugin. A canvas that `beginWorld`, `beginTarget` or `beginTargetWorld` opens with `lit` set starts from its `ambientLight`, and `drawLight` and `drawOccluder` add to it. Each of its lights holds every value of its own, so the plugin sets the `scale`, the `intensity`, the `itemMask` and the layers too.

This function of C tells whether a guard sees the hero. The plugin requires the service, as [the engine part](../core/extending.md#the-engine-part) of a plugin shows for others.

```c
#include <string.h>

#include "haylen/contract/c/HaylenLighting2D.h"

// The guard sees what gets more than a third of the full light.
static HaylenResult seesHero(HaylenObject lighting, uint64_t tree, HaylenVec2 hero, bool* seen, HaylenError* error) {
    const HaylenLighting2DLighting2DTable* table = (const HaylenLighting2DLighting2DTable*)lighting.table;
    HaylenLighting2DLighting2DQuery query;
    HaylenColor light;
    memset(&query, 0, sizeof query);
    query.header.type = HAYLEN_LIGHTING2D_LIGHTING2D_QUERY_TYPE;
    query.lightMask = 1;
    query.shadows = true;
    const HaylenResult result = table->illuminate(lighting.self, tree, hero, &query, &light, error);
    if (result == HAYLEN_RESULT_OK) {
        *seen = light.r > 0.33F;
    }

    return result;
}
```
