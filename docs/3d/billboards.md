# 🪧 Billboards, sprites and text in the world

This guide explains the flat things of a 3D world: sprites, which show a picture or a frame of a sprite sheet, and texts, which show the same fonts, styles and markup as the text of 2D. It covers how they become meters, how they face the camera or keep their size on the screen, how a sprite sheet plays on a sprite, how text runs along a curve, how nodes carry both, and what they cost.

## Which one to use

| Need | Use |
| --- | --- |
| A tree, a character of a sheet, a marker or a spark that belongs to the world | A [`Sprite3D`](../lua-api/graphics3d.md#sprite3d) |
| A sign on a wall, a name over a head, words around a drum | A [`Text3D`](../lua-api/graphics3d.md#text3d) |
| A GUI with buttons, lists and fields on a wall, a machine or a curved screen | A [panel of GUIs](world-guis.md) |
| What a character says, for people who do not hear it | [Captions](world-guis.md#captions) |
| A GUI with buttons, bars and focus over a thing of the world | An [anchor](anchors.md) with a GUI of `haylen.ui` |
| Thousands of sparks, puffs or leaves with a life of their own | An emitter of [particles](particles.md) |
| Letters with depth, made of a mesh | The [text of the primitives](meshes.md#primitives) |

## A sprite in the world

A sprite is a flat picture that `world:addSprite` adds to a [render world](render-worlds.md). Its pixels become meters by `pixelsPerMeter`, 100 by default, so a picture 200 pixels tall stands 2 meters tall. The `pivot` is the point of the picture that lies at the origin of its `transform`, from the top left at `(0, 0)` to the bottom right at `(1, 1)`, so the pivot `(0.5, 1)` stands a tree on the ground.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world = graphics3d.renderWorld(scene.world(self))
local pine = world:addSprite({
    texture = assets.texture('trees/pine.png', {filter = 'linear', mipmaps = true}),
    pixelsPerMeter = 128,
    pivot = m.vec2(0.5, 1),
    billboard = 'cylindrical',
    transform = m.compose({4, 0, -3}),
})
print(pine.worldSize) -- The width and the height in meters.
```

A sprite shows both of its sides, casts no shadow and shows its own colors, whatever the lights of the world. The option `lit` lets the lights reach it, `castsShadows` gives it a shadow, and `color` multiplies its picture. The `alphaMode` is `'blend'`, which draws soft edges in the order of the view. A crowd of sprites with hard edges, such as a forest, takes `'mask'`, which keeps the pixels above `alphaCutoff`, writes depth and needs no order.

## How it faces the camera

The option `billboard` of a sprite and of a text says how it turns:

| Value | What it does | Such as |
| --- | --- | --- |
| `'none'` | Stays as its transform turns it. This is the default. | A poster on a wall |
| `'spherical'` | Faces the camera from every side. Of the turn of its transform only the lean to the side stays, so the name of a hero who walks away stays upright. | A name, a marker, a glow |
| `'cylindrical'` | Turns around the y axis of its transform alone. | A tree, a character of a sheet, a beam |

Each view turns the billboards toward its own camera on the GPU. So a split screen, a mirror and the two eyes of a headset each see the right side, and no code runs for a billboard when the camera moves.

With `screenSize`, a pixel of the picture or of the text covers one point of the screen at any distance, so the name over a character stays readable from far away. Without `depthTest`, it draws over whatever stands in front of it, as the marker of an objective does. The `renderOrder` orders the billboards that blend over each other, as it does for a [material](materials.md#what-a-material-says).

```lua
local name = world:addText({
    text = 'Ada',
    style = {size = 22, outlineWidth = 3, outlineColor = '#FF241733'},
    billboard = 'spherical',
    screenSize = true,
    depthTest = false,
})

function Scene:update()
    name.transform = m.compose(hero.worldPosition + m.vec3(0, 1.9, 0))
end
```

## Pick a billboard

A ray passes the sprites and the texts, since a name or a glow over a character should not take the tap that is meant for the character. A billboard with `pickable = true` meets the rays of [`world:raycast`](render-worlds.md#picking), as the marker of a shop that a person taps does. The ray meets the whole rectangle of the picture or of the text, also where the picture is transparent.

The option `camera` of the ray names the camera that the person looks through, so the ray meets the billboard turned and sized as that camera shows it. Without it, a billboard faces the start of the ray, and a ray never meets one whose `screenSize` is `true`, since only a camera gives it a size in the world.

```lua
local shop = world:addSprite({texture = pin, billboard = 'spherical', screenSize = true, depthTest = false, pickable = true})

local hit = world:raycast(camera:ray(input.mousePosition()), {camera = camera})
if hit and hit.part == shop then
    print('The person tapped the shop.')
end
```

## Play a sprite sheet

The `frame` of a sprite is a rectangle of its texture, in pixels, or a frame of an [animation of sprites](../lua-api/animation2d.md#animframedataindex). The table of `animation:frameData(index)` carries the offset and the size of the original picture of a trimmed frame, so the picture never jumps between frames, and the pivot of its slice, which takes the place of the pivot of the sprite. That pivot mirrors with `flipHorizontal` and `flipVertical`, so a character that turns around stays on its feet.

```lua
local atlas = assets.load('animation-2d/fighter.json', 'spriteAtlas2d', {filter = 'linear', mipmaps = true})
local walk = atlas:animation('walk')
local fighter = world:addSprite({texture = walk.texture, frame = walk:frameData(1), pixelsPerMeter = 290, billboard = 'cylindrical'})
local time, shown = 0, 1

function Scene:update(dt)
    time = time + dt
    local frame = walk:frameAt(time)
    if frame ~= shown then
        shown = frame
        fighter.frame = walk:frameData(frame)
    end
end
```

## Text in the world

A text is laid out by the fonts, the shaping and the [text styles](../lua-api/graphics2d.md#text-style) of 2D, with their outlines, shadows, gradients, emoji and wrapping. Its `size` and every other length of its style are pixels, which `pixelsPerMeter` turns into meters, so a size of 40 at 100 pixels for each meter gives letters whose em square, the box that a font draws each letter in, is 40 centimeters tall. The letters stay sharp at any distance, since they draw through the distance fields of their fonts.

```lua
local sign = world:addText({
    text = 'Harbor',
    style = {size = 40, color = '#FFFFE9A8', align = 'center'},
    anchor = m.vec2(0.5, 0.5),
    transform = m.compose({0, 2.3, -0.89}),
})
sign.text = 'Closed'
sign:setStyle({size = 40, color = '#FFF0473E'})
```

The `anchor` is the point of the block of the text that lies at the origin of its transform. The style takes no anchor, rotation, scale or pixel snap, since the anchor and the transform of the text do their work.

A [rich text](../graphics/text.md#markup) of `text.newRichText` takes the place of the text and its style, with its colors, images, links, effects and typewriter. The app updates it as it does in 2D, and one rich text may show in the world and in 2D at once.

```lua
local words = text.newRichText('[b][gradient=#FFFFE9A8,#FFFFC93C]Harbor[/gradient][/b] [wave]opens[/wave]', {size = 40})
world:addText({richText = words, transform = m.compose({0, 2.3, -0.89})})

function Scene:update(dt)
    words:update(dt)
end
```

Text needs the feature `vertexColors` in the list `graphics3d.features` of `haylen.json`, as the [rendering guide](rendering.md#features-of-3d) explains. An app without the list has every feature.

Text with `screenSize` grows with the text size of the system, and the letters of every text take an outline that stands out from their color while the system asks for more contrast. The options `followsTextScale` and `followsContrast` turn each off, as the [accessibility guide](accessibility.md#text-and-guis-of-the-world) explains.

## Text along a curve

A [`TextPath3D`](../lua-api/graphics3d.md#textpath3d) lays the lines of a text along a curve of `haylen.math`, such as a closed spline around a drum. The baseline of the first line sits on the curve, every letter turns with it, and the tops of the letters point along its normals. The option `up` picks the side they point to, and the normals turn with the curve as little as they can. The `alignment` starts the text at the start of the curve, centers it or ends it at the end, `offset` slides it along the curve and `distance` lifts it off the curve. Letters past the end of an open curve do not show, and a closed curve goes around.

```lua
local circle = {}
for index = 1, 24 do
    local angle = (index - 1) / 24 * math.pi * 2
    circle[index] = m.vec3(math.sin(angle) * 0.42, 0, math.cos(angle) * 0.42)
end
local rim = graphics3d.newTextPath(m.spline3d(circle, {closed = true}))
local round = world:addText({text = 'Round one, ring the bell!', style = {size = 24}, path = rim})

function Scene:update(dt)
    rim.offset = rim.offset + 0.12 * dt
    round.path = rim
end
```

A text takes a copy of its path, so the app gives it the path again after it changes one. A text along a path stays on its curve, so it takes no `billboard` mode and no `screenSize`.

## On nodes

The `sprite3d` and `text3d` components of a [3D node](nodes.md#components) show a sprite and a text at the world transform of their node. Their properties are the options above, which tweens animate, scenes save and the inspector shows. The texture and the font load by their package paths, and [`graphics3d.setTexture`](../lua-api/graphics3d.md#graphics3dsettexturecomponent-texture) and [`graphics3d.setFont`](../lua-api/graphics3d.md#graphics3dsetfontcomponent-font) give a component what the app made itself.

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local hero = tree:add({name = 'hero'})
hero:addComponent('sprite3d', {texture = 'heroes/ada.png', pivot = m.vec2(0.5, 1), billboard = 'cylindrical'})
local label = hero:add({name = 'label', position = m.vec3(0, 1.9, 0)})
label:addComponent('text3d', {text = 'Ada', size = 22, billboard = 'spherical', screenSize = true})
```

## What they cost

Sprites that share a texture and the same look share one material, and those with the same pivot also share one quad, so the renderer draws a crowd of them as instances of one mesh. Another frame, color, flip or transform of a sprite writes a few numbers of its instance. Another texture or look gives it another material, and another pivot or a frame with a trim gives it another quad.

A text keeps its letters in one mesh, which draws once for each texture and look of its fonts. A new transform or color writes only its instance, while new words, another style, a rich text that plays an effect and a path that moves lay the letters out again. A text that holds still costs nothing in the next frame.

## From C++

The plugin `Graphics3DPlugin` makes a `Sprite3D` and a `Text3D` from their options, and `RenderWorld3D::addPart` adds them to a world. Both are parts of a render world, as [things with instances of their own](render-worlds.md#things-with-instances-of-their-own) explains.

<!-- example
void example(haylen::core::Engine& engine, haylen::graphics3d::RenderWorld3D& world, const haylen::graphics::Texture& texture)
-->
```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Sprite3D.hpp"
#include "haylen/3d/graphics/Text3D.hpp"

using haylen::graphics3d::Billboard3D;

const auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const auto pine = graphics.createSprite({.texture = texture, .pivot = {0.5F, 1.0F}, .billboard = {.mode = Billboard3D::Mode::Cylindrical}});
const auto name = graphics.createText({.text = "Ada", .billboard = {.mode = Billboard3D::Mode::Spherical, .screenSize = true}});
world.addPart(pine);
world.addPart(name);
pine->setTransform(haylen::math::Mat4::compose({4.0F, 0.0F, -3.0F}, {}, {1.0F, 1.0F, 1.0F}));
```
