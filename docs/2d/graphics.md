# 🖌️ 2D graphics

This guide explains how the 2D renderer of Haylen, `graphics2d::Renderer2D`, draws a frame. It is for app developers who want to know where their draws go, what each kind of draw costs and how to keep a busy scene fast. It covers canvases and their order, design units and the viewport, cameras, the draw order, batching, smooth edges, sprites, paths, lit canvases, post-processing and the effects of 2D. The [`haylen.graphics2d` reference](../lua-api/graphics2d.md) lists every function, the [rendering guide](../graphics/rendering.md) covers what every renderer shares, such as the GPU device, textures and render targets, and the [UI guide](../ui/ui.md) covers the interface that draws on top of the renderer.

## Your first picture

A scene draws in two functions. The function `render` draws the world, and `ui` draws what lies over it, such as a score. Each draw goes into a canvas, which the scene opens first. Save this as `source/main.lua` of an app, put an image at `content/sprites/hero.png` and start the app with `haylen app run`:

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local hero = graphics2d.newSprite(assets.texture('sprites/hero.png'), {x = 0, y = 0})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        hero:draw()
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Score 120', 40, 40, {size = 48})
    end,
})
```

The camera looks at the point `(0, 0)` of the world, so the hero stands in the middle of the screen, while the text sits 40 units from its top left corner. The sections [Canvases](#canvases), [Cameras and parallax](#cameras-and-parallax) and [Draw order](#draw-order) are what a first game needs. The sections that tell how the engine draws each thing are for the day that a scene gets slow.

These words come back on the whole page:

| Word | Meaning |
| --- | --- |
| Texture | An image in the memory of the GPU, the graphics processor. Its pixels are called texels. |
| Render target | A texture that the app draws into, such as a minimap. |
| Draw call | One order to the GPU to draw. A frame of few draw calls is fast, whatever the number of its sprites. |
| Batch | Draws that go to the GPU together in one draw call. |
| Instance | One of the many copies of a simple form that a draw call draws, such as one sprite of a batch. |
| Vertex | A corner of the triangles that every form is made of. |
| Pass | A run of draws into one image. A canvas with effects needs several. |
| Shader | A small program that the GPU runs for every vertex or every pixel. Its fragment stage is the part that colors the pixels. |
| Premultiplied | A color whose red, green and blue are multiplied by its alpha already. |

## How a frame is drawn

The renderer is `graphics2d::Renderer2D` (`engine/include/haylen/2d/graphics/Renderer2D.hpp`). An app does not draw on the GPU right away. It records draw commands into canvases, and the renderer keeps them until the frame ends. Then it sorts them, merges them into as few GPU draw calls as it can, uploads the data of the whole frame once and submits the frame.

A frame goes through these steps:

1. After the app updates, `Engine::frame` begins the frame of the [frame composer](../graphics/rendering.md#frame-composition) with the viewport and the `clearColor` of `haylen.json`, which begins the frame of the renderer, a source of the composer that `graphics2d::Graphics2DPlugin` owns.
2. Scenes and plugins record their draws in `render` and then in `ui`. The functions `beginWorld`, `beginScreen` and `beginTarget` open a canvas, and each one closes the canvas before it. Every draw turns its data into GPU instances or vertices at once and stores a draw item with its sort key. During a scene transition this step runs twice: once for the scenes before the change and once for the scenes after it. Each run draws inside a capture of its own image, as [scene transitions](#scene-transitions) explains.
3. The composer submits the frame, which the profiler shows as `submit`. It asks the renderer to prepare: the renderer creates the render targets that lighting, post-processing and metaballs need, casts the shadow maps of the frame on the task pool, sorts each canvas and merges its items into commands. Once the composer uploaded the textures of the frame, the renderer uploads the instance, vertex and index data of the whole frame. Each canvas then renders its offscreen passes in the order the frame recorded them, the captures render, and the world and screen canvases draw into the passes of their destinations by their order before the composer commits.
4. The method `Device::collectGarbage` destroys the GPU objects whose last handle went away during the frame.

Canvases only exist inside this window, so draws belong in `render` and `ui`, never in `update`. A draw without an open canvas raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

## Canvases

A canvas is a place that draws go into. Every draw goes into the canvas that is open. There are three kinds:

| Canvas | Started with | Coordinates | Lighting and post-processing |
| --- | --- | --- | --- |
| World | `beginWorld(camera, options)` | World units through the camera. The view covers the camera viewport, or the visible design area without one, divided by the zoom. | Yes. |
| Screen | `beginScreen(options)` | Design units of `viewport.visibleRect()`. | No. |
| Render target | `beginTarget(target, camera, options)` | World units through the camera. The view covers the camera viewport in pixels of the target, or the whole target. | Yes, composited into the target. |

Use a world canvas for the game world and a screen canvas for the menus and the HUD, the display of the score, the health and the like. Use a render target canvas for anything you want as a texture, such as a minimap or a mirror.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local mirror = graphics.newRenderTarget(256, 144)
local mirrorCamera = graphics2d.newCamera({position = {128, 72}})

scene.push({
    render = function(self)
        graphics2d.beginTarget(mirror, mirrorCamera, {clear = '#FF10202A'})
        graphics2d.drawCircle(128, 72, 40, '#FFFFD040')

        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-200, -100, 400, 200}, '#FF3A7D44')
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(mirror.texture, 20, 20, {pivotX = 0, pivotY = 0})
    end,
})
```

### The order canvases reach the screen

The engine submits canvases in two steps.

First, the offscreen work runs in the order the frame recorded it:

- The metaball fields of every canvas.
- Every render target canvas, cleared to its `clear` color or to transparent.
- The scene pass of every canvas with lighting or post-processing, followed by its light pass when the canvas is lit.
- The post-processing materials of a canvas, all but the last one.
- The composite of a render target canvas into its target.
- Every [capture](#captures), once the canvases before its end have their passes.

Second, the screen pass clears the framebuffer with the `clearColor` of `haylen.json`. It draws every world and screen canvas that no capture took, by their `order` and then in the order they began. It draws inside the rectangle of the viewport that the [scaling policy](#design-units-and-the-viewport) computes, so letterbox bars show the clear color. A world canvas draws only inside the part of that rectangle that its camera viewport covers. Render targets render first. So a screen canvas that draws the texture of a render target shows what the target recorded in the same frame, whatever the order of the two canvases.

A world canvas with lighting or post-processing reaches the screen as one image that covers its whole viewport. The image blends with the premultiplied alpha of its scene, and its clear color makes it opaque by default. So it hides everything that earlier canvases drew there, unless its clear color is transparent. Begin such a canvas before the canvases that must show on top of it, or give those canvases a higher `order`.

Every such canvas keeps render targets of its own, with the pixel size of its viewport, so split screens and minimaps light each view on its own. It keeps the scene image, and when it is lit, the light map, and the emission, surface and info images once one of its draws needs them, as [lighting](#lighting) explains. It adds a distortion map when it has distortion draws, and two more targets when it has post-processing materials, bloom or blur. Bloom and blur each add a pair of half-size targets, and a pair at every smaller size their radius reaches.

### Clear colors

Only offscreen canvases take a `clear` color. Screen canvases and world canvases without lighting or post-processing draw straight onto the screen, over what earlier canvases drew, so they reject a `clear` option with an error. A render target canvas clears to transparent by default.

### Transforms and tints

A transform moves, turns, scales and skews the next draws of the open canvas as one piece, like a card that a person picks up and tilts. The functions `graphics2d.pushTransform(transform)` and `graphics2d.popTransform()` open and close one, `Renderer2D::pushTransform` and `Renderer2D::popTransform` in C++, with a `Transform2D` of `haylen.math`. Every draw inside takes it: sprites, shapes, text, meshes, paths, strokes, nine-slices, glass, metaballs and image blends. Nested transforms compose, so the last one pushed applies first, as in a tree of nodes. Clips, fades and masks pushed under a transform lie in its coordinates too. The transform folds into the view of each draw call, so draws under one transform still merge, and a frame that pushes the same transforms as the frame before it allocates nothing. The function `graphics2d.drawBounds()`, `Renderer2D::getDrawBounds` in C++, returns the area that a draw may show under the transforms and clips around it, which tile layers, maps, node trees and repeated parallax layers use to leave out what lies outside.

Lights and occluders light the whole canvas, so they take the coordinates of the canvas, and drawing one under a transform raises an error.

A tint multiplies the color of the next draws, alpha included, so a whole card fades out or takes a color at once. The functions `graphics2d.pushTint(color)` and `graphics2d.popTint()` open and close one, `Renderer2D::pushTint` and `Renderer2D::popTint` in C++. Nested tints multiply. The tint reaches the shaders in the draw block, so it never splits a batch of draws that share it, and every material and shader that writes with `haylen_output` takes it.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
    end,
    ui = function(self)
        graphics2d.beginScreen()
        -- The card turns around its center and fades in and out.
        graphics2d.pushTransform(m.transform2d({400, 300}, math.sin(time) * 0.2))
        graphics2d.pushTint(m.color(1, 1, 1, 0.5 + math.sin(time) * 0.5))
        graphics2d.drawShape({-150, -60, 300, 120}, {radius = 16, color = '#2A9D8F'})
        graphics2d.drawText(nil, 'Level up', -110, -24, {size = 40})
        graphics2d.popTint()
        graphics2d.popTransform()
    end,
})
```

### Clips

The functions `graphics2d.pushClip(rect, radius)` and `graphics2d.popClip()` limit the next draws of the open canvas to a rectangle in the coordinates of the canvas and of the transforms pushed around the clip. A clip keeps the pixels whose centers lie inside it, and each edge rounds to the nearest pixel boundary on its own. Nested clips intersect, and a new canvas starts without clips. A draw that its clip hides whole sends nothing to the GPU, and a text sends only the glyphs that reach into its clip, so a long page in a small clip costs what its visible part costs. The effects of sprites and the draws with a material always draw, since their shaders may reach past the sprite.

A clip that stays upright and square cuts with the scissor of the GPU, which costs nothing. A clip with a `radius` rounds its corners, and a clip that a transform turns or skews keeps its shape too. Both draw what they hold into the image of a [mask](#groups-and-masks) of their shape, a rounded rectangle whose edge fades over one pixel like every curve, inside a scissor of their bounds. So they cost what a mask costs, and a group or a mask that begins inside such a clip ends before the clip pops. A picture alone needs no such clip: a [shape](#shapes-and-smooth-edges) with the `texture` and the `source` of the part that shows draws it with round corners in one quad, as the images of the UI do.

Every canvas also covers whole pixels of its destination. The viewport of the screen starts and ends on pixel boundaries, and so does the part of the screen that a camera viewport covers. So the canvases of a split screen share their edges without a gap.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushClip({100, 100, 300, 80})
        graphics2d.drawText(nil, 'This line stops at the edge of its box', 100, 110, {size = 40})
        graphics2d.popClip()
        -- A card with rounded corners keeps the picture inside its corners.
        graphics2d.pushClip({100, 220, 300, 160}, 24)
        graphics2d.drawRect({100, 220, 300, 160}, '#E9C46A')
        graphics2d.drawCircle(380, 240, 80, '#E76F51')
        graphics2d.popClip()
    end,
})
```

### Fades

A fade makes the next draws of the open canvas transparent toward the edges of a rectangle, so whatever lies below them shows through. It is a mask on the alpha of the draws, not a color painted over them. Each edge of the rectangle has a strength from 0 to 1: the alpha of a draw at that edge drops by the strength, and grows back to full over the length of the fade. The functions `graphics2d.pushFade(rect, options)` and `graphics2d.popFade()` open and close a fade, `Renderer2D::pushFade` and `Renderer2D::popFade` in C++. The areas of `haylen.ui` that scroll fade their content this way along the edges where it continues.

Every program that draws into a canvas takes the fade: sprites, text, meshes, shapes, materials, image blends, metaballs and the images of groups. The fragment shader multiplies the alpha it writes by the coverage of every edge, so a rounded card, its border, its shadow and its text fade alike. A fade does not clip, so pair it with a clip when the draws must stop at the rectangle. Nested fades multiply, and a group fades its whole image once instead of each draw inside it.

A draw takes only the edges whose fade reaches into its clip, so a draw away from every fading edge pays nothing for the fade. One draw takes at most eight edges at once, which covers four nested lists that each fade along both of their ends. Draws that share their fade and their clip still merge into one draw call.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({100, 100, 400, 300}, '#3050A0')
        graphics2d.pushClip({100, 100, 400, 300})
        graphics2d.pushFade({100, 100, 400, 300}, {length = 60, top = 1, bottom = 1})
        for row = 0, 9 do
            graphics2d.drawText(nil, 'Row ' .. row, 120, 80 + row * 40, {size = 32})
        end
        graphics2d.popFade()
        graphics2d.popClip()
    end,
})
```

## Design units and the viewport

An app draws and lays out in design units, not in pixels. The `design` section of `haylen.json` sets the design size, 1920 by 1080 units by default, and a scaling policy, `expand` by default. The viewport maps the design area onto the real framebuffer by that policy, so the same layout fits a phone, a tablet and a desktop window. The [`haylen.viewport` reference](../lua-api/viewport.md#scaling-policies) lists the policies, and `viewport.setScaling` and `viewport.setDesignSize` change them while the app runs.

Three rectangles describe the mapping:

- The visible rectangle, `viewport.visibleRect()`, is the part of the design space that the screen shows, in design units. With `expand` it can start at negative coordinates and reach past the design size. Screen canvases draw in this space, and a camera without a viewport shows this area divided by its zoom.
- The safe rectangle, `viewport.safeRect()`, is the visible area that no notch, rounded corner, system bar or native view covers. Put buttons and important HUD text inside it.
- The pixel rectangle, `viewport.pixelRect()`, is the part of the framebuffer that shows the visible rectangle, on whole pixels. Outside it, the letterbox bars of `fit` and `pixelPerfect` show the clear color.

An app whose `orientation` in `haylen.json` is `any` turns its design with the screen. A design taller than wide, such as 440 by 956 units, lays out as 956 by 440 units on a screen wider than tall, and turns back when the screen does. So a phone on its side keeps the size of the design units and the UI lays out again for the wide screen, as a native app does, instead of shrinking the whole design to fit the short side. An app of one orientation keeps its design as it is. `viewport.designSize()` returns the turned size.

The engine recomputes the viewport at the start of every frame, so a resize or a rotation shows from the next frame on. Pointer and touch positions arrive in design units already. Inside a world canvas, `graphics2d.canvasUnitSize()` tells how long one design unit of the screen is in world units, so outlines keep one thickness at any zoom.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local viewport = require('haylen.viewport')

scene.push({
    ui = function(self)
        local safe = viewport.safeRect()
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Lives 3', safe:left() + 24, safe:top() + 24, {size = 40})
        graphics2d.drawText(nil, 'Pause', safe:right() - 24, safe:top() + 24, {size = 40, anchor = {1, 0}})
    end,
})
```

## Cameras and parallax

A camera, `graphics2d::Camera2D`, decides which part of the world a world or render target canvas shows. Its position is the point the view shows, which the app sets or a camera rig moves after a target. A camera rig, `graphics2d::CameraRig2D`, moves its camera toward a target through these steps:

- The dead zone, an area where the target moves without moving the view.
- The drag margins on each side, with their drag offset.
- The look-ahead, which leads the target by its velocity.
- The smoothing, `off`, `position` or `positionAndLimits`, which eases the view toward its goal.
- The limits of the camera, which the smoothing `positionAndLimits` eases into.

The kind of a rig says what it follows. A rig of the kind `follow` follows one target, or the middle of several targets with a zoom that fits them all. A rig of the kind `zones` follows a target through the zones of a level. A zone is an area that gives the camera its own limits, which default to the area, its own zoom and its own offset while the target is inside it. Where zones overlap, the zone of highest priority wins, and between equal zones the camera stays in the zone the target is already in. The rig eases the limits, zoom and offset into a zone it enters over its blend time, along a smoothstep curve. Limits that arrive from outside every zone ease through the smoothing `positionAndLimits` of the rig instead. A rig of the kind `rail` follows the point of its rail nearest the target, where a rail is a line such as the track of a side-scrolling level. One camera takes one rig at a time, and a game hands the camera to another rig to change how it follows, such as from the zones of a level to the rail of a chase.

The method `update` of the camera advances the shake, the flash and the rotation of the rotation mode `'smooth'`. The frequency, direction and amount of the shake are settings. Every world canvas of the camera draws the flash over what it holds as it closes.

The zoom has two axes and limits. These methods help with common needs:

- The method `zoomAt` zooms around a point of the screen, for pinch and wheel input.
- The method `frame` of a rig of the kind `follow` keeps several targets in view.
- The function `Camera2D::blend` returns a view between two cameras, for smooth cuts.
- The method `debugDraw` draws the view and the limits, and the method `debugDraw` of a rig draws its drag box and its target.
- The method `screenRay` returns the world ray from the middle of the view to the point under a screen point, which the ray casts of the spatial structures and the physics take.

A camera with a `viewport` draws into that rectangle of the screen, and every canvas of the viewport clips to it. This is how one frame draws split screens and minimaps with several cameras.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera({limits = {0, 0, 4000, 1200}})
local rig = graphics2d.newCameraRig('follow', camera, {smoothing = 'position'})
local player = {x = 100, y = 600}

scene.push({
    update = function(self, dt)
        player.x = player.x + 200 * dt
        rig:update(player.x, player.y, dt)
        camera:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawCircle(player.x, player.y, 24, '#FFFFFFFF')
    end,
})
```

A pixel canvas, `graphics2d::PixelCanvas2D`, renders pixel art at a low resolution. It draws into a render target one pixel larger on every side, through a copy of the camera whose drawn position is rounded to whole pixels of the canvas. Then it draws the target scaled up, with its source moved by the part of a pixel that the camera lay between. The art keeps whole pixels while the screen scrolls in its own small steps, which smooths the slow scrolling of a canvas scaled several times. A turned view keeps whole pixels without the smooth shift.

A parallax layer, `graphics2d::Parallax2D`, scrolls a texture at its own rate as the camera moves, which suggests depth. It repeats its texture on either axis over the part of the world the camera sees, scrolls by itself over time and stops following the camera outside its limits. Its offset also moves static batches through `drawStatic`, so baked layers get parallax without baking again. The [camera](../lua-api/graphics2d.md#camera2d), [camera rig](../lua-api/graphics2d.md#camerarig2d), [pixel canvas](../lua-api/graphics2d.md#pixelcanvas2d) and [parallax](../lua-api/graphics2d.md#parallax2d) references describe every setting.

A strip of scenery, such as hills whose top is clear, repeats across and never down, so its texture wraps on that axis alone:

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

-- With `wrap = 'repeat'` the bottom row of the picture would blend into its top edge and show as a thin line.
local texture = assets.texture('scenery/hills.png', {filter = 'linear', wrapU = 'repeat'})
local hills = graphics2d.newParallax(texture, {position = {0, -224}, scrollScale = {0.45, 1}, repeatX = true})
```

## Draw order

Every draw carries a `graphics2d::DrawOrder2D` with its `layer`, `depth`, `sortOffset`, `sortId`, `visibility` and `blend`. Inside a canvas, draws go by layer, lowest first. The function `pushLayerOffset` moves the layer of every draw of a scope, so a group of draws changes layer as one.

The `sort` option of the canvas decides how draws of one layer are ordered:

- The default, `sort = 'layer'`, ignores the depth and the y of draws.
- With `sort = 'depth'`, `Renderer2D::SortMode::Depth` in C++, draws of one layer also go by `depth`, lowest first.
- With `sort = 'y'`, `Renderer2D::SortMode::Y` in C++, draws of one layer go by the y they stand on plus their `sortOffset`. Sprites stand on their pivot, and every sprite of a batch sorts on its own. Text stands on its position and rich text on the bottom of its block. Shapes, meshes, nine-slices, static batches, image blends and metaballs stand on their lowest point.

Draws that sort the same go by their `sortId`, lowest first, and draws with the same `sortId` keep the order the app recorded them in. So a canvas that never sets a layer draws in the order of the calls. Some apps walk their objects in an order that changes, such as the keys of a table. They give each object its id as `sortId`, so two objects on one row never swap places.

A draw whose `visibility` bits share none with the `visibilityMask` of its canvas is dropped when it is recorded, so it costs nothing later. Use this to leave details out of a minimap.

Depth sorting is how top-down games draw units that stand in front of each other: the depth of each unit is the y of its feet. Sorting by y does the same without setting any depth:

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local trees = {}
for index = 1, 3 do
    trees[index] = graphics2d.newSprite(graphics.whiteTexture(), {x = index * 120, y = 300 - index * 40, width = 40, height = 120, pivotY = 1, layer = 1})
end

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {sort = 'depth'})
        graphics2d.drawRect({-1000, -1000, 2000, 2000}, '#FF3A7D44')
        for _, tree in ipairs(trees) do
            tree.depth = tree.y
            tree:draw()
        end

        -- The same trees sorted by y, with the ground on a lower layer so it never sorts among them.
        graphics2d.beginWorld(camera, {sort = 'y'})
        graphics2d.drawRect({-1000, -1000, 2000, 2000}, '#FF3A7D44', {layer = -1})
        for _, tree in ipairs(trees) do
            tree:draw()
        end
    end,
})
```

### Blend modes

The blend mode decides how a draw mixes with what is below it. The GPU blends the modes `alpha`, the default, `additive`, `multiply`, `screen`, `premultiplied`, `erase` and `opaque` on its own. The modes `overlay`, `darken`, `lighten`, `colorDodge`, `colorBurn`, `hardLight`, `softLight`, `difference` and `exclusion` must read the color below, which the blending of the GPU cannot do, so only groups take them. The [blend modes reference](../lua-api/graphics2d.md#blend-modes) describes each one.

A canvas with such a group renders offscreen. Where the group lies among its draws, it stops its pass, copies the image it drew so far and goes on in a new pass that keeps that image. Then the `backdrop` program draws the image of the group and reads the copy. One copy serves every such group whose pixels no draw changed since, such as the cells of a grid, and it copies only the box of those groups. So groups that lie apart cost one copy and two passes of the canvas together, and each group that lies over the one before it costs one more copy and one more pass.

Draws write straight colors, the way images and colors are usually made. The blends `multiply` and `screen` need colors multiplied by their alpha, so the shaders multiply them first. So a partly transparent multiply or screen draw weakens its effect instead of brightening what is below. Offscreen images, and the clear colors of their passes, hold premultiplied colors.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-300, -200, 600, 400}, '#FF3A7D44')
        graphics2d.drawCircle(0, 0, 120, '#80FFC040', {blend = 'additive'})
        graphics2d.beginGroup({blend = 'overlay', layer = 1})
        graphics2d.drawRect({-100, -100, 200, 200}, '#FFFF8040')
        graphics2d.endGroup()
    end,
})
```

## Batching

After it sorts a canvas, the renderer walks its draws and merges neighbors into one GPU draw call when they share all of these:

- The program, such as the sprite, shape or text program.
- The blend mode.
- The clip rectangle.
- The fade.
- The texture.
- The shading: the material with its values and, in lit canvases, the lighting options and the layer of the draw.

The renderer lays the instance data out in draw order before the upload. So any run of neighbors that match becomes one instanced draw, whatever order the app recorded them in. A different texture, blend mode, program, clip, fade or shading between two draws starts a new draw call, and a static batch is always a draw call of its own.

This table shows which program and texture each kind of draw uses, so you can tell which draws can merge:

| Draws | Program | Texture |
| --- | --- | --- |
| `graphics2d.draw`, `sprite:draw()`, `batch:draw()`, `graphics2d.drawNineSlice`, particle emitters | sprite | Their texture. |
| `graphics2d.drawVector` | sprite | The page of the vector atlas that holds the raster. |
| Sprites and batches with a `partMask` | recolor | Their texture, and the mask as a second texture. |
| Sprite batches with several textures, or with sprite data and a material | batch | Their textures, up to 8, which each sprite picks from. |
| Sprites with an `effect` | effect | Their texture. |
| `graphics2d.drawRect` | sprite | The white texture. |
| `graphics2d.drawCircle`, `drawEllipse`, `drawPoints`, `drawRing`, `drawArc`, `drawShape` | shape | The white texture, or the `texture` of a shape. |
| `graphics2d.drawPolygon`, `drawRectOutline`, `drawLine`, `drawPolyline` | mesh | The white texture. |
| `graphics2d.drawMesh`, `graphics2d.drawStroke`, `mesh:draw()` | mesh | Their texture, or the white texture. |
| `graphics2d.drawText` | text for TrueType fonts, sprite for bitmap fonts | The atlas of the font or its pages. |
| `graphics2d.drawRichText`, the text of `haylen.ui` components | text for TrueType glyphs, sprite for bitmap glyphs, images and boxes | The atlas or page of each font, each image and the white texture. |
| `graphics2d.drawStatic` | sprite, from the buffer of the batch | The texture of the batch. |
| `graphics2d.drawLight` | light, one draw call for each run of matching lights, into the light map | The light texture, the surface and info targets and the shadow atlas. |
| `graphics2d.drawMetaballs` | sprite into its field, then metaball, one draw call each | The field. |
| `graphics2d.drawImageBlend` and the shader-based scene transitions | blend, one draw call each | Both images. |
| `haylen.ui` | shapes, texts and meshes inside the clips of the panes | The UI textures. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local atlas = assets.texture('sprites/props.png')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        -- These three sprites share the texture, the program and the blend, so they make one draw call.
        graphics2d.draw(atlas, 100, 100, {source = {0, 0, 64, 64}})
        graphics2d.draw(atlas, 200, 100, {source = {64, 0, 64, 64}})
        graphics2d.draw(atlas, 300, 100, {source = {128, 0, 64, 64}})
        -- A rectangle uses the white texture, so it starts a second draw call.
        graphics2d.drawRect({100, 200, 300, 20}, '#FF202020')
    end,
})
```

### Inside a batch

Sprites, glyphs, nine-slice pieces and metaball splats are instances of one shared quad. Each instance is 48 bytes: position, size, texture coordinates, color, flash color, rotation, four parameter bytes and pivot. The sprite program reads the flip flags from the first parameter byte. The texture coordinates are four numbers of 16 bits from 0 to 1, which address every texel of an atlas exactly. A source rectangle that reaches past its texture, such as a tile repeated over a floor, spreads its coordinates over a range of 2, 4 or more textures, centered on 0 when it starts left of or above the texture. The size of that range takes the free bits of the first parameter byte, so the sampler repeats or mirrors the texture across the quad by its `wrap`. The text program reads the outline, the weight and the softness of a glyph from the first, second and fourth bytes. A glyph without any of them, which most text is, draws with the `text_plain` variant of the text program, which fills its shape alone, since a modest GPU does the work of the outline and the softness for every glyph that a branch would skip. On the Adreno 610, four layers of plain text that cover the screen cost about 27 milliseconds, and 32 through the program that also outlines and softens. A material draws every glyph with its own text program. Both lean the quad around its pivot by the skew in the third byte.

Some programs need more per instance:

- A recolored sprite takes a second record of the same size right after its own. Its first sixteen bytes hold the four part colors, and the recolor program reads both records at the same instance through two vertex buffers.
- A sprite of the batch program takes a second record the same way, with the four numbers of its data and the index of its texture. The index picks one of the textures of the batch, which are all bound at once and sampled with the sampler of the first.
- A shape is one 48-byte record of its own in the same stream, which the shape program reads.
- Polygons and meshes are indexed triangles of 20-byte vertices.

Every instanced program samples its texture only inside the texels of the source rectangle of the quad, half a texel in from its sides. So linear filtering never reads the neighbors of a region of an atlas, or the borders around a stretched nine-slice center. A region one texel wide fills its quad with that texel.

The renderer keeps one streaming buffer each for instances, vertices and indices. It writes each of them once per frame and grows them to one and a half times the need when a frame outgrows them. When the app recorded the draws in their final order, the instances upload as recorded, and otherwise they are first copied into draw order.

Everything a frame records and submits goes into storage that the renderer keeps from frame to frame. That covers the draw items, the instances, the sorted order, the commands, the text painter and the resources a frame keeps alive. Once that storage has grown to what the app draws, a frame of any kind of draw allocates nothing in the renderer. The storage grows to at least twice the room it had when a frame needs more, so a frame that draws a little more than every frame before, such as a readout whose numbers grow a digit, grows it once and leaves room for the frames after it. The renderer sets that growth itself rather than leaving it to the standard library, so it is the same on every platform. The draw functions of Lua read the lists of their tables, such as points, outlines, vertices, indices, sprites, colors and the fields of a float buffer, into storage they keep too, so a Lua frame that draws what the frame before it drew allocates nothing either.

### Measuring a frame

The function `graphics2d.stats()`, `Renderer2D::getStats()` in C++, reports the counters of a frame: canvases, passes, draw calls, sprites, uploaded instances, vertices, indices, lights, occluders, shadow maps, texture switches and uploaded bytes. The 2D renderer reports the same counters to the statistics of the engine, which add them to those of the frame composer and the other renderers by name, so `debug.stats().rendering` holds the draw calls and passes of the whole frame. The compact statistics and the debug overlay, which F3 cycles as the [debug reference](../lua-api/debug.md) describes, show them live, and the web runtime passes them to the page in the `rendering` of `onStats`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local stats = graphics2d.stats()
        if stats.drawCalls > 200 then
            print('The last frame took ' .. stats.drawCalls .. ' draw calls.')
        end
    end,
})
```

## Shapes and smooth edges

Every curve the renderer draws has an edge that fades over one pixel of its destination. This holds at any size, zoom, rotation, screen density and graphics API, without multisampling. A circle, an ellipse, a point of `drawPoints`, a ring, an arc and every shape of `graphics2d.drawShape`, `Renderer2D::drawShape` in C++, is one quad around a rectangle with rounded corners or an ellipse. That shape is a `graphics2d::Shape2D` (`engine/include/haylen/2d/graphics/Shape2D.hpp`), and the [UI](../ui/ui.md#smooth-edges) draws the curves of its components with it too.

This is how the shape program draws:

- The record of a shape holds its center, half size and rotation, and its softness and margin as half floats. It also holds its fill and border colors, its border width, its sweep, the angle the sweep starts at and the radius of each corner. Its flags say whether it is an ellipse.
- The vertex stage grows the quad by the margin: one pixel of the destination past the edge plus half the softness. The renderer works the margin out from the view of the canvas and the size of its pass when the shape is drawn.
- The fragment stage measures the exact signed distance from the center of each pixel to the edge. For a rectangle it uses the radius of the corner the pixel lies near. For an ellipse it finds the nearest point of the edge in four steps along the circles that fit the curve of the edge and one Newton step, so the distance is exact at any ratio of the radii in a fixed and small amount of work, and a flat ellipse measures its depth across its short side. On the Adreno 610 of a phone with a screen of 1080 by 2280 pixels, an ellipse that covers the screen costs the GPU about 21 milliseconds. It cuts the shape to the sector of the sweep.
- It turns that distance into coverage over the size of one pixel, which its vertex stage takes from how the canvas maps its units to the pixels of the viewport, the same for every pixel of the shape. So the fade stays one pixel wide inside render targets, captures, lit canvases and turned or zoomed cameras alike. The softness widens the fade, which is how soft shadows draw.
- The border runs inside the edge and the fill inside the border, both measured from the same distance. So they meet without a seam, and the outer edge of the border is the edge of the shape.
- A thin shape loses the coverage past its far side, and a thin border the coverage past its inner edge. So a hairline ring or a capsule thinner than a pixel covers only the share of the pixels it crosses.
- A shape with a texture stretches it over its rectangle under the fill color. The texture is clamped inside, so the fade past the edge never wraps around a texture that repeats.
- The shader library applies the coverage in `haylen_output`, so a [material](../graphics/shaders.md) that shades a shape keeps its edge whatever color it writes.

Polygons are tessellated instead, since their edges are straight. The fill stops half a pixel inside the outline, and a fringe of triangles fades it to nothing half a pixel outside. Corners move no further than two half pixels. `PolygonMesh2D` (`engine/src/2d/graphics/PolygonMesh2D.cpp`) builds them:

- The outlines of a shape fill by the nonzero rule. `math::Triangulator` (`engine/src/math/Triangulator.cpp`) finds the outline around every outline, so an outline wound opposite to the one around it is a hole. It joins every hole to the outline around it through a bridge to a vertex the hole sees, and clips the joined ring one ear at a time.
- The edge of a hole fades into the hole. An edge that two outlines share, such as the edge between two convex pieces or two chunks of a terrain, gets no fringe. The fills of both outlines reach it, and a corner on it slides along it, so the pieces join without a seam.
- The triangulator, the edges and the vertices keep their storage in the renderer, so a shape drawn every frame allocates nothing once its buffers have grown.
- The fringe keeps the color of the shape and loses its alpha, since the blends weigh a color by its alpha. The blend `premultiplied` adds the color as it is, so there every channel fades with the alpha. `EdgeColor2D` (`engine/src/2d/graphics/EdgeColor2D.hpp`) holds this rule for polygons, meshes, strokes and paths alike.

Strokes of `graphics2d.drawStroke`, `Renderer2D::drawStroke` in C++, and the outlines and curves of [paths](#paths) are tessellated the same way by `StrokeBuilder2D` (`engine/src/2d/graphics/StrokeBuilder2D.cpp`):

- Every cross section of a stroke is four vertices: the outer edge and the core on each side. The core lies half a pixel inside the edge and the outer vertices half a pixel past it. A section joins the one before it with three quads.
- A miter join is one section whose offsets grow longer along the bisector. A bevel or round join and a round cap are runs of sections around one point. Their outer side turns in steps that keep the arc within a quarter pixel, and their inner side stays at the corner of the offset edges. That corner stays within the shorter of the two segments, out to the outer edge of the fade, which reaches a pixel past the core. So a sharp turn, such as the point of a needle-thin triangle, never folds the fade of a thin stroke past its points into slivers that draw as dots. Butt and square caps add a section that fades past the end.
- A stroke thinner than a pixel keeps no core and fades by the share of the pixel it covers.
- Lines, polylines and the outlines of rectangles are strokes too, with butt ends and miter joins. So their edges fade like the edges of strokes, a thin line never breaks into dashes, and a translucent polyline covers each pixel once at its turns.
- Dashes cut the length into separate runs, whose texture coordinates keep counting along the whole stroke.
- A stroke along a `math::Spline2D` first flattens the curve into points whose lines stay within a quarter pixel of it. It splits each segment where its middle strays from its chord.
- The builder keeps its storage in the renderer, so a stroke drawn every frame allocates nothing once its buffers have grown. The stroke draws on the mesh program with the other meshes of its texture and order.

Meshes fade their outline over one pixel too. The renderer finds the edges that only one triangle holds, where vertices at the same place count as one, moves them half a pixel in and adds a fringe that fades to nothing half a pixel out, in the colors and texture coordinates of their vertices. Corners meet like the corners of polygons, and its storage stays in the renderer, so a mesh drawn every frame allocates nothing once it has grown. A draw with `fadeEdges` off keeps its triangles as they are. The attachments of skeletons, which meet edge to edge, and the scene transitions, whose pieces reach the edges of the screen, draw that way.

Kept meshes, `graphics2d::Mesh2D`, hold their vertices in C++ between draws. A deformation moves them with one call of `mesh:setPositions` from a float buffer, and the draw copies them into the streaming buffer through the transform it is given.

Filled rectangles and sprites keep hard edges, so rectangles that share an edge tile without a seam. Lines and the outlines of rectangles are strokes, whose fade lies half a pixel on each side of the edge. So a line whose edges lie on whole pixels stays crisp.

The `sampleCount` of `haylen.json` multisamples only the window. A render target has the samples that its options name, as [render targets](../graphics/rendering.md#render-targets) explain, while the images of lit and post-processed canvases have one sample, so no edge of the engine depends on samples.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawShape({200, 208, 320, 120}, {radius = 16, color = '#80000000', softness = 24})
        graphics2d.drawShape({200, 200, 320, 120}, {radius = 16, color = '#FF232938', borderWidth = 3, borderColor = '#FF8FB0FF'})
        graphics2d.drawStroke({600, 300, 700, 220, 800, 300}, {width = 0.5, color = '#FFFFFFFF'})
    end,
})
```

## Boxes

A box, `graphics2d::Box2D` (`engine/include/haylen/2d/graphics/Box2D.hpp`), is the look of a rectangle of an interface, such as a card, a button, a chip, a tab or a panel. [`graphics2d.drawBox`](../lua-api/graphics2d.md#graphics2ddrawboxrect-options) draws it from Lua, and `Renderer2D::drawBox` from C++. A box has these parts:

- A background, a color or a gradient that lies over the rectangle of the box. Linear, radial and conic gradients take the same table as [`image:fillGradient`](../lua-api/graphics.md#gradients).
- A border with a width and a color for each side, or a gradient for all of them. It is solid, dashed or dotted, and it lies inside the rectangle, across its edge or outside it.
- Four corners, each with a horizontal and a vertical radius and a shape. A round corner follows an ellipse, a cut corner a straight line and a superellipse corner the curve of its exponent, where 2 is round and a larger one squarer. A continuous corner is a superellipse that starts a little further along the sides than its radius, so the sides flow into the curve without a kink, as the corners of app icons do.
- Outer shadows that fall under the box, and inner shadows that fall inside the border over the background. Each has an offset, a blur and a spread.
- An outline at an offset outside the border, such as the ring of the focus.

Radii follow the rules of CSS. Radii that do not fit a side shrink together by one share, so the corners keep their proportions, and a corner without a radius on one axis is sharp. A border that lies across or outside the edge grows the box and the radii of its round corners by as much, so the curve keeps its center. Dashes and dots fit a whole number of times on every side. A dash is 3 times the widest side and a gap 2 times when the border names neither, and dots are as wide as their side with gaps as wide as the widest side.

This is how a box draws:

- A box whose corners are all round with one radius on both axes and whose border is solid, one color and one width draws as a [shape](#shapes-and-smooth-edges). It records the very instance that `drawShape` records and merges with the other shapes.
- Any other box is one quad of the box program, whose fragment stage measures the distance to the edge from the radii and exponents of the nearest corner and fades it over one pixel, as shapes do. The fill, the border and the dashes come from the same distance, so they meet without seams. Where two sides of different colors meet, the colors change along the line from the outer corner to the inner one.
- Each shadow is one more quad of the same program, which blurs the box analytically with a Gaussian whose deviation is half the blur, sampled four times across the corner. No shadow renders into an image of its own, and the cost of a shadow follows its area. An outer shadow reaches three deviations past the box and draws as a ring around it, since no shadow shows under its box, and an inner shadow covers only the box inside the border.
- Outer shadows draw first, the last one at the bottom, then the body, then the inner shadows and the outline. Every part stands on the bottom of the body, so a canvas sorted by y keeps the parts of a box together.

Each feature that costs work compiles into a variant of its own, so a box pays only for what it shows:

| Feature | Chosen by |
| --- | --- |
| `shape` | A corner with a radius that is cut, a superellipse or continuous. |
| `sides` | Sides that show with different colors, and no gradient on the border. |
| `dashed` | A dashed or dotted border or outline. |
| `gradient` | A gradient on the background or on the border. |
| `shadow` | A shadow, which takes `shape` too when the corners need it. |

A box with corners of two radii, or with sides of different widths in one color, needs no feature and draws with the plain `box` variant. The variants of lit canvases add the feature `lit`, or `litcolors` where the canvas has no image of the surface and the info, as [lighting](#lighting) explains.

The renderer keeps the colors of the gradients of boxes in one texture of 256 by 128 texels, one row for each gradient. A gradient keeps its row from frame to frame while it draws, so a frame that draws the gradients of the frame before it uploads nothing. A frame can draw 128 different gradients on boxes, and one more raises an error. A row holds 256 colors from the first stop to the last, so two stops at one offset blend over one 255th of the gradient.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local card = {
    background = '#FFFFFFFF',
    radius = 16,
    cornerShape = 'continuous',
    border = {width = 1, color = '#FFD5DBE5'},
    shadows = {{y = 8, blur = 24, color = '#40000000'}, {y = 1, blur = 3, color = '#30000000'}},
}

local tab = {
    background = {kind = 'linear', colors = {'#FF4FA3E0', '#FF2A9D8F'}, angle = math.pi / 2},
    radius = {{24, 12}, {24, 12}, 0, 0},
    border = {width = 3, color = '#FFFFFFFF', bottom = 0},
    outline = {width = 2, color = '#FF3080FF', offset = 3, style = 'dashed'},
}

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawBox({200, 200, 320, 180}, card)
        graphics2d.drawBox({600, 200, 200, 64}, tab)
    end,
})
```

In C++, `Renderer2D::drawBox` draws a `Box2D` with a draw order. This scene keeps a card and draws it every frame, which allocates nothing:

```cpp
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"

class CardScene final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine&, const haylen::core::Variant&) override {
        card.background.color = haylen::math::Color::white();
        card.setRadius(16.0F);
        card.setBorder(1.0F, haylen::math::Color::fromHex(0xFFD5DBE5U));
        for (haylen::graphics2d::Box2D::Corner& corner : card.corners) {
            corner.shape = haylen::graphics2d::Box2D::CornerShape::Continuous;
        }

        card.shadows = {{.offset = {0.0F, 8.0F}, .blur = 24.0F, .color = haylen::math::Color::fromHex(0x40000000U)}};
    }

    void ui(haylen::core::Engine& engine) override {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        renderer.drawBox({200.0F, 200.0F, 320.0F, 180.0F}, card);
    }

  private:
    haylen::graphics2d::Box2D card;
};
```

### Rounded polygons and morphs

A rounded polygon, `graphics2d::PolygonShape2D` (`engine/include/haylen/2d/graphics/PolygonShape2D.hpp`), takes the place of the rectangle of a shape, a box or a glass. It holds a `math::RoundedPolygon2D`, a regular polygon, a star, a circle, a rectangle, a pill or a polygon of its own vertices, whose corners round by a share of half the shorter side. A smoothing turns the ends of each arc into curves that leave the sides without a kink. The polygon has no size of its own, so one shape serves every rectangle.

A morph holds two polygons and a `progress`. Its corners find their partners first: the corners of both outlines that point the same way and lie closest turn into each other, in their order around the outline. The curves between two partners are cut at the same shares of the way on both sides, so each curve has one to turn into, whatever the counts of points, and no point runs across the shape. The outline of any progress is then one blend of curves. A progress past either end carries the way on, so a spring may swing past its goal.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tween = require('haylen.tween')

local morph = graphics2d.newMorph({kind = 'pill'}, {kind = 'star', points = 6, innerRadius = 0.7, rounding = 0.4})
tween.to(morph, 0.6, {progress = 1}, {ease = 'backOut'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawBox({200, 200, 160, 160}, {polygon = morph, background = '#FF2A9D8F', shadows = {{y = 6, blur = 20, color = '#50000000'}}})
    end,
})
```

```cpp
#include <memory>

#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"

using haylen::graphics2d::PolygonShape2D;
using haylen::math::RoundedPolygon2D;

std::shared_ptr<PolygonShape2D> makeBadge() {
    const RoundedPolygon2D circle({.kind = RoundedPolygon2D::Kind::Circle});
    const RoundedPolygon2D star({.kind = RoundedPolygon2D::Kind::Star, .points = 6, .innerRadius = 0.7F, .rounding = 0.4F});
    return std::make_shared<PolygonShape2D>(circle, star);
}

void drawBadge(haylen::graphics2d::Renderer2D& renderer, const std::shared_ptr<PolygonShape2D>& badge, float progress) {
    badge->setProgress(progress);
    renderer.drawShape({.bounds = {200.0F, 200.0F, 160.0F, 160.0F}, .polygon = badge, .color = haylen::math::Color::white(), .borderWidth = 4.0F, .borderColor = haylen::math::Color::black()});
}
```

This is how a polygon draws:

- The fill and a solid border are one mesh of triangles, whose edges fade over one pixel of the destination as every edge does, and which merges with the other draws of its texture.
- The shape keeps the triangles of the sizes that it drew at last, so a polygon that draws again copies them. A morph whose progress changes builds them again in the same storage, so a morph that plays allocates nothing once it has grown.
- A gradient shows through a mask of the polygon, a dashed or dotted line runs along the outline a whole number of times, and a shadow blurs the polygon in a group. Shadows of one blur share one image and its passes, so a list of many shadowed polygons takes the passes of one. The shadow of a plain box takes none, so it still costs less.
- Glass measures the distance to the edge of the polygon for its rim and its bend.

A polygon draws whole, without a sector, and glass in a polygon takes no material.

### GPU time of boxes

The table below is for the GPU time of a box that covers a screen of 1080 by 2280 pixels in each variant. Nobody measured it yet on the two modest devices it is for, so every cell is empty until a run on them fills it.

| Variant | Adreno 610 | iPhone 13 |
| --- | --- | --- |
| `box` | Not measured | Not measured |
| `box_shape` | Not measured | Not measured |
| `box_sides` | Not measured | Not measured |
| `box_dashed` | Not measured | Not measured |
| `box_gradient` | Not measured | Not measured |
| `box_shadow` | Not measured | Not measured |

## Paths

A path, `graphics2d::Path2D` (`engine/include/haylen/2d/graphics/Path2D.hpp`), is a shape made of commands: moves, lines, quadratic and cubic Bézier curves, arcs of circles and closes. It draws shapes that the other primitives cannot, such as a leaf, a speech bubble, a logo, a pie slice, a star that crosses itself or a frame with a curved corner. Its outlines can cross themselves, overlap each other and cut holes. The fill rule decides what lies inside:

- The rule `nonZero` fills every area the outlines wind around. An outline wound opposite to the one around it cuts a hole, and outlines wound the same way add up.
- The rule `evenOdd` fills the areas inside an odd count of outlines. Every overlap cuts a hole, whatever the windings, and the middle of a star drawn in one outline stays empty.

This is how a path draws:

- The path flattens its curves and arcs into lines that stay within a quarter pixel of the destination. A curve takes as many equal steps as the bend of its control points needs, and an arc as many as its radius needs.
- A fill resolves its outlines by the rule into simple outlines and holes, which touch at most at corners, through the polygon booleans of the engine. They work on a grid of 64 steps per pixel, which never shows. Then `PolygonMesh2D` fills them like a polygon: the fill stops half a pixel inside every edge and a fringe fades it to nothing half a pixel outside. So the edges that crossings and holes make fade like the outer edges.
- A stroke strokes every outline on its own with `StrokeBuilder2D`, closed where the path closes it, with the joins, caps, dashes and texture of strokes. Every outline starts its dash pattern and its texture again.
- A transform places, turns and scales the path. The path builds its triangles in its own units, where one pixel of the destination is the pixel of the canvas over the scale of the transform. So the edges stay one pixel wide at any scale, and the scale also widens the stroke.

`PathTessellation2D` (`engine/src/2d/graphics/PathTessellation2D.cpp`) keeps the triangles of the fill and of the stroke of each path between draws. Their vertices are white with the coverage of their point in their alpha, and a draw only tints and places them into the streaming buffer. A path keeps four builds of its fill and four of its stroke, one for each fill rule and step of the size of a pixel, and one for each size of a pixel and look of a stroke it draws with. A draw that matches none of them builds again the one drawn longest ago. So a path drawn every frame at a few scales, by both rules or with an outline under a thinner line builds nothing again. The counter `pathBuilds` of `graphics2d.stats()`, `Renderer2D::Stats::pathBuilds` in C++, tells how many fills and strokes a frame built. A path keeps a copy of the commands it built from and compares the new ones with it. So a path that draws again unchanged, also after `path:clear()` and the same commands, allocates nothing. A path whose commands change every frame, such as a wave, tessellates every frame into the storage of the build it replaces. A fill resolves its outlines with the polygon booleans only when they need it: outlines that neither cross nor touch themselves, and whose bounds share no point, already are the simple outlines that the booleans would give, so they fill as they are. So a wave, a blob or a chart whose shape changes every frame allocates nothing once its storage has grown to the sizes it repeats, while a fill whose outlines cross, touch or lie inside each other allocates while the booleans resolve it. A camera that zooms changes the size of a pixel in every frame. A fill resolves its outlines for a step of a quarter of an octave, about 19 percent, and only moves its fringe to the size of the pixel within the step, so a zoom resolves each path once in every step and its edges stay one pixel wide. A stroke builds again on every frame of the zoom, since its joins, caps and dashes follow the size of the pixel.

Each kind of shape has the primitive that suits it best:

| Shape | Primitive | Why |
| --- | --- | --- |
| Circles, ellipses, rounded rectangles, capsules, rings, arcs and pie slices with a border, a soft shadow or a texture | `graphics2d.drawShape` and the functions of circles, rings and arcs | One quad whose shader measures the exact distance to the edge, the cheapest and the sharpest at any zoom. |
| Many dots | `graphics2d.drawPoints` | One quad of the shape program for each dot, in one draw call. |
| Lines through points with per-point widths and colors, a texture or dashes, and curves of a spline | `graphics2d.drawStroke` | A stroke built for every draw, with every look of a line. |
| Polygons and shapes of outlines with holes, such as the results of `m.polygon` or the outlines of a terrain | `graphics2d.drawPolygon` | A fill that triangulates its outlines directly and joins outlines that share edges without a seam. |
| Shapes with curves, outlines that cross or overlap, the even-odd rule, or a shape drawn again and again | `graphics2d.newPath` | Curves and arcs, both fill rules, and triangles kept between draws. |
| Triangles with colors or texture coordinates of each vertex | `graphics2d.drawMesh` and `graphics2d.newMesh` | Free triangles, also deformed every frame. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local bubble = graphics2d.newPath()
bubble:moveTo(20, 0):lineTo(220, 0):quadraticTo(240, 0, 240, 20):lineTo(240, 100):quadraticTo(240, 120, 220, 120)
bubble:lineTo(80, 120):lineTo(40, 160):lineTo(50, 120):lineTo(20, 120):quadraticTo(0, 120, 0, 100):lineTo(0, 20):quadraticTo(0, 0, 20, 0):close()

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        bubble:fill(100, 100, {color = '#FFF7F1E3'})
        bubble:stroke(100, 100, {width = 3, join = 'round', color = '#FF3B2F2F'})
    end,
})
```

The property `path.bounds`, `Path2D::getBounds` in C++, is the smallest rectangle around the lines, curves and arcs of a path, such as to center it or to lay a texture over it. It is exact and flattens nothing.

In C++, `Renderer2D::fillPath` and `Renderer2D::strokePath` draw a path with a `Path2D::Fill`, a `Stroke2D`, a draw order and a `math::Transform2D`. This scene builds a ring with a hole once and draws it every frame from its kept triangles:

```cpp
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"

class RingScene final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine&, const haylen::core::Variant&) override {
        ring.arc({0.0F, 0.0F}, 60.0F, 0.0F, haylen::math::Math::kTau);
        ring.close();
        ring.arc({0.0F, 0.0F}, 30.0F, 0.0F, haylen::math::Math::kTau);
        ring.close();
    }

    void ui(haylen::core::Engine& engine) override {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        const haylen::math::Transform2D place = haylen::math::Transform2D::compose({400.0F, 300.0F}, 0.0F, {1.5F, 1.5F});
        renderer.beginScreen();
        renderer.fillPath(ring, {.color = haylen::math::Color::fromHex(0xFF3A7BD5U), .rule = haylen::math::Polygon2D::FillRule::EvenOdd}, {.transform = place});
        renderer.strokePath(ring, {.width = 2.0F, .color = haylen::math::Color::white()}, {.transform = place});
    }

  private:
    haylen::graphics2d::Path2D ring;
};
```

## Sprites, sprite batches and static batches

The renderer offers three ways to draw sprites, from the most flexible to the fastest:

| Way | Lua | C++ | Cost per frame |
| --- | --- | --- | --- |
| Single sprite | `graphics2d.draw`, `sprite:draw()` | `Renderer2D::draw(const Sprite2D&)` | One call from Lua into the engine, and one instance converted and uploaded. |
| Sprite batch | `graphics2d.newSpriteBatch`, `batch:draw()` | `SpriteBatch2D::draw`, `Renderer2D::drawBatch` | Every instance converted and uploaded, with no Lua call per sprite. |
| Static batch | `batch:bake()`, `graphics2d.drawStatic` | `SpriteBatch2D::bake`, `Renderer2D::createStaticBatch`, `Renderer2D::drawStatic` | One draw call, with nothing converted or uploaded. |

A `SpriteBatch2D` keeps its sprites in C++ and shares one texture. It can also share up to 8 textures with the same filter, wrap and mipmaps, and each sprite picks one. So sprites of separate images that a layer interleaves still make one draw call without an atlas, as [batches of several textures](../lua-api/graphics2d.md#batches-of-several-textures) explain. A modest GPU looks up every texture that the program of a batch could read, in every pixel, so a batch draws with the program for up to 2, 4 or 8 textures that just holds its own. Keep a batch that covers much of the screen to 2 textures where you can. A material has one batch program for any number of textures. The method `batch:set(index, fields)` changes only the fields it is given, so a script touches only the sprites that move. The method `drawBatch` converts batches of 8,192 sprites or more on the worker pool with `JobSystem::parallelFor`, while the frame thread takes its own share. The web build has one thread, so it converts them inline.

The method `batch:bake()` copies the sprites into a GPU buffer that never changes, so bake again to change the copy. The functions `graphics2d.drawStatic(batch, x, y, order)` and `Renderer2D::drawStatic(batch, order, offset)` shift the whole batch by an offset in world units without touching its data. This lets parallax and scrolling layers reuse one batch. Each static batch holds one buffer of the buffer pool until its last handle goes away.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local stars = graphics2d.newSpriteBatch(graphics.whiteTexture())
for index = 1, 20000 do
    stars:add({x = math.random(-4000, 4000), y = math.random(-2000, 2000), width = 2, height = 2})
end
local sky = stars:bake()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawStatic(sky, camera.x * 0.8, camera.y * 0.8, {layer = -1})
    end,
})
```

## Buffers that the GPU writes

Some draws never pass through the CPU: a compute program writes the sprites, the vertices of a mesh or the lights into buffers on the GPU, and the renderer draws them in one draw call whose count a draw record on the GPU holds, so the CPU never learns how many there are. The particles that simulate on the GPU draw this way. `Renderer2D::drawSpriteBuffer` takes a `SpriteBuffer2D`, `Renderer2D::drawMeshBuffer` a `MeshBuffer2D` and `Renderer2D::drawLightBuffer` a `LightBuffer2D`, which Lua reaches as [`graphics2d.drawSpriteBuffer`](../lua-api/graphics2d.md#buffers-that-the-gpu-writes) and its siblings. A buffer draw takes its place in the draw order like any other draw, takes no part mask and no distortion, and counts as covering the whole canvas for what reads behind it, such as glass, since the CPU cannot tell where it draws. Each draw record is the one that `gpu::Device::drawIndirect` reads, as the [RHI guide](../graphics/rhi.md#indirect-draws) explains: four 32-bit counts for sprites and lights, 4 corners, the count, 0 and 0, and five for a mesh, the indices, 1, the first index, a base added to each index and 0.

The static `pack` of each buffer writes one record on the CPU, and a compute program that writes records follows the same bytes, all little-endian.

| Record | Bytes | Layout |
| --- | --- | --- |
| Sprite | 48 | The position and the size as 2 floats each, the source as 4 shares of the texture in 16 bits each, left, top, right and bottom, the color and the flash as 4 bytes of red, green, blue and alpha from the lowest byte, the rotation as a float, 4 bytes of the flips with the range of a source past the texture in the first one and the shortening of the tilt in the fourth one, and the pivot as 2 floats. |
| Mesh vertex | 20 | The position and the texture coordinates as 2 floats each, and the color as 4 bytes. |
| Light | 144 | Nine groups of 4 floats: the center and the half size, the color times the intensity with the blend, the type, the range, the height and -1, the cone, the position with the item mask and the rotation, the layers, the color of shadows and two groups that a light without shadows leaves as `pack` wrote them. |

A light buffer draws only point and spot lights without shadows, since a canvas places the shadows and the directional lights for each light it draws, and its `light` names the blend, the texture, the item mask and the layers that every record shares. A compute program that fades the edges of a mesh by hand reads the size of a pixel from `Renderer2D::getPixelSize`.

```cpp
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBuffer2D.hpp"
#include "haylen/graphics/Device.hpp"

void drawSwarm(haylen::graphics::Device& device, haylen::graphics2d::Renderer2D& renderer, const haylen::graphics::Texture& texture) {
    const std::array<std::byte, haylen::graphics2d::SpriteBuffer2D::kRecordSize> first = haylen::graphics2d::SpriteBuffer2D::pack(texture, {.position = {10.0F, 10.0F}, .size = {8.0F, 8.0F}});
    const std::array<std::uint32_t, 4> record{4, 1, 0, 0};
    const haylen::graphics2d::SpriteBuffer2D sprites{
        .instances = device.createBuffer(first, {.usage = {.vertex = true, .storage = true}, .update = haylen::graphics::Buffer::Update::Dynamic}),
        .arguments = device.createBuffer(std::as_bytes(std::span(record)), {.usage = {.storage = true, .indirect = true}, .update = haylen::graphics::Buffer::Update::Dynamic}),
    };
    renderer.drawSpriteBuffer(texture, sprites);
}
```

## Nine-slices

A nine-slice, `graphics2d::NineSlice2D` (`engine/include/haylen/2d/graphics/NineSlice2D.hpp`), is a texture with nine source rectangles, row by row from the top-left corner. It draws a frame of any size whose corners keep their shape. The method `NineSlice2D::fromBorders` cuts one source rectangle with fixed borders, and `NineSlice2D::fromPieces` takes nine separate rectangles, such as the pieces an atlas packs apart. In Lua, `graphics2d.newNineSlice(texture, {borders = ...})` or `{pieces = ...}` builds one.

The method `NineSlice2D::layout(area, borderScale, patches)`, `slice:layout(rect, borderScale)` in Lua, cuts an area into the quads of the frame. The method `Renderer2D::drawNineSlice(slice, area, color, order, borderScale)`, `graphics2d.drawNineSlice(slice, rect, color, options)` in Lua, draws them by these rules:

- Each border is as wide as the widest piece of its side column, or as tall as the tallest piece of its side row. So separate pieces of different sizes, such as the ones an atlas packs, keep their corners whole.
- The corners keep their size times `borderScale`. When the area is narrower or shorter than the scaled borders of an axis, every border shrinks by the same factor until the borders of that axis meet, and the pieces between them draw nothing. So a corner keeps its shape, and the round end of a bar that draws thinner than its image stays round.
- With the `stretch` fill, the edges and the center stretch over their part.
- With the `tile` fill, an edge repeats along its length at the scale its border gives its piece. A piece thinner than its border stretches across the border and keeps its shape along it. The center repeats at the scaled size of its piece.
- Copies are placed by their index, and the last copy of a row or column is cropped from the start of its piece. A last copy thinner than a thousandth of a tile, which is a rounding error of the length, is left out.
- Every quad samples only the texels of its piece, so linear filtering never reads the gaps between the pieces of an atlas. A stretched center one texel wide fills its part with that texel.
- A nine-slice drawn from a render target shows upright, since render targets keep their top row first as textures do. A world canvas with a turned camera turns the whole frame.

All pieces go into one draw item with the texture of the slice, so frames that share a texture batch together. The slices of a sprite atlas take their bounds from the untrimmed canvas of their frame, so a trimmed frame moves its slice by the pixels it dropped. A slice that reaches past the pixels its frame keeps raises `The slice "<name>" reaches past the pixels its frame keeps in the atlas. Keep the slice inside the opaque pixels of the frame or export the atlas without trimming.`. UI themes use nine-slices for their surfaces, as the [UI guide](../ui/ui.md) explains. They draw them through the renderer at their place in their pane, so they lay out and sample exactly like `drawNineSlice`. The [`haylen.graphics2d` reference](../lua-api/graphics2d.md#nineslice2d) lists the errors.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local panel = graphics2d.newNineSlice(assets.texture('ui/panel.png', {filter = 'linear'}), {borders = {24, 24, 24, 24}, fill = 'tile'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawNineSlice(panel, {660, 200, 600, 400}, '#FFFFFFFF', {borderScale = 0.75})
    end,
})
```

## Atlas frames on sprites

The animations of [`haylen.animation2d`](animation.md) keep frames: regions of an atlas texture with their trim, pivot, boxes and points. The class `graphics2d::AtlasRegion2D` shows one frame on a sprite. Its method `apply(sprite, texture, pivot)` sets the texture, source, size and pivot of the sprite and leaves its place, scale, rotation, colors and flips alone. The pivot is the pivot of the frame, or the share `pivot` of the untrimmed frame, so a trimmed frame stays in place, and it mirrors where the sprite flips, so a flipped character stays on its feet. The methods `getBox(name, sprite)` and `getPoint(name, sprite)` place a box or a point of the frame in the world through the place, size, scale, rotation and flips of the sprite. A region only views its frame, so the frame must outlive it. In Lua, a sprite animator shows each frame it reaches on its sprite this way, and `animator:box(name)` and `animator:point(name)` place the boxes and points of its current frame, as the [`haylen.animation2d` reference](../lua-api/animation2d.md#spriteanimator2d) shows.

```cpp
#include <optional>

#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"

class Archer final {
  public:
    // Shows the current frame of the animator and returns where the arrow leaves the bow.
    std::optional<haylen::math::Vec2> show(const haylen::animation2d::SpriteAnimator2D& animator, const haylen::graphics::Texture& sheet) {
        const haylen::animation2d::SpriteFrame2D* shown = animator.getShownFrame();
        if (shown == nullptr) {
            return std::nullopt;
        }

        const haylen::graphics2d::AtlasRegion2D region(*shown);
        region.apply(sprite, sheet, animator.pivot);
        return region.getPoint("muzzle", sprite);
    }

    haylen::graphics2d::Sprite2D sprite;
};
```

### Outlines of frames

A large sprite with transparent corners, such as a round shield, a tree or a character that spreads its arms, makes the GPU fill and blend every transparent pixel of its rectangle. The class `graphics::ImageOutline` traces the alpha of an area of an image into the convex polygon of a few corners that holds every visible pixel with room for the filter, and `AtlasBuilder2D` traces one for every frame when its option `outlineCorners` names the most corners, from 3 to 8. The frame keeps its outline, `apply` hands it to the sprite, and the sprite draws the polygon instead of its rectangle through the same program, so it looks the same and the GPU skips the corners. A frame whose outline would cover more than 85 percent of its rectangle keeps the rectangle.

A sprite drawn smaller than its frame reads the mipmaps of the texture, and each smaller mipmap spreads a pixel over more room. So the outline holds a wider polygon for each mipmap, `getCorners(level)`, and the sprite draws the one of the smallest mipmap that it reads. Once that polygon would cover more than 85 percent of the rectangle, the sprite draws the rectangle, so the edges of a small sprite stay whole at any size.

Sprites in a row that share an outline, a flip and a mipmap share one strip of corners and draw in one call, as sprites of one rectangle do. A sprite with an outline draws on its own instead of joining the batch of a sprite component, a sprite with an effect draws its rectangle, since the glow of the effect reaches past the pixels of the frame, and sprite batches and animated batches keep their rectangles. A script that sets the `source` or the `texture` of a sprite takes it off the outline of its frame.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local builder = animation2d.newAtlasBuilder()
builder:add('shield', assets.load('items/shield.png', 'image'))
local items = builder:build({outlineCorners = 8, filter = 'linear'})
local shield = graphics2d.newSprite(items.texture)
items:apply(shield, 'shield')
print(#shield.outline)
```

## Skeletons

The poses of the skeletons of [`haylen.animation2d`](animation.md#skeletons) keep the bones in the world, and the attachment, color and deform of every slot in draw order. The class `graphics2d::SkeletonRenderer2D` draws a `Pose2D`. Its method `draw(renderer, pose, order)` sends every slot that shows a region or a mesh as a mesh of the atlas texture. A region is the quad of its frame on its bone, cut to the pixels a trimmed frame keeps, and a mesh places each vertex by its bone or by the weights of its bones, plus the offsets of its deform. Neighboring slots of one blend mode share one draw, and a slot of another blend mode starts the next. The attachments meet edge to edge, so their meshes keep hard edges instead of fading their outline. The method `getBounds(pose)` returns the rectangle around every region and mesh of the pose, which culls poses outside the view. A renderer keeps its vertices between calls, so it allocates nothing once they have grown, and one renderer serves any number of poses. In Lua, `pose:draw(order)` and `pose:bounds()` go through the renderer that the engine keeps for Lua. The `skeleton2d` component of a node draws the pose of the `animator2d` component of its node through a renderer of its own, with the world transform of the node as the transform of the draw, as [What a node shows](nodes.md#what-a-node-shows) explains.

```cpp
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"
#include "haylen/math/Rect2D.hpp"

class Knights final {
  public:
    // Draws the knight when its pose reaches into the view, the part of the world that the camera shows.
    void draw(haylen::graphics2d::Renderer2D& renderer, const haylen::graphics2d::Camera2D& camera, const haylen::math::Rect2D& view, const haylen::animation2d::Pose2D& knight) {
        renderer.beginWorld(camera);
        if (view.intersects(skeletons.getBounds(knight))) {
            skeletons.draw(renderer, knight, {.layer = 2});
        }
    }

  private:
    haylen::graphics2d::SkeletonRenderer2D skeletons;
};
```

## Animated batches

An animated batch draws a crowd of sprites of one texture that each play an animation of a shared set, such as villagers, bullets or coins. The class `graphics2d::AnimatedBatch2D` is a sprite batch with an `animation2d::BatchAnimator2D`, which plays the animations of the sprites with their own time and speed, as the [animation guide](animation.md#animated-batches) explains. The method `getAnimator()` returns that animator, whose `update(deltaSeconds, jobs)` advances every sprite and whose `play`, `seek` and `completed` act on the sprites by their index. Every time a sprite comes to show another frame, the batch writes the source, size and pivot of that frame into its sprite, scaled by the scale of the sprite and mirrored where it flips, as `AtlasRegion2D` does. The method `draw(renderer, order)` then draws every sprite in one call. The animations of a batch share its texture, and an animation of another texture raises `std::invalid_argument`. A batch stays where it was made, since its animator reports the frames to it. In Lua, `animation2d.newAnimatedBatch` makes one, as the [`haylen.animation2d` reference](../lua-api/animation2d.md#animatedbatch2d) shows.

```cpp
#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/graphics/AnimatedBatch2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Texture.hpp"

class Crowd final {
  public:
    explicit Crowd(const haylen::graphics::Texture& sheet) : villagers(sheet) {
        villagers.addAnimation("walk", haylen::animation2d::SpriteAnimation2D::fromGrid(sheet, {.frameSize = {32.0F, 32.0F}, .framesPerSecond = 10.0F}));
        for (int index = 0; index < 2000; ++index) {
            const float x = static_cast<float>(index % 50) * 40.0F;
            const float y = static_cast<float>(index / 50) * 40.0F;
            static_cast<void>(villagers.add({.position = {x, y}}, "walk", 0.8F + static_cast<float>(index % 5) * 0.1F));
        }
    }

    void update(float deltaSeconds, haylen::core::JobSystem& jobs) {
        villagers.getAnimator().update(deltaSeconds, &jobs);
    }

    void draw(haylen::graphics2d::Renderer2D& renderer, const haylen::graphics2d::Camera2D& camera) const {
        renderer.beginWorld(camera);
        villagers.draw(renderer, {.layer = 1});
    }

  private:
    haylen::graphics2d::AnimatedBatch2D villagers;
};
```

## Recoloring by parts

Recoloring by parts lets one set of images make every outfit of a character. A sprite or a sprite batch whose draw order has a `partMask` draws with the recolor program. The base is a white or gray sprite. The mask is a texture with the layout of the base. It marks every part in red, green, blue or yellow, such as the hat, the shirt, the trousers and the boots.

Each sprite has `PartColors2D` (`haylen/2d/graphics/PartColors2D.hpp`), with a color for each color of the mask. The program multiplies every part of the base by its color, which keeps the shading of the base:

- Yellow counts as red and green together, so it takes its own color and leaves the rest of each to its part.
- The alpha of the mask fades parts out at their soft edges.
- A part color mixes in by its alpha, so white or transparent keeps a part as it is.
- The color and flash of the sprite apply over the result.

Recolored sprites of one texture and mask share a draw call whatever their colors, since the colors travel in their instances and the GPU does all the work per pixel. In lit canvases they light with a flat normal. The [`haylen.graphics2d` reference](../lua-api/graphics2d.md#recoloring-by-parts) shows the Lua keys and the errors.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local villager = assets.texture('characters/villager.png', {filter = 'linear'})
local mask = assets.texture('characters/villager-mask.png', {filter = 'linear'})
local guard = graphics2d.newSprite(villager, {x = 400, y = 300, partMask = mask, partColors = {red = '#FFC0392B', green = '#FF2E86C1'}})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        guard:draw()
    end,
})
```

## Sprite effects

A sprite effect, `graphics2d::SpriteEffect2D` (`SpriteEffect2D.hpp`), dissolves a sprite into noise with a colored edge and draws an outline and a glow around its visible pixels. A sprite with an active effect draws with the effect program. Like a recolored sprite, it takes a second record after its own in the instance stream. That record holds the colors of the dissolve edge, the outline and the glow. It also holds the dissolve with its edge and the size of its noise, the width of the outline and the size of the glow. The program reads both records at the same instance.

The vertex stage grows the quad by the reach of the outline and the glow. The fragment stage samples the texture only inside the source of the sprite and hides the pixels whose value noise falls under the dissolve. It colors the band just above the dissolve. For the outline it takes the most covered of twelve points around each pixel. For the glow it measures the distance to the sprite: twelve rays look for the first of twelve steps that the sprite covers, and place its edge between that step and the one before by their coverage. The glow fades with the square of that distance over its size, so it changes smoothly from pixel to pixel and shows no rings at any size. Then it draws the sprite over both.

Sprites of one texture share a draw call whatever their effects, and lit canvases light them like sprites. The [sprite effects reference](../lua-api/graphics2d.md#sprite-effects) lists the keys.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local hero = assets.texture('sprites/hero.png', {filter = 'linear'})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(hero, 400, 300, {effect = {outlineWidth = 3, outlineColor = '#FFFFFFFF', glowSize = 16, glowColor = '#C040C0FF'}})
    end,
})
```

## Vector images

A vector image, `graphics::VectorImage` (`haylen/graphics/VectorImage.hpp`), is an SVG document that NanoSVG reads into curves, a picture of a [format of a plugin](#vector-formats-of-plugins), or the colors of a color glyph of a font, which the [text guide](../graphics/text.md#color-emoji) describes. An SVG document keeps paths and basic shapes with their fills and strokes, line joins, caps and dashes, linear and radial gradients, transforms, groups, opacity and the view box. A gradient lays itself out in the bounding box of its shape, the default of SVG, where `x2="1"` is the far side of the box, or in user space with `gradientUnits="userSpaceOnUse"`. The color `currentColor` paints white, so the color of a draw tints the parts that use it, the way icons follow the color of their text. Clip paths, masks, `use`, style sheets and text are left out.

The asset type `vectorImage` reads `.svg` files on the task pool, and `graphics.newVectorImage(text)` reads a document from Lua. Both read through `graphics::VectorFormats`, whose method `open` reads one in C++. The method `VectorImage::rasterize(scale)` turns an image into straight RGBA pixels on any thread, with the colors of its edges spread into the transparent pixels around them, which Lua reaches as a texture with `vectorImage:rasterizeAsync` and as an image with `vectorImage:rasterizeImageAsync`. The method `VectorImage::getAreas`, `vectorImage:areas` in Lua, turns a document into the outlines of each color instead, for meshes and bodies of physics in its shape.

The function `graphics2d.drawVector`, `Renderer2D::drawVector(image, sprite)` in C++, draws an image in the place, size and look of a sprite. It works out the scale that the image covers on the screen: the size of the draw in pixels of its destination over the size of the image. Then it draws the raster of the step that covers that scale from the vector atlas of the renderer:

- Scales come in steps a quarter of an octave apart, about 19 percent. An image drawn at a size between two steps takes the larger raster and never blurs. An image that grows or zooms takes a sharper raster as it reaches each step.
- The first raster of an image is made at once on the frame thread, so the image shows from its first draw. Every other step is made on the task pool, and until it arrives the nearest step that the atlas holds draws in its place.
- Rasters live in pages of 1024 by 1024 pixels, one dynamic texture each, packed in shelves with a pixel between them. So the draws of many images at many sizes share a few textures and batch into few draw calls. A raster larger than a page takes a page of its own, no larger than the raster, which leaves once no frame drew it for ten seconds. No page is larger than 4096 pixels on a side, or the largest texture of the device when that is smaller, with a pixel to spare around the raster. So an image drawn larger than 4094 pixels draws the raster of the largest step that fits, stretched, and eight pages of the atlas never hold more than 512 MiB of pixels.
- Once the atlas holds eight pages, the page that drew longest ago starts over with a new texture, and its images make their rasters again when they draw. When every page drew in the current frame, the atlas adds a page past the eight, so keep the images of one frame within eight pages.
- A page whose rasters changed uploads once per frame, before the passes.

The UI draws the SVG pictures of its components through `ui::ImageLibrary` (`engine/include/haylen/ui/ImageLibrary.hpp`) instead of the atlas, because the UI draws each picture as a texture of its own. It rasterizes a document in the same steps for the pixels a component covers, every raster on the task pool with the nearest raster standing in. It keeps each raster as a texture. While the rasters pass its budget, it releases the ones that no frame drew in the last two frames, the longest unused first, as the [UI guide](../ui/ui.md#component-catalog) describes.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local heart = assets.vectorImage('icons/heart.svg')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawVector(heart, 100, 100, {width = 24, height = 24, color = '#FFFF8080'})
        graphics2d.drawVector(heart, 300, 100, {width = 240, height = 240, color = '#FFFF8080'})
    end,
})
```

### Vector formats of plugins

A plugin adds a format of vector images, or reads SVG documents in its own way, with a `haylen::graphics::VectorFormat` of `haylen/graphics/VectorFormat.hpp`. The formats find the reader of a file by its bytes, never by its name, and a format that a plugin adds answers before the reader of SVG of the engine, the one added last first, until its owner ends. The images it read stay with whoever holds them. Every vector image goes through the formats: the assets, `graphics.newVectorImage` and the pictures and icons of the UI.

- The method `getExtensions` names the extensions of the files of the format, such as `.drawing`.
- The method `recognizes` reads the bytes of a file and tells whether the file belongs to the format.
- The method `open` reads a file into a `VectorPicture`, which keeps nothing of the bytes of the file and never changes.

The picture tells its size in its units with `getSize`, which must be finite and above 0, paints itself at a scale with `rasterize`, and gives the outlines of its colors to meshes and bodies with `getAreas`, or nothing. The engine checks a raster against the largest side of an image, `Image::kMaxSide`, before it asks for one, so a file never makes it take memory without a bound.

All these functions run on worker threads, several at once, so a format keeps no state of a file. The formats are the service `haylen.graphics.VectorImages` in C++. The method `assets::Manager::addExtensions` makes the files of its extensions load as `vectorImage` when a load names no type, which also makes the UI draw them, and [`assets.addExtensions`](../lua-api/assets.md#assetsaddextensionstype-extensions-options) does it from Lua.

<!-- example
struct DrawingFormat : haylen::graphics::VectorFormat {
    std::span<const std::string_view> getExtensions() const noexcept override;
    bool recognizes(std::span<const std::uint8_t> encoded) const override;
    std::unique_ptr<const haylen::graphics::VectorPicture> open(std::span<const std::uint8_t> encoded, std::string_view file) const override;
};
struct DrawingPlugin {
    void start(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/VectorFormats.hpp"

void DrawingPlugin::start(haylen::core::Engine& engine) {
    engine.getService<haylen::graphics::VectorFormats>().add(std::make_shared<DrawingFormat>(), getLifetime());
    engine.getAssets().addExtensions("vectorImage", {".drawing"}, getLifetime());
}
```

A plugin of any language adds a format through the registry `haylen.graphics.VectorFormats` of the [plugin contract](../reference/contract.md) and the extension through `haylen.assets.Types`. The interface `VectorFormat` lists its extensions, recognizes a file and opens it as a `VectorPicture`, which paints into a view of exactly the bytes of the raster and writes its outlines into a sink. An image may outlive the plugin, so a picture holds everything that it needs itself until the engine calls its `release`.

<!-- example
#include "haylen/graphics/VectorFormatProvider.hpp"
void example(const haylen::graphics::VectorFormatsClient& formats, haylen::graphics::VectorFormatProvider& drawing, const haylen::assets::TypesClient& types, HaylenOwner owner)
-->
```cpp
#include <array>

#include "haylen/assets/TypesClient.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VectorFormatsClient.hpp"

const HaylenHandle format = formats.add(drawing.getClient(), owner);
const std::array<HaylenString, 1> extensions{haylen::core::ContractValues::toC(".drawing")};
const HaylenHandle loading = types.addExtensions("vectorImage", extensions, owner);
```

## Text

Text draws in batches like sprites. Plain text of one TrueType font is one run of glyph quads of the text program, with the atlas of the font as its texture. Each font has its own atlas, so switching fonts between draws starts a new draw call, and a bitmap font draws its pages through the sprite program. Rich text draws in layers through a text painter, and the glyphs of one font share a draw call. Outlines and shadows add more quads. The [text guide](../graphics/text.md#how-glyphs-are-drawn) explains how fonts make their glyphs, how the text program draws them and how layouts are cached.

A text that an app draws every frame can be laid out once. The function `text.layout(font, text, style)` of [`haylen.text`](../lua-api/text.md) shapes it into a `TextLayout`, and `graphics2d.drawText(layout, x, y, style)` draws it, `Renderer2D::drawText(layout, position, style, colors, order)` in C++ with a `text::Layout` that `Font::layout` or `FontFamily::layout` made. The style of the layout gives the size, the wrap and the alignment, and the style of the draw gives the paint: the color, the outline, the shadow, the gradient, the anchor, the scale, the rotation and the pixel snap. So one layout draws in several colors without shaping it again. The runs of colors, `text::ColorRun` in C++ and the option `colors` in Lua, fill ranges of code points in colors of their own, as the syntax colors of a code editor do, in the same draw call as the rest of the text.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        -- Both lines use the default font, so they share one draw call.
        graphics2d.drawText(nil, 'Gold 120', 40, 40, {size = 40})
        graphics2d.drawText(nil, 'Wood 35', 40, 90, {size = 40})
    end,
})
```

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

-- The title is shaped once and drawn twice every frame, as a shadow and as the text.
local title = text.layout(nil, 'Haylen Island', {size = 64})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(title, 44, 44, {color = '#80000000'})
        graphics2d.drawText(title, 40, 40, {color = '#FFD166'})
    end,
})
```

### Text on paths

Text follows a path through a `graphics2d::TextPath2D`, which `graphics2d.newTextPath` makes from a list of points, a [path](#paths) with one outline or a `Spline2D`, so a title arches over a banner, a name runs around the rim of a badge or a label rides the curve of a road. The path keeps its curves as lines measured by their length, within a tenth of a unit by default, and each glyph finds its point and direction by its distance along the path. The baseline of the first line of the text sits on the path, and every glyph sits with the middle of its baseline on the path and turns by the direction of the path there, as one quad of its distance field, so no glyph bends, stretches or blurs. Further lines of the text follow below the first, the way a block of text stacks.

The path holds where the text sits. Its `alignment` puts the text at the start of the path, around its middle or before its end, its `offset` moves it along the path, which also animates text that runs around a closed path, and its `distance` lifts it away from the path toward the tops of the glyphs, or below the path when negative. The glyphs whose middle falls past the ends of an open path do not draw, so text slides in and out of a path, while a closed path takes the text around. The style of the text keeps every other part of its look, its outline, shadow, gradient, bold and italic, and its `scale` stretches the text along the path and away from it, while its `anchor` and `rotation` stay at their defaults, since the path places and turns the text. Underlines, strikes and the backgrounds of rich text draw one piece along each line of the path that they cover, at most once around a closed path, and every gradient follows its glyph. `Renderer2D::drawTextOnPath` and `drawRichTextOnPath` draw text along a path in C++, and the same laid out text draws on a path without shaping it again, so a text on a path that draws what it drew in the frame before allocates nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local banner = graphics2d.newTextPath(graphics2d.newPath():arc(480, 420, 260, math.pi * 1.2, math.pi * 0.6), {alignment = 'center', distance = 12})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawTextOnPath(nil, 'Summer Festival', banner, {size = 48, outlineWidth = 3, outlineColor = '#FF3A2A1E'})
    end,
})
```

## Groups and masks

A group draws several draws as one image, so parts that overlap fade together instead of showing through each other. A mask draws content only inside, or outside, a shape drawn with any draws. Use `graphics2d.beginGroup` and `graphics2d.endGroup` for groups, and `graphics2d.pushMask` and `graphics2d.popMask` for masks. In C++ they are `Renderer2D::beginGroup` and `Renderer2D::endGroup`, and `Renderer2D::pushMask`, `Renderer2D::endMaskShape` and `Renderer2D::popMask`.

A group, and the shape and the content of a mask, each draw apart from the canvas around them, with its view and its options, without a clear color, lighting and post-processing. The renderer finds the box of pixels that each of them changes, cuts it by its clip and, for a mask that keeps the inside of its shape, by the box of that shape, and draws nothing but this box. The boxes of groups that do not draw each other lie side by side in one image, `graphics2d::GroupAtlas2D`, which one pass draws. So forty small masks cost one pass over a small image, and a mask as large as the screen costs an image as large as the screen. A group whose box is empty costs nothing.

A group with a blur, and one whose drop shadow has a blur, takes an image and passes for the blur. Groups of a canvas whose blurs are equal, such as the cards of a list with one shadow, lie in one image with the room of the blur between them, so fifty of them take the passes of one. These take an image and passes of their own instead: a group with another blur, a group with a progressive blur, a group that holds glass or a blend that reads what lies below, and a group whose draws reach the edge of the canvas, since its blur goes on past that edge. A clip changes nothing, so a list that scrolls inside a panel shares them all. A list that fills the screen draws the cards that the screen cuts on their own, so one column costs three times the passes of one card, one time for the cards between the ends and one for each end. For a shadow with a blur of 12 pixels, one card takes 6 passes and such a list 18. The part of a group holds what the group draws and what its blurs reach around it, cut by what the clip of the group can show. So a card with a soft shadow costs its own area, and a card that scrolled out of its list costs nothing. Its part starts on the grid of the smallest size of the blur, so the blur of a group that moves looks the same everywhere.

Some groups need every pixel of their pass, so each of them takes an image of that size: one whose blend is `opaque` or whose color matrix gives transparent pixels an alpha, one that holds metaballs, glass, a distortion or a draw with a material, whose shader may read the pixel it draws, and the shape of a mask with a `dither`. So a draw with a material inside a group or a mask costs the whole pass, however small it is. Draw it outside the group, or draw the group into a small [render target](../graphics/rendering.md#render-targets) of its own, where that cost matters. A draw whose pixels the processor cannot tell, such as a sprite with an outline or a glow, a distance field or a draw whose count the GPU writes, makes its group as large as the pass too.

The images live in the [render graph](../graphics/rendering.md) of the frame, which shares them between groups and frames. Their sizes grow in coarse steps, so groups and masks that move and grow take the images of the frame before.

When a group or mask ends, its draws and metaballs move ahead of the draws of the canvas it drew over, together with those of the groups inside it. Its canvas moves ahead of that canvas too. So the draws of every canvas stay in one run, and its image renders before anything samples it. The canvas then opens again with the clips, fades and layer offsets it had. It draws the image as one draw of the image blend program: a quad whose corners follow the view however the camera turns or zooms.

The `mask` pattern of `Renderer2D::drawImageBlend` multiplies the content by the alpha of the shape, or by what the shape leaves uncovered. So the edge of a mask is as smooth as the shape drawn into it. A group or a mask with a `dither` turns that share into whole cells of an ordered pattern instead, as the [effects guide](../graphics/effects.md#dithered-fades) shows. The opacity of a group scales the whole image, whose colors stay premultiplied. Masks need no stencil buffer and no multisampling, and the shape and the content of small masks share one pass.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local portrait = assets.texture('ui/portrait.png', {filter = 'linear'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushMask(function()
            graphics2d.drawCircle(120, 120, 64, '#FFFFFFFF')
        end)
        graphics2d.draw(portrait, 120, 120)
        graphics2d.popMask()
    end,
})
```

### Filters and masks of groups

A group takes a filter and a mask in its options, `filter` and `mask` of `graphics2d.beginGroup` and `Renderer2D::GroupOptions` in C++, with the functions of a filter in [`graphics2d.beginGroup`](../lua-api/graphics2d.md#filters). The type `graphics2d::Filter2D` folds the functions in their order into one color matrix, one blur and at most one drop shadow, so a list of functions costs what one of each costs.

- The colors grade the image of the group as it composites, in the `filtered` variant of the image blend program, or of the backdrop program for a group that blends with what lies below. A group without colors takes the plain program, so it pays nothing for them.
- A blur renders the image of the group into images of half its size and smaller over the area its draws cover, through the same chain as a [glass](../graphics/effects.md#glass), and the group composites the blurred image. Its draws cost that area and not the radius of the blur. Each image of the chain is cleared around that area, where the blur of the empty pixels of the group stays transparent.
- A [progressive blur](../graphics/effects.md#progressive-blur) replaces the last step of a blur: the sizes of the image that its largest radius needs each blur once and gather in one image, and one pass mixes the sizes around the radius of each pixel. Its map lies over the box that the group drew unless it names an `area`.
- A drop shadow draws the image of the group once more under it, moved by its offset, through a color matrix that keeps only the alpha of the image in the color of the shadow. A shadow without a blur reads the image as it is, so it costs one draw and no pass. A shadow with a blur blurs apart from the group over the root of the sum of the squares of both blurs.
- A mask draws a gradient or a texture as the shape of a mask of the group, so it draws that shape as a [mask](#groups-and-masks) does. A group with a mask and a blur or a shadow cuts its content inside a group of its own first, so the blur reaches the cut edge.

The images of the blurs and the shadows live in the render graph too, so a frame that draws the same groups again allocates nothing.

The table below is for the GPU time of a group that covers a screen of 1080 by 2280 pixels with each filter. Nobody measured it yet on the two modest devices it is for, so every cell is empty until a run on them fills it.

| Filter | Adreno 610 | iPhone 13 |
| --- | --- | --- |
| None | Not measured | Not measured |
| Colors | Not measured | Not measured |
| `blur` of 8 units | Not measured | Not measured |
| `dropShadow` without a blur | Not measured | Not measured |
| `dropShadow` with a blur of 8 units | Not measured | Not measured |
| A gradient `mask` | Not measured | Not measured |

```cpp
#include <array>

#include "haylen/2d/graphics/Renderer2D.hpp"

void drawCard(haylen::graphics2d::Renderer2D& renderer, const haylen::graphics::Texture& photo) {
    using haylen::graphics2d::Filter2D;
    const Filter2D::Function sepia{.kind = Filter2D::Kind::Sepia, .amount = 0.6F};
    const Filter2D::Function blur{.kind = Filter2D::Kind::Blur, .amount = 2.0F};
    renderer.beginGroup({.filter = Filter2D::fold(std::array{sepia, blur})});
    renderer.drawShape({.bounds = {40.0F, 40.0F, 320.0F, 200.0F}, .radii = {16.0F, 16.0F, 16.0F, 16.0F}, .texture = photo});
    renderer.endGroup();
}
```

## Captures

The world and screen canvases that begin inside a capture of the [frame composer](../graphics/rendering.md#frame-composition), which `graphics.beginCapture` and `graphics.endCapture` open and close, draw into its target instead of the screen, with lighting, post-processing, clips and viewports as on the screen. Each canvas is an entry of the composer, so the capture takes the canvases by their order with the entries of other renderers. A render target canvas begun inside a capture still draws into its own target, and a canvas that draws the captured texture after the capture ended shows this frame.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local mirror = graphics.newRenderTarget(256, 256)
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics.beginCapture(mirror, {clear = '#FF101820'})
        graphics2d.beginWorld(camera, {ambientLight = '#FF404060'})
        graphics2d.drawCircle(0, 0, 40, '#FFFFC080')
        graphics.endCapture()

        graphics2d.beginScreen()
        graphics2d.draw(mirror.texture, 40, 40, {width = 256, height = 256, blend = 'premultiplied'})
    end,
})
```

## Scene transitions

A transition with an effect renders both sides of a change of the scene stack. The method `SceneManager::getViews` returns the views of the frame. Without a transition, the visible scenes draw straight onto the screen. During a transition there are three views:

- The outgoing image, a render target with the pixel size of the viewport, which holds the scenes before the change.
- The incoming image, a render target of the same size, which holds the scenes after the change.
- The screen, where the effect draws both images.

The class `Engine` renders every view inside a capture of its image. The plugins and the loading view draw in the view of the current scenes, and the view of the effect draws the effect before its own scenes.

An effect that covers the screen works in three phases:

1. It renders the current scenes into the outgoing image until full cover, where the stack changes.
2. While the next scene loads, the hold draws the effect at its switch point with the last outgoing frame and no scene at all. Only the loading view and the plugins draw on top, so the wait costs almost nothing.
3. The reveal renders the scenes after the change into the incoming image.

An effect that shows both scenes starts once the next scene has loaded. The scenes that leave the stack keep rendering into the outgoing image until its exit point. There they exit before that frame renders, so nothing draws them after they exit, and the image keeps their last frame.

An effect is a `core::TransitionEffect`, which knows no dimension: it receives the engine and the two images as render targets, and draws through any renderer it reaches. The built-in effects of `graphics2d::SceneTransition2D` draw the images through the 2D renderer of `graphics2d::Graphics2DPlugin` with sprites, perspective meshes and clipped polygons, and `SceneTransition2D::fade` makes the classic transition through a color. The 2D graphics plugin offers every kind of `SceneTransition2D` to the scene manager under its name in the table `core::EnumNames<SceneTransition2D::Kind>`, such as `fade` or `pageTurn`, through `SceneManager::addEffect`. A change of Lua names an effect, and `SceneManager::makeEffect` makes it with the `core::TransitionEffect::Options` of the change, its direction and its color, so the scene module of Lua knows no dimension and a renderer of a plugin offers effects of its own the same way. The effects `dissolve`, `pixelate`, the radial wipes, `iris` and `pageTurn` use the patterns of `Renderer2D::drawImageBlend`, one full-rectangle draw of the `blend.glsl` program that reads both images.

The images hold colors premultiplied by their alpha, since the scenes render over the clear color, which a [transparent window](../platform/desktop.md#transparency) keeps transparent. So the built-in effects draw them with the `premultiplied` blend mode, which looks the same as `alpha` over an opaque clear color. Custom effects that should compose with the desktop do the same. The [scene reference](../lua-api/scene.md#changes) lists the effects and the Lua API, and custom effects in Lua or C++ receive both images too. The [native views](../ui/native-views.md#transitions-of-scenes) of the scenes lie over the images, and `getPlacement` of the effect tells how they follow. In C++, a transition takes a `graphics2d::SceneTransition2D` or any `core::TransitionEffect`:

```cpp
#include <memory>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"

// Shows the incoming scene through a growing band in the middle of the outgoing one.
class BandTransition final : public haylen::core::TransitionEffect {
  public:
    [[nodiscard]] float getSwitchProgress() const noexcept override {
        return 0.0F;
    }
    [[nodiscard]] float getExitProgress() const noexcept override {
        return 1.0F;
    }
    void render(haylen::core::Engine& engine, const Frames& frames, float progress) override {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        const haylen::math::Rect2D area = renderer.getCanvasBounds();
        renderer.draw({.texture = frames.outgoing.getTexture(), .position = area.getMin(), .size = area.getSize(), .pivot = {}});
        const float height = area.height * progress;
        const haylen::math::Vec2 pixels = frames.incoming.getSize();
        renderer.draw({.texture = frames.incoming.getTexture(), .source = {0.0F, pixels.y * (1.0F - progress) * 0.5F, pixels.x, pixels.y * progress}, .position = {area.x, area.getCenter().y - height * 0.5F}, .size = {area.width, height}, .pivot = {}});
    }
};

void openLevel(haylen::core::Engine& engine, std::shared_ptr<haylen::core::Scene> level, std::shared_ptr<haylen::core::Scene> map) {
    using haylen::graphics2d::SceneTransition2D;
    engine.getService<haylen::core::SceneManager>().replace(std::move(level), {.transition = {.duration = 0.6F, .effect = std::make_shared<SceneTransition2D>(SceneTransition2D::Kind::PageTurn, SceneTransition2D::Options{.direction = haylen::scenes::Direction::Left})}});
    engine.getService<haylen::core::SceneManager>().push(std::move(map), {.transition = {.duration = 0.4F, .effect = std::make_shared<BandTransition>()}});
}
```

## Lighting

A world or render target canvas becomes lit when it receives `ambientLight`. The [lighting guide](lighting.md) explains lights, occluders and what a light reaches, and this section explains the passes on the GPU.

The scene pass of a lit canvas renders into up to four targets with the pixel size of the canvas at once. It uses pipelines with four color attachments and the lit programs, which write through `haylen_output` of the shader library:

| Target | Holds |
| --- | --- |
| Scene | The colors of the draws, cleared to the `clear` color of the canvas. Unshaded draws leave black here. |
| Emission | The colors of unshaded draws, and the colors of draws with `emission` times that strength. |
| Surface | The world normal of normal-mapped sprites in red and green, and their specular strength in blue. |
| Info | The light mask, the layer shifted by 128 and the shininess of the draw divided by 255. A draw writes it only where it covers more than half of the pixel, so these values never blend between two draws. |

Draws with the `alpha`, `premultiplied` and `opaque` blends write the surface and the info. Draws with `additive`, `multiply`, `screen` and `erase`, such as glows, shadows and holes, leave them alone, and multiplying draws leave the emission alone too. A device without independent blend, such as WebGL2 and OpenGL ES before 3.2 without its extension, blends every color attachment of a pass with the blend of the first, so every pipeline of a lit pass gives its four targets the blend of the draw, which `gpu::Device` requires of all its pipelines. The lit block of the shader library tells `haylen_output` how the blend covers the targets, and a draw writes zero into a target it must leave alone, which no blend of a lit pass changes the target with. A premultiplied draw premultiplies the surface and the info it covers.

A lit canvas whose draws all take the lights as its background does needs none of the three other targets: no draw has a material, a normal map, `emission` or `unshaded`, and every light reaches the light mask and the layer of each draw just as it reaches the mask 1 and the layer 0 of the background. Its scene pass then draws with the programs of unlit canvases into the scene alone, its lights draw with `light_uniform` and `light_uniform_shadowed`, which light every pixel without reading the info and surface targets, the lights that miss the background draw nothing, and the composite adds no emission. The image is the same, and the canvas creates the three targets only once a draw needs them. A canvas that differs only in draws with `emission` or `unshaded`, such as labels and handles over a lit room, creates the emission alone: its scene pass draws into two targets with the variants `litcolors` of the lit programs, which write the scene and the emission alone, and its lights still take the programs that read neither the info nor the surface. On the Adreno 610 of a phone with a screen of 1080 by 2280 pixels, four such layers that cover the screen cost the GPU about 19 milliseconds instead of 34, and 36 instead of 63 with four lights, and the three targets it skips would take about 30 megabytes.

The light pass then draws every light of the canvas into the light map, which starts at the ambient color, in the order the lights were drawn:

- Each light is one quad. A point light takes a quad twice its radius wide, a spot light only the part of it that its outer angle spans, turned with it, and directional lights take the view of the canvas.
- Every light is an instance of 144 bytes in a buffer that the frame writes once. Neighboring lights that share a blend mode, a texture and whether they cast shadows draw as the instances of one call, so hundreds of lights cost a few draw calls. Lights with shadows draw with a program of their own, `light_shadowed`, and the others with `light`, which never reads the shadow map, since a modest GPU reads the textures that a branch guards even where the branch does not run. Directional lights draw with a version of each that ends in `_directional`, which reads no falloff and measures no angle. On the Adreno 610 of a phone with a screen of 1080 by 2280 pixels, a light without shadows that covers the screen costs the GPU about 5 milliseconds instead of 10.
- The light shader reads the info target at its pixel and skips the pixels whose light mask or layer the light does not reach. It applies the falloff of the light texture and the cone of spot lights. For normal-mapped pixels it applies the angle to the light and the highlight of their specular strength. Then it applies the shadow map.
- The pipeline blend of the light adds, subtracts or mixes the result into the light map.

A light without shadows whose falloff spreads over many pixels changes very little from one pixel to the next. So when every light of such a uniform canvas is a point light with the falloff of the engine that reaches at least 128 pixels far, for each unit of its intensity past 1 as much again, or a directional light, the light map has half the width and half the height of the canvas. The composite reads it between its texels, and the picture stays the same within the rounding of 8 bits.

The composite multiplies the scene by the light map, adds the emission and applies the post-processing. It draws with a program that holds only the steps of the canvas that read images: `composite`, with `_lighting` for a lit canvas, `_effects` for one that distorts or splits its colors, `_lookup` for one that grades through a lookup texture and `_tones` for one with a `toneMapping` or an `exposure`. Bloom and blur split the composite into two passes, and each pass takes a program of its own, `composite_first` for the image before them and `composite_finish` for the rest, which has a version for each curve of the tones, such as `composite_finish_tones_agx`. Without grading, tones, grain, dither and pixelation, a canvas of one pass takes `composite_lighting_plain` or `composite_plain`, which light, tint, darken the corners and fade, and do nothing else. On that phone the composite of a canvas without those steps costs about 5 milliseconds instead of 11.

The light map is `RGBA16F` when the GPU device can render into it, blend it and filter it, so light goes past 1 and below 0. Otherwise it uses the offscreen format, where light stops at 1. The functions `graphics2d.hdrLighting()` and `Renderer2D::isHdrLighting()` tell which one the device uses. A light without a texture uses the falloff texture of the engine, 128 by 128 pixels, which `graphics2d.lightTexture()` and `Renderer2D::getLightTexture()` return. Its alpha is `(1 - smoothstep(0, 1, d))^2`, where `d` is the distance from the center as a share of the radius, and `lighting2d::Light2D::falloff` computes the same on the CPU.

The functions `graphics2d.drawLight` and `Renderer2D::drawLight(const lighting2d::Light2D&)` draw lights, and `graphics2d.drawOccluder` and `Renderer2D::drawOccluder(const lighting2d::Occluder2D&)` draw occluders. Both work only in a lit canvas.

Shadows come from occluders, which become edges in world space when they are drawn:

- Before the passes, every light with shadows gets one row of a shadow atlas. The atlas is an `R32F` image 2176 texels wide that the frame writes once. A row holds the map of the light, which is 1024 texels wide, and then ten smaller copies of it. Each copy is half as wide as the one before it, down to one texel, and each of its texels keeps the nearer edge of the two that it covers. The last 128 texels hold the farthest edges of the map the same way, in copies from 64 texels down to one.
- The class `lighting2d::ShadowMap2D` casts the rows on the task pool, from the edges of the canvas of each light.
- A point or spot light stores in each texel the distance to the nearest edge in that direction, as a share of its radius. A directional light stores, at each point across the view of the canvas, the depth along the light of the nearest edge.
- Every texel that an edge touches takes it, so the outlines of occluders that overlap leave no gaps.
- The light shader looks at a window of texels around the direction of the pixel. The window is 1, 5 or 13 texels wide for the filters `none`, `pcf5` and `pcf13`, the smoothness widens it, and it is never narrower than the pixel itself. The shadow is the share of the window that lies more than 1.5 world units in front of the pixel, so an edge fades without steps.
- A wide window reads the smallest copy that still gives it at most 16 texels, so a soft shadow costs about the same as a hard one.
- Two reads of a copy whose texels are as wide as the window tell first whether any edge stands before the pixel, and two of the copy of the farthest edges whether all of them do. Most pixels of a scene are fully lit or fully dark, so they skip the window, and a pixel outside the falloff or the cone of the light skips the shadow map.
- The method `lighting2d::Light2D::isShadowedAt` answers the same question exactly on the CPU, for gameplay.

Every lit canvas owns its targets. They are created before the first pass of the frame, and created again when the pixel size of the canvas changes.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF202040'})
        graphics2d.drawRect({-400, -300, 800, 600}, '#FF707070')
        graphics2d.drawRect({40, -30, 60, 60}, '#FF403028', {layer = 1})
        graphics2d.drawOccluder({points = {40, -30, 100, -30, 100, 30, 40, 30}})
        graphics2d.drawLight({x = -150, y = 0, radius = 500, color = '#FFFFC080', castsShadows = true})
    end,
})
```

## Post-processing

A world or render target canvas with `postProcess` renders offscreen like a lit canvas, without the light pass when it has no ambient light. The composite then applies the adjustments of `graphics2d::PostProcess2D` (`engine/include/haylen/2d/graphics/PostProcess2D.hpp`) in this order:

1. The `pixelate`, which samples the image at the middle of square blocks.
2. The distortion map, which moves every pixel down the slope of the coverage of the [distortion draws](#distortion).
3. The `chromaticAberration`, which reads red and blue apart toward the corners.
4. The light map and the emission, when the canvas is lit, at each of those points.
5. The bloom, added from its own image.
6. The `saturation` around the luminance, then the `contrast` around middle gray scaled by the alpha of the pixel, then the `brightness`.
7. The `tint`, multiplied into every pixel.
8. The `colorLut`, a lookup texture of square cells that grades every color, mixed in by `colorLutStrength`.
9. The `colorVision`, which shows or corrects a deficiency of color vision.
10. The vignette, which darkens by `vignetteStrength` from `vignetteRadius` over `vignetteSoftness`.
11. The `fade`, which mixes toward its color by its alpha, so it covers the canvas with that color as if it were opaque.
12. The `toneMapping` of the [canvas options](../lua-api/graphics2d.md#canvas-options), which decodes the colors into linear light, multiplies them by the `exposure` and takes them through its curve, as [high dynamic range](#high-dynamic-range) describes.
13. The `grain`, noise of interleaved gradients that moves every frame, and the `dither`, the same noise of one step of 8 bits. The dither spreads the rounding of smooth gradients, so they show no bands.
14. The `materials`, in order. The composite writes into a post target. Every material but the last draws the image before it into the other post target, and the last draws into the destination of the canvas. Each one is one quad of the sprite program of the material.

A canvas with `materials` and a tone mapping maps its tones after the materials instead, so they read its light before the curve takes it. Its last material then draws into a post target too, and a pass of its own maps the tones of that image and adds the grain and the dither into the destination.

Without bloom and blur, the composite is one pass. Bloom and blur split it into two stages:

1. The first stage writes the image of steps 1 to 4 into a post target. The filter program shrinks that image to half its size, keeping for bloom only what passes `bloomThreshold`.
2. It goes on shrinking it, each time to half the size, until `bloomRadius` or `blur` spans at most four texels. There it blurs the image, across and then down, with nine Gaussian taps a texel or less apart. So a wide radius leaves no gaps between its taps, which would show as rings around bright shapes.
3. It grows the blurred image back, size by size, to half the size of the canvas. Every step averages four taps around each texel, which keeps the blur smooth.
4. The second stage reads the blurred image instead of the sharp one when the canvas blurs, adds the bloom and finishes the steps from 5 on.

So bloom and blur each cost a full-size pass, three half-size passes and two smaller passes for every size the radius needs, and the other adjustments cost nothing beyond the composite. Distances are in units of the destination: design units for world canvases and pixels for render target canvases. The [canvas options reference](../lua-api/graphics2d.md#post-process-options) lists every option with its default.

Colors stay premultiplied by their alpha through the composite. The composite keeps the alpha of the scene, raises it where emission glows and toward 1 with the fade, and never lets a color pass its alpha. A canvas over an opaque clear color looks the same either way, and a [transparent window](../platform/desktop.md#transparency) composes correctly with the desktop. A window that is not transparent at the moment clears alpha to 1 in its screen pass, and draws with pipelines that never write alpha. So nothing an app draws lets the desktop through an opaque window. Screen canvases raise an error when they are given lighting, post-processing, high dynamic range or tone mapping.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {postProcess = {bloomStrength = 0.6, bloomThreshold = 0.7, vignetteStrength = 0.4, dither = true}})
        graphics2d.drawRect({-300, -200, 600, 400}, '#FF203040')
        graphics2d.drawCircle(0, 0, 60, '#FFFFF0C0')
    end,
})
```

### High dynamic range

The images of a canvas hold 8 bits for each channel by default, so every color stops at 1 before the composite reads it: a texture of high dynamic range, an `emission` of 4 and a light map that brightens a sprite past its unlit colors all reach bloom as plain white. A canvas with `ambientLight` or `postProcess` that sets `highDynamicRange` keeps its scene, its emission, the images of its groups, the images behind its glass, its bloom and blur and the images of its post-processing in half floats (`rgba16Float`) instead. So a color of 6 passes a `bloomThreshold` of 1 and glows six times as strongly as a color of 1, the light of an HDR texture, such as a Radiance `.hdr` file or a KTX2 file of half floats, keeps its range on screen, and the `materials` of the post-processing read the colors above 1. The surface and info images of lit draws, the distortion map and the destination keep 8 bits, and the destination clips each color at 1 unless the canvas maps its tones.

The option needs a device that renders, blends and filters half floats, which `graphics2d.hdrLighting()` tells, and it doubles the memory and the bandwidth of the images it changes. The default keeps every canvas as it was, so an app asks for it where it draws light above 1.

The `toneMapping` of a canvas takes that light to the colors of its destination as its last step, with the curves of the [tone mappings of 3D](../3d/post-processing.md#tone-mapping) by the same names, `agx`, `aces`, `reinhard`, `cineon` and `neutral`, from one source in the shader library of graphics that both renderers read. It decodes each color into linear light, multiplies it by the `exposure` and takes it through the curve, so a sun of 6 rolls off into a bright white with its hue instead of clipping into a flat disc. The curves take the light up to the white of standard range, which the destination of a canvas holds. The default `none` keeps every color as it is. The tone mapping runs after the `materials` of the post-processing, which read the light above 1, and the `colorLut` grades the colors before it, so the lookup texture reads them from 0 to 1. A canvas without `highDynamicRange` maps its tones too, which brightens or darkens it by its `exposure` and softens its brightest colors.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local sun = assets.texture('sky/sun.hdr', {filter = 'linear'})

scene.push({
    render = function(self)
        local hdr = graphics2d.hdrLighting()
        graphics2d.beginWorld(camera, {postProcess = {bloomStrength = 0.4, bloomThreshold = 1}, highDynamicRange = hdr, toneMapping = 'agx', exposure = 1.2})
        graphics2d.draw(sun, -64, -64, {width = 128, height = 128})
    end,
})
```

## Distortion

A draw whose order has a `distortion` above 0 bends the image of its canvas instead of drawing colors, like a lens, a shock wave or the heat above a fire. It goes into the distortion map of its canvas. The renderer multiplies the alpha of its instances or vertices by the distortion and draws it with additive blending into a target the size of the canvas. That target is cleared to nothing in a pass before the scene pass.

The map then blurs, through the same chain of smaller copies as the blur of post-processing, by a Gaussian whose deviation is 0.6 of the bend distance `PostProcess2D::distortion`. The composite reads the blurred map one deviation to each side of every pixel and moves the pixel down its slope. The edge of a draw that goes from nothing to full coverage moves the pixels at it by the whole bend distance, and the bend fades smoothly over about two deviations on each side. So the edges of a draw bend the image, while the flat middle of a draw leaves it in place. The blur grows with the bend distance, so the slope of the bend never passes 1: two pixels never swap places, and the image never folds into a ghost copy or tears into slices, however sharp the edge of the texture of a distortion draw. A longer bend reaches further around the edge rather than moving the pixels at it more steeply, and a texture that a distortion draw shrinks far without mipmaps still bends the image smoothly. Only composited canvases have the map. Other canvases skip distortion draws when they are recorded, so effects that distort stay harmless in a canvas without post-processing. The [distortion reference](../lua-api/graphics2d.md#distortion) lists which draws take it.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local ring = assets.texture('effects/ring.png', {filter = 'linear'})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {postProcess = {distortion = 32}})
        graphics2d.drawRect({-300, -200, 600, 400}, '#FF3A7D44')
        graphics2d.draw(ring, 0, 0, {width = 300, height = 300, distortion = 1})
    end,
})
```

## Metaballs

Metaballs draw liquids and blobs from many points: nearby circles merge into one smooth shape. The function `graphics2d.drawMetaballs`, `Renderer2D::drawMetaballs(points, radius, style, order)` in C++, draws them in two steps:

1. Each call gets a field at half the resolution of its canvas, as large as the area of its points on the screen. The fields of a canvas lie side by side in one image, or in a few when they need more room than the canvas, so fifty small slimes fill their fields in one pass. Before the canvas renders, one instanced draw of the sprite program adds a soft circle for every point into the field, with additive blending. A call whose points lie out of the view draws nothing. The kernel is `(1 - d^2)^2` over 1.85 times the radius, which reaches 0.5 exactly at the radius.
2. The draw item of the call then draws a quad over the area of the points, which reads the field with linear filtering. It shows the surface where the field reaches the threshold, and the outline in the band above it. Both are smoothed over the screen-space change of the field.

The field saturates at 1 in the offscreen format, which the threshold never needs to reach. The item sorts and blends like any draw, and lit canvases light the surface.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local drops = {-40, 0, 0, 10, 40, -5, 80, 20}

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawMetaballs(drops, 30, {color = '#E02080FF', outlineColor = '#FFA0E0FF', outlineWidth = 0.15})
    end,
})
```

## Distance fields

A distance field holds the signed distance from every point of an area to the nearest edge of the shapes of a scene, negative inside closed shapes. One field serves several effects: soft shadows from a light, a glow around the shapes, outlines along their edges, custom shaders that read it, and particles that collide with it. The class `DistanceField2D`, `graphics2d.newDistanceField` in Lua, keeps the distances in a grid of cells:

1. A build walks every edge of the occluders, circles and boxes in steps of half a cell and offers the cells around each step their exact nearest point on the edge. Two sweeps over the grid then carry the nearest points from cell to cell, so every cell ends with the nearest point that any neighbor knows, within a tenth of a cell of the true distance. A scan of every row by the even-odd rule finds the cells inside closed shapes, which take negative distances. The build reuses its storage, so a field that measures moving shapes every frame allocates nothing, and `buildAsync` runs it on the task pool.
2. The field writes its distances into a texture of one half float channel with linear filtering, which `field.texture` hands to the materials of the app.
3. The function `graphics2d.drawDistanceField`, `Renderer2D::drawDistanceField(field, style, order)` in C++, draws one quad over the area. Its program composites, from the back, the shadow, the glow, the outline and the fill. A draw with a light compiles into a variant of its own that marches from each pixel toward the light through the field and darkens the pixel by how close the march passes to a shape, so the edges of the shadows soften with distance. A draw without a light skips that work.

The particles of [`haylen.particles2d`](particles.md#collision) read the same field on the CPU, since they simulate there: the distance at the end of a step tells whether a particle went too near a shape, and the change of the distance across a cell gives the direction that moves it out.

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local field = graphics2d.newDistanceField({area = {-320, -180, 640, 360}, columns = 320, rows = 180})
local pillar = lighting2d.newOccluder({points = {-20, -80, 20, -80, 20, 80, -20, 80}})

scene.push({
    update = function(self, dt)
        pillar.rotation = pillar.rotation + dt * 0.5
        field:build({occluders = {pillar}, circles = {{center = {160, 0}, radius = 40}}})
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawDistanceField(field, {light = {-260, -120}, softness = 0.08, fill = '#FF505A6E', outlineWidth = 2, glowColor = '#6080FFFF', glowRadius = 20})
    end,
})
```

## Glass

A glass draw shows what lies behind its shape blurred, graded, tinted and lit at its rim. It ends the pass of its destination to read it, an end that the glass draws after it share while nothing drawn since then reaches what they read, and a screen with glass draws into an image of its own first. The [effects guide](../graphics/effects.md#glass) explains the steps, the glass of the UI and the cost.

## Custom shaders

Materials shade draws with the shaders that apps write, as the [shader guide](../graphics/shaders.md) explains. A draw with a material in its `DrawOrder2D` keeps a copy of the values the material had. Neighboring draws that share a material and its values still merge into one draw call.

The pipelines of a material live with its shader, one for each program, blend mode and kind of target. They are created the first time a draw needs them, and released when the shader reloads or goes away. Some GPU devices compile programs when they make them, such as Metal. There, every program of a shader starts compiling on the queue of preparations as soon as its file is read. So the first draws wait only for what is left of the compile, as [shader load time](../graphics/shaders.md#load-time) measures.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local ripple = graphics2d.newMaterial(assets.shader('shaders/ripple.shader'), {strength = 0.01})
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        -- Both rectangles use the same material with the same values, so they make one draw call.
        graphics2d.drawRect({-200, -100, 180, 200}, '#FF3A7D44', {material = ripple})
        graphics2d.drawRect({20, -100, 180, 200}, '#FF3A7D44', {material = ripple})
    end,
})
```

## Node trees

A node tree, `nodes2d::NodeTree2D` (`engine/include/haylen/2d/nodes/NodeTree2D.hpp`), keeps composed objects as a tree that lives between frames, as the [nodes guide](nodes.md) describes. What a node shows is its component of the group `drawable2d`, and `graphics2d::NodeDrawer2D`, which `Graphics2DPlugin::drawTree` runs, draws them. The draw walks the nodes in tree order and leaves out the nodes whose world bounds miss the area the canvas shows. Each component type draws through its `graphics2d::DrawablePool2D`, which the drawer flushes when the next node draws through another pool. The sprites join neighboring `sprite2d` components of one texture and draw order into one `drawBatch`, so a tree of many sprites of an atlas costs a few draw items however deep it is. Text, frames and particles draw through the usual functions of the renderer, and a frame draws as one batch of its pieces, turned with its node. A plugin adds a kind of drawable with a component type of the group whose pool derives from `DrawablePool2D`.

```lua
local graphics2d = require('haylen.graphics2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local tree, camera

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        camera = graphics2d.newCamera()
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        tree:draw()
    end,
})
```

## Tile layers and Tiled maps

A tile layer, `graphics2d::TileLayer2D`, `graphics2d.newTileLayer` in Lua, draws a grid of cells that code builds, such as a generated cave or a streamed world. It keeps its cells in chunks of a fixed size, in a hash map keyed by the coordinates of the chunk. So a world can grow in every direction and costs nothing where it has no cells.

A chunk bakes into one `StaticSpriteBatch2D` for each texture its cells use, on the first draw after one of its cells changed. A draw sorts the chunks row by row from the top, only when chunks come or go. It culls them with `Renderer2D::getDrawBounds` and records one static draw for each baked batch in view. Setting cells allocates only when a chunk is created, and a frame that draws what the frame before drew allocates nothing.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local cave = graphics2d.newTileLayer(assets.texture('tiles/cave.png'), {cellWidth = 16, cellHeight = 16})
cave:defineFrame(1, {source = {0, 0, 16, 16}})
for column = -50, 50 do
    cave:setCell(column, 4, 1)
end
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        cave:draw()
    end,
})
```

Maps of the Tiled editor draw through `graphics2d::TileMapRenderer2D::draw(renderer, view, options)`, which Lua calls as `renderer:draw(camera, options)`, as the [Tiled guide](tiled.md#drawing) explains. These are the parts that matter for the renderer:

- A tile layer bakes into static batches in blocks of 32 by 32 cells, each block the first time it comes into view, with one batch for each run of tiles that share a texture. A draw without a camera bakes the whole layer. The tint and opacity of the layer are baked into the colors of the instances.
- With a camera, a region draws only when its bounds, moved by the parallax of the layer, meet the area that the draw may show, `Renderer2D::getDrawBounds`. That is the visible design area for world canvases and the size of the target for render target canvases, through the clips and transforms around the draw. Tile objects are culled one by one, image layers that repeat draw only the copies that cover the visible area, and other image layers draw whole. Without a camera nothing is culled.
- Parallax moves a layer by the distance between the camera position and the parallax origin of the map, times one minus the parallax factor, through the offset of `drawStatic`. So parallax never bakes again.
- The edits of a map, such as `map:fill` and `map:setTile`, raise its revision, and the renderer bakes again only the blocks of the cells that changed, each once it is in view. A layer that joins or leaves the map gains or drops its batches.
- Every layer uses the given draw order with its blend replaced by the blend mode of the layer. Later layers cover earlier ones because they are recorded later.
- The option `TileMapRenderer2D::DrawOptions::ySort`, `{ySort = true}` in Lua, bakes tile layers into rows of cells that stand on the same y. That is a row of an orthogonal map or a diagonal of an isometric one, split at the edges of the blocks for culling. Object layers then draw object by object. Each row and object gets the y it stands on as its depth and as its sort point. The `ySort` bake is kept apart from the regular one, so a map can draw one layer both ways.

## Debug drawings

The method `Renderer2D::addCanvasOverlay(overlay, owner)` runs a function in every canvas just before it closes, with the clips and layer offsets of the canvas cleared, until its owner or the `core::Connection` that it returns ends, and Lua adds one with [`graphics2d.addCanvasOverlay(fn, {owner})`](../lua-api/graphics2d.md#graphics2daddcanvasoverlayfn-options), whose function receives the kind of the canvas. So the overlay draws over what the canvas holds, in its own coordinates, and `Renderer2D::getCanvasKind()` tells the kind of canvas it runs in. The method `Renderer2D::visitDrawn(visitor)` hands it every textured quad and block of text the canvas holds, which Lua reads with `graphics2d.drawn()`.

The [debug drawings](../lua-api/debug.md#drawings) of the engine draw through these methods. The method `Renderer2D::offerPick(tag, placement, layer)` offers a draw to the pick of the inspector, which Lua draws take through their option [`pick`](../lua-api/graphics2d.md#picks-of-the-inspector). They draw the shapes of physics worlds in world and render target canvases. The method `Renderer2D::drawBounds(family, color, labelSize)` outlines every textured quad and text block that the open canvas holds, and names each sprite after the path of the texture it was loaded from. The labels of `DebugDraw2D` and of `drawBounds` draw in the `text::FontFamily` that they take, and a drawing without labels lays no text out and asks the system for no font.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Score 120', 40, 40, {size = 48})
        for _, item in ipairs(graphics2d.drawn()) do
            graphics2d.drawRectOutline({item.x, item.y, item.width, item.height}, 1, '#FFFF4040')
        end
    end,
})

-- Every screen canvas, those of other scenes and of the UI included, shows its bounds.
graphics2d.addCanvasOverlay(function(kind)
    if kind == 'screen' then
        local bounds = graphics2d.canvasBounds()
        graphics2d.drawRectOutline({bounds.x, bounds.y, bounds.width, bounds.height}, 2, '#FF40C0FF')
    end
end)
```

## Performance guidance

- Draw what shares a texture next to each other in draw order. Pack sprites into atlases, which [`haylen.animation2d`](../lua-api/animation2d.md) and [`haylen.assets`](../lua-api/assets.md) load from sprite atlas JSON files, and give ground, units, effects and the HUD layers of their own.
- Depth sorting mixes textures by depth, so every change of texture between neighbors costs a draw call. Put everything that sorts together on one atlas.
- Filled rectangles batch with each other in the sprite program, on the white texture. Circles, rings, arcs and shapes batch with each other in the shape program. Lines, the outlines of rectangles, polygons, strokes and paths batch with each other in the mesh program. Alternating these kinds of draw, or textured sprites, alternates draw calls. A circle costs one 48-byte record whatever its radius, so many small circles, such as particles, cost no more than sprites.
- Draw many moving sprites of one texture with a sprite batch rather than one `graphics2d.draw` per sprite, and change only the sprites that move with `batch:set`. On an Apple M5 Pro in Release, a `graphics2d.draw` call costs the frame thread about a quarter of a microsecond, mostly to read its option table. A sprite table that `drawBatch` reads costs about 85 nanoseconds, and a sprite of a float buffer or a sprite batch about 10 nanoseconds, as the [Lua benchmark](../core/lua.md#performance) measures. Option tables cost in proportion to the keys they hold, so pass only the keys that differ from the defaults.
- Bake what never moves and draw it with `drawStatic`, and move it with the offset instead of baking again.
- The renderer leaves out what an open [clip](#clips) hides whole. Without a clip it submits every recorded draw, apart from those of tile layers, node trees and Tiled maps outside the view. In large worlds, skip what is off the screen with [`graphics2d.drawBounds()`](../lua-api/graphics2d.md#graphics2ddrawbounds), which follows the clips and transforms around the draw, and use [`haylen.spatial2d`](../lua-api/spatial2d.md) to find what is visible.
- A post-processed canvas costs an offscreen pass, a composite over its viewport and a render target, plus a pass and a target per material. A lit canvas adds a scene pass that writes four targets, two of them when no draw has a material or a normal map and the lights reach every draw alike, a light pass with one quad per light and a floating-point light map. The light pass draws in one call every run of lights that share a blend mode and a texture, so draw the lights of one kind next to each other. One such canvas per frame covers most apps.
- Every light with shadows casts its shadow map on the CPU from the occluder edges within its reach, spread over the task pool. Keep occluders simple, with one edge per face of an object, and give shadows only to the lights that need them.
- Text fills the places of new glyphs in the frame that first draws them, on the threads of the task pool, as [new glyphs](../graphics/text.md#new-glyphs) explains. The renderer uploads the region of an atlas that changed once in that frame, and frames that add nothing upload nothing. On a page, whose one thread runs everything, a frame with hundreds of new characters takes long, so measure the strings a scene shows while it loads, with `text.measure` or `Font::measure`. Shadows double the glyph quads, and each font breaks the batches of the others.
- Clip rectangles split batches, so scroll areas and clipped panels cost a draw call each.
- The method `map:setTile` bakes the region of its cell again. Grids that change cells every frame draw best as a `TileLayer2D`, whose chunks are smaller and bake only when they change. Or keep the cells that change in a small layer of their own.
- Record draws in their final order, for example layer by layer from the lowest, so the renderer uploads instances without copying them into draw order.
- Measure in Release builds. Debug builds run without optimizations and with the validation of the graphics API.
- A background needs no care of its own. When the first draws of a canvas are opaque rectangles over its whole destination, without a gradient, a fade or a material, the pass starts with their color as its clear, so they cost nothing, and what earlier canvases drew under them draws nothing either. The destination is the whole framebuffer or image, so in a canvas with letterbox bars a rectangle over the visible area draws as any other.
- On a modest phone, the pixels that draws cover cost more than the draws themselves. On the Adreno 610 of a phone with a screen of 1080 by 2280 pixels, one layer that covers the whole screen costs the GPU about 2 milliseconds for a plain color, 4 for a rectangle, 5 for a picture with mipmaps, 7 for a rounded shape and 9 for a screen full of text, out of the 16.7 of a frame at 60 frames per second. So an app keeps the layers that cover the screen few, such as one background instead of a rectangle under a full-screen panel. To see where the layers pile up, turn on [`graphics2d.setDebugView('overdraw')`](../lua-api/graphics2d.md#graphics2dsetdebugviewname), or type `debugView2d overdraw` in the [console](../lua-api/debug.md#console). Where the screen turns red, crop the clear borders of pictures, bake still layers into one render target, and skip the draws that an opaque panel hides. The same holds for maps: a ground tile under a whole and opaque tile of a higher layer costs as much as one that shows, so leave it out of the map, as the generator of Haylen Island does with the sand under its grass.
- Positions are 32-bit floats on their way to the GPU. They keep a step of a hundredth of a unit up to about 100,000 units from the origin. Near a million the step is a sixteenth of a unit, and sprites start to jitter. A larger world keeps a local origin near the player, as the chunks of a streamed world do. When the player crosses into another chunk, it moves the origin, the camera and every object by the same amount. Physics has the same limit, so its bodies move with the origin.

## Sprite benchmark

```sh
haylen engine bench
```

The command `bench` builds the `haylen-sprites2d-benchmark` app in Release for the host and runs it on the local GPU. The app is `engine/bench/Sprites2DBenchmark.cpp`, written in C++. Desktop builds add it with `haylen_add_app(... CPP ...)` when `HAYLEN_BUILD_BENCHMARKS` is on, with the package `engine/bench/sprites2d-benchmark`. Its `haylen.json` opens a 1280 by 720 high-DPI window with vsync off and a 1920 by 1080 design area with the `fit` policy. Its `content/noise.json` describes the images of the last phase.

The benchmark runs these phases:

- Six phases draw 100,000, 1,000,000 and 2,000,000 sprites, each first dynamic and then baked. Every phase draws sprites of 3 by 3 units from a tinted 4 by 4 white texture, in a grid dense enough to cover the design area. It runs 30 warm-up frames and 240 measured frames.
- Dynamic phases move every sprite every frame with `JobSystem::parallelFor` and draw them with one `drawBatch`. So all instance data is converted and uploaded every frame, 96 MB at 2,000,000 sprites of 48 bytes.
- Baked phases draw one static batch made with `createStaticBatch`, and shift it every frame through the offset of `drawStatic`.
- A seventh phase moves 100,000 sprites while it loads 48 textures of 1024 by 1024 pixels in the background. An asset type of the benchmark makes the pixels of each image on a worker. It makes the texture on the frame thread within the upload budget of the asset manager, as a picture of an app loads. The phase lasts until every texture is ready, so it shows what finishing GPU resources costs a frame.

The app quits after the last phase. Each phase prints one row of the table that every benchmark prints, as the [benchmarks guide](../tools/benchmarks.md#what-the-numbers-mean) describes. The row names the sprites drawn per frame and the kind of the phase, `dynamic`, `baked`, or `dynamic` with the textures that load. Its times are the wall time between frames, which includes the GPU and, on displays that pace frames themselves like macOS does, the display, so `P99 ms` shows the worst hitches of the phase. Its runs are the frames measured, 240, or until every texture of the last phase is ready. The benchmark adds three columns:

| Column | Meaning |
| --- | --- |
| `Msprites/s` | Millions of sprites drawn per second. |
| `Work ms` | CPU time of the frame outside the `submit` step, where the renderer uploads and waits for the next drawable. |
| `GPU ms` | The average time the GPU took for a frame, where the device measures it, or a dash. |

These are the results measured on an Apple M5 Pro with Metal in Release:

| Phase | Frame rate | CPU per frame (`Work ms`) |
| --- | --- | --- |
| 2,000,000 animated sprites | 105 fps | 4.5 ms |
| 2,000,000 baked sprites | 120 Hz, the refresh limit of the display | 0.02 ms |
| 100,000 animated sprites while 48 textures of 1024 pixels load | 115 fps, 12.5 ms at the slowest frame, every texture ready after 9 frames | 0.55 ms, against 0.36 ms without the loads |

## Render benchmark

```sh
haylen engine bench --suite render2d
```

The suite `render2d` builds `haylen-render2d-benchmark` in Release, from `engine/bench/Render2DBenchmark.cpp`. It runs whole engine frames on the headless platform, whose null GPU device takes the draw calls and uploads without a GPU. So it measures what the frame thread spends to record, sort, batch and submit. With `--graphics-api` or `--gpu` it draws the same frames offscreen through the GPU devices of the build and adds the time of the GPU, as the [benchmarks guide](../tools/benchmarks.md) explains. Each scene runs 30 warm-up frames and 300 measured frames of a 1920 by 1080 design area:

- Ten thousand sprites in runs of four textures, and then alternating them.
- Eight layers of sprites that each cover the whole screen, in one batch of one, two, four and eight textures, from two of eight textures and through a material, whose GPU time shows what the textures of a batch cost in every pixel, with the time of the first frame of a batch, which makes its pipelines.
- 400 gems of 256 pixels that overlap across the screen, drawn as their rectangles and then through the outlines that their atlas traced, whose GPU time on a real device shows the fill that the transparent corners cost.
- A thousand circles, rounded panels and lines.
- 400 circles under a bar, a card and a sheet of glass, and the same circles without the glass, and then one glass over the whole screen, with and without a rim and a refraction along its edge.
- 200 kept paths of curves, arcs and a hole, each filled by the even-odd rule and stroked with round joins, and then one wave of 16 curves whose commands change every frame.
- 200 labels that stay the same, and 200 labels whose numbers change every frame.
- Text that draws a new character every frame, and a page of 500 new characters of many strokes every frame, as a page of Chinese opens.
- 20 rich text blocks with a wave effect.
- A screen of 40 interface components.

For each scene it prints the CPU time of a frame, the time of the GPU on a real device, the draw calls, instances and uploaded kilobytes of the last frame, and the allocations of the frame thread per frame. It counts them by replacing the allocation functions of the program. These are the numbers of an Apple M5 Pro in Release:

| Scene | Frame ms | Draw calls | Instances | Uploaded KB | Allocations | Allocated KB |
| --- | --- | --- | --- | --- | --- | --- |
| 10,000 sprites in runs of 4 textures | 0.275 | 4 | 10,000 | 468.8 | 0 | 0 |
| 10,000 sprites alternating 4 textures | 0.438 | 10,000 | 10,000 | 468.8 | 0 | 0 |
| 10,000 sprites alternating 4 frames of a runtime atlas | 0.289 | 1 | 10,000 | 468.8 | 0 | 0 |
| 3,000 circles, panels and lines | 0.133 | 2,000 | 3,000 | 140.6 | 0 | 0 |
| 400 circles without glass | 0.027 | 1 | 400 | 18.8 | 0 | 0 |
| 400 circles under 3 glass surfaces | 0.029 | 29 | 400 | 18.9 | 0 | 0 |
| 200 kept paths, filled and stroked | 1.765 | 1 | 0 | 4,670.0 | 0 | 0 |
| 1 path that changes every frame | 0.252 | 1 | 0 | 97.9 | 344.6 | 43.89 |
| 200 labels that stay | 0.074 | 1 | 4,892 | 229.3 | 0 | 0 |
| 200 labels that change every frame | 0.741 | 1 | 4,090 | 191.7 | 7,000 | 3,204 |
| 20 rich text blocks with a wave | 0.032 | 1 | 1,440 | 67.5 | 0 | 0 |
| A screen of 40 interface components | 0.026 | 48 | 514 | 24.1 | 0 | 0 |

Labels that stay find their layouts in the cache of their font, so they cost what their glyph quads cost. Text that changes every frame lays out again in the storage of the layouts that its font gives up, which costs the shaping of its glyphs. So a readout of numbers is cheapest when it changes a few times per second, as the compact debug statistics do. Alternating textures turns every sprite into a draw call, while the same sprites cut from one atlas that `animation2d::AtlasBuilder2D` packs at run time draw in one. Kept paths allocate nothing and draw in one call, and their cost is the vertices of their curves, which every frame copies into the streaming buffer through their transforms. The path and glass rows were measured while other builds loaded the machine. A path whose commands change every frame tessellates every frame into the storage of the build it replaces, and its fill skips the polygon booleans while its outlines neither cross nor touch. Alternating circles and panels with lines splits the batches of the shape program, as the [performance guidance](#performance-guidance) explains. Each glass adds the passes over its region, which are the 28 draw calls more of the glass row, and a few microseconds of the frame thread, and its cost on the GPU is in the [effects guide](../graphics/effects.md#cost-and-budget). The suite also packs 400 images of 8 to 72 pixels a side into one linear atlas, trimmed, padded, extruded and bled, and reports the average of 30 packings after five that warm it up, since a single packing of a few milliseconds takes on the speed that the rows before left the processor at. One packing takes 6.3 ms on one worker and gives an atlas of 1024 by 685 pixels.

## Draw lists

A draw list is a command buffer of 2D draws, `graphics2d::DrawList2D`, which records shapes, glass, boxes, polygons, lines, paths, texts, rich texts, nine-slices and images, with the clips, fades and filters around them, and which `Renderer2D::drawList` replays into the open canvas in one call. A list records once and replays every frame until what it draws changes, and clearing it keeps its storage and the storage inside each command, so a list that records the same draws again allocates nothing. The storage keeps the textures too, so a list that nothing draws any more lets go of them with `releaseTextures`. The replay draws inside the transforms, tints and clips that the canvas has open, so one list draws in many places. An image that shows the texture of a render target blends its premultiplied colors by itself, so its tint stays a straight color. A list may hold marks, which the renderer skips and its owner reads to replay the list in parts with the range form of `drawList`, as the UI does to draw the children of a node between what the node paints under them and over them. A clip, a fade or a filter that one part pushes may pop in a later part. The UI records what each node paints into such a list and replays it through this entry, so a UI frame and the same draws made one by one draw the same frame. A polygon and a line of a list keep their triangles between frames, as a [path](#paths) does, and work them out again only once their points change, so the area of a chart with a thousand values costs little while it rests.

```cpp
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"

void recordBadge(haylen::graphics2d::DrawList2D& list) {
    list.clear();
    haylen::graphics2d::DrawList2D::Shape& circle = list.add<haylen::graphics2d::DrawList2D::Shape>();
    circle.shape = {.bounds = {0.0F, 0.0F, 32.0F, 32.0F}, .radii = {16.0F, 16.0F, 16.0F, 16.0F}, .color = haylen::math::Color::white()};
}

void drawBadges(haylen::graphics2d::Renderer2D& renderer, const haylen::graphics2d::DrawList2D& badge) {
    renderer.beginScreen();
    for (int index = 0; index < 4; ++index) {
        renderer.pushTransform(haylen::math::Transform2D::translation({40.0F * static_cast<float>(index), 0.0F}));
        renderer.drawList(badge);
        renderer.popTransform();
    }
}
```

A list that draws among the sprites of a canvas that sorts, such as a character made of many images, takes a draw order: `drawList(list, order)` gives every draw of the list the layer, the depth, the visibility and the light of the order, while each draw keeps its own blend, material and normal map. The list stands as one thing. Its draws keep the order that it recorded, and a canvas that sorts by y sorts the whole list by the origin of the open transforms, moved by `sortOffset`, wherever its images lie.

```cpp
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"

// Draws a character whose feet stand at the origin of its list, behind what stands lower on the screen.
void drawCharacter(haylen::graphics2d::Renderer2D& renderer, const haylen::graphics2d::DrawList2D& character, haylen::math::Vec2 feet) {
    renderer.pushTransform(haylen::math::Transform2D::translation(feet));
    renderer.drawList(character, {.layer = 1, .lightMask = 3});
    renderer.popTransform();
}
```

### Draw lists of plugins of any language

Plugins of every language that calls C record and draw lists through the services `haylen.graphics2d.DrawLists2D` and `haylen.graphics2d.Canvases2D` of the plugin contract. `DrawLists2D` makes a list under an owner and records shapes, glass, boxes with their borders and shadows, polygons, lines, paths, texts, textures and meshes into it, with the clips, fades and filters around them, and `Canvases2D` begins a canvas of the screen, of a world or of a render target and draws a list into the canvas that is open in one call, such as in a hook of the stage `haylen.stage.render`. A text lays out once as the list records it, in a family of the font library such as `default` or one that the app added. The function `measureText` returns the size that a text takes, so a plugin places what stands around it. A list draws only once every clip, fade and filter it pushed is popped, and a list whose owner ends is gone. The service `haylen.graphics2d.PolygonShapes2D` makes the [rounded polygons and the morphs](#rounded-polygons-and-morphs) of plugins, whose handles the shapes and boxes of a list take in `polygon`, and a morph shows its newest progress each time a list draws, so a plugin that moves it records nothing again. Scripts draw through the canvases and the functions of `haylen.graphics2d` instead.

```cpp
#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/graphics/DrawLists2DClient.hpp"

using haylen::graphics2d::Canvases2DClient;
using haylen::graphics2d::DrawLists2DClient;

HaylenHandle recordBadge(const DrawLists2DClient& lists, HaylenOwner owner) {
    const HaylenHandle badge = lists.create(owner, {.capacity = 2});
    lists.addShape(badge, {.kind = DrawLists2DClient::ShapeKind::Ellipse, .bounds = {0.0F, 0.0F, 32.0F, 32.0F}, .sweep = 6.2831853F, .color = haylen::math::Color::white()});
    lists.addText(badge, "7", {.family = "default", .size = 20.0F, .color = haylen::math::Color::black(), .position = {10.0F, 4.0F}});
    return badge;
}

void drawBadge(const Canvases2DClient& canvases, HaylenHandle badge) {
    canvases.beginScreen({.order = 10});
    canvases.draw(badge);
}
```

A list also draws the textures that a plugin makes with [`haylen.graphics.Textures`](../reference/contract.md). The function `addImage` stretches a texture over a rectangle, and `addMesh` draws triangles of a texture, or of plain colors for the texture 0. The list keeps the texture, so a change of its pixels shows without recording the list again. The function `beginTarget` of `Canvases2D` begins a canvas in the pixels of a render target of `haylen.graphics.RenderTargets`, and `beginTargetWorld` shows a world there through a camera. The target starts transparent, or in the color `clear` of the canvas. The functions `getInstance` of both services hand a texture or a target to a script, which draws it or shows it in a GUI like its own.

```cpp
#include <cstdint>

#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/graphics/DrawLists2DClient.hpp"

using haylen::graphics2d::Canvases2DClient;
using haylen::graphics2d::DrawLists2DClient;

// Records a map of 256 by 256 pixels with the arrow of the player over it.
HaylenHandle recordMap(const DrawLists2DClient& lists, HaylenHandle map, HaylenOwner owner) {
    static constexpr HaylenVec2 kArrow[] = {{128.0F, 116.0F}, {136.0F, 138.0F}, {120.0F, 138.0F}};
    static constexpr std::uint32_t kTriangle[] = {0, 1, 2};
    const HaylenHandle list = lists.create(owner, {.capacity = 2});
    lists.addImage(list, map, {.area = {0.0F, 0.0F, 256.0F, 256.0F}, .tint = haylen::math::Color::white()});
    lists.addMesh(list, 0, {.points = kArrow, .indices = kTriangle, .tint = {1.0F, 0.8F, 0.2F, 1.0F}});
    return list;
}

void drawMap(const Canvases2DClient& canvases, HaylenHandle screen, HaylenHandle list) {
    canvases.beginTarget(screen, {});
    canvases.draw(list);
}
```

#### Lists among the sprites of an app

The function `draw` replays a list in the order it recorded, in the layer 0. The function `drawPlaced` draws it as one thing among what else the canvas draws, at a `Placement` that starts from `getDefaultPlacement`: its position, rotation, scale and tint, and an order with the layer, the depth, the bits of visibility and the light of the list. So a plugin records a character once and draws it every frame where it stands, in one call. A canvas that sorts by y sorts the list by its position, moved by `sortOffset`, so record a character with its feet at the origin. An image and a mesh of a list take a `normalMap`, which the lights of a lit canvas read.

```cpp
#include "haylen/2d/graphics/Canvases2DClient.hpp"

using haylen::graphics2d::Canvases2DClient;

void drawCharacter(const Canvases2DClient& canvases, HaylenHandle character, haylen::math::Vec2 feet) {
    Canvases2DClient::Placement placement = canvases.getDefaultPlacement();
    placement.position = feet;
    placement.order.layer = 1;
    placement.order.specular = 0.4F;
    canvases.drawPlaced(character, placement);
}
```

#### Effects of the screen from plugins

The material of the shape that `addGlass` records shades the glass, and its shader reads what lies behind through `haylen_backdrop`, as [an effect on a glass](../graphics/effects.md#an-effect-on-a-glass) describes. A glass over the whole screen, in a canvas with a higher order than those of the app, is an effect of the screen, such as an old television, a heat haze or a filter for color blindness.

```cpp
#include <cstddef>
#include <span>

#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/2d/graphics/Materials2DClient.hpp"

using haylen::graphics2d::Canvases2DClient;
using haylen::graphics2d::DrawLists2DClient;
using haylen::graphics2d::Materials2DClient;

// Records the haze once from the package that the shader compiler wrote for the plugin.
HaylenHandle recordHaze(const Materials2DClient& materials, const DrawLists2DClient& lists, std::span<const std::byte> shader, haylen::math::Rect2D screen, HaylenOwner owner) {
    const HaylenHandle haze = materials.create(owner, {.shader = shader});
    const HaylenHandle list = lists.create(owner, {.capacity = 1});
    lists.addGlass(list, {.bounds = screen, .sweep = 6.2831853F, .color = haylen::math::Color::white(), .material = haze}, {.saturation = 1.0F, .brightness = 1.0F, .refraction = 12.0F});
    return list;
}

void drawHaze(const Canvases2DClient& canvases, HaylenHandle haze) {
    canvases.beginScreen({.order = 1000});
    canvases.draw(haze);
}
```

#### Paths of plugins

The service `haylen.graphics2d.Paths2D` keeps the [paths](#paths) of plugins, such as a logo, a speech bubble or a route on a map. The function `create` makes one from its commands in one call: the list of moves, lines, quadratic and cubic curves, arcs and closes, the points that they take one after the other, and the arcs. A list then fills it with `addPathFill` and strokes it with `addPathStroke`, by its handle, each at a position with a rotation and a scale, so one path draws in many places. The options are those of `path:fill` and `path:stroke` of Lua: the color, the fill rule, a texture such as a gradient, the width, the joins, the caps and the dashes.

The path belongs to its owner and ends with it, or once `release` lets go of it, while a list that recorded it goes on drawing it. It keeps its triangles between draws, so a frame builds them only for a path that changed, a new size of a pixel or a new look. The function `setCommands` replaces the outlines, which every list that holds the path shows from its next draw without recording again. The function `trace` adds the outline of a [rounded polygon or a morph](#rounded-polygons-and-morphs), `getBounds` tells the rectangle around the path, and `readOutlines` writes its outlines as lines, such as for the bodies of a physics world.

```cpp
#include <cstdint>

#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/2d/graphics/Paths2DClient.hpp"

using haylen::graphics2d::DrawLists2DClient;
using haylen::graphics2d::Paths2DClient;

// Records a leaf of two curves with a round hole and a dashed line around both.
HaylenHandle recordLeaf(const Paths2DClient& paths, const DrawLists2DClient& lists, HaylenOwner owner) {
    static constexpr std::uint32_t kVerbs[] = {HAYLEN_GRAPHICS2D_PATHS2D_VERB_MOVE, HAYLEN_GRAPHICS2D_PATHS2D_VERB_QUADRATIC, HAYLEN_GRAPHICS2D_PATHS2D_VERB_QUADRATIC, HAYLEN_GRAPHICS2D_PATHS2D_VERB_CLOSE, HAYLEN_GRAPHICS2D_PATHS2D_VERB_ARC, HAYLEN_GRAPHICS2D_PATHS2D_VERB_CLOSE};
    static constexpr HaylenVec2 kPoints[] = {{0.0F, 60.0F}, {60.0F, -20.0F}, {120.0F, 60.0F}, {60.0F, 140.0F}, {0.0F, 60.0F}};
    static constexpr float kDashes[] = {8.0F, 4.0F};
    const HaylenGraphics2DPaths2DArc hole[] = {Paths2DClient::Arc::toC({.center = {60.0F, 60.0F}, .radius = 12.0F, .sweep = 6.2831853F})};
    const HaylenHandle leaf = paths.create(owner, {.verbs = kVerbs, .points = kPoints, .arcs = hole});
    const HaylenHandle list = lists.create(owner, {.capacity = 2});
    lists.addPathFill(list, leaf, {.color = {0.3F, 0.7F, 0.4F, 1.0F}, .fillRule = DrawLists2DClient::FillRule::EvenOdd, .position = {40.0F, 40.0F}, .scale = {1.0F, 1.0F}});
    lists.addPathStroke(list, leaf, {.width = 3.0F, .color = haylen::math::Color::white(), .join = DrawLists2DClient::Join::Round, .dashes = kDashes, .position = {40.0F, 40.0F}, .scale = {1.0F, 1.0F}});
    return list;
}
```

A plugin shades its draws with shaders of its own through the service `haylen.graphics2d.Materials2D`. The function `create` makes a [material](#custom-shaders) from the bytes of a `.shader` package, which the tooling compiles from the source in the content of the plugin, `set` and `setTexture` fill its uniforms and textures by name, and the shapes, images and meshes of a list take its handle in `material`. A draw takes the values that the material has when the list draws, so a plugin that moves a value every frame records nothing again.

```cpp
#include <array>
#include <cstdint>

#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/2d/graphics/Materials2DClient.hpp"
#include "haylen/io/FilesClient.hpp"
#include "varn/dataview/DataView.h"

using haylen::graphics2d::DrawLists2DClient;
using haylen::graphics2d::Materials2DClient;

// Reads the shader from the content of the plugin and makes its material.
HaylenHandle makeFlames(const haylen::io::FilesClient& files, const Materials2DClient& materials, HaylenOwner owner) {
    const haylen::io::PackageReaderClient reader = files.open("@studio-effects/shaders/flames.shader");
    const varn::dataview::DataView bytes = varn::dataview::DataView::allocate(reader.getSize());
    static_cast<void>(reader.read(0, bytes.handle()));
    reader.release();
    return materials.create(owner, {.shader = {bytes.data(), bytes.size()}});
}

void recordFlames(const DrawLists2DClient& lists, HaylenHandle list, HaylenHandle flames) {
    lists.addShape(list, {.bounds = {0.0F, 0.0F, 200.0F, 120.0F}, .sweep = 6.2831853F, .color = haylen::math::Color::white(), .material = flames});
}

void moveFlames(const Materials2DClient& materials, HaylenHandle flames, float time) {
    const std::array<float, 1> value{time};
    materials.set(flames, "time", value);
}
```

## The shaders of the engine

The shaders of 2D live in `engine/shaders/2d`, next to `engine/shaders/3d` of 3D, while the filter program of `engine/shaders/filter.glsl`, which copies, shrinks and blurs images in a variant for each, for bloom and blur and for the composition of the frame, which every renderer shares, stays in `engine/shaders`. They are written in the [Haylen shader language](../graphics/shaders.md#the-haylen-shader-language) and compiled by the Haylen shader compiler `haylen-shaderc` when the engine builds. A build keeps only the code of the shader languages of its own graphics APIs. Each source holds the programs of one kind of draw:

| Source | Programs |
| --- | --- |
| `sprite.glsl` | The sprite program with its small programs `sprite_direct` and `sprite_solid`, and the batch programs `sprite_batch2`, `sprite_batch4` and `sprite_batch8` for batches of up to 2, 4 and 8 textures. |
| `text.glsl` | The text program, its variant `text_plain` for glyphs without an outline, a synthetic bold or softness and its small program `text_plain_direct`. |
| `mesh.glsl` | The mesh program for meshes, polygons and strokes, with its small programs `mesh_direct` and `mesh_solid`. |
| `shape.glsl` | The program of [shapes](#shapes-and-smooth-edges), with its small programs `shape_direct` and `shape_solid`. |
| `box.glsl` | The program of [boxes](#boxes) and of their shadows, in a variant for each mix of the features a box shows. |
| `recolor.glsl` | The program that [recolors sprites by parts](#recoloring-by-parts). |
| `effect.glsl` | The program of [sprite effects](#sprite-effects). |
| `blend.glsl` | The image blend patterns of scene transitions, groups and masks. |
| `backdrop.glsl` | The program that draws the image of a group whose blend mixes with what lies below it. |
| `glass.glsl` | The program of [glass](../graphics/effects.md#glass), which shades a shape with the image behind it. |
| `progressive.glsl` | The two programs of [progressive blurs](../graphics/effects.md#progressive-blur), one whose radius follows a line or a distance and one whose radius follows an image. |
| `metaball.glsl` | The surface of metaballs. |
| `light.glsl` | The light pass. |
| `field.glsl` | The program that draws [distance fields](#distance-fields), in a variant with the shadows of a light and one without. |
| `composite.glsl` | The lighting and post-processing composite, in a variant for each set of steps. |
| `particles2d.glsl` | The compute programs of the [GPU simulation of particles](particles.md#gpu-simulation), which move, spawn and draw the particles of an emitter on the GPU. |

A modest phone fills its screen with these programs at a cost that matters, so the fragment stage of each draw does only the work that the draw needs. Most of what fills a screen is a texture or a plain color outside every fade, so sprites, meshes and shapes have two small programs for them, picked for each draw call after the draws are merged, so they never split a batch. The programs `sprite_direct`, `mesh_direct` and `shape_direct` read a texture once and tint it, and the programs `sprite_solid`, `mesh_solid` and `shape_solid` draw the white texture without reading it, where `shape_solid` draws rectangles and circles and an ellipse of two radii takes `shape_direct`. Plain glyphs outside every fade have a small program too, `text_plain_direct`. The vertex stage of a small program finds the whole color of the draw once, from its color, its flash, its tint and the kind of its blend, so a pixel only multiplies it with its texel or its coverage. Shapes and glyphs take that color multiplied by its alpha, and their pipelines blend it as it is, so no pixel divides by an alpha that the blend multiplies in again. A shape or a glyph with the blend `opaque`, a picture or a mesh with `multiply` or `screen`, and a textured shape with `premultiplied` take the program with every step, since their colors change with the alpha of each pixel. The other draws, inside a fade, with the filter `pixelArt` or in the scene pass of a lit canvas with four targets, take the programs with every step. The renderer hands every one of those draws the form of its texture and the count of the edges of its fade. A draw of the white texture, such as a rectangle, a line or a shape without a texture, skips its lookups, since every texel is 1. A texture of a single level, such as the atlas of text, a vector image, a render target or a texture without mipmaps, is read without the slopes that pick a level, and a glyph finds the texels of its source once for the five lookups of its distance field, each of which the GPU blends from four texels. A draw outside every fade skips the fade, and so does a sprite, a shape, a box or a text that no edge of a fade reaches, such as the content in the middle of an area that scrolls. A fade of four edges or fewer reads only the first four. A shape measures its coverage once for each pixel, a circle measures it from its center, and shapes never take the flash of sprites. The pixels in the core of a shape or a box, past its border, its corners and the fade of its edge, skip the distance to the edge, so a large panel costs little more than a rectangle. Colors, coverages and light take the medium precision that such a GPU computes twice as fast, while points, texture coordinates and distances keep the full one. It stands on locals, results and outputs and never on a parameter of a function, which the Vulkan driver of the Adreno 610 refuses, as the [driver issues](../graphics/rhi.md#driver-issues) describe. The vertex stage hands the fragment stage at most 15 locations, the most that every GPU links, so each kind of draw hands over only the values that differ between its instances. The values that hold across the quad of an instance, such as its color, its flash and the radii of a shape, reach the fragment stage flat, without the work of interpolating them. A modest GPU reads the textures that a branch on a uniform guards even where the branch does not run, so a step that reads textures and that many draws skip compiles into a variant of its own, such as the lighting and the effects of the composite, the shrink and the blur of the filter program and the lights with shadows. The [performance guidance](#performance-guidance) lists what a layer of each kind costs.

The programs that draw into lit canvases compile a second time with `HAYLEN_LIT` for the four targets, and a third time with `HAYLEN_LIT HAYLEN_LIT_COLORS` for the scene and the emission alone, so a program writes exactly the targets of its pass. The box program adds sixteen variants of boxes and two of shadows, each also for both kinds of lit pass. Every program shares the shader library in `engine/shaders/include/haylen`, which the custom shaders of apps include too, as the [shader guide](../graphics/shaders.md#the-shader-library) explains. The renderer makes each program the first time a draw needs it. Some graphics APIs compile a program when the program is made, such as Metal. On those, the GPU device starts compiling every source on its queue of preparations when the renderer starts, as [shader load time](../graphics/shaders.md#load-time) explains.

## Using the renderer from C++

C++ apps and plugins reach the same renderer through `engine.getService<haylen::graphics2d::Renderer2D>()`. This scene bakes a row of ground tiles once, draws it in a lit world canvas with a light, and draws a label in a screen canvas:

```cpp
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/2d/graphics/StaticSpriteBatch2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/text/FontLibrary.hpp"

class NightScene final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
        haylen::graphics2d::SpriteBatch2D row(engine.getGraphics().getWhiteTexture());
        for (int column = 0; column < 64; ++column) {
            row.add({.position = {static_cast<float>(column) * 32.0F, 0.0F}, .size = {30.0F, 30.0F}, .pivot = {0.0F, 0.0F}, .color = haylen::math::Color::fromHex(0xFF3A7D44U)});
        }
        ground = row.bake(engine.getService<haylen::graphics2d::Renderer2D>());
    }

    void render(haylen::core::Engine& engine) override {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera, {.sort = haylen::graphics2d::Renderer2D::SortMode::Depth, .ambientLight = haylen::math::Color::fromHex(0xFF303050U)});
        renderer.drawStatic(ground);
        renderer.drawLight({.position = {400.0F, 16.0F}, .radius = 240.0F, .color = haylen::math::Color::fromHex(0xFFFFB060U)});
    }

    void ui(haylen::core::Engine& engine) override {
        engine.getService<haylen::graphics2d::Renderer2D>().beginScreen();
        engine.getService<haylen::graphics2d::Renderer2D>().drawText(*engine.getService<haylen::text::FontLibrary>().getDefaultFont(), "Night 3", {48.0F, 48.0F}, {.size = 48.0F});
    }

  private:
    haylen::graphics2d::Camera2D camera;
    haylen::graphics2d::StaticSpriteBatch2D ground;
};
```

The call `engine.getService<haylen::core::SceneManager>().push(std::make_shared<NightScene>())` shows it. The [embedding guide](../tools/embedding.md) explains how a C++ app is built.
