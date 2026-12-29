# 📖 `haylen.graphics2d`

The module `haylen.graphics2d` draws everything a 2D app shows: sprites, sprite batches, shapes, lines, paths, meshes, text, rich text, nine-slices, vector images, metaballs, distance fields, lights and occluders, into world, screen and offscreen canvases. It also has cameras, parallax layers, groups, masks, captures and the materials that shade draws with custom shaders. Draw inside the `render` and `ui` hooks of a scene, and make cameras, sprites, batches and materials anywhere. Textures, render targets, fonts and shaders come from [`haylen.graphics`](graphics.md), and lights and occluders from [`haylen.lighting2d`](lighting2d.md). The [rendering guide](../graphics/rendering.md) explains canvases, batching and every effect, and the [text guide](../graphics/text.md) explains text and markup.

```lua
local graphics2d = require('haylen.graphics2d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes or does.

| Function | Returns | Section |
| --- | --- | --- |
| [`graphics2d.beginWorld(camera, options)`](#graphics2dbeginworldcamera-options) | Nothing | [Canvases](#canvases) |
| [`graphics2d.beginScreen(options)`](#graphics2dbeginscreenoptions) | Nothing | [Canvases](#canvases) |
| [`graphics2d.beginTarget(target, camera, options)`](#graphics2dbegintargettarget-camera-options) | Nothing | [Canvases](#canvases) |
| [`graphics2d.canvasBounds()`](#graphics2dcanvasbounds) | The area that the open canvas shows | [Canvases](#canvases) |
| [`graphics2d.drawBounds()`](#graphics2ddrawbounds) | The area that the next draw may show | [Canvases](#canvases) |
| [`graphics2d.canvasUnitSize()`](#graphics2dcanvasunitsize) | The length of a unit of the destination | [Canvases](#canvases) |
| [`graphics2d.canvasLit()`](#graphics2dcanvaslit) | Whether the open canvas is lit | [Canvases](#canvases) |
| [`graphics2d.canvasKind()`](#graphics2dcanvaskind) | The kind of the open canvas | [Canvases](#canvases) |
| [`graphics2d.canvasOptions()`](#graphics2dcanvasoptions) | The options the open canvas began with | [Canvases](#canvases) |
| [`graphics2d.pushTransform(transform)`](#graphics2dpushtransformtransform) | Nothing | [Canvases](#canvases) |
| [`graphics2d.popTransform()`](#graphics2dpoptransform) | Nothing | [Canvases](#canvases) |
| [`graphics2d.pushTint(color)`](#graphics2dpushtintcolor) | Nothing | [Canvases](#canvases) |
| [`graphics2d.popTint()`](#graphics2dpoptint) | Nothing | [Canvases](#canvases) |
| [`graphics2d.pushClip(rect, radius)`](#graphics2dpushcliprect-radius) | Nothing | [Canvases](#canvases) |
| [`graphics2d.popClip()`](#graphics2dpopclip) | Nothing | [Canvases](#canvases) |
| [`graphics2d.pushFade(rect, options)`](#graphics2dpushfaderect-options) | Nothing | [Canvases](#canvases) |
| [`graphics2d.popFade()`](#graphics2dpopfade) | Nothing | [Canvases](#canvases) |
| [`graphics2d.pushLayerOffset(offset)`](#graphics2dpushlayeroffsetoffset) | Nothing | [Canvases](#canvases) |
| [`graphics2d.popLayerOffset()`](#graphics2dpoplayeroffset) | Nothing | [Canvases](#canvases) |
| [`graphics2d.newCamera()`](#graphics2dnewcamera) | A camera | [Camera](#camera2d) |
| [`graphics2d.blendCameras(from, to, amount)`](#graphics2dblendcamerasfrom-to-amount) | A camera between two views | [Camera](#camera2d) |
| [`graphics2d.newCameraRig(kind, camera, options)`](#graphics2dnewcamerarigkind-camera-options) | A camera rig | [CameraRig2D](#camerarig2d) |
| [`graphics2d.newPixelCanvas(width, height, options)`](#graphics2dnewpixelcanvaswidth-height-options) | A pixel canvas | [PixelCanvas](#pixelcanvas2d) |
| [`graphics2d.newParallax(texture, properties)`](#graphics2dnewparallaxtexture-properties) | A parallax layer | [Parallax](#parallax2d) |
| [`graphics2d.draw(texture, x, y, options)`](#graphics2ddrawtexture-x-y-options) | Nothing | [Sprite](#sprite2d) |
| [`graphics2d.newSprite(texture, properties)`](#graphics2dnewspritetexture-properties) | A sprite | [Sprite](#sprite2d) |
| [`graphics2d.newSpriteBatch(texture)`](#graphics2dnewspritebatchtexture) | A sprite batch | [SpriteBatch](#spritebatch2d) |
| [`graphics2d.drawBatch(texture, sprites, order)`](#graphics2ddrawbatchtexture-sprites-order) | Nothing | [SpriteBatch](#spritebatch2d) |
| [`graphics2d.drawBatch(texture, buffer, layout, order)`](#graphics2ddrawbatchtexture-buffer-layout-order) | Nothing | [SpriteBatch](#spritebatch2d) |
| [`graphics2d.drawStatic(batch, x, y, order)`](#graphics2ddrawstaticbatch-x-y-order) | Nothing | [StaticSpriteBatch](#staticspritebatch2d) |
| [`graphics2d.newTileLayer(textures, options)`](#graphics2dnewtilelayertextures-options) | A tile layer | [TileLayer](#tilelayer2d) |
| [`graphics2d.newTileMapRenderer(map)`](#graphics2dnewtilemaprenderermap) | A renderer of a Tiled map | [TileMapRenderer2D](#tilemaprenderer2d) |
| [`graphics2d.drawRect(rect, color, order)`](#graphics2ddrawrectrect-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawRectOutline(rect, thickness, color, order)`](#graphics2ddrawrectoutlinerect-thickness-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawLine(x1, y1, x2, y2, thickness, color, order)`](#graphics2ddrawlinex1-y1-x2-y2-thickness-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawCircle(x, y, radius, color, order)`](#graphics2ddrawcirclex-y-radius-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawEllipse(x, y, radiusX, radiusY, color, order)`](#graphics2ddrawellipsex-y-radiusx-radiusy-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawPoints(points, options)`](#graphics2ddrawpointspoints-options) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawRing(x, y, radius, thickness, color, order)`](#graphics2ddrawringx-y-radius-thickness-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawArc(x, y, radius, thickness, startAngle, endAngle, color, order)`](#graphics2ddrawarcx-y-radius-thickness-startangle-endangle-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawShape(rect, options)`](#graphics2ddrawshaperect-options) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawBox(rect, options)`](#graphics2ddrawboxrect-options) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawGlass(rect, options)`](#graphics2ddrawglassrect-options) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawPolygon(points, color, order)`](#graphics2ddrawpolygonpoints-color-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawPolyline(points, thickness, color, closed, order)`](#graphics2ddrawpolylinepoints-thickness-color-closed-order) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawStroke(points, options)`](#graphics2ddrawstrokepoints-options) | Nothing | [Shapes and lines](#shapes-and-lines) |
| [`graphics2d.drawMesh(texture, vertices, indices, order)`](#graphics2ddrawmeshtexture-vertices-indices-order) | Nothing | [Mesh](#mesh2d) |
| [`graphics2d.newMesh(texture, vertices, indices)`](#graphics2dnewmeshtexture-vertices-indices) | A mesh | [Mesh](#mesh2d) |
| [`graphics2d.newGridMesh(texture, columns, rows, options)`](#graphics2dnewgridmeshtexture-columns-rows-options) | A mesh of a grid of cells | [Mesh](#mesh2d) |
| [`graphics2d.newPath()`](#graphics2dnewpath) | An empty path | [Path](#path2d) |
| [`graphics2d.newPolygon(options)`](#graphics2dnewpolygonoptions) | The shape of a rounded polygon | [PolygonShape2D](#polygonshape2d) |
| [`graphics2d.newMorph(start, finish)`](#graphics2dnewmorphstart-finish) | The shape of a morph between two polygons | [PolygonShape2D](#polygonshape2d) |
| [`graphics2d.drawText(font, text, x, y, style)`](#graphics2ddrawtextfont-text-x-y-style) | Nothing | [Text](#text) |
| [`graphics2d.drawText(layout, x, y, style)`](#graphics2ddrawtextlayout-x-y-style) | Nothing | [Text](#text) |
| [`graphics2d.measureText(font, text, style)`](#graphics2dmeasuretextfont-text-style) | The width and height of a text block | [Text](#text) |
| [`graphics2d.defaultFont()`](#graphics2ddefaultfont) | The default font of the engine | [Text](#text) |
| [`graphics2d.newTextPath(source, options)`](#graphics2dnewtextpathsource-options) | A line that text follows | [TextPath2D](#textpath2d) |
| [`graphics2d.drawTextOnPath(font, text, path, style)`](#graphics2ddrawtextonpathfont-text-path-style) | Nothing | [TextPath2D](#textpath2d) |
| [`graphics2d.drawTextOnPath(layout, path, style)`](#graphics2ddrawtextonpathlayout-path-style) | Nothing | [TextPath2D](#textpath2d) |
| [`graphics2d.drawRichTextOnPath(markup, path, options)`](#graphics2ddrawrichtextonpathmarkup-path-options) | Nothing | [TextPath2D](#textpath2d) |
| [`graphics2d.escapeRichText(text)`](#graphics2descaperichtexttext) | The markup that shows a text as it is | [RichText](#richtext) |
| [`graphics2d.newRichText(markup, options)`](#graphics2dnewrichtextmarkup-options) | A laid out rich text | [RichText](#richtext) |
| [`graphics2d.drawRichText(markup, x, y, options)`](#graphics2ddrawrichtextmarkup-x-y-options) | Nothing | [RichText](#richtext) |
| [`graphics2d.measureRichText(markup, options)`](#graphics2dmeasurerichtextmarkup-options) | The width and height of a rich text block | [RichText](#richtext) |
| [`graphics2d.addTextEffect(name, effect, options)`](#graphics2daddtexteffectname-effect-options) | A connection that removes the effect | [RichText](#richtext) |
| [`graphics2d.addTextIcon(name, texture, options)`](#graphics2daddtexticonname-texture-options) | A connection that removes the icon | [RichText](#richtext) |
| [`graphics2d.textEffectNames()`](#graphics2dtexteffectnames) | The names of the registered text effects | [RichText](#richtext) |
| [`graphics2d.newNineSlice(texture, options)`](#graphics2dnewnineslicetexture-options) | A nine-slice | [NineSlice](#nineslice2d) |
| [`graphics2d.pointer(component)`](#graphics2dpointercomponent) | The pointers over a node | [Pointer2D](#pointer2d) |
| [`graphics2d.point(tree, position, kind, options)`](#graphics2dpointtree-position-kind-options) | Whether a node takes a pointer that the app aims | [Pointer2D](#pointer2d) |
| [`graphics2d.sprite(component)`](#graphics2dspritecomponent) | A copy of the sprite of a node | [Components of nodes](#components-of-nodes) |
| [`graphics2d.setSprite(component, sprite)`](#graphics2dsetspritecomponent-sprite) | Nothing | [Components of nodes](#components-of-nodes) |
| [`graphics2d.setTexture(component, texture)`](#graphics2dsettexturecomponent-texture) | Nothing | [Components of nodes](#components-of-nodes) |
| [`graphics2d.setFont(component, font)`](#graphics2dsetfontcomponent-font) | Nothing | [Components of nodes](#components-of-nodes) |
| [`graphics2d.drawNineSlice(slice, rect, color, options)`](#graphics2ddrawninesliceslice-rect-color-options) | Nothing | [NineSlice](#nineslice2d) |
| [`graphics2d.drawVector(image, x, y, options)`](#graphics2ddrawvectorimage-x-y-options) | Nothing | [Vector images](#vector-images) |
| [`graphics2d.beginGroup(options)`](#graphics2dbegingroupoptions) | Nothing | [Groups and masks](#groups-and-masks) |
| [`graphics2d.endGroup()`](#graphics2dendgroup) | Nothing | [Groups and masks](#groups-and-masks) |
| [`graphics2d.pushMask(drawShape, options)`](#graphics2dpushmaskdrawshape-options) | Nothing | [Groups and masks](#groups-and-masks) |
| [`graphics2d.popMask()`](#graphics2dpopmask) | Nothing | [Groups and masks](#groups-and-masks) |
| [`graphics2d.drawImageBlend(from, to, rect, options)`](#graphics2ddrawimageblendfrom-to-rect-options) | Nothing | [Image blends](#image-blends) |
| [`graphics2d.drawMetaballs(points, radius, options)`](#graphics2ddrawmetaballspoints-radius-options) | Nothing | [Metaballs](#metaballs) |
| [`graphics2d.newDistanceField(options)`](#graphics2dnewdistancefieldoptions) | A distance field | [DistanceField2D](#distancefield2d) |
| [`graphics2d.drawDistanceField(field, options)`](#graphics2ddrawdistancefieldfield-options) | Nothing | [DistanceField2D](#distancefield2d) |
| [`graphics2d.drawLight(light)`](#graphics2ddrawlightlight) | Nothing | [Lights](#lights) |
| [`graphics2d.drawOccluder(occluder)`](#graphics2ddrawoccluderoccluder) | Nothing | [Lights](#lights) |
| [`graphics2d.lightTexture()`](#graphics2dlighttexture) | The radial falloff texture of lights | [Lights](#lights) |
| [`graphics2d.hdrLighting()`](#graphics2dhdrlighting) | Whether light maps hold light in floating point | [Lights](#lights) |
| [`graphics2d.drawSpriteBuffer(texture, buffers, order)`](#graphics2ddrawspritebuffertexture-buffers-order) | Nothing | [Buffers that the GPU writes](#buffers-that-the-gpu-writes) |
| [`graphics2d.drawMeshBuffer(texture, buffers, order)`](#graphics2ddrawmeshbuffertexture-buffers-order) | Nothing | [Buffers that the GPU writes](#buffers-that-the-gpu-writes) |
| [`graphics2d.drawLightBuffer(buffers)`](#graphics2ddrawlightbufferbuffers) | Nothing | [Buffers that the GPU writes](#buffers-that-the-gpu-writes) |
| [`graphics2d.packSprite(texture, sprite)`](#graphics2dpackspritetexture-sprite) | The bytes of the record of a sprite | [Buffers that the GPU writes](#buffers-that-the-gpu-writes) |
| [`graphics2d.packMeshVertex(vertex)`](#graphics2dpackmeshvertexvertex) | The bytes of a vertex of a mesh | [Buffers that the GPU writes](#buffers-that-the-gpu-writes) |
| [`graphics2d.packLight(light)`](#graphics2dpacklightlight) | The bytes of the record of a light | [Buffers that the GPU writes](#buffers-that-the-gpu-writes) |
| [`graphics2d.pixelSize()`](#graphics2dpixelsize) | The length of a pixel of the destination | [Buffers that the GPU writes](#buffers-that-the-gpu-writes) |
| [`graphics2d.newMaterial(shader, uniforms)`](#graphics2dnewmaterialshader-uniforms) | A material | [Material](#material2d) |
| [`graphics2d.setDebugView(name)`](#graphics2dsetdebugviewname) | Nothing | [Statistics and inspection](#statistics-and-inspection) |
| [`graphics2d.debugView()`](#graphics2ddebugview) | A string | [Statistics and inspection](#statistics-and-inspection) |
| [`graphics2d.stats()`](#graphics2dstats) | The counters of the renderer | [Statistics and inspection](#statistics-and-inspection) |
| [`graphics2d.drawn()`](#graphics2ddrawn) | The quads and text blocks of the open canvas | [Statistics and inspection](#statistics-and-inspection) |
| [`graphics2d.addCanvasOverlay(fn, options)`](#graphics2daddcanvasoverlayfn-options) | A connection | [Statistics and inspection](#statistics-and-inspection) |
| [`graphics2d.addDebugDrawer(name, fn, options)`](#graphics2dadddebugdrawername-fn-options) | A connection | [Statistics and inspection](#statistics-and-inspection) |

### Values

Functions accept these forms wherever the reference names the type:

| Type | Accepted values |
| --- | --- |
| Color | A `Color` from [`haylen.math`](math.md), a `'#RRGGBB'` or `'#AARRGGBB'` string, or a table `{r, g, b, a}` or `{r = 1, g = 1, b = 1, a = 1}` with components from 0 to 1, where `a` is 1 by default. |
| Vec2 | A `Vec2` from [`haylen.math`](math.md), or a table `{x, y}` or `{x = 0, y = 0}`. |
| Rect | A `Rect2D` from [`haylen.math`](math.md), or a table `{x, y, width, height}` or `{x = 0, y = 0, width = 0, height = 0}`. |

The y axis points down. Angles are in radians, and a positive rotation turns clockwise on the screen. Pivots are shares of a size, so `pivotX = 0.5, pivotY = 0.5` is the center and `0, 0` is the top-left corner.

A malformed color string raises `invalid color text, expected #RRGGBB or #AARRGGBB`. Option tables reject keys they do not know with `Unknown option "<key>".` and keys that are not strings with `Option tables only accept string keys.`. An unknown name for an enum option raises an argument error that contains `unknown value '<name>'`. An option that must be a table or a function, such as the `data` of a sprite table, the `fonts` of rich text or the `zones` of a camera rig, raises `The option "<option>" of "<function>" is invalid: <reason>.` for another value, and a sprite of the list of `graphics2d.drawBatch` that is not a table raises `The item <n> of "sprites" of "drawBatch" is invalid: table expected, got <type>.`.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({40, 40, 200, 100}, '#FF2050A0')
        graphics2d.drawRect(m.rect2d(260, 40, 200, 100), {r = 1, g = 0.5, b = 0})
        graphics2d.drawCircle(600, 90, 50, m.color(0.2, 0.8, 0.4, 1))
    end,
})
```

### Draw order

Every draw that takes an `order` table, and every options table that lists `layer`, `depth` and `blend`, places and shades the draw in its canvas with these keys. The [rendering guide](../2d/graphics.md#draw-order) explains how canvases sort them.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `layer` | integer | `0` | Higher layers draw later, on top of lower layers. |
| `depth` | number | `0` | Inside one layer, higher depths draw later when the canvas sorts by depth. Other canvases ignore it. |
| `sortOffset` | number | `0` | Moves the point that a canvas sorted by `'y'` sorts the draw by, such as from the center of a sprite down to its feet. |
| `sortId` | integer | `0` | Orders the draws that sort the same, lowest first, such as characters on one row of a canvas sorted by `'y'`. |
| `visibility` | integer | `1` | Bits of the draw. A canvas whose `visibilityMask` shares no bit with them skips the draw. |
| `blend` | string | `'alpha'` | The [blend mode](#blend-modes) of the draw. |
| `material` | Material | none | A [custom shader material](#material2d) that shades the pixels of the draw. Sprites, batches, static batches, nine-slices, rectangles, lines, shapes, meshes and text take materials. Image blends, metaballs and distance fields raise `Image blends, metaballs and distance fields do not take a material.`. |
| `partMask` | Texture | none | Recolors sprites and sprite batches by parts, as [recoloring by parts](#recoloring-by-parts) explains. Vector images and baked batches raise an error with it, and other draws ignore it. |
| `normalMap` | Texture | none | In lit canvases, the normal map of a sprite, with the layout of its texture. |
| `specular` | number | `0` | In lit canvases, the strength of the highlights of a normal-mapped sprite, scaled by the alpha of its normal map. It must be zero or more. |
| `shininess` | number | `32` | In lit canvases, how tight the highlights of a normal-mapped sprite are, from 1 to 255. |
| `emission` | number | `0` | In lit canvases, how strongly the colors of the draw glow whatever the light. It must be zero or more. |
| `lightMask` | integer | `1` | In lit canvases, bits that the item masks of lights test, from 0 to 255. |
| `unshaded` | boolean | `false` | In lit canvases, keeps the colors of the draw whatever the light. |
| `distortion` | number | `0` | Above 0, the draw bends the image of its canvas instead of drawing colors, as [distortion](#distortion) explains. |

Unlit canvases ignore the lighting keys, and [`haylen.lighting2d`](lighting2d.md) explains how lit canvases use them. A draw copies the values of its material when it is made, so a material changed between two draws shades each draw with its own values. A negative `specular` or `emission` raises `A draw needs a specular strength and an emission of zero or more.`, and a `shininess` out of range raises `A draw shininess must be from 1 to 255.`.

The `sort` option of a canvas chooses how the draws of one layer are ordered:

- The value `'layer'` keeps the order in which the app made them.
- The value `'depth'` sorts them by `depth`.
- The value `'y'` sorts them by the y they stand on plus their `sortOffset`, so lower draws cover higher ones without setting any depth.

Draws that sort the same draw by their `sortId`, lowest first, and draws with the same `sortId` keep the order in which the app made them. Some apps walk their objects in an order that changes from frame to frame, such as the keys of a table with `pairs`. They give each object its own `sortId`, such as its id. The function [`graphics2d.pushLayerOffset`](#graphics2dpushlayeroffsetoffset) shifts the layer of every following draw of the canvas. Visibility bits hide draws from some canvases: draw the world once for the main camera and again for a minimap canvas whose `visibilityMask` leaves out details.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({100, 100, 200, 200}, '#FF2050A0', {layer = 2})
        graphics2d.drawRect({150, 150, 200, 200}, '#80FFC040', {layer = 1, blend = 'additive'})
    end,
})
```

#### Blend modes

| Name | Effect |
| --- | --- |
| `'alpha'` | Regular transparency. |
| `'additive'` | Adds the color to what is below, for glows, fire and sparks. |
| `'multiply'` | Multiplies with what is below, which darkens. |
| `'screen'` | The inverse of multiply, which lightens. |
| `'premultiplied'` | Transparency for colors already multiplied by their alpha. |
| `'erase'` | Takes away as much of what is below as the draw covers, down to transparent, so whatever lies under the canvas shows there, such as a hole in a layer. It reads only the alpha of the draw, and in a window that shows nothing behind it the hole is black. |
| `'opaque'` | No blending: the draw replaces what is below. |
| `'overlay'` | Multiplies the dark colors below and screens the light ones, which raises the contrast. |
| `'darken'`, `'lighten'` | Keeps the darker or the lighter of the two colors, channel by channel. |
| `'colorDodge'`, `'colorBurn'` | Brightens what is below toward the color, or darkens it toward the color. |
| `'hardLight'`, `'softLight'` | Multiplies or screens by the color itself, harshly or softly, like a spotlight or a diffused light. |
| `'difference'`, `'exclusion'` | Subtracts the darker color from the lighter one, or does it with less contrast. |

Every mode but `'premultiplied'` takes straight colors, the way images and colors are usually made, so a partly transparent multiply or screen draw weakens its effect in proportion to its alpha. A `'premultiplied'` draw takes every color of its own already multiplied by its alpha, the texture as well as its `color`, its fill and its border, as [`color:premultiplied()`](math.md#colorpremultiplied) returns it, so `graphics2d.drawCircle(300, 250, 60, m.color(1, 0.5, 0, 0.5):premultiplied(), {blend = 'premultiplied'})` looks like the same circle of the straight color with the blend `'alpha'`. The tint, the soft edges and the [fade](#graphics2dpushfaderect-options) around such a draw scale every channel of it, so it fades out as the same draw of straight colors does. The modes from `'overlay'` on mix each color with the color below it, which the blending of the GPU cannot reach. So only [groups](#graphics2dbegingroupoptions) take them, and any other draw with one raises `The blend mode "<name>" mixes with what lies below, which only groups do. Draw inside "beginGroup" with that blend instead.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({100, 100, 400, 300}, '#FF3A7D44')
        graphics2d.drawCircle(300, 250, 120, '#FF804020', {blend = 'multiply'})
        graphics2d.drawCircle(300, 250, 60, '#FFFFD080', {blend = 'screen'})
    end,
})
```

### Canvases

Every draw goes into the open canvas. A scene opens a world, screen or render target canvas, and each new canvas closes the one before it. Drawing without an open canvas raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`. Canvases exist only while the engine renders a frame, so draws belong in `render` or `ui` and never in `update`. The [rendering guide](../2d/graphics.md#canvases) explains the kinds of canvas and the order they reach the screen.

#### graphics2d.beginWorld(camera, options)

Opens a world canvas that draws in world coordinates through `camera`. The view of the camera covers its `viewport`, or the current visible design area without one, divided by its zoom, and the canvas reaches only that part of the screen. This is how split screens and minimaps draw several cameras in one frame. The table `options` is optional and takes the [canvas options](#canvas-options).

The canvas refuses a camera that shows no area. A `viewport` without a positive width and height, or with a number that is not finite, raises `A camera viewport needs finite numbers and a positive width and height.`. A `position`, an `offset` or a shake that is not finite raises `A canvas draws through a camera with a finite <property>, while it has <x>, <y>.`, and a rotation raises `A canvas draws through a camera with a finite rotation, while its view turns by <angle>.`. A camera with the rotation mode `'upright'` ignores its rotation, so it draws with any. A zoom far too small or too large, which only other limits than the ones of a new camera let in, or a position far out of reach raises `A canvas cannot show the view of a camera at <x>, <y> with the zoom <x>, <y>. Bring the zoom nearer to 1 or the position nearer to 0, 0.`.

A world canvas with `ambientLight` or `postProcess` renders offscreen over its `clear` color and reaches the screen as an image that covers what earlier canvases drew. Other world canvases draw straight onto the screen, so a `clear` color without `ambientLight` or `postProcess` raises `World canvases only support a clear color with lighting or post-processing.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {
            sort = 'depth',
            ambientLight = '#FF404060',
            postProcess = {saturation = 0.8, vignetteStrength = 0.4, bloomStrength = 0.6, bloomThreshold = 0.7, chromaticAberration = 2},
        })
        graphics2d.drawRect({-200, -100, 400, 200}, '#FF3A7D44')
        graphics2d.drawLight({x = 0, y = 0, radius = 180, color = '#FFFFC080'})
    end,
})
```

#### Canvas options

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sort` | string | `'layer'` | The value `'layer'` sorts draws by layer only. The value `'depth'` also sorts by depth inside each layer, and `'y'` sorts by the y each draw stands on, as the [draw order](#draw-order) describes. |
| `order` | integer | `0` | Canvases reach their destination by order, lowest first, and canvases with the same order in the order they began. |
| `visibilityMask` | integer | all bits | Draws whose `visibility` shares no bit with the mask are skipped. |
| `ambientLight` | Color | none | Turns on lighting. The canvas is multiplied by a light map that starts at this color and receives every `graphics2d.drawLight`, and occluders cast the shadows of its lights. |
| `clear` | Color | see the meaning | The background of offscreen canvases. Render target canvases are transparent by default. World canvases with `ambientLight` or `postProcess` take the `clearColor` of `haylen.json` by default. Screen canvases and other world canvases draw straight onto the screen, so they raise an error when given a clear color. |
| `postProcess` | table | none | Adjustments of the whole image, applied when the canvas reaches its destination, with the [post-process options](#post-process-options). |
| `highDynamicRange` | boolean | `false` | Keeps the scene, the emission, the groups, the bloom, the blur, the images behind glass and the images of the post-processing of a canvas with `ambientLight` or `postProcess` in half floats, so colors above 1, such as the texels of an [HDR texture](assets.md#asset-types), bright `emission` and strong lights, keep their brightness until the canvas reaches its destination. Bloom then grows with the brightness of what glows instead of stopping at white, and the destination keeps colors from 0 to 1. It needs a device where `graphics2d.hdrLighting()` is `true` and costs twice the memory and bandwidth of the images it changes. |
| `toneMapping` | string | `'none'` | The curve that takes the colors of a canvas with `ambientLight` or `postProcess` to the colors of its destination, as the last step after its `materials`, with the names and the curves of the [tone mappings of 3D](../3d/post-processing.md#tone-mapping): `'agx'` rolls bright light off toward white and keeps the hues of dim light, `'aces'` gives more contrast and warmer highlights, `'reinhard'` compresses each channel so `whitePoint` reaches white, `'cineon'` gives deep shadows and soft highlights, `'neutral'` keeps colors up to 0.76 and compresses only what lies above, and `'none'` keeps the colors, which the destination clips at 1. It suits a canvas with `highDynamicRange`, whose colors pass 1. |
| `exposure` | number | `1` | Multiplies the light of the canvas, decoded into linear values, before `toneMapping` takes it. A value other than `1` needs `ambientLight` or `postProcess`. |
| `whitePoint` | number | `4` | The light that the curve `'reinhard'` takes to white. |
| `debugDrawings` | boolean | `true` | Shows the [drawings of `haylen.debug`](debug.md#drawings) over the canvas, such as the physics shapes. A canvas of an interface in units of its own, such as a heads-up display, turns them off. |

#### Post-process options

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `tint` | Color | `'#FFFFFFFF'` | Multiplies every pixel. |
| `saturation` | number | `1` | 0 is gray, and values above 1 boost color. |
| `brightness` | number | `1` | Multiplies the brightness. |
| `contrast` | number | `1` | Scales the contrast around middle gray. |
| `vignetteStrength` | number | `0` | How dark the vignette makes the corners, from 0 to 1. |
| `vignetteRadius` | number | `0.6` | The distance from the center where the vignette starts, where 1 reaches the corners. |
| `vignetteSoftness` | number | `0.5` | The width of the falloff of the vignette. |
| `fade` | Color | `'#00000000'` | Mixes the result toward this color by its alpha, for fades to black or white. |
| `distortion` | number | `24` | How far the [distortion draws](#distortion) move pixels, in units of the destination, at an edge where their coverage goes from nothing to full. The bend fades smoothly around that edge and never folds the image. |
| `chromaticAberration` | number | `0` | Splits red and blue apart toward the corners by this many units, like a cheap lens. |
| `pixelate` | number | `0` | Draws the image in square blocks of this many units, where 0 keeps every pixel. |
| `blur` | number or table | `0` | Blurs the whole image over this radius in units, such as the world behind a pause menu, or over the radius that a [progressive blur](#progressive-blurs) gives each point, whose edge is always `'unbounded'`. |
| `bloomStrength` | number | `0` | Adds the parts of the image brighter than the threshold, blurred, times this strength, so lights, fire and neon glow. |
| `bloomThreshold` | number | `0.8` | The brightness, from 0 to 1 and above for floating-point light, that a color needs to bloom. |
| `bloomRadius` | number | `12` | How far bloom spreads, in units. It must be positive. |
| `colorLut` | Texture | none | Grades every color through a lookup texture of square cells side by side, one cell for each step of blue, with red across a cell and green down it. So it is as wide as its height squared, such as 256 by 16 pixels for 16 steps. |
| `colorLutStrength` | number | `1` | How much of the lookup texture mixes in, from 0 to 1. |
| `colorVision` | string | `'normal'` | Shows the image as a deficiency of color vision sees it: `'protanopia'` without red cones, `'deuteranopia'` without green cones or `'tritanopia'` without blue cones. A developer checks that the app still reads, or corrects for it with `correctColorVision`. |
| `correctColorVision` | boolean | `false` | Instead of showing what the `colorVision` deficiency sees, shifts the differences it cannot see into colors it can, for players who have it. |
| `grain` | number | `0` | Adds noise that changes every frame, like the grain of film, from 0 to 1. |
| `dither` | boolean | `false` | Spreads the rounding of every color to 8 bits over neighboring pixels, so smooth gradients, fog and the falloff of lights show no bands. |
| `materials` | list of Material | empty | Custom shader passes that run after the other adjustments, in order, each over the image that the step before made. The image is the texture of each pass, which covers the whole canvas. |

Units are design units for world canvases and pixels for render target canvases. The [rendering guide](../2d/graphics.md#post-processing) gives the order of the steps and what each one costs. These errors come from post-processing:

| Error | Cause |
| --- | --- |
| `The color vision "<name>" is unknown. It is "normal", "protanopia", "deuteranopia" or "tritanopia".` | The `colorVision` has another name. |
| `Post-processing needs a distortion, chromatic aberration, pixelate, blur, bloom strength and bloom threshold of at least 0 and a positive bloom radius.` | One of these values is out of range. |
| `A color lookup texture is as wide as its height squared, such as 256 by 16 pixels.` | The `colorLut` has another shape. |
| `The strength of a color lookup texture must be from 0 to 1.` | The `colorLutStrength` is out of range. |
| `The grain of post-processing must be from 0 to 1.` | The `grain` is out of range. |
| `A post-processing material needs a shader.` | An entry of `materials` has no shader. |

#### graphics2d.beginScreen(options)

Opens a screen canvas that draws in design coordinates, the space of `viewport.visibleRect()`. Use it for HUDs, menus and anything that does not move with the camera. The table `options` takes `sort`, `order` and `visibilityMask` of the [canvas options](#canvas-options). A screen canvas draws on top of what earlier canvases drew, so `ambientLight`, `postProcess`, `highDynamicRange`, `toneMapping` or `exposure` raises `Screen canvases do not support lighting, post-processing, high dynamic range or tone mapping.`, and `clear` raises `Screen canvases do not support a clear color.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen({order = 10})
        graphics2d.drawText(nil, 'Score 120', 40, 40, {size = 48})
    end,
})
```

#### graphics2d.beginTarget(target, camera, options)

Opens a canvas that draws into the first color of the render target `target` through `camera`, into its samples when it has several, which resolve into `target.texture`, and leaves its other colors and its depth as they are. The first color takes a format that the device blends into, or the call raises a sentence that names it. The view of the camera covers the size of the target, so a camera at `target.width / 2, target.height / 2` shows the region from 0, 0 to the size of the target. A camera `viewport` is a rectangle of the target in pixels. The table `options` takes the [canvas options](#canvas-options), and `clear` is transparent by default. With `ambientLight` or `postProcess`, the canvas renders lit and post-processed offscreen and then composites into the target, so a minimap, a portrait or a mirror can show a lit scene.

Draw the result with `target.texture`. The target holds colors premultiplied by their alpha, so draw its texture with `blend = 'premultiplied'` wherever it is not fully opaque, or its soft edges come out darker. A target that is not valid raises `A render target canvas needs a valid render target.`, and a camera that shows no area raises as in [`graphics2d.beginWorld`](#graphics2dbeginworldcamera-options). A canvas that draws into the target cannot sample its texture, and such a draw raises `A draw cannot sample the render target that its canvas draws into.`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local minimap = graphics.newRenderTarget(256, 256)
local minimapCamera = graphics2d.newCamera()
minimapCamera.x = 128
minimapCamera.y = 128

scene.push({
    render = function(self)
        graphics2d.beginTarget(minimap, minimapCamera, {clear = '#FF10202A'})
        graphics2d.drawCircle(128, 128, 40, '#FFFFD040')

        graphics2d.beginScreen()
        graphics2d.draw(minimap.texture, 20, 20, {pivotX = 0, pivotY = 0})
    end,
})
```

#### graphics2d.canvasBounds()

Returns a `Rect2D` with the area that the open canvas shows, in its own coordinates. For a world canvas this is the part of the world the camera sees. Without an open canvas it returns an empty rectangle at 0, 0.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        local bounds = graphics2d.canvasBounds()
        graphics2d.drawRectOutline(bounds, 8, '#FFFF0000')
    end,
})
```

#### graphics2d.drawBounds()

Returns a `Rect2D` with the area that the next draw may show, in the coordinates of that draw: what the open canvas shows inside the clip of [`graphics2d.pushClip`](#graphics2dpushcliprect-radius), seen through the transforms of [`graphics2d.pushTransform`](#graphics2dpushtransformtransform). What lies outside it shows nothing, so an app that draws a large world leaves it out. Tile layers, Tiled maps, node trees and repeated parallax layers do so by themselves. It is empty at 0, 0 without an open canvas, inside a clip that lies outside the canvas and under a transform that shows nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local stars = {{x = 40, y = 20}, {x = 5000, y = 900}, {x = -9000, y = 300}}

scene.push({
    render = function()
        graphics2d.beginWorld(camera)
        graphics2d.pushTransform(m.transform2d({0, 0}, 0, {0.25, 0.25}))
        local area = graphics2d.drawBounds()
        for _, star in ipairs(stars) do
            if area:contains(star) then
                graphics2d.drawCircle(star.x, star.y, 4, '#FFFFFFFF')
            end
        end
        graphics2d.popTransform()
    end,
})
```

#### graphics2d.canvasUnitSize()

Returns how long one unit of the destination is in the coordinates of the open canvas: a design unit for world canvases and a pixel for render target canvases. For a camera without rotation this is `1 / zoom`. Outlines and markers multiplied by it keep the same thickness at any zoom. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.zoom = {3, 3}

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-50, -50, 100, 100}, '#FF3A7D44')
        -- Two design units thick whatever the zoom.
        graphics2d.drawRectOutline({-50, -50, 100, 100}, 2 * graphics2d.canvasUnitSize(), '#FFFFFFFF')
    end,
})
```

#### graphics2d.canvasLit()

Returns `true` when the open canvas is lit: a world or render target canvas with `ambientLight`, which is the only kind of canvas that takes lights and occluders. Effects that bring their own light draw it only then. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local night = true

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, night and {ambientLight = '#FF202040'} or nil)
        graphics2d.drawCircle(0, 0, 40, '#FFFFA040')
        if graphics2d.canvasLit() then
            graphics2d.drawLight({x = 0, y = 0, radius = 200, color = '#FFFFB060'})
        end
    end,
})
```

#### graphics2d.canvasKind()

Returns the kind of the open canvas: `world` for `graphics2d.beginWorld`, `screen` for `graphics2d.beginScreen` and `target` for `graphics2d.beginTarget`. A shared drawing, such as an overlay of `graphics2d.addCanvasOverlay`, uses it to draw only where it belongs. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

```lua
local graphics2d = require('haylen.graphics2d')

local function drawBadge(text)
    if graphics2d.canvasKind() == 'screen' then
        graphics2d.drawText(nil, text, 16, 16)
    end
end
```

#### graphics2d.canvasOptions()

Returns a new table with the options the open canvas began with: `sort`, `order`, `visibilityMask`, `highDynamicRange`, `toneMapping`, `exposure`, `whitePoint` and `debugDrawings` always, `ambientLight` and `clear` when the canvas set them, and `postProcess` with every field of its effects when the canvas has them, where `colorLut` is present only when the effects name one. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {postProcess = {saturation = 0.4}})
        local options = graphics2d.canvasOptions()
        if options.postProcess and options.postProcess.saturation < 1 then
            graphics2d.drawText(nil, 'Muted', 0, 0)
        end
    end,
})
```

#### graphics2d.pushTransform(transform)

Places the following draws of the open canvas through `transform`, a `Transform2D` of [`haylen.math`](math.md#transform2d), until `graphics2d.popTransform`. Every kind of draw takes it, and so do the clips, fades and masks pushed under it. Nested transforms compose, so the last one pushed applies first, and transforms end when a new canvas begins. A transform that squashes its draws flat, such as a scale of 0 on an axis, and one with a number that is not finite show none of them. Lights and occluders take the coordinates of the canvas, so `graphics2d.drawLight` and `graphics2d.drawOccluder` under a transform raise `Lights take the coordinates of the canvas. Draw them outside "pushTransform".` and `Occluders take the coordinates of the canvas. Draw them outside "pushTransform".`. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`. The [rendering guide](../2d/graphics.md#transforms-and-tints) explains how draws take transforms and tints.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        -- A badge twice its size, turned a little around its corner.
        graphics2d.pushTransform(m.transform2d({600, 200}, 0.2, {2, 2}))
        graphics2d.drawShape({0, 0, 120, 40}, {radius = 20, color = '#FFE76F51'})
        graphics2d.drawText(nil, 'New', 30, 4, {size = 28})
        graphics2d.popTransform()
    end,
})
```

#### graphics2d.popTransform()

Removes the transform that the last `graphics2d.pushTransform` added. A call without a matching push raises `The "popTransform" call has no matching "pushTransform".`.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushTransform(m.transform2dFromTranslation({200, 100}))
        graphics2d.drawCircle(0, 0, 40, '#FF4080FF')
        graphics2d.popTransform()
        graphics2d.drawCircle(0, 0, 40, '#FFFF8040')
    end,
})
```

#### graphics2d.pushTint(color)

Multiplies the color of the following draws of the open canvas, alpha included, by `color` until `graphics2d.popTint`. Nested tints multiply, and tints end when a new canvas begins. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        -- The whole card shows at half its alpha.
        graphics2d.pushTint('#80FFFFFF')
        graphics2d.drawShape({100, 100, 300, 160}, {radius = 16, color = '#FF2A9D8F'})
        graphics2d.drawText(nil, 'Paused', 140, 150, {size = 48})
        graphics2d.popTint()
    end,
})
```

#### graphics2d.popTint()

Removes the tint that the last `graphics2d.pushTint` added. A call without a matching push raises `The "popTint" call has no matching "pushTint".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushTint('#FFFF0000')
        graphics2d.drawRect({0, 0, 100, 100}, '#FFFFFFFF')
        graphics2d.popTint()
        graphics2d.drawRect({100, 0, 100, 100}, '#FFFFFFFF')
    end,
})
```

#### graphics2d.pushClip(rect, radius)

Limits the following draws of the open canvas to `rect`, in the coordinates of the canvas and of the transforms pushed around the clip. The optional `radius`, `0` by default, rounds the corners of the clip. The clip keeps the pixels of the destination whose centers lie inside the rectangle. So a clip whose edges fall between pixels neither shows a row past them nor cuts one inside them. Nested clips intersect with the clip around them. Clips end with `graphics2d.popClip` or when a new canvas begins.

A clip with a radius, or one that a transform turns or skews, draws what it holds into the image of a mask of its shape, whose edge fades over one pixel. A group or a mask that begins inside such a clip must end before it, or `graphics2d.popClip` raises `The "popClip" call would close a clip while a group or mask that began inside it is open. Close them first.`. A negative radius raises `A clip needs a corner radius of zero or more.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushClip({100, 100, 300, 80})
        graphics2d.drawText(nil, 'This line is cut at the edge of the box', 100, 110, {size = 40})
        graphics2d.popClip()
        -- A photo inside a card with rounded corners.
        graphics2d.pushClip({100, 220, 240, 160}, 20)
        graphics2d.drawRect({100, 220, 240, 160}, '#FFE9C46A')
        graphics2d.drawCircle(320, 240, 90, '#FFE76F51')
        graphics2d.popClip()
    end,
})
```

#### graphics2d.popClip()

Removes the clip that the last `graphics2d.pushClip` added. A call without a matching push raises `The "popClip" call has no matching "pushClip".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushClip({0, 0, 400, 400})
        graphics2d.drawCircle(400, 400, 200, '#FF4080FF')
        graphics2d.popClip()
        graphics2d.drawCircle(800, 400, 100, '#FFFF8040')
    end,
})
```

#### graphics2d.pushFade(rect, options)

Fades the alpha of the following draws of the open canvas out toward the edges of `rect`, in the coordinates of the canvas, so whatever lies below them shows through. The options give the `length` of the fade and the strength of each edge. A strength of `0` keeps the draws along that edge as they are, and `1` leaves nothing of them at the edge. From the edge, the alpha grows back to full over the length. The fade does not clip, and draws past an edge that fades fade further, down to nothing. Nested fades multiply, and fades end with `graphics2d.popFade` or when a new canvas begins. The [rendering guide](../2d/graphics.md#fades) explains how draws take a fade.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `length` | number | `0` | How far from each edge the fade reaches, in canvas units. The value `0` fades nothing. |
| `left` | number | `0` | The strength of the fade at the left edge, from `0` to `1`. |
| `top` | number | `0` | The strength of the fade at the top edge, from `0` to `1`. |
| `right` | number | `0` | The strength of the fade at the right edge, from `0` to `1`. |
| `bottom` | number | `0` | The strength of the fade at the bottom edge, from `0` to `1`. |

A draw takes at most eight edges of the fades around it whose fade reaches into its clip, and more raise `A draw takes <count> edges of the fades around it, and the most it takes is 8. Nest fewer fading areas around it.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushFade({100, 100, 600, 200}, {length = 80, right = 1})
        graphics2d.drawText(nil, 'This line fades out before its end', 100, 160, {size = 48})
        graphics2d.popFade()
    end,
})
```

#### graphics2d.popFade()

Removes the fade that the last `graphics2d.pushFade` added. A call without a matching push raises `The "popFade" call has no matching "pushFade".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.pushFade({0, 0, 400, 400}, {length = 100, bottom = 1})
        graphics2d.drawCircle(200, 200, 200, '#FF4080FF')
        graphics2d.popFade()
        graphics2d.drawCircle(600, 200, 100, '#FFFF8040')
    end,
})
```

#### graphics2d.pushLayerOffset(offset)

Adds `offset` to the layer of every following draw of the open canvas until `graphics2d.popLayerOffset`. Nested offsets add up, and a new canvas starts without offsets. It lets a group of draws that sets its own layers, such as a character with its shadow and its name, move to another layer as a whole. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local function drawUnit(x, y)
    graphics2d.drawCircle(x, y + 30, 24, '#60000000', {layer = 0})
    graphics2d.drawRect({x - 16, y - 32, 32, 64}, '#FF4080FF', {layer = 1})
end

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        drawUnit(300, 300)
        -- The selected unit draws above every other unit, shadow included.
        graphics2d.pushLayerOffset(10)
        drawUnit(320, 310)
        graphics2d.popLayerOffset()
    end,
})
```

#### graphics2d.popLayerOffset()

Removes the offset that the last `graphics2d.pushLayerOffset` added. A call without a matching push raises `The "popLayerOffset" call has no matching "pushLayerOffset".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.pushLayerOffset(5)
        graphics2d.drawRect({100, 100, 200, 200}, '#FFFF8040')
        graphics2d.popLayerOffset()
        graphics2d.drawRect({150, 150, 200, 200}, '#FF4080FF', {layer = 4})
    end,
})
```

### Sprite effects

The `effect` of a sprite dissolves it into noise with a colored edge, and draws an outline and a glow around its visible pixels. It all runs on the GPU, so sprites of one texture share a draw call whatever their effects. The quad of the sprite grows by the outline and the glow, which spill past its frame. The [rendering guide](../2d/graphics.md#sprite-effects) explains how the effect draws. The table takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `dissolve` | number | `0` | How much of the sprite has dissolved, from 0 for none to 1 for all of it. The outline and the glow fade with it. |
| `dissolveEdge` | number | `0.08` | The share of the noise along the dissolving border that takes the dissolve color, from 0 to 1. |
| `dissolveSize` | number | `6` | The size of the cells of the noise in pixels of the texture, from 1, which dissolves pixel by pixel, to 64. |
| `dissolveColor` | Color | `'#00000000'` | The color of the dissolving border, such as glowing embers. |
| `outlineWidth` | number | `0` | The width of the outline in pixels of the texture, from 0 to 64. |
| `outlineColor` | Color | `'#FFFFFFFF'` | The color of the outline. |
| `glowSize` | number | `0` | How far the glow reaches in pixels of the texture, from 0 to 64. |
| `glowColor` | Color | `'#FFFFFFFF'` | The color of the glow, whose alpha sets its strength. |

The `color` and `flash` of the sprite apply to the sprite itself, before the outline and the glow. Sprite batches and baked batches draw without effects. These errors come from effects:

| Error | Cause |
| --- | --- |
| `A sprite effect needs a dissolve and a dissolve edge from 0 to 1, a dissolve size from 1 to 64 and an outline width and a glow size from 0 to 64.` | A value is out of range. |
| `A sprite takes a part mask or an effect, not both.` | The sprite also has a `partMask`. |
| `A sprite with an effect does not take a material.` | The sprite also has a `material`. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local hero = graphics2d.newSprite(assets.texture('sprites/hero.png', {filter = 'linear'}), {x = -200, y = 0})
local dissolve = 0

scene.push({
    update = function(self, dt)
        dissolve = (dissolve + dt * 0.4) % 1
        hero.effect = {dissolve = dissolve, dissolveColor = '#FFFF8020', dissolveEdge = 0.1, dissolveSize = 4}
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        hero:draw()
        graphics2d.draw(hero.texture, 200, 0, {effect = {outlineWidth = 3, outlineColor = '#FFFFFFFF', glowSize = 16, glowColor = '#C040C0FF'}})
    end,
})
```

### Recoloring by parts

A white or gray sprite drawn with a `partMask` takes a color for each part that the mask marks in red, green, blue or yellow. It keeps its shading, so one set of images makes every outfit of a character. The [rendering guide](../2d/graphics.md#recoloring-by-parts) explains how the colors mix. The `partColors` of a sprite, or of each sprite of a batch, name the color of each mask color, as `{red = Color, green = Color, blue = Color, yellow = Color}`.

The keys `partMask` and `partColors` work with `sprite:draw()`, `graphics2d.draw`, `batch:draw` and `graphics2d.drawBatch` with sprite tables. A material with a part mask raises `A draw with a part mask does not take a material.`, `graphics2d.drawStatic` raises `A baked sprite batch draws without a part mask. Draw a sprite batch to recolor its sprites.`, and `graphics2d.drawVector` raises `A vector image draws without a part mask.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local base = assets.texture('characters/villager.png', {filter = 'linear'})
local mask = assets.texture('characters/villager-mask.png', {filter = 'linear'})
local crowd = graphics2d.newSpriteBatch(base)
local outfits = {
    {red = '#FFC0392B', green = '#FF2E86C1', blue = '#FF1E8449', yellow = '#FF6E2C00'},
    {red = '#FFF4D03F', green = '#FF8E44AD', blue = '#FF34495E', yellow = '#FF784212'},
}
for index = 1, 40 do
    crowd:add({x = 60 + (index % 10) * 90, y = 120 + (index // 10) * 140, partColors = outfits[index % #outfits + 1]})
end
local hero = graphics2d.newSprite(base, {x = 960, y = 700, partMask = mask, partColors = {red = '#FFFFFFFF', green = '#FF000000'}})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        crowd:draw({partMask = mask})
        hero:draw()
    end,
})
```

### Distortion

A draw with a `distortion` above 0 bends the image of its canvas instead of drawing colors. Its coverage is the alpha of its texture times its color and the distortion. The coverage adds up in the distortion map of the canvas, and the composite moves every pixel down the slope of the map. The `distortion` of the [post-process options](#post-process-options) sets how far, at an edge where the coverage goes from nothing to full, and the bend fades smoothly around that edge, as [the rendering guide](../2d/graphics.md#distortion) explains. This makes these effects:

- A ring pushes the image outward at its outer edge and inward at its inner edge, like a shock wave.
- A soft dot bends the image around its edge, like a lens.
- Soft blobs that rise and fade shimmer like heat above a fire. The [rendering guide](../2d/graphics.md#distortion) explains the map.

Only world and render target canvases with lighting or post-processing have the map, and other canvases skip distortion draws. Only sprites, sprite batches, nine-slices, rectangles, lines, shapes and meshes make them, and particle emitters take the same `distortion` key. Other draws raise `Only sprites, sprite batches, nine-slices, shapes and meshes draw as distortion.`, and `graphics2d.drawStatic` raises `A baked sprite batch draws without a distortion. Draw a sprite batch to distort with its sprites.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local ring = assets.texture('effects/ring.png', {filter = 'linear'})
local background = assets.texture('backgrounds/town.png', {filter = 'linear'})
local time = 0

scene.push({
    update = function(self, dt)
        time = (time + dt) % 1
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {postProcess = {distortion = 32}})
        graphics2d.draw(background, 0, 0)
        local size = 100 + time * 900
        graphics2d.draw(ring, 0, 0, {width = size, height = size, color = {1, 1, 1, 1 - time}, distortion = 1})
    end,
})
```

### Batches of several textures

A sprite batch draws from up to 8 textures in one draw call. So sprites of separate images that mix in one layer, such as heroes, rocks and trees that a world sorted by y interleaves, need no atlas to share a batch. The functions `graphics2d.newSpriteBatch` and `graphics2d.drawBatch` take a list of textures. Each sprite names the one it draws from with its `texture` key, counted from 1, or with the `texture` field of a float buffer. A sprite without a size takes the size of its own texture.

Every sprite also has `data`, four numbers that the [material](#material2d) of the draw reads in its shader as `haylen_data`. So one material and one draw call give every sprite its own phase, strength, color or frame, as the [shader guide](../graphics/shaders.md#sprite-data) describes. A batch with several textures, or with data and a material, draws with the batch program, which reads a second record for each sprite. The data of a batch of one texture without a material changes nothing and costs nothing.

The textures of a batch draw with one sampler, so they share their filter, wrap and mipmaps. A batch with several textures draws without a part mask, a normal map or a distortion, and it does not bake. These errors stop such a batch:

| Error | Cause |
| --- | --- |
| `A sprite batch draws from at most 8 textures.` | The list holds more than 8 textures. |
| `The textures of a sprite batch share their filter, wrap and mipmaps, since they draw with one sampler.` | The textures sample differently. |
| `A sprite draws from the texture <number> of its batch, which has <count> textures.` | A sprite table names a texture past the list. |
| `A sprite of a batch names a texture past the <count> textures of the batch.` | A float buffer names a texture past the list. |
| `The data of a sprite holds up to 4 numbers, and this one has <count>.` | The `data` of a sprite table holds more than four numbers. |
| `A sprite batch with several textures draws without a part mask.` | The order has a `partMask`. |
| `A sprite batch with several textures draws without a normal map.` | The order has a `normalMap` in a lit canvas. |
| `A sprite batch with several textures or sprite data draws without a distortion.` | The order has a `distortion`. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

-- The shader `content/shaders/sway.glsl` bends each sprite by `haylen_data.x` as its phase and `haylen_data.y` as its strength.
local sway = graphics2d.newMaterial(assets.shader('shaders/sway.shader'))
local images = {assets.texture('meadow/grass.png'), assets.texture('meadow/flower.png'), assets.texture('meadow/bush.png')}
local meadow = graphics2d.newSpriteBatch(images)
for index = 1, 600 do
    meadow:add({x = math.random(0, 1920), y = math.random(0, 1080), pivotY = 1, texture = index % 3 + 1, data = {math.random() * 6.28, 0.05}})
end

scene.push({
    render = function(self)
        sway:set('time', haylen.elapsed())
        graphics2d.beginScreen()
        meadow:draw({material = sway})
    end,
})
```

### Shapes and lines

Rectangles and lines draw with the white texture and keep hard edges. Circles, ellipses, points, rings, arcs, shapes and boxes draw as one quad each, whose edge the shader covers exactly. So the edge fades over one pixel of the screen or of the render target at any radius, zoom and density. Polygons and strokes fade their edges over a fringe one pixel wide. The [rendering guide](../2d/graphics.md#shapes-and-smooth-edges) explains how. Every function here takes an optional [draw order](#draw-order).

#### graphics2d.drawRect(rect, color, order)

Fills `rect` with `color`. The `x` and `y` of the rectangle are its top-left corner.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({40, 40, 320, 24}, '#FF202020')
        graphics2d.drawRect({40, 40, 240, 24}, '#FF40C060', {layer = 1})
    end,
})
```

#### graphics2d.drawRectOutline(rect, thickness, color, order)

Draws the border of `rect` with lines `thickness` units wide, inside the rectangle. The border is one closed [stroke](#graphics2ddrawstrokepoints-options), so its corners meet in miters and its edges fade over one pixel of the destination. A border that fills the rectangle draws as one wide line. A thickness of 0 or less draws nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRectOutline({100, 100, 300, 200}, 4, '#FFFFFFFF')
    end,
})
```

#### graphics2d.drawLine(x1, y1, x2, y2, thickness, color, order)

Draws a straight line from `x1`, `y1` to `x2`, `y2`, `thickness` units wide and centered on the segment. The line is a [stroke](#graphics2ddrawstrokepoints-options) with butt ends, so its edges fade over one pixel of the destination. A line thinner than a pixel fades by the share of the pixels it covers, so it never breaks into dashes. A line of zero length, or a thickness of 0 or less, draws nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawLine(100, 100, 500, 300, 3, '#FFFF4040')
    end,
})
```

#### graphics2d.drawCircle(x, y, radius, color, order)

Fills a circle centered on `x`, `y`. A radius of 0 or less draws nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawCircle(300, 300, 80, '#FF4080FF')
        graphics2d.drawCircle(500, 300, 3, '#FFFFFFFF')
    end,
})
```

#### graphics2d.drawEllipse(x, y, radiusX, radiusY, color, order)

Fills an ellipse centered on `x`, `y` with the horizontal radius `radiusX` and the vertical radius `radiusY`. Its edge fades over one pixel like the edge of a circle. A radius of 0 or less draws nothing. A [shape](#graphics2ddrawshaperect-options) of the kind `'ellipse'` also turns and takes a border, a sector, a softness and a texture.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawEllipse(300, 300, 120, 50, '#FF4080FF')
        graphics2d.drawEllipse(300, 420, 40, 12, '#60000000')
    end,
})
```

#### graphics2d.drawPoints(points, options)

Fills a circle at every point of `points`, such as the stars of a sky, the dots of a chart or the sparks of a simulation. The points are a flat list `{x1, y1, x2, y2, ...}` or a [`FloatBuffer`](collections.md#float-buffers) of the same pairs. Every point is one quad with the smooth edge of a circle, and all of them go into one draw call with the other shapes. The table `options` is optional and also takes the keys of the [draw order](#draw-order):

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `radius` | number | `1` | The radius of every point. A radius of 0 or less draws nothing. |
| `color` | Color | white | The color of every point. |
| `colors` | list of Color | none | One color for each point, in place of `color`. |
| `count` | integer | every point | The number of points to draw from the start, so a buffer of a fixed size holds points that grow. |

Points with both `color` and `colors` raise `Points take either one "color" or "colors" for each point.`, and `colors` of another count raise `Points take one color for each of their <count> points.`. A `count` past the points given raises `The points draw <count> of the <total> they were given.`. The points raise the same errors as the points of [`graphics2d.drawStroke`](#graphics2ddrawstrokepoints-options).

```lua
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local random = m.random(7)
local stars = collections.newFloatBuffer(400)
for index = 1, 400, 2 do
    stars[index], stars[index + 1] = random:range(0, 1280), random:range(0, 720)
end

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawPoints(stars, {radius = 1.5, color = '#C0FFFFFF'})
        graphics2d.drawPoints({200, 500, 260, 440, 320, 470}, {radius = 6, colors = {'#FFFF6060', '#FF60FF90', '#FF6090FF'}})
    end,
})
```

#### graphics2d.drawRing(x, y, radius, thickness, color, order)

Draws a circle outline `thickness` units wide, whose middle line lies at `radius` from the center. A ring thicker than twice its radius fills the whole circle, and a thickness of 0 or less draws nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRing(300, 300, 64, 6, '#FFFFD040')
    end,
})
```

#### graphics2d.drawArc(x, y, radius, thickness, startAngle, endAngle, color, order)

Draws the part of a ring that goes from `startAngle` to `endAngle`, in radians, with square ends. Angle 0 points right, and angles grow clockwise. A span of a full turn or more draws the whole ring.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local progress = 0.7

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        local start = -m.pi / 2
        graphics2d.drawArc(300, 300, 48, 10, start, start + m.tau * progress, '#FF40E0A0')
    end,
})
```

#### graphics2d.drawShape(rect, options)

Draws a rectangle with rounded corners or an ellipse, turned around its center, which also draws pills, capsules, circles, rings and arcs. It fills the shape and draws a border along its edge in the same quad, so the fill and the border meet without a seam. The argument `rect` is the area of the shape before it turns, and `options` is optional and also takes the keys of the [draw order](#draw-order):

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | `'rectangle'` | The kind `'rectangle'` rounds its corners by `radius`, and `'ellipse'` fills `rect` with an ellipse and leaves `radius` unused. |
| `polygon` | [PolygonShape2D](#polygonshape2d) | none | A rounded polygon or a morph that fills `rect` in place of the rectangle or the ellipse, whose `kind` and `radius` it leaves unused. It draws whole, so it takes no `sweep`. |
| `radius` | number or table | `0` | The radius of every corner, or four radii from the top-left corner clockwise. A radius past half the shorter side rounds the whole end, so a radius of half the height makes a pill. |
| `rotation` | number | `0` | Turns the shape around the center of `rect`, in radians, clockwise. |
| `startAngle` | number | `0` | Where the sector that the sweep keeps starts, in radians clockwise from the x axis of the shape after its rotation. |
| `sweep` | number | `m.tau` | Keeps the sector that starts at `startAngle` and turns clockwise by this angle, with straight sides from the center, such as the part of a ring that shows progress or a triangle cut from a rectangle around its corners. A full turn keeps the whole shape. |
| `color` | Color | `'#FFFFFFFF'` | The fill. |
| `texture` | Texture | none | An image stretched over `rect` under the fill color, such as a portrait inside a circle or a [gradient](graphics.md#gradients), which turns with the shape. |
| `source` | Rect2D | the whole texture | The part of the `texture` that stretches over `rect`, in its pixels, such as the middle of a wide photo in a round avatar. The shape draws it without a clip, so it costs what a whole texture costs. |
| `borderWidth` | number | `0` | The width of the border, which runs inside the edge, at most half the shorter side. |
| `borderColor` | Color | `'#00000000'` | The color of the border. A clear fill with a border draws an outline. |
| `softness` | number | `0` | Widens the fade of the edge to this many units, centered on the edge, such as for a soft shadow. |

The edge fades over one pixel of the destination, or over the softness when it is wider. A shape thinner than a pixel covers only the share of the pixels it crosses. A shape without a positive width and height draws nothing. The border of an ellipse follows its edge closely: it stays as wide as `borderWidth` on a round ellipse and within a few percent of it on a flat one. Shapes draw with the white texture through their own program, so neighboring shapes merge into one draw call, and a shape with a `texture` draws in a call of that texture. A [material](#material2d) shades them through its `shape` program, where `uv` goes from 0 to 1 across the rectangle of the shape, or across its `source` in the coordinates of the texture.

A negative radius, border width or softness raises `A shape needs corner radii, a border width and a softness of zero or more.`. A radius table of another length raises `The option "radius" of a shape takes one radius for every corner or four, from the top-left corner clockwise.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local portrait = assets.texture('images/portrait.png', {filter = 'linear'})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawShape({200, 208, 320, 120}, {radius = 16, color = '#80000000', softness = 24})
        graphics2d.drawShape({200, 200, 320, 120}, {radius = 16, color = '#FF232938', borderWidth = 3, borderColor = '#FF8FB0FF'})
        graphics2d.drawShape({240, 360, 240, 32}, {radius = 16, rotation = math.sin(haylen.elapsed()) * 0.3, color = '#FFF2B23A'})
        graphics2d.drawShape({600, 200, 120, 120}, {radius = 60, startAngle = -math.pi / 2, sweep = math.pi * 1.5, color = '#FF6FDCA0'})
        graphics2d.drawShape({600, 360, 160, 100}, {kind = 'ellipse', rotation = 0.3, color = '#00000000', borderWidth = 4, borderColor = '#FFF2B23A'})
        graphics2d.drawShape({800, 200, 96, 96}, {kind = 'ellipse', texture = portrait, borderWidth = 3, borderColor = '#FFFFFFFF'})
    end,
})
```

#### graphics2d.drawBox(rect, options)

Draws a box of an interface over `rect`, such as a card, a button, a chip or a panel: a background, a border with a width and a color for each side, corners with two radii and a shape each, outer and inner shadows and an outline. The [rendering guide](../2d/graphics.md#boxes) explains how a box draws and what each feature costs. The argument `options` is optional and also takes the keys of the [draw order](#draw-order) but `material` and `distortion`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `background` | Color or table | `'#00000000'` | The fill inside the border, a color or a [gradient](graphics.md#gradients) table laid over `rect`. |
| `border` | table | none | The border, with the keys of the next table. |
| `radius` | number or table | `0` | One radius for both axes of every corner, a pair `{x, y}` of a horizontal and a vertical radius for every corner, or four corners from the top-left one clockwise, each a radius or a pair. Radii that do not fit a side shrink together, and a corner without a radius on one axis is sharp. |
| `cornerShape` | string, number or table | `'round'` | The shape of every corner, or a list of four from the top-left corner clockwise. The shape `'round'` follows an ellipse, `'cut'` a straight line, `'superellipse'` the curve of exponent 4 and `'continuous'` a smooth curve that starts a little further along the sides. A number is the exponent of a superellipse from 1 to 32, where 2 is round and a larger one squarer. |
| `polygon` | [PolygonShape2D](#polygonshape2d) | none | A rounded polygon or a morph that fills `rect` in place of the box, whose `radius` and `cornerShape` it leaves unused. The background, the border, the shadows and the outline follow its form, and the whole border takes the width and the color of the top side. |
| `shadows` | list | none | The shadows from the one on top, each a table with the keys of the shadow table below. |
| `outline` | table | none | A line around the box outside the border, with the keys of the outline table below. |

The table `border` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | number | `0` | The width of every side. |
| `color` | Color or table | `'#FF000000'` | The color of every side, or a [gradient](graphics.md#gradients) table laid over `rect` that paints the whole border. |
| `style` | string | `'solid'` | The style `'solid'`, `'dashed'` or `'dotted'`. Dashes and dots fit a whole number of times on every side, and their gaps show the background. |
| `align` | string | `'inside'` | Where the border lies: `'inside'` the rectangle, `'center'` across its edge or `'outside'` it. A border across or outside the edge grows the box and its round corners by as much. |
| `dash` | number | `0` | The length of a dash, 3 times the widest side when it is 0. |
| `gap` | number | `0` | The length of a gap, 2 times the widest side for dashes and the widest side for dots when it is 0. |
| `top`, `right`, `bottom`, `left` | number or table | none | One side with its own width, or a table with its `width` and `color`, which take the place of the ones of the border. |

Each table of `shadows` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `x`, `y` | number | `0` | The offset of the shadow. |
| `blur` | number | `0` | The blur, a Gaussian whose deviation is half of it. A blur of 0 still fades over one pixel. |
| `spread` | number | `0` | Grows an outer shadow on every side, or moves an inner one further in. A negative spread does the opposite. |
| `color` | Color | `'#FF000000'` | The color of the shadow. |
| `inset` | boolean | `false` | Draws the shadow inside the border over the background, as a pressed field shows, instead of under the box. |

The table `outline` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | number | `0` | The width of the outline. |
| `color` | Color | `'#FF000000'` | The color of the outline. |
| `style` | string | `'solid'` | The style `'solid'`, `'dashed'` or `'dotted'`. |
| `offset` | number | `0` | The room between the outer edge of the box and the outline, which follows the corners of the box. |
| `dash` | number | `0` | The length of a dash, 3 times the width when it is 0. |
| `gap` | number | `0` | The length of a gap, 2 times the width for dashes and the width for dots when it is 0. |

A box that only rounds its corners alike and draws one solid border draws as a [shape](#graphics2ddrawshaperect-options) and merges with the shapes around it. Any other box and each of its shadows is one quad, and a box without a positive width and height draws nothing. The colors of a gradient come from a ramp of 256 colors, so two stops at one offset blend over one 255th of the gradient. A frame draws at most 128 different gradients on boxes. Boxes with gradients read their tables in every draw, which allocates, while a box without a gradient whose tables the app keeps draws every frame without allocating.

These errors come from a wrong box:

| Error | Cause |
| --- | --- |
| `A box needs corner radii of zero or more.` | A radius is negative or not finite. |
| `A superellipse corner of a box needs an exponent from 1 to 32.` | The exponent of a corner is out of range. |
| `A box needs border widths, a dash and a gap of zero or more.` | A width, the dash or the gap of the border is negative or not finite. |
| `A shadow of a box needs a blur of zero or more and a finite offset and spread.` | The blur is negative, or a value of a shadow is not finite. |
| `The outline of a box needs a width, a dash and a gap of zero or more and a finite offset.` | A value of the outline is negative or not finite. |
| `The option "border" of a box takes a table, such as {width = 2, color = '#FF202020'}.` | The border is not a table. |
| `The side "<side>" of the border of a box takes a width or a table, such as {width = 2, color = '#FFFF0000'}.` | A side is neither a number nor a table. |
| `The option "radius" of a box takes one radius for every corner, a pair {x, y} for every corner or four corners from the top-left one clockwise, each a radius or a pair.` | The radius is a table of another length. |
| `A corner of the option "radius" of a box takes a radius or a pair {x, y} of a horizontal and a vertical radius.` | A corner of the list is neither a number nor a pair. |
| `The option "cornerShape" of a box takes one shape for every corner or four from the top-left one clockwise.` | The list of shapes has another length. |
| `The option "shadows" of a box takes a list of shadows, such as {{y = 4, blur = 12, color = '#40000000'}}.` | The shadows are not a table. |
| `The option "outline" of a box takes a table, such as {width = 2, color = '#FF3080FF', offset = 2}.` | The outline is not a table. |
| `A box draws no distortion. Draw a shape with the distortion instead.` | The draw order has a `distortion`. |
| `A box draws with the programs of the renderer and takes no material. Draw a shape with the material instead.` | The draw order has a `material`. |
| `The boxes of one frame draw more than 128 different gradients, which is the most a frame draws. Share gradients between boxes or draw fewer of them.` | The frame drew too many different gradients on boxes. |
| `Unknown option "<key>".` | A table has another key. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local button = {
    background = {kind = 'linear', colors = {'#FF4FA3E0', '#FF2A9D8F'}, angle = math.pi / 2},
    radius = 22,
    cornerShape = 'continuous',
    shadows = {{y = 6, blur = 16, color = '#50000000'}},
    outline = {width = 2, color = '#FF8FB0FF', offset = 3},
}

local field = {
    background = '#FFF4F6FA',
    radius = 10,
    border = {width = 1, color = '#FFB0BAC8', bottom = {width = 2, color = '#FF457B9D'}},
    shadows = {{y = 2, blur = 6, color = '#30000000', inset = true}},
}

local ticket = {
    background = '#FFFFF1D6',
    radius = {{28, 14}, 0, {28, 14}, 0},
    cornerShape = {'round', 'cut', 'round', 'cut'},
    border = {width = 3, color = '#FFE76F51', style = 'dashed', align = 'center'},
}

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawBox({100, 100, 240, 64}, button)
        graphics2d.drawBox({100, 200, 320, 56}, field)
        graphics2d.drawBox({100, 300, 280, 140}, ticket)
    end,
})
```

#### graphics2d.drawGlass(rect, options)

Draws a surface of glass in a shape over what lies behind it: what the canvas drew before it and what the canvases before that canvas drew into the same destination this frame. The image behind the shape shows blurred, with its saturation and brightness changed, a tint mixed over it, a rim of light along the edge and a bend near the edge like the rim of a lens. A glass with only the defaults is a plain backdrop blur, such as the blurred bar behind a menu. The [effects guide](../graphics/effects.md) explains how glass works, what it costs and how to write effects of your own on it. The argument `rect` is the area of the shape before it turns, and `options` is optional and takes the options of the glass, the options of [`drawShape`](#graphics2ddrawshaperect-options) but `texture`, and the keys of the [draw order](#draw-order):

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `blur` | number or table | `16` | Blurs the image behind over this radius in units of the canvas. The value `0` keeps it sharp. A table blurs it by a [progressive blur](#progressive-blurs) over the bounds of the shape. |
| `saturation` | number | `1` | Scales the colors away from their gray. The value `0` makes them gray and values above 1 make them richer. |
| `brightness` | number | `1` | Multiplies the colors. Values above 1 make the glass lighter. |
| `tint` | Color | `'#00000000'` | Mixed over the image behind by its alpha, such as a white haze of frosted glass. |
| `rim` | number | `0` | Brightens a band along the edge as if light caught it, strongest where the edge faces the top-left, from 0 for none to 1. |
| `rimWidth` | number | `2` | The width of the band of the rim, at least one pixel. |
| `refraction` | number | `0` | Bends the image near the edge. The edge shows what lies this far past it, and the bend fades inward over three times the distance. |
| `filter` | list | none | A [filter](#filters) for the image behind, such as `{{blur = 12}, {grayscale = 0.5}}`. Its colors grade the image after the saturation and the brightness, and its blur replaces `blur`. A glass takes no drop shadow. |

The `color` of the shape multiplies the glass, and its alpha fades the whole glass. With the [blend](#blend-modes) `'premultiplied'` the `color` and the `borderColor` hold their alpha already, as those of any draw do, while the `tint` stays a straight color. Its `borderWidth` and `borderColor` draw a border over the glass along the edge. Its `kind`, `polygon`, `radius`, `rotation`, `startAngle`, `sweep` and `softness` shape it like any shape, and the edge fades over one pixel of the destination.

A [material](#material2d) in the options replaces the look of the glass with a shader of the app. The shader runs as its `shape` program and reads the image behind the glass with `haylen_backdrop(shift)`, as the [shader guide](../graphics/shaders.md#the-shader-library) explains. The image behind is ready up to `refraction` units past the edge of the shape, so a material that reads farther sets `refraction` to how far it reads.

Each glass ends the pass of its destination, renders what lies behind it into smaller images and draws in a new pass, so it costs a few passes over its own area whatever its blur, and nothing over the rest of the screen. A screen whose canvases hold glass draws into an image of its own, which reaches the swapchain at the end of the frame. A glass in a [group or mask](#groups-and-masks) reads what the group drew before it. A glass in a canvas with ambient light raises `A glass draws in a canvas without ambient light. Draw it in a canvas that begins after the lit one.`.

A shape with a `texture` raises `Unknown option "texture".`. A negative radius, border width or softness raises `A glass needs corner radii, a border width and a softness of zero or more.`. A negative `blur`, `saturation`, `brightness`, `rimWidth` or `refraction` raises `A glass needs a blur, a saturation, a brightness, a rim width and a refraction of zero or more.`, and a `rim` outside 0 to 1 raises `A glass needs a rim from 0 to 1.`. A filter with a drop shadow raises `The option "filter" of a glass takes no drop shadow, since a glass shows what lies behind it.`.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        for index = 0, 9 do
            graphics2d.drawCircle(-450 + index * 100, math.sin(haylen.elapsed() + index) * 200, 60, '#FFE8A33D')
        end
    end,
    ui = function(self)
        graphics2d.beginScreen()
        -- A bar of frosted glass with a rim of light and a bend at its edge.
        graphics2d.drawGlass({60, 60, 1800, 140}, {radius = 40, blur = 24, saturation = 1.6, tint = '#33FFFFFF', rim = 0.6, refraction = 10})
        -- A plain backdrop blur behind a panel.
        graphics2d.drawGlass({60, 760, 600, 260}, {radius = 24, blur = 32})
    end,
})
```

#### graphics2d.drawPolygon(points, color, order)

Fills a simple polygon, convex or concave, given as a list of points in either winding. The fill stops half a pixel of the destination inside the outline, and a fringe fades it out to half a pixel outside. So its edges cover the pixels they cross like the edges of shapes. Fewer than three points draw nothing.

In place of the points it takes a shape of the [`m.polygon`](math.md#polygon-operations) functions: a list of outlines, each a list of points. An outline wound opposite to the outline around it cuts a hole, and the edge of the hole fades into the hole. Outlines that share an edge, such as the convex pieces of `m.polygon.decompose` or the outlines of a [terrain](physics2d.md#terrainoutlines), fill up to it without a fringe. So the whole shape fades only along its outer outline and its holes, and its pieces join without a seam. A table that is not a list of points or outlines raises the `bad argument` error of Lua.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local frame = m.polygon.subtract({{100, 100}, {400, 100}, {400, 300}, {100, 300}}, {{160, 160}, {340, 160}, {340, 240}, {160, 240}})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawPolygon(frame, '#FF4080FF')
    end,
})
```

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawPolygon({{200, 100}, {300, 300}, {200, 220}, {100, 300}}, '#FFE0A030')
    end,
})
```

#### graphics2d.drawPolyline(points, thickness, color, closed, order)

Draws line segments through `points`, `thickness` units wide. When `closed` is `true`, a last segment joins the final point to the first one. The segments are one [stroke](#graphics2ddrawstrokepoints-options) that turns in miters, which become bevels past four widths. So the edges fade over one pixel of the destination, and a translucent polyline covers each pixel once, also at its turns. A thickness of 0 or less draws nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawPolyline({{100, 100}, {300, 120}, {260, 300}}, 2, '#FFFFFFFF', true)
    end,
})
```

#### graphics2d.drawStroke(points, options)

Draws a line through `points`, with joins, caps, a width and a color for each point, a texture along its length and dashes. The points are a flat list `{x1, y1, x2, y2, ...}` or a [`FloatBuffer`](collections.md#float-buffers) of the same pairs. Points that repeat the point before them are dropped. In place of the points it takes a [`Spline2D`](math.md#spline2d), such as a Bézier curve. It flattens the spline so the curve stays within a quarter pixel of the destination at any zoom, closed when the spline is, with one `width` and one `color` and without `count`. The table `options` is optional and also takes the keys of the [draw order](#draw-order):

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `count` | integer | every point | The number of points to draw from the start, so a buffer of a fixed size holds a line that grows. |
| `width` | number | `1` | The width of the stroke. |
| `widths` | list or FloatBuffer | none | One width for each point, which replaces `width` and blends along each segment, such as a brush stroke or a tapered rope. |
| `color` | Color | white | The color of the stroke. |
| `colors` | list of Color | none | One color for each point, blended along each segment. |
| `join` | string | `'miter'` | How segments meet: `'miter'`, `'round'` or `'bevel'`. |
| `cap` | string | `'butt'` | How the ends look: `'butt'`, `'round'` or `'square'`, which reaches half the width past the end. |
| `miterLimit` | number | `4` | A miter longer than this many widths becomes a bevel. It must be 1 or more. |
| `closed` | boolean | `false` | Joins the last point to the first, without caps. A stroke of two points never closes. |
| `texture` | Texture | white | The image drawn along the stroke, from its left edge at the top of the image to its right edge at the bottom. |
| `textureMode` | string | `'stretch'` | The value `'stretch'` spans the image once over the whole length, and `'tile'` repeats it every `textureLength`, which takes a texture whose `wrap` is `'repeat'`. |
| `textureLength` | number | `0` | The length that one copy of the image covers in tile mode, or the width times the aspect of the image when 0. |
| `dashes` | list or FloatBuffer | none | Lengths drawn and left out in turn, repeated along the stroke, where a list of an odd count repeats twice. A dash of length 0 draws the dot of a round or square cap. |
| `dashOffset` | number | `0` | The distance into the dash pattern where the stroke starts. |

These errors come from strokes:

| Error | Cause |
| --- | --- |
| `A stroke along a spline draws the whole curve, without "count".` | A spline has a `count`. |
| `A stroke along a spline takes one width and one color, without widths or colors for each point.` | A spline has `widths` or `colors`. |
| `A stroke needs at least two points.` | Fewer than two points draw. |
| `The stroke draws <count> points of the <total> it was given.` | The `count` is past the points given. |
| `The points are x and y pairs, and <count> numbers leave one alone.` | The list holds an odd count of numbers. |
| `The points are a list of numbers or a float buffer.` | The points are another type. The same message names the `widths` or the `dashes`. |
| `The points are a list of numbers, and entry <index> is not a number.` | An entry of the list is not a number. The same message names the `widths` or the `dashes`. |
| `A stroke needs points of finite numbers.` | A coordinate is not finite, also in `graphics2d.drawLine`, `graphics2d.drawPolyline` and `graphics2d.drawRectOutline`. |
| `A stroke has one width for each of its <count> points, or none.` | The `widths` have another count. |
| `A stroke has one color for each of its <count> points, or none.` | The `colors` have another count. |
| `A stroke needs finite widths and a texture length of zero or more and a miter limit of 1 or more.` | A width is negative or infinite, the texture length is negative, or the miter limit is under 1. |
| `A dash pattern needs lengths of zero or more that add up to more than zero, and a finite offset.` | The pattern has no length. |
| `A dash pattern makes more than 65536 dashes along the stroke.` | The pattern cuts the stroke too finely. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local rope = assets.texture('effects/rope.png', {wrap = 'repeat'})
local curve = m.spline2d({{100, 640}, {300, 520}, {500, 700}, {700, 580}}, {kind = 'bezier'})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawStroke({100, 500, 300, 420, 500, 520, 700, 440}, {width = 12, join = 'round', cap = 'round', color = '#FF40C0FF'})
        graphics2d.drawStroke({100, 200, 400, 120, 700, 200}, {width = 16, texture = rope, textureMode = 'tile', layer = 1})
        graphics2d.drawStroke({100, 300, 700, 300}, {widths = {2, 20}, colors = {'#FFFFFF00', '#FFFFFFFF'}, dashes = {24, 12}, cap = 'round'})
        graphics2d.drawStroke(curve, {width = 6, cap = 'round', color = '#FFF2B23A'})
    end,
})
```

### Text

Plain text draws with a font or a font family, shaped in every script and ordered in its direction, as the [text guide](../graphics/text.md#scripts-and-directions) explains.

#### graphics2d.drawText(font, text, x, y, style)

Draws the UTF-8 `text` with `font`, a `Font` or a `FontFamily`, or with the default font of the engine when `font` is `nil`. The anchor point of the text block sits at `x`, `y`, and the rotation turns the block around that point. The table `style` is optional and takes the [text style](#text-style) and the keys of the [draw order](#draw-order).

- A family draws every character its regular face lacks with the first fallback that has it, which is how one string mixes Latin, Arabic, Devanagari or CJK text.
- A TrueType font is shaped by HarfBuzz and drawn from a signed distance field, so it stays sharp at any size, with the ligatures, joining forms, conjuncts and marks of every script. A bitmap font draws its own images, pixel for pixel at its native size.
- Every line is ordered for display by the Unicode bidirectional algorithm, so right-to-left text reads from the right and keeps numbers and Latin words in their own order.
- The character `\n` starts a new line, and so do `\r`, `\r\n`, which counts as one, and the other paragraph separators of Unicode, such as U+2029. Tabs and other control characters draw nothing and take no room.
- Lines wrap where the Unicode line breaking rules allow, which includes between Chinese and Japanese characters and between Thai phrases.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Victory!', 960, 300, {
            size = 96,
            color = '#FFFFE070',
            outlineWidth = 4,
            outlineColor = '#FF402000',
            shadowOffset = {6, 6},
            shadowColor = '#80000000',
            anchor = {0.5, 0.5},
        })
        graphics2d.drawText(nil, 'A long message that wraps inside the panel.', 960, 420, {size = 32, maxWidth = 400, align = 'center', anchor = {0.5, 0}})
        -- A name that runs long shrinks to fit its plate, and a long story shrinks until it fits its box.
        graphics2d.drawText(nil, 'Captain Marigold of the Northern Sea', 960, 560, {size = 48, maxWidth = 360, wrap = false, minScale = 0.5, anchor = {0.5, 0.5}})
        graphics2d.drawText(nil, 'The tide rose over the reef while the crew counted the coins of the old wreck.', 960, 640, {size = 40, maxWidth = 420, maxHeight = 120, minScale = 0.4, anchor = {0.5, 0}})
        -- The keyword and the number of a line of code take the colors of their tokens.
        graphics2d.drawText(nil, 'local tide = 12', 960, 800, {size = 32, code = true, colors = {{from = 0, to = 5, color = '#FFC678DD'}, {from = 13, to = 15, color = '#FFD19A66'}}})
    end,
})
```

A family with fallbacks for other scripts draws them in the same call:

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local family = graphics.newFontFamily({
    regular = graphics2d.defaultFont(),
    fallbacks = {assets.font('fonts/noto-sans-arabic-regular.ttf'), assets.font('fonts/noto-sans-devanagari-regular.ttf')},
})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(family, 'مرحبا بالعالم، رقم 42 (Harbor)', 1200, 200, {size = 40, maxWidth = 600, language = 'ar'})
        graphics2d.drawText(family, 'Order 7: السعر 42', 100, 300, {size = 40, direction = 'leftToRight'})
        graphics2d.drawText(family, 'नमस्ते दुनिया', 100, 400, {size = 40, language = 'hi', bold = true, italic = true, underline = true, strike = false, rotation = 0.05, scale = {1.1, 1}, lineSpacing = 1.4, lineHeight = 'natural', outlineWidth = 0, shadowBlur = 0, pixelSnap = false})
    end,
})
```

#### graphics2d.drawText(layout, x, y, style)

Draws a `TextLayout` that [`text.layout`](text.md#textlayoutfont-text-style) shaped, without shaping it again. The anchor point of the text block sits at `x`, `y`. The table `style` is optional and takes the [text style](#text-style) and the keys of the [draw order](#draw-order). The style of the layout gave its size, wrap and alignment, so the style of the draw gives only the paint: `color`, `colors`, `outlineWidth`, `outlineColor`, `shadowOffset`, `shadowColor`, `shadowBlur`, `gradient`, `anchor`, `scale`, `rotation` and `pixelSnap`. A frame that draws the same layouts as the frame before it allocates nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local score = text.layout(nil, 'Score 1200', {size = 48})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(score, 42, 42, {color = '#80000000'})
        graphics2d.drawText(score, 40, 40, {color = '#FFFFD166', outlineWidth = 2})
    end,
})
```

#### Text style

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | number | `32` | The font size in canvas units: the height of the em square of a TrueType font. |
| `color` | Color | `'#FFFFFFFF'` | The text color. |
| `outlineWidth` | number | `0` | The outline width in canvas units, where 0 draws no outline. Every outline of the text draws under every fill, so an outline never covers the letters beside it. Outlines, blurs and glows reach at most the spread of the distance field of the font, less the smoothing of small text, and bitmap fonts have none. |
| `outlineColor` | Color | `'#FF000000'` | The outline color. |
| `shadowOffset` | Vec2 | `{0, 0}` | The offset of the drop shadow. |
| `shadowColor` | Color | `'#00000000'` | The shadow color. The shadow draws only when its alpha is above 0. The shadow of a bitmap font is the silhouette of its glyphs. |
| `shadowBlur` | number | `0` | Softens the shadow over this many canvas units. |
| `gradient` | table | none | Fills the glyphs with colors that blend from stop to stop across each line of the text, as [gradient text](../graphics/text.md#gradient-text) explains. The table takes `colors`, a list of 1 to 4 colors spread evenly, or `stops`, a list of 1 to 4 pairs of an offset from 0 to 1 and a color in increasing order, such as `{{0, '#FFFFF4C2'}, {0.5, '#FFF6C26B'}, {1, '#FF7A4A10'}}`, and `angle`, the direction in radians clockwise from the x axis, `math.pi / 2` by default, which runs from the top of each line down. The colors multiply `color`, so its alpha still fades the text. A draw with a gradient takes no `material`. |
| `align` | string | `'start'` | The alignment of each line inside the block. The values `'start'` and `'end'` are the sides where the lines of the paragraph begin and end: left and right for left-to-right text and the other way around for right-to-left text. The values `'left'`, `'center'` and `'right'` are fixed sides, and `'fill'` stretches the spaces of every wrapped line to reach both edges and leaves the last line of a paragraph at its start. |
| `maxWidth` | number | `0` | Wraps whole words at this width, where 0 never wraps. |
| `wrap` | boolean | `true` | Whether lines wrap at `maxWidth`. Without wrapping every line stays whole, and `maxWidth` only bounds the box that `minScale` fits the text into. |
| `balance` | string | `'lastLine'` | How the wrapped lines of a paragraph share its words: `'lastLine'` moves a word down so the last line never holds one word alone, `'allLines'` gives every line about the same width and `'none'` fills every line as far as it goes, as [balanced lines](../graphics/text.md#balanced-lines) explains. |
| `maxHeight` | number | `0` | The height of the box that `minScale` fits the text into, where 0 bounds no height. |
| `minScale` | number above 0, at most 1 | `1` | Draws text that does not fit its box smaller, down to this share of `size`, at the largest size where it fits: wrapped lines until they fit `maxHeight`, and text that does not wrap until its widest line fits `maxWidth` and its lines fit `maxHeight`. Text that fits at `size` keeps it, and text that never fits draws at the smallest size. The fitted layout is cached like any other, so text that stays the same fits once. |
| `lineSpacing` | number | `1.2` | The distance between lines as a multiple of the line height. |
| `lineHeight` | string | `'natural'` | How tall the lines are: `'natural'` gives each line its own height, which also grows with glyphs whose ink reaches past the metrics of their font, such as stacked marks, and `'uniform'` gives every line the height of the tallest, so the baselines keep one step. The [text guide](../graphics/text.md#line-heights) explains both. |
| `direction` | string | `'auto'` | The direction of every paragraph: `'auto'` takes the direction of its first strong letter, and `'leftToRight'` and `'rightToLeft'` force it. It decides the order of mixed runs and the side of `'start'`. |
| `language` | string | `''` | The BCP 47 language tag of the text, such as `'ar'`, `'fa'`, `'ur'` or `'sr'`, which the shaper uses to pick the forms a language prefers. |
| `bold`, `italic` | boolean | `false` | With a `FontFamily`, pick its bold and italic faces or synthesize them. A `Font` synthesizes them. |
| `underline`, `strike` | boolean | `false` | Draw a line under the text or through it, in its color, across every line it wraps into. |
| `anchor` | Vec2 | `{0, 0}` | The point of the block placed at `x`, `y`, as a share of its size. The value `{0.5, 0.5}` centers the text. |
| `rotation` | number | `0` | The rotation in radians. |
| `scale` | Vec2 | `{1, 1}` | Stretches the drawn block from its anchor point on each axis, without laying the text out again. The function `graphics2d.measureText` returns the stretched size for the same style. |
| `pixelSnap` | boolean | `false` | Moves every line so its left edge lands on a whole pixel of the destination, centered and right-aligned lines included, and puts its baseline on a whole pixel row. This keeps small text crisp and stops it from shimmering as it moves. It applies when neither the text nor the view of its canvas turns, and it never changes the layout. |
| `ligatures` | boolean | `true` | Joins letters such as f and i into one glyph where the font has a ligature for them, which suits prose. The value `false` keeps a glyph for every letter, which code, file names and the names of functions need. |
| `code` | boolean | `false` | Lays the text out as code, which keeps a glyph for every letter and breaks lines only between tokens, never inside a string that fits on a line or after the indentation of a line, as [code](../graphics/text.md#code) explains. |
| `colors` | table | none | Fills ranges of the text in colors of their own instead of `color`, as the syntax colors of code do. Each range is a table `{from, to, color}`, where `from` and `to` count code points from 0 and the range covers `from` up to `to`. The ranges follow each other in the order of the text without overlapping. The outline and the shadow keep their own colors, and the alpha of a range fades its characters. |

A wrong `gradient` raises one of these errors:

| Error | Cause |
| --- | --- |
| `A text gradient is a table with "stops" or "colors", such as {colors = {'#FFFFE9A0', '#FFC8861E'}}.` | The value is not a table. |
| `A gradient takes its colors from either "stops" or "colors".` | The table has both keys, or neither. |
| `A text gradient holds at most 4 color stops.` | The list has more than 4 entries. |
| `A gradient needs at least one color stop.` | The list is empty. |
| `The stops of a gradient are a list of offset and color pairs, such as {{0, '#FF000000'}, {1, '#FFFFFFFF'}}.` | A stop is not a pair. |
| `The stops of a gradient need offsets from 0 to 1 in increasing order.` | An offset is out of range or out of order. |
| `The angle of a text gradient must be a finite number of radians.` | The angle is infinite or not a number. |
| `A text with a gradient does not take a material.` | The draw also has a `material`. |
| `Unknown option "<key>".` | The table has another key. |

A `colors` that is not a list of tables raises `The option "colors" of a text is a list of ranges such as "{from = 0, to = 5, color = '#FFC8861E'}".`, a range that is not a table raises `Every range of the option "colors" of a text is a table such as "{from = 0, to = 5, color = '#FFC8861E'}".`, and ranges that end before they begin, overlap or go out of order raise `The colors of a text are ranges that each end after they begin and follow each other in the order of the text without overlapping.`.

A `size`, `maxWidth`, `maxHeight`, `minScale` or `lineSpacing` that is not a finite number raises `Text needs a finite size, maximum width, maximum height, minimum scale and line spacing.`. A `minScale` out of range raises `The "minScale" of a text style is a share of its size above 0 and at most 1.`.

#### graphics2d.measureText(font, text, style)

Returns the width and height of the text block that `graphics2d.drawText` would draw with the same arguments. The argument `font` can be a `Font`, a `FontFamily` or `nil` for the default font. Only the layout keys of `style` and its `scale` change the result, and its draw order keys change nothing.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        local width, height = graphics2d.measureText(nil, 'Paused', {size = 64})
        graphics2d.drawRect({960 - width / 2 - 20, 500 - 10, width + 40, height + 20}, '#C0000000')
        graphics2d.drawText(nil, 'Paused', 960 - width / 2, 500, {size = 64, layer = 1})
    end,
})
```

#### graphics2d.defaultFont()

Returns the `Font` that the engine uses when a text function receives `nil` as its font.

```lua
local graphics2d = require('haylen.graphics2d')

local font = graphics2d.defaultFont()
print(font:lineHeight(24))
```

### Vector images

A [`VectorImage`](graphics.md#vectorimage) of `haylen.graphics` draws sharp at any size and zoom. The [rendering guide](../2d/graphics.md#vector-images) explains how the engine rasterizes it at the scale it covers and keeps the rasters in a vector atlas.

#### graphics2d.drawVector(image, x, y, options)

Draws a vector image with its pivot at `x`, `y`, at its own size unless the options give one. The table `options` takes the keys of [`graphics2d.draw`](#graphics2ddrawtexture-x-y-options) but `source`, `partColors` and `effect`. A `partMask` raises `A vector image draws without a part mask.`, and an image without a document raises `Cannot draw a vector image without a document.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local heart = assets.vectorImage('icons/heart.svg')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        for index = 1, 8 do
            local size = 16 * index
            graphics2d.drawVector(heart, 40 + index * index * 12, 200, {width = size, height = size, color = '#FFFF8080', rotation = math.sin(haylen.elapsed()) * 0.2})
        end
    end,
})
```

### Groups and masks

A group draws everything between its two calls into an image, which then draws as one. So the parts of a character, a panel or an effect that overlap fade together instead of showing each other through. A mask draws its content only inside, or outside, a shape drawn with any draws. It goes through the coverage of the shape, so soft and smooth edges stay soft. The [rendering guide](../2d/graphics.md#groups-and-masks) explains what they cost. Groups and masks nest, and a canvas that ends, or a frame, closes the groups and masks it left open.

#### graphics2d.beginGroup(options)

Starts a group in the open canvas. The group sorts its draws among themselves like a canvas of its own. It draws its image at the place its options give among the draws of the canvas. The image is unlit and has no post-processing of its own, even in a canvas that has them. The clips of the canvas apply to the image and not to the draws inside, which start without clips. The table `options` is optional and also takes the keys of the [draw order](#draw-order) but `material`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `opacity` | number | `1` | The opacity of the whole image, from 0 to 1. |
| `dither` | number | `0` | Shows the opacity as a pattern of square cells of this size in units of the canvas, each of which shows whole or not at all, in the ordered pattern of four by four cells. The pattern stays put on what the canvas shows, so it moves with the world. The value `0` blends the opacity smoothly. |
| `filter` | list | none | A [filter](#filters) of the image, such as `{{blur = 4}, {saturate = 0.5}}`. |
| `mask` | table | none | A [mask](#group-masks) that cuts the image by a gradient or a texture. |

The image composites with the `blend` of the options, plain transparency by default. A blend from `'overlay'` on mixes the image with what the canvas drew below the group, as a layer of a drawing program does. A canvas with ambient light cannot do that and raises `A group that blends with what lies below draws in a canvas without ambient light.`. A group with `'opaque'` replaces everything below it with its image, transparent parts included. An opacity outside 0 to 1 raises `A group needs an opacity from 0 to 1.`, and a negative dither raises `A group needs a dither of zero or more.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local fade = 1

scene.push({
    update = function(self, dt)
        fade = math.max(0, fade - dt * 0.2)
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.beginGroup({opacity = fade, layer = 1})
        graphics2d.drawCircle(300, 120, 50, '#FFFF8040')
        graphics2d.drawCircle(340, 120, 50, '#FFFF8040')
        graphics2d.endGroup()
    end,
})
```

#### Filters

A filter changes what a group shows of what it drew. It is a list of functions, each a table with one key that names it, and they apply in their order, as the filters of a drawing program do:

| Function | Value | Meaning |
| --- | --- | --- |
| `blur` | number or table | Blurs the image over this radius in units of the canvas, or over the radius that a [progressive blur](#progressive-blurs) gives each point. |
| `brightness` | number | Multiplies the colors. The value `1` keeps them, `0` makes them black and values above 1 make them lighter. |
| `contrast` | number | Moves the colors away from the middle gray. The value `1` keeps them and `0` makes them all gray. |
| `saturate` | number | Scales the colors away from their gray. The value `1` keeps them, `0` makes them gray and values above 1 make them richer. |
| `grayscale` | number | Turns the colors gray, from `0`, which keeps them, to `1`. |
| `sepia` | number | Turns the colors brown like an old photograph, from `0` to `1`. |
| `invert` | number | Inverts the colors, from `0` to `1`, where `0.5` makes them all gray. |
| `hueRotate` | number | Turns every hue by an angle in radians. |
| `colorMatrix` | list | Twenty numbers, four rows of five. Each row gives the red, green, blue or alpha of the result as the sum of the red, green, blue and alpha of the color, each by its number, and the fifth number. |
| `dropShadow` | table | A shadow of the shape of the image under it, with `x` and `y`, the offset in units of the canvas, `blur`, its radius, and `color`, black by default. |

The color functions fold into one color matrix, blurs add up into one blur, a filter takes one progressive blur and the shadow stays apart, so a long list costs as much as one function of each kind. The colors grade the image first, the blur blurs the graded image and the shadow falls under the blurred one. A filter takes one drop shadow, so a second shadow is a group inside another group with a shadow of its own. A group with only colors costs nothing more than a plain group. A blur and a blurred shadow each render the image into smaller images over the area the group drew, as a [glass](#graphics2ddrawglassrect-options) does, so their cost follows that area and not the blur. The [rendering guide](../2d/graphics.md#filters-and-masks-of-groups) explains the cost on modest GPUs.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local photo = require('haylen.assets').texture('images/photo.png')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.beginGroup({filter = {{sepia = 0.6}, {contrast = 1.2}, {dropShadow = {y = 8, blur = 16, color = '#66000000'}}}})
        graphics2d.drawShape({40, 40, 320, 200}, {radius = 16, texture = photo})
        graphics2d.endGroup()
    end,
})
```

An item that is not a table raises the error of a wrong item type. A table that names no function, or more than one, raises `Item <n> of the option "filter" must name one filter function, such as {blur = 4}.` or `Item <n> of the option "filter" must name one filter function, and it names more.`, and an unknown name raises `Item <n> of the option "filter" names the unknown filter function "<name>".` with the names. A filter that is no list, such as `{blur = 4}`, raises `The option "filter" takes a list of filter functions, such as {{blur = 4}, {saturate = 0.5}}.`. A negative amount raises `The filter function "<name>" needs an amount of zero or more.`, and an amount of `grayscale`, `invert` or `sepia` past 1 adds `, up to 1`. A shadow with a negative blur raises `A drop shadow needs a finite offset and a blur of zero or more.`, a second shadow raises `A filter takes one drop shadow. Draw the group inside another group to give it a second one.`, and a color matrix of another length raises `The filter function "colorMatrix" takes a list of 20 numbers, four rows of five for the red, green, blue and alpha of the result.`.

#### Progressive blurs

The `blur` of a filter, of a [glass](#graphics2ddrawglassrect-options) and of the [post-processing](#post-process-options) takes a table for a blur whose radius changes from point to point, as the [effects guide](../graphics/effects.md#progressive-blur) explains:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | `'linear'` | Where the position of a point comes from: `'linear'` along a line, `'radial'` out from a center or `'map'` from the red of a texture. |
| `edge` | string | `'unbounded'` | The value `'unbounded'` mixes with what lies past the edges of the area, and `'bounded'` reads nothing past them and leaves what lies there sharp. |
| `from`, `to` | vector | `{0, 0}`, `{0, 1}` | The points of the positions 0 and 1 of a linear blur, as shares of the area. |
| `center` | vector | `{0.5, 0.5}` | The point of the position 0 of a radial blur. |
| `reach` | number or vector | `{0.5, 0.5}` | How far from the center a radial blur reaches the position 1, as a share of the width and of the height. |
| `stops` | list | required | From 1 to 8 stops `{offset, radius}`, by their offsets from 0 to 1, with the radius in units of the canvas. The radius eases from each stop to the next. |
| `image` | `haylen.Texture` | none | The texture of a blur of the kind `'map'`, such as a picture or the texture of a render target. |
| `area` | rectangle | the shape, the group or the view | The rectangle that the map lies over, in units of the canvas. |

A list without stops, or with more than eight, raises `The option "stops" of a blur takes from 1 to 8 stops.`. A blur of the kind `'map'` without a texture raises `The option "blur" of the kind "map" needs a texture in "image".`. Offsets out of order raise `The stops of a progressive blur need offsets from 0 to 1 in order.`, a negative radius raises `The stops of a progressive blur need radii of zero or more.`, equal points raise `A linear blur needs two different points, one where it starts and one where it ends.` and a reach that is not above 0 raises `A radial blur needs a center and a reach above 0.`.

#### Group masks

The `mask` of a group cuts its image by a gradient or a texture over an area, without a shape function of [`graphics2d.pushMask`](#graphics2dpushmaskdrawshape-options). The alpha of the gradient or the texture covers the image, so a gradient from white to transparent fades a list out at its end. The mask cuts the image before its filter, so a blurred and masked group blurs the cut edge too. The table takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `area` | Rect | `{0, 0, 0, 0}` | Where the gradient or the texture lies, in units of the canvas. |
| `gradient` | table | none | A gradient table, as [`image:fillGradient`](graphics.md#imagefillgradientgradient-area) takes it, laid over the area. |
| `image` | Texture | none | A texture stretched over the area. |
| `mode` | string | `'inside'` | `'inside'` shows the image where the mask covers, and `'outside'` where it does not. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.beginGroup({mask = {area = {40, 40, 300, 400}, gradient = {angle = math.pi / 2, colors = {'#FFFFFFFF', '#FFFFFFFF', '#00FFFFFF'}}}})
        for row = 0, 9 do
            graphics2d.drawText(nil, 'Row ' .. row, 60, 60 + row * 40, {size = 24})
        end
        graphics2d.endGroup()
    end,
})
```

A mask that is not a table raises `The option "mask" of a group takes a table, such as {area = rect, gradient = {colors = {'#FFFFFFFF', '#00FFFFFF'}}}.`, and a mask with both a gradient and a texture, or with neither, raises `The mask of a group needs a gradient or an image, and only one of them.`.

#### graphics2d.endGroup()

Ends the group that the last `graphics2d.beginGroup` began and draws its image. A call without an open group raises `The "endGroup" call has no matching "beginGroup".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({100, 100, 400, 300}, '#FF3A7D44')
        graphics2d.beginGroup({blend = 'overlay'})
        graphics2d.drawCircle(300, 250, 120, '#FFFFC080')
        graphics2d.endGroup()
    end,
})
```

#### graphics2d.pushMask(drawShape, options)

Calls the function `drawShape` at once to draw the shape of a mask with any draws, such as circles, sprites, text or meshes. Then everything until `graphics2d.popMask()` draws only inside that shape, or outside it with `mode = 'outside'`, as for round avatars, reveals, fog of war and shaped panels. The masked draws composite as one image like a group. The table `options` is optional and takes `mode`, `'inside'` by default or `'outside'`, `dither` and the keys of the [draw order](#draw-order) but `material`. A `dither` above 0 shows the coverage of the shape as a pattern of square cells of that size in units of the canvas, like the `dither` of a group, so the soft edge of a shape turns into a pattern of whole pixels, such as a tree that dissolves into a dither around a character behind it. A negative dither raises `A mask needs a dither of zero or more.`. In C++, `Renderer2D::pushMask(options)` begins the shape with a `Renderer2D::MaskOptions`, `Renderer2D::endMaskShape()` ends it and `Renderer2D::popMask()` ends the content.

The function `drawShape` cannot yield, and one that opens another canvas or leaves a group or a mask of its own open raises `The function that draws the shape of a mask must stay in its canvas and end every group and mask that it begins.`. An error that it raises goes on with its whole stack, and the mask it began ends with empty content as the error leaves `pushMask`, so the draws after a protected call that catches the error draw as they would without the mask. Inside a coroutine that the error ends, the mask ends when the coroutine closes.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local portrait = assets.texture('ui/portrait.png')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.pushMask(function()
            graphics2d.drawCircle(120, 120, 64, '#FFFFFFFF')
        end)
        graphics2d.draw(portrait, 120, 120)
        graphics2d.popMask()
    end,
})
```

#### graphics2d.popMask()

Ends the content of the mask that the last `graphics2d.pushMask` began and draws it. A call without an open mask raises `The "popMask" call has no matching "pushMask".`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({0, 0, 1920, 1080}, '#FF3A7D44')
        -- Fog of war covers everything outside the circle the player sees.
        graphics2d.pushMask(function()
            graphics2d.drawCircle(960, 540, 300, '#FFFFFFFF')
        end, {mode = 'outside', layer = 5})
        graphics2d.drawRect({0, 0, 1920, 1080}, '#E0000000')
        graphics2d.popMask()
    end,
})
```

### Components of nodes

The components `sprite2d`, `text2d`, `frame2d` and `light2d` of [2D nodes](nodes2d.md#components-of-2d-nodes) name their textures and fonts by their package paths. These functions hand them what code made, such as a texture drawn into a render target, a font that the app built or a sprite with an effect, which a saved description leaves out. A component of another type raises `This call needs a component of the type "<type>".`.

#### graphics2d.sprite(component)

Returns a copy of the [`Sprite2D`](#sprite2d) that a `sprite2d` component shows.

#### graphics2d.setSprite(component, sprite)

Shows a copy of the [`Sprite2D`](#sprite2d) in a `sprite2d` component, with what its properties do not describe, such as its effect or its material.

#### graphics2d.setTexture(component, texture)

Shows a texture in a `sprite2d` or a `frame2d` component, or shapes the light of a `light2d` component with it. The `texture` property of the component then names the package path of the texture, or nothing for a texture made in code, and a new path in it loads that texture instead.

#### graphics2d.setFont(component, font)

Draws the text of a `text2d` component in a font. No font raises `A text component needs a font.`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local card = tree:add({components = {sprite2d = {size = {64, 96}}}})
local sprite = card:component('sprite2d')
graphics2d.setTexture(sprite, graphics.whiteTexture())
local copy = graphics2d.sprite(sprite)
copy.flash = '#80FFFFFF'
graphics2d.setSprite(sprite, copy)
local title = tree:add({y = -60, components = {text2d = {text = 'Ace'}}})
graphics2d.setFont(title:component('text2d'), graphics2d.defaultFont())
```

### Image blends

An image blend mixes two textures through a pattern, such as the shader-based scene transitions do. Custom transitions and effects can use it too.

#### graphics2d.drawImageBlend(from, to, rect, options)

Draws the textures `from` and `to` over `rect`, mixed through a pattern that `progress` advances from `from` at 0 to `to` at 1. The textures of render targets sample upright on every graphics API. Both textures are required, and one that is missing raises `An image blend needs a texture to blend from and one to blend to.`. The table `options` also takes the keys of the [draw order](#draw-order) but `material`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `pattern` | string | `'dissolve'` | The pattern `'dissolve'` switches cells in random order with a soft edge, `'pixelate'` breaks `from` into growing blocks and brings `to` back out of them, and `'radial'` sweeps a hand clockwise from twelve o'clock. The pattern `'iris'` closes a circle on `from` to the color and opens it on `to`, and `'pageTurn'` curls `from` away like a page. The pattern `'mask'` shows `from` where `to` is opaque, or where it is transparent when `reversed`, going from `from` whole at 0 to masked at 1. |
| `progress` | number | `0` | From 0 to 1. |
| `center` | Vec2 | `{0.5, 0.5}` | The center of `'radial'` and `'iris'`, from `{0, 0}` at the top-left of the rectangle to `{1, 1}` at its bottom-right. |
| `cellSize` | number | `1` | The size of the dissolve cells in pixels of `from`. |
| `blockSize` | number | `48` | The size of the largest pixelate blocks in pixels of `from`. |
| `color` | Color | `'#FF000000'` | The color the iris passes through. |
| `reversed` | boolean | `false` | Sweeps the radial pattern counterclockwise, and shows `from` outside the mask of the `'mask'` pattern. |
| `angle` | number | `0` | The direction in radians that the page turn moves toward, where 0 points right and `math.pi / 2` points down. |

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local day = graphics.newRenderTarget(320, 180)
local night = graphics.newRenderTarget(320, 180)
local camera = graphics2d.newCamera()
camera.position = {160, 90}
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
    end,
    render = function(self)
        graphics2d.beginTarget(day, camera, {clear = '#FF87CEEB'})
        graphics2d.drawCircle(100, 60, 30, '#FFFFE060')
        graphics2d.beginTarget(night, camera, {clear = '#FF101830'})
        graphics2d.drawCircle(220, 50, 20, '#FFE0E0FF')

        graphics2d.beginScreen()
        local progress = (math.sin(time) + 1) / 2
        graphics2d.drawImageBlend(day.texture, night.texture, {100, 100, 640, 360}, {pattern = 'radial', progress = progress})
        graphics2d.drawImageBlend(day.texture, night.texture, {800, 100, 640, 360}, {pattern = 'dissolve', progress = progress, cellSize = 4})
        graphics2d.drawImageBlend(day.texture, night.texture, {100, 560, 640, 360}, {pattern = 'iris', progress = progress, center = {0.3, 0.4}, color = '#FFFFFFFF'})
        graphics2d.drawImageBlend(day.texture, night.texture, {800, 560, 640, 360}, {pattern = 'pageTurn', progress = progress, angle = math.pi})
    end,
})
```

### Metaballs

Metaballs merge nearby soft circles into one smooth shape, such as a liquid made of particles. The [rendering guide](../2d/graphics.md#metaballs) explains how the field draws.

#### graphics2d.drawMetaballs(points, radius, options)

Adds up a soft circle of `radius` around every point into a field, and draws the surface where the field reaches the threshold. The argument `points` is a flat list of positions, `{x1, y1, x2, y2, ...}`, so thousands of points need no table each, and the `positions` of a [`physics2d`](physics2d.md) fluid fill it directly. A lone circle shows exactly its radius at the default threshold, and two circles join when they come closer than about two and a half radii. The field of each call is a render target at half the resolution of the canvas, drawn with one instanced pass. The table `options` is optional and also takes the keys of the [draw order](#draw-order) but `material`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `color` | Color | `'#FFFFFFFF'` | The fill of the surface. |
| `outlineColor` | Color | `'#00000000'` | The color of the band of the field just above the threshold. |
| `outlineWidth` | number | `0` | The width of that band in field units, where a lone circle is 1 at its center. |
| `threshold` | number | `0.5` | The field value where the surface starts, between 0 and 1. Lower values make the shapes rounder and merge them sooner. |

A radius that is not positive raises `A metaball radius must be positive.`, and a threshold outside 0 to 1 raises `A metaball threshold must be between 0 and 1.`. A negative outline width, or one that takes the threshold past 1, raises `A metaball outline width must be zero or more and keep the threshold plus the width below 1.`. An odd number of values raises a `bad argument` error that ends with `metaball positions need two numbers per point`.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local drops = {}

scene.push({
    render = function(self)
        local time = haylen.elapsed()
        for index = 0, 199 do
            drops[index * 2 + 1] = math.cos(index * 2.4 + time) * math.sqrt(index) * 12
            drops[index * 2 + 2] = math.sin(index * 2.4 + time) * math.sqrt(index) * 9
        end
        graphics2d.beginWorld(camera)
        graphics2d.drawMetaballs(drops, 14, {color = '#E02080FF', outlineColor = '#FFA0E0FF', outlineWidth = 0.15, threshold = 0.5, layer = 1})
    end,
})
```

### Lights

Lights and occluders draw only in lit canvases, world or render target canvases with `ambientLight`. The module [`haylen.lighting2d`](lighting2d.md) explains the kinds of light, blend modes, masks and shadows, and the [rendering guide](../2d/graphics.md#lighting) explains the passes.

#### graphics2d.drawLight(light)

Draws a light into the light map of the open lit canvas, over the lights drawn before it. The argument `light` is a [`Light2D`](lighting2d.md#light2d) from `lighting2d.newLight`, which a scene makes once, or a table with the same keys. The keys are such as `type`, `x`, `y`, `radius`, `color`, `intensity`, `rotation`, `innerConeAngle`, `outerConeAngle`, `height`, `blend`, `itemMask`, `layerMin`, `layerMax` and the shadow settings. A light whose `visible` is `false` draws nothing. Lights drawn one after another with the same blend mode and texture draw in one call, so draw the lights of one kind together.

Drawing a light in any other canvas raises `Lights can only be drawn in a lit canvas, a world or render target canvas with ambient light.`. A value out of its range raises an error such as `A light intensity must be zero or positive.`.

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local beam = lighting2d.newLight({type = 'spot', x = 150, y = 50, radius = 400, rotation = 2.5, innerConeAngle = 0.15, outerConeAngle = 0.3, color = '#FF60A0FF', intensity = 1.5})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF202040'})
        graphics2d.drawRect({-400, -300, 800, 600}, '#FF5A8A50')
        graphics2d.drawLight({x = -100, y = 0, radius = 200, color = '#FFFFB060', intensity = 0.85 * lighting2d.flicker(haylen.elapsed())})
        graphics2d.drawLight(beam)
    end,
})
```

#### graphics2d.drawOccluder(occluder)

Draws an outline that blocks the lights with shadows of the open lit canvas. The argument `occluder` is an [`Occluder2D`](lighting2d.md#occluder2d) from `lighting2d.newOccluder`, or a table with its keys `points`, `closed`, `cull`, `mask`, `x`, `y`, `rotation`, `scaleX` and `scaleY`. Drawing an occluder outside a lit canvas raises `Occluders can only be drawn in a lit canvas, a world or render target canvas with ambient light.`, and too few points raise `An occluder needs at least 2 points, and 3 when it is closed.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF101018'})
        graphics2d.drawRect({-400, -300, 800, 600}, '#FF707070')
        graphics2d.drawRect({40, -30, 60, 60}, '#FF403028', {layer = 1})
        graphics2d.drawOccluder({points = {40, -30, 100, -30, 100, 30, 40, 30}, cull = 'counterClockwise'})
        graphics2d.drawOccluder({points = {{-200, 100}, {-100, 140}}, closed = false})
        graphics2d.drawLight({x = -150, y = 0, radius = 500, castsShadows = true, shadowFilter = 'pcf13', shadowSmoothness = 1})
    end,
})
```

#### graphics2d.lightTexture()

Returns the radial falloff `Texture`, 128 by 128 pixels, that `graphics2d.drawLight` uses when a light has no texture of its own. It is white, with an alpha that fades from the center to the edge, which also suits glows and soft shadows.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local glow = graphics2d.newSprite(graphics2d.lightTexture(), {x = 960, y = 540, width = 400, height = 400, color = '#80FFD080', blend = 'additive'})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        glow:draw()
    end,
})
```

#### graphics2d.hdrLighting()

Tells whether light maps hold light in floating point, which lets lights brighter than 1 brighten the scene beyond its unlit colors. It is `true` where the GPU device renders, blends and filters floating-point targets, and otherwise light stops at 1. Only where it is `true` does a canvas take the `highDynamicRange` of the [canvas options](#canvas-options).

```lua
local graphics2d = require('haylen.graphics2d')

local glare = graphics2d.hdrLighting() and 3 or 1
print('The sun shines with intensity ' .. glare)
graphics2d.beginWorld(graphics2d.newCamera(), {ambientLight = '#FF202030', highDynamicRange = graphics2d.hdrLighting()})
```

### Buffers that the GPU writes

A compute program of [`haylen.graphics`](graphics.md#computeprogram) can write sprites, meshes and lights into buffers, such as the particles of a simulation that runs on the GPU, and these functions draw them while the CPU never learns how many there are. Each draw reads its count from a draw record that a buffer of the usage `'indirect'` holds, which the same compute program writes, as the [RHI guide](../graphics/rhi.md#indirect-draws) explains. A buffer draw takes no part mask and no distortion, and the [rendering guide](../2d/graphics.md#buffers-that-the-gpu-writes) lays out the bytes of each record.

#### graphics2d.drawSpriteBuffer(texture, buffers, order)

Draws the sprites of a buffer on the texture in one draw call, in the [draw order](#draw-order) of `order`. The table `buffers` takes these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `instances` | `Buffer` | required | The records of the sprites, each 48 bytes as `graphics2d.packSprite` writes it, in a buffer of the usage `'vertex'`. |
| `arguments` | `Buffer` | required | A buffer of the usage `'indirect'` that holds the draw record: four 32-bit counts, 4 corners, the count of sprites, 0 and 0. |
| `offset` | integer | `0` | Where the draw record starts in `arguments`, a multiple of 4. |
| `standingY` | number | `0` | The y that a canvas that sorts by y sorts the whole draw by. |

A buffer of the wrong usage raises `The sprite records of a buffer draw lie in a buffer of the usage "vertex".` or `The draw arguments of a buffer draw lie in a buffer of the usage "indirect".`, a draw record past the end of its arguments raises `The draw record of a buffer draw takes 16 bytes of its arguments, from an offset that is a multiple of 4.`, a negative offset raises `The "offset" of "graphics2d.drawSpriteBuffer" must not be negative.`, and a part mask or a distortion raises `A sprite buffer draws without a part mask and without a distortion.`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local texture = graphics2d.lightTexture()
local sprites = {
    instances = graphics.newBuffer(graphics2d.packSprite(texture, {x = 100, y = 100, width = 64, height = 64}), {usage = {'vertex', 'storage'}, update = 'dynamic'}),
    arguments = graphics.newBuffer(string.pack('<I4I4I4I4', 4, 1, 0, 0), {usage = {'indirect', 'storage'}, update = 'dynamic'}),
}

scene.push({
    render = function(self)
        graphics2d.beginWorld(graphics2d.newCamera())
        graphics2d.drawSpriteBuffer(texture, sprites, {layer = 2})
    end,
})
```

#### graphics2d.drawMeshBuffer(texture, buffers, order)

Draws the triangles of a mesh of a buffer on the texture, or in the plain colors of its vertices when the texture is `nil`, in one draw call. Its edges draw as the triangles give them, without the fade of `graphics2d.drawMesh`. The table `buffers` takes these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `vertices` | `Buffer` | required | The vertices, each 20 bytes as `graphics2d.packMeshVertex` writes it, in a buffer of the usage `'vertex'`. |
| `indices` | `Buffer` | required | The 32-bit indices of the triangles, in a buffer of the usage `'index'`. |
| `arguments` | `Buffer` | required | A buffer of the usage `'indirect'` that holds the draw record: five 32-bit counts, the count of indices, 1, the first index, a base added to each index and 0. |
| `offset` | integer | `0` | Where the draw record starts in `arguments`, a multiple of 4. |
| `standingY` | number | `0` | The y that a canvas that sorts by y sorts the whole draw by. |

The errors name the role and the usage the same way, such as `The mesh indices of a buffer draw lie in a buffer of the usage "index".`, and its draw record takes 20 bytes.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local corners = graphics2d.packMeshVertex({x = 0, y = 0}) .. graphics2d.packMeshVertex({x = 80, y = 0, color = '#FF4080'}) .. graphics2d.packMeshVertex({x = 0, y = 80})
local mesh = {
    vertices = graphics.newBuffer(corners, {usage = {'vertex'}}),
    indices = graphics.newBuffer(string.pack('<I4I4I4', 0, 1, 2), {usage = {'index'}}),
    arguments = graphics.newBuffer(string.pack('<I4I4I4I4I4', 3, 1, 0, 0, 0), {usage = {'indirect'}}),
}

graphics2d.beginWorld(graphics2d.newCamera())
graphics2d.drawMeshBuffer(nil, mesh)
```

#### graphics2d.drawLightBuffer(buffers)

Draws the lights of a buffer into the light map of the open lit canvas in one draw call, over the lights drawn before it. The table `buffers` takes these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `light` | [`Light2D`](lighting2d.md#light2d) or table | a point light | The light whose blend, texture, item mask and layers every record shares, which a point or spot light without shadows is. |
| `lights` | `Buffer` | required | The records of the lights, each 144 bytes as `graphics2d.packLight` writes it, in a buffer of the usage `'vertex'`. |
| `arguments` | `Buffer` | required | A buffer of the usage `'indirect'` that holds the draw record: four 32-bit counts, 4 corners, the count of lights, 0 and 0. |
| `offset` | integer | `0` | Where the draw record starts in `arguments`, a multiple of 4. |

It raises what `graphics2d.drawLight` raises outside a lit canvas, the errors of the buffers of `graphics2d.drawSpriteBuffer`, and `The lights of a light buffer are point or spot lights without shadows, since a canvas places directional lights and shadows for each light it draws.` for another `light`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local lights = {
    light = {radius = 120},
    lights = graphics.newBuffer(graphics2d.packLight({x = 40, y = 40, radius = 120, color = '#FFFFB060'}), {usage = {'vertex'}}),
    arguments = graphics.newBuffer(string.pack('<I4I4I4I4', 4, 1, 0, 0), {usage = {'indirect'}}),
}

graphics2d.beginWorld(graphics2d.newCamera(), {ambientLight = '#FF202030'})
graphics2d.drawLightBuffer(lights)
```

#### graphics2d.packSprite(texture, sprite)

Returns the 48 bytes of the record of a sprite on the texture as a string, which a buffer of sprites holds and a compute program can copy and change. The table `sprite` takes the [sprite fields](#sprite-fields) of `graphics2d.drawBatch`.

```lua
local graphics2d = require('haylen.graphics2d')

local record = graphics2d.packSprite(graphics2d.lightTexture(), {x = 10, y = 20, width = 16, height = 16, color = '#FF8040'})
print(#record)
```

#### graphics2d.packMeshVertex(vertex)

Returns the 20 bytes of a vertex of a mesh as a string, from a table with the keys `x`, `y`, `u`, `v` and `color` of the vertices of [`graphics2d.drawMesh`](#graphics2ddrawmeshtexture-vertices-indices-order).

```lua
local graphics2d = require('haylen.graphics2d')

local vertex = graphics2d.packMeshVertex({x = 10, y = 20, u = 0.5, v = 0.5, color = '#FFFFFF'})
print(#vertex)
```

#### graphics2d.packLight(light)

Returns the 144 bytes of the record of a point or spot light as a string, from a [`Light2D`](lighting2d.md#light2d) or a table with its keys. A directional light or a light with shadows raises `A light of a light buffer is a point or spot light without shadows, since a canvas places directional lights and shadows for each light it draws.`.

```lua
local graphics2d = require('haylen.graphics2d')

local record = graphics2d.packLight({type = 'spot', x = 0, y = 0, radius = 200, rotation = 1.2})
print(#record)
```

#### graphics2d.pixelSize()

Returns the length in the coordinates of the next draw of one pixel of the destination, through the transforms pushed on the canvas, so a compute program that writes a mesh can fade its edges over one pixel by hand. It needs an open canvas.

```lua
local graphics2d = require('haylen.graphics2d')

graphics2d.beginWorld(graphics2d.newCamera())
print('A pixel spans ' .. graphics2d.pixelSize() .. ' units')
```

### Statistics and inspection

#### graphics2d.setDebugView(name)

Shows how the canvases of the screen cost the GPU in place of their picture, from the next frame until another call changes it. The name is `'overdraw'`, or `'none'` for the picture again.

The view `'overdraw'` shows how many draws cover each pixel. A frame starts white, and every draw darkens the pixels that it covers by one step: one layer is pale yellow, four are orange, eight are red and sixteen are dark red. A draw that covers a pixel costs the same whether you see it or not, so an invisible panel and the clear corners of a big picture count too. The draws inside a group count like the ones around it. The view leaves out the lights, the post-processing and the blurs, and what the app draws into a render target keeps its picture. The [performance guidance](../2d/graphics.md#performance-guidance) tells what to do about red places.

```lua
local graphics2d = require('haylen.graphics2d')

graphics2d.setDebugView('overdraw')
print(graphics2d.debugView()) -- overdraw
```

#### graphics2d.debugView()

Returns the name of the view that `graphics2d.setDebugView` or the console picked, `'none'` by default.

#### graphics2d.stats()

Returns a table with the counters of the renderer for the current frame. The draw counters grow while the frame is recorded, and the GPU counters are filled when the frame is submitted. So read them in `update` to see the totals of the frame before.

| Key | Meaning |
| --- | --- |
| `canvases` | Canvases begun. |
| `passes` | GPU render passes. |
| `drawCalls` | GPU draw calls. |
| `sprites` | Quads submitted: sprites, batch sprites, glyphs and particles. |
| `instances` | Sprite instances uploaded to the GPU. |
| `vertices` | Mesh and polygon vertices uploaded. |
| `indices` | Mesh and polygon indices uploaded. |
| `pathBuilds` | Fills and strokes of [paths](#path2d) whose triangles were built, which is 0 in a frame whose paths draw as they did before. |
| `lights` | Lights drawn. |
| `occluders` | Occluders drawn. |
| `shadows` | Shadow maps cast, one per light with shadows. |
| `textureSwitches` | Texture changes between draw calls. |
| `uploadedBytes` | Bytes uploaded to GPU buffers and to the textures that change in place, such as the atlases of fonts and of the UI and dynamic textures. |

```lua
local graphics2d = require('haylen.graphics2d')
local log = require('haylen.log')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local stats = graphics2d.stats()
        log.debug(stats.drawCalls .. ' draw calls, ' .. stats.sprites .. ' sprites')
    end,
})
```

#### graphics2d.drawn()

Returns the textured quads and blocks of text that the open canvas holds so far, in the order they were drawn. Each entry is a table with these fields:

| Field | Meaning |
| --- | --- |
| `x`, `y`, `width`, `height` | The bounds in the coordinates of the canvas. |
| `text` | The value `true` for a block of text. |
| `label` | The path of the texture of a sprite, on the first quad of each draw. |

- Every sprite and every quad of a batch or a nine-slice is one entry, a baked batch is one entry, and every text draw is one block.
- Plain shapes, such as rectangles and lines, the sprites and batches drawn with `graphics.whiteTexture()` and the draws with a distortion are left out.
- The bounds of a block of text reach a little past its letters, by the spread of the distance field of its glyphs.

It suits checks and tools that need to know where things draw, such as the bounds that the debug drawings outline. Without an open canvas it raises `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.`.

```lua
local graphics2d = require('haylen.graphics2d')
local log = require('haylen.log')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Score 120', 40, 40, {size = 48})
        for _, item in ipairs(graphics2d.drawn()) do
            log.debug(string.format('%s at %.0f, %.0f', item.text and 'Text' or item.label, item.x, item.y))
        end
    end,
})
```

#### graphics2d.addCanvasOverlay(fn, options)

Draws over every canvas just before it closes and returns a [`Connection`](signal.md), which ends the overlay with its `owner` too. The function `fn(kind)` runs once for each canvas of the frame, the canvases of the UI included, with the kind of the canvas, `'world'`, `'screen'` or `'target'`, and draws in the coordinates of that canvas with the clips, the tints and the layer offsets of the canvas cleared. It suits a tool that marks every canvas, such as a grid of the world or the outline of what each canvas covers, the way the debug drawings of the engine do. An overlay never runs while another overlay draws.

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | The default owner | The table or userdata whose end ends the overlay. |

```lua
local graphics2d = require('haylen.graphics2d')

-- Every world canvas shows the axes of the world through its own camera.
local axes = {}
graphics2d.addCanvasOverlay(function(kind)
    if kind == 'world' then
        graphics2d.drawLine(-1000, 0, 1000, 0, 2, '#FFFF4040')
        graphics2d.drawLine(0, -1000, 0, 1000, 2, '#FF40FF40')
    end
end, {owner = axes})
```

#### graphics2d.addDebugDrawer(name, fn, options)

Adds a drawer to the [debug drawing](debug.md#drawings) named `name`, as [`graphics3d.addDebugDrawer`](graphics3d.md#graphics3dadddebugdrawername-fn-options) does for the views of 3D. While the drawing is on, the engine calls `fn(kind)` in every canvas just before the canvas closes, where `kind` is `'world'`, `'screen'` or `'target'`. The function draws in the coordinates of the canvas, such as the path of an enemy or the cells of a navigation grid. The canvas of the UI and a canvas with `debugDrawings = false` never call it.

It returns the [`Connection`](signal.md#connection) of the drawer. Its method `disconnect` removes the drawer, and its property `blocked` holds it.

| Option | Default | Meaning |
| --- | --- | --- |
| `owner` | The default owner | The table or userdata whose end removes the drawer. |

An empty name raises a bad argument error with `a drawing needs a name`.

```lua
local debug = require('haylen.debug')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local level = {enemies = {{x = 100, y = 200, range = 120}}}
function level:enter()
    graphics2d.addDebugDrawer('ranges', function(kind)
        if kind ~= 'world' then
            return
        end
        for _, enemy in ipairs(self.enemies) do
            graphics2d.drawRing(enemy.x, enemy.y, enemy.range, 2 * graphics2d.canvasUnitSize(), '#C0FF4040')
        end
    end, {owner = self})
    debug.setDrawing('ranges', true)
end
scene.push(level)
```

#### Picks of the inspector

In development, a press on the screen picks what the app draws under it for the inspector of [`haylen.debug`](debug.md), which then shows it under its root `selected` and moves, scales and turns it with its handles. Sprites and the nodes of trees offer themselves, and any other draw takes part through its option `pick`, which names the table or the userdata that the pick selects, such as the object of the app that the draw shows. The functions [`draw`](#graphics2ddrawtexture-x-y-options), [`drawVector`](#graphics2ddrawvectorimage-x-y-options), [`drawShape`](#graphics2ddrawshaperect-options) and [`drawRect`](#graphics2ddrawrectrect-color-order), in its `order` table, take the option. The draw offers the rectangle that it covers, and the inspector edits the fields of the value, such as `x`, `y`, `rotation`, `scaleX` and `scaleY`, the way it edits a sprite. The option costs nothing while no pick runs, so a shipped app keeps it. Another type than a table or a userdata raises `The option "pick" takes the table or the userdata that the inspector selects when a press on the screen picks the draw.` while a pick runs.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local door = {x = 300, y = 200, width = 60, height = 120}
scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({door.x, door.y, door.width, door.height}, '#FF8A5A30', {pick = door})
    end,
})
```

## Camera2D

A `Camera2D` shows a part of the world for `graphics2d.beginWorld` and `graphics2d.beginTarget`. Its `position` is the point of the world it shows. A [camera rig](#camerarig2d) moves that position after a target, and `camera:update` advances the shake and the rotation smoothing. The [rendering guide](../2d/graphics.md#cameras-and-parallax) explains how following works. Vector and rectangle properties return copies, so assign a new value instead of changing a field of the returned one.

The methods measure the view with the screen, the visible design area of `viewport.visibleRect()`, and a `viewport` is a rectangle of that screen in design coordinates. Screen points, such as the pointer positions of [`haylen.input`](input.md), are in the same design coordinates. A render target canvas measures the view with the target instead, so for a camera used with `graphics2d.beginTarget` the methods describe the screen view unless the camera has a viewport.

### graphics2d.newCamera()

Returns a new `Camera2D` at 0, 0 with zoom 1. Without a viewport, its view always follows the current visible design area, so it stays right when the window is resized.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.zoom = {2, 2}

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawCircle(0, 0, 20, '#FFFFFFFF')
    end,
})
```

### graphics2d.blendCameras(from, to, amount)

Returns a new `Camera2D` between the views of `from` and `to`, where an `amount` of 0 gives the view of `from` and 1 the view of `to`. The position, offset, rotation and viewport move in a straight line, and the zoom changes at a steady rate. The result takes the other settings of `to`. Tween `amount` for a smooth cut between two cameras, such as from the player to a boss.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tween = require('haylen.tween')

local player = graphics2d.newCamera()
local boss = graphics2d.newCamera()
boss.position = {1200, 300}
boss.zoom = {0.5, 0.5}
local cut = {amount = 0}
tween.to(cut, 2, {amount = 1}, {ease = 'quadInOut'})

scene.push({
    render = function(self)
        graphics2d.beginWorld(graphics2d.blendCameras(player, boss, cut.amount))
        graphics2d.drawCircle(0, 0, 40, '#FF40A0FF')
        graphics2d.drawCircle(1200, 300, 120, '#FFFF4040')
    end,
})
```

### Properties

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | `{0, 0}` | The point of the world the view shows at its anchor. |
| `x`, `y` | number | `0` | The parts of the position. |
| `offset` | Vec2 | `{0, 0}` | Moves the view in world units after the limits, so it can show past them, for a look around or a nudge of a cutscene. |
| `anchor` | string | `'center'` | The value `'center'` puts the position at the center of the view, which zooms and turns around it. The value `'topLeft'` puts it at the top-left corner, and a camera rig then ignores its dead zone and drag margins. |
| `zoom` | Vec2 | `{1, 1}` | The scale of the view on each axis: 2 shows half the area at twice the size. It stays between `minZoom` and `maxZoom`, and an axis that is not a number raises `The camera zoom must be a number.`. |
| `minZoom`, `maxZoom` | number | `0.05`, `20` | The limits of every zoom change. The smallest zoom must be above 0 and not above the largest, or the assignment raises `The smallest zoom must be above 0 and not above the largest zoom.` or `The largest zoom must not be below the smallest zoom.`. |
| `rotation` | number | `0` | The rotation of the view in radians. |
| `rotationMode` | string | `'instant'` | How the view takes `rotation`: `'instant'` turns it at once, `'smooth'` eases the drawn rotation toward it at `rotationSmoothingSpeed`, the short way around, and `'upright'` keeps the view upright, ignoring `rotation` and the rotation of the shake. |
| `viewport` | Rect or nil | `nil` | The part of the screen the camera draws into, in design coordinates, for split screens and minimaps. It may reach past the edges of the screen, and the canvas then draws only the part on the screen with the view of the whole viewport. The value `nil` covers the whole visible area. |
| `limits` | Rect or nil | `nil` | The world area the view stays inside while a rig follows, a snap or a clamp. A limit smaller than the view centers the view on it. |
| `rotationSmoothingSpeed` | number | `5` | The rate per second of the rotation mode `'smooth'`. |
| `trauma` | number | `0` | The amount of shake, from 0 to 1, which decays over time. Assigning it sets the trauma directly. |
| `maxShakeOffset` | number | `24` | The shake offset in world units at full trauma. |
| `maxShakeAngle` | number | `0.05` | The shake rotation in radians at full trauma. |
| `shakeFrequency` | number | `25` | How fast the shake noise moves. Lower values sway, and higher values rattle. |
| `traumaDecay` | number | `1.5` | The trauma lost per second. |
| `pixelSnap` | boolean | `false` | Rounds the drawn position to whole view pixels at the current zoom, and the center of a view of an odd size down to a whole view pixel, which keeps pixel art from shimmering. |
| `viewSize` | Vec2 | the visible design size | Read only. The size of the viewport, or of the visible design area without one, at zoom 1. |

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.anchor = 'center'
camera.offset = {0, -40}
camera.rotation = 0.05
camera.minZoom = 0.5
camera.maxZoom = 3
camera.limits = {0, 0, 3584, 2304}
camera.rotationMode = 'smooth'
camera.rotationSmoothingSpeed = 4
camera.maxShakeAngle = 0.03
camera.traumaDecay = 2
camera.pixelSnap = true
print(camera.viewSize.x, camera.viewSize.y)
```

### camera:update(dt)

Decays the trauma by `traumaDecay` per second, computes the shake of this frame, fades the flash and eases the drawn rotation in the rotation mode `'smooth'`. Call it once per frame. A `dt` that is not finite or is negative raises `A camera moves forward by a number of seconds that is finite and not negative.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    update = function(self, dt)
        camera:update(dt)
    end,
})
```

### camera:addTrauma(amount)

Adds shake that moves in every direction. The trauma stays between 0 and 1, and the shake grows with the square of the trauma, so small hits stay subtle.

```lua
local graphics2d = require('haylen.graphics2d')
local timer = require('haylen.timer')

local camera = graphics2d.newCamera()
camera.maxShakeOffset = 16
camera.shakeFrequency = 18
timer.every(2, function() camera:addTrauma(0.6) end)
```

### camera:shake(amount, dx, dy)

Adds trauma that shakes the view only back and forth along the direction `dx`, `dy`, without turning it, until the trauma settles, such as a recoil along the line of a shot. A direction of zero length raises `The vector has no direction, because its length is zero.`, and `camera:addTrauma` shakes in every direction.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

local camera = graphics2d.newCamera()
timer.every(3, function() camera:shake(0.8, 1, 0) end)

scene.push({
    update = function(self, dt)
        camera:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-100, -100, 200, 200}, '#FFA04040')
        graphics2d.drawText(nil, string.format('Trauma %.2f', camera.trauma), -100, 120)
    end,
})
```

### camera:snapTo(x, y)

Moves the view to `x`, `y` at once, inside the limits, and puts the drawn rotation on `rotation`, such as when a level starts. A camera that a rig follows snaps with [`rig:snapTo`](#rigsnaptox-y), which moves the goal of the rig too.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.limits = {0, 0, 2000, 1200}
camera:snapTo(-500, -500)
print(camera.x, camera.y)
```

### camera:resetSmoothing()

Puts the drawn rotation on `rotation` at once, without easing it.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.rotationMode = 'smooth'
camera.rotation = 1.2
camera:resetSmoothing()
print(camera:renderRotation())
```

### camera:clampToLimits()

Moves the camera so its view stays inside `limits`. Without limits it does nothing.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.limits = {0, 0, 2000, 1200}
camera.position = {5000, 0}
camera:clampToLimits()
print(camera.x, camera.y)
```

### camera:zoomAt(factor, x, y)

Multiplies the zoom by `factor`, within the zoom limits, and keeps the world point under the screen point `x`, `y` in place. This is how the mouse wheel and pinch gestures zoom toward the pointer. It changes only the zoom and the position of the camera, so a camera rig that follows a target keeps that target and moves the view back to it at its next update. A factor that is not a number raises `The camera zoom must be a number.`.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.minZoom = 0.5
camera.maxZoom = 4

scene.push({
    enter = function(self)
        input.on('mouseScroll', function(event)
            local x, y = input.mousePosition()
            camera:zoomAt(event.scrollY > 0 and 1.1 or 1 / 1.1, x, y)
        end, {owner = self})
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-400, -300, 800, 600}, '#FF3A7D44')
    end,
})
```

### camera:shakeOffset()

Returns the shake offset of this frame as a `Vec2`, which `camera:update` computes. It is zero without trauma.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera:addTrauma(0.8)
camera:update(0.016)
local offset = camera:shakeOffset()
print(offset.x, offset.y)
```

### camera:flash(color, duration)

Covers the view with `color`, such as a white flash on a hit or a red one on damage. The alpha of the color fades out over `duration` seconds as `camera:update` advances it, fast at first and slowly at the end. Every world canvas of the camera draws it over what it holds, unshaded, and a new flash replaces the one that is fading.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    update = function(self, dt)
        if input.keyPressed('space') then
            camera:flash('#C0FFFFFF', 0.3)
            camera:addTrauma(0.5)
        end
        camera:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-200, -100, 400, 200}, '#FF3A7D44')
    end,
})
```

### camera:flashColor()

Returns the color that the flash covers the view with now, transparent once it faded.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera:flash('#C0FF0000', 0.5)
camera:update(0.1)
print(camera:flashColor().a)
```

### camera:renderPosition()

Returns the position the view is drawn from as a `Vec2`: the position plus the offset and the shake, rounded to whole view pixels when `pixelSnap` is `true`.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.offset = {10, 0}
local position = camera:renderPosition()
print(position.x, position.y)
```

### camera:renderRotation()

Returns the rotation the view is drawn with: the rotation, eased in the rotation mode `'smooth'`, plus the rotation of the shake, or 0 in the rotation mode `'upright'`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.rotationMode = 'smooth'
camera.rotation = 0.3

scene.push({
    update = function(self, dt)
        camera:update(dt)
    end,
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, string.format('Turning %.3f', camera:renderRotation()), 40, 40)
    end,
})
```

### camera:audioListener()

Returns the listener of audio that hears what the view shows, a table that [`audio.setListener`](audio.md#audiosetlistenerlistener) takes: its `position` is the position of the camera plus its offset at `z` 0, without its shake, with the directions of a 2D world, whose right is `+x`, and a `velocity` of zero, which a camera that moves sets itself for the Doppler effect.

```lua
local audio = require('haylen.audio')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    update = function(self, dt)
        camera.position = {640, 360}
        audio.setListener(camera:audioListener())
    end,
})
```

### camera:viewTransform()

Returns the `Transform2D` from [`haylen.math`](math.md) that maps world coordinates to view coordinates, where 0, 0 is the top-left corner of the view, with the zoom, rotation, offset and shake. Its inverse maps view coordinates back to the world.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.position = {100, 50}
camera.zoom = {2, 2}
local transform = camera:viewTransform()
local view = transform:apply({100, 50})
local world = transform:inverse():apply(view)
print(view.x, view.y, world.x, world.y)
```

### camera:visibleBounds()

Returns a `Rect2D` with the world area that the view covers, with the zoom, rotation, offset and shake.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.zoom = {2, 2}
local visible = camera:visibleBounds()
print(visible.x, visible.y, visible.width, visible.height)
```

### camera:worldToScreen(x, y)

Converts a world position to a screen point in design coordinates and returns `x, y`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    ui = function(self)
        local screenX, screenY = camera:worldToScreen(0, 0)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Origin', screenX, screenY)
    end,
})
```

### camera:screenToWorld(x, y)

Converts a screen point in design coordinates, such as the pointer position, to a world position and returns `x, y`.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        local worldX, worldY = camera:screenToWorld(input.mousePosition())
        graphics2d.drawCircle(worldX, worldY, 8, '#FFFFFF00')
    end,
})
```

### camera:screenRay(x, y)

Returns the world ray from the center of the view to the world point under the screen point `x`, `y`, as `x1, y1, x2, y2`. A raycast of [`haylen.spatial2d`](spatial2d.md) or [`haylen.physics2d`](physics2d.md) takes it to find what lies along the line of sight from the middle of the view to the pointer.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        local x1, y1, x2, y2 = camera:screenRay(input.mousePosition())
        graphics2d.drawLine(x1, y1, x2, y2, 2, '#FFFFFF00')
    end,
})
```

### camera:drawDebug(order)

Draws the view as the screen shows it and the limits. It draws in world coordinates, so it belongs in a world canvas, usually one of a camera that is zoomed out or of the camera itself, and [`rig:drawDebug`](#rigdrawdebugorder) adds what a rig follows. The table `order` is an optional [draw order](#draw-order).

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.limits = {-600, -400, 1200, 800}
local overview = graphics2d.newCamera()
overview.zoom = {0.4, 0.4}
overview.viewport = {1500, 20, 400, 240}
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
        camera.position = {math.cos(time) * 500, math.sin(time) * 300}
        camera:clampToLimits()
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF3A7D44')
        graphics2d.beginWorld(overview, {order = 1})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF3A7D44')
        camera:drawDebug()
    end,
})
```

### Split screen and minimaps

Every camera with a viewport draws into its own part of the screen, lit and post-processed canvases included, so one frame draws the world once per camera. Visibility bits leave details out of a minimap.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local viewport = require('haylen.viewport')

local left = graphics2d.newCamera()
local right = graphics2d.newCamera()
local leftRig = graphics2d.newCameraRig('follow', left)
local rightRig = graphics2d.newCameraRig('follow', right)
local minimap = graphics2d.newCamera()
minimap.zoom = {0.1, 0.1}
local players = {{x = -300, y = 0}, {x = 300, y = 100}}

local function drawWorld()
    graphics2d.drawRect({-3000, -2000, 6000, 4000}, '#FF3A7D44')
    for _, player in ipairs(players) do
        graphics2d.drawCircle(player.x, player.y, 32, '#FFFFFFFF')
        graphics2d.drawText(nil, 'Player', player.x, player.y - 60, {size = 24, visibility = 2})
    end
end

scene.push({
    update = function(self, dt)
        local area = viewport.visibleRect()
        left.viewport = {area.x, area.y, area.width / 2, area.height}
        right.viewport = {area.x + area.width / 2, area.y, area.width / 2, area.height}
        minimap.viewport = {area.x + area.width / 2 - 150, area.y + 20, 300, 180}
        leftRig:update(players[1].x, players[1].y, dt)
        rightRig:update(players[2].x, players[2].y, dt)
        players[1].x = players[1].x - 60 * dt
    end,
    render = function(self)
        graphics2d.beginWorld(left, {ambientLight = '#FFB0B0C0'})
        drawWorld()
        graphics2d.drawLight({x = players[1].x, y = players[1].y, radius = 300})
        graphics2d.beginWorld(right)
        drawWorld()
        graphics2d.beginWorld(minimap, {order = 1, visibilityMask = 1})
        drawWorld()
    end,
})
```

## CameraRig2D

A `CameraRig2D` moves a camera after a target, as the [rendering guide](../2d/graphics.md#cameras-and-parallax) explains. Its kind decides how. A rig of the kind `'follow'` follows the target through the dead zone, the drag margins, the look-ahead, the smoothing and the limits of the camera, and frames several targets. A rig of the kind `'zones'` follows the same way and gives the camera the limits, zoom and offset of the zone the target is in, easing into a zone it enters. A rig of the kind `'rail'` follows the point of its rail nearest to the target. The rig keeps its camera alive, and the camera keeps its own shake and rotation, which `camera:update` advances.

### graphics2d.newCameraRig(kind, camera, options)

Returns a new `CameraRig2D` of the kind `kind`, `'follow'`, `'zones'` or `'rail'`, that moves `camera`. The table `options` is optional. Every kind takes the options of following, which are also properties of the rig:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `smoothing` | string | `'off'` | How the view moves toward the goal, and the zoom of `rig:frame` with it: `'off'` jumps there, `'position'` eases there at `smoothingSpeed` and stops at the limits of the camera, and `'positionAndLimits'` eases into the limits too. |
| `smoothingSpeed` | number | `5` | The rate of the smoothing per second. |
| `deadZone` | Vec2 | `{0, 0}` | The width and height in world units of the area around the view center where the target moves without moving the view. A negative value raises `The dead zone of a camera rig cannot be negative.`. |
| `dragHorizontal`, `dragVertical` | boolean | `false` | Let the target move inside the drag margins on that axis before the view follows. |
| `dragMargins` | table | `{0.2, 0.2, 0.2, 0.2}` | How far the target moves from the view center on each side, in shares of half the view, as `{left, top, right, bottom}` or `{left = 0.2, ...}`. Reading it returns a table with named fields, and a negative margin raises `The drag margins of a camera rig cannot be negative.`. |
| `dragOffset` | Vec2 | `{0, 0}` | Where the target rests on an axis that does not drag, from -1 on the right or bottom margin to 1 on the left or top margin, such as ahead of a character that faces right. |
| `lookAheadTime` | number | `0` | Seconds of target velocity that the view leads the target by. |
| `maxLookAhead` | number | `200` | The largest look-ahead distance in world units. |
| `lookAheadSmoothingSpeed` | number | `4` | The rate at which the look-ahead follows the velocity, so a sudden stop does not jerk the view back. |

A rig of the kind `'zones'` also takes these options:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `limits` | Rect | none | The limits of the camera outside every zone. |
| `zoom` | number or Vec2 | `1` | The zoom of the camera outside every zone. |
| `blendTime` | number | `0.5` | The seconds the camera takes to ease into a zone it enters. |
| `zones` | list | none | Zones to add, as `rig:addZone` takes them. |

A rig of the kind `'rail'` also takes `rail`, the points of its rail as a list `{x1, y1, x2, y2, ...}` or a float buffer, as `rig:setRail` takes them. Without a rail it follows the target itself. An option of another kind raises `Unknown option "<key>".`, and a negative blend time or a zoom that is not positive raises `A camera rig needs a blend time of zero or more and a positive zoom.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.limits = {0, 0, 3584, 2304}
local rig = graphics2d.newCameraRig('follow', camera, {smoothing = 'position', smoothingSpeed = 6, dragHorizontal = true, dragMargins = {0.3, 0.2, 0.3, 0.2}, lookAheadTime = 0.3})
local player = {x = 400, y = 300}
rig:snapTo(player.x, player.y)

scene.push({
    update = function(self, dt)
        player.x = player.x + 200 * dt
        rig:update(player.x, player.y, dt)
        camera:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawCircle(player.x, player.y, 24, '#FFFFFFFF')
        rig:drawDebug({layer = 10})
    end,
})
```

### Properties

Besides the options of following, a rig has these properties:

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `kind` | string | read | The kind of the rig: `'follow'`, `'zones'` or `'rail'`. |
| `camera` | Camera | read | The camera the rig moves. |
| `zone` | string or nil | read | The name of the zone the target is in, always `nil` for a rig without zones. |
| `zoneCount` | integer | read | The number of zones, always 0 for a rig without zones. |
| `zones` | list | read | A new list of the zones, each a table with `name`, `area`, `limits`, `zoom`, `offset` and `priority` as `rig:addZone` takes it, empty for a rig without zones. |
| `options` | table | read | A new table with every option of the rig, as `graphics2d.newCameraRig` and `rig:configure` take them: the options of following, with `limits`, `zoom`, `blendTime` and `zones` on a rig of the kind `'zones'` and `rail` on a rig of the kind `'rail'` that has one. |
| `blendTime` | number | read and write | The seconds the camera takes to ease into a zone. Setting it on a rig of another kind raises `Only a camera rig of the kind "zones" has zones.`. |

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
local rig = graphics2d.newCameraRig('zones', camera, {zones = {{name = 'cave', area = {0, 0, 900, 600}}}})
rig.blendTime = 0.8
rig.smoothing = 'position'
print(rig.kind, rig.camera == camera, rig.zone, rig.zoneCount, rig.blendTime)
```

### rig:configure(options)

Changes the options that the table `options` names and keeps the others. It takes what `graphics2d.newCameraRig` takes for the kind of the rig and raises the same errors, and a list of `zones` takes the place of every zone the rig has. Options that fail leave the whole rig as it was.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
local rig = graphics2d.newCameraRig('zones', camera, {zones = {{name = 'cave', area = {0, 0, 900, 600}}}})
local saved = rig.options

rig:configure({blendTime = 0.2, zones = {{name = 'boss', area = {0, 0, 1200, 600}, zoom = 0.8}}})
print(rig.zones[1].name)

rig:configure(saved)
print(rig.zones[1].name)
```

### rig:update(x, y, dt)

Moves the camera after the target `x`, `y` for a frame of `dt` seconds. The goal of the view stays put while the target moves inside the dead zone and the drag margins. It leads the target by its velocity with the look-ahead and rests at the drag offset on axes that do not drag. The position eases toward the goal with the smoothing of the rig and stays inside the limits of the camera. A rig of the kind `'zones'` first picks the zone of the target and eases the limits, zoom and offset of the camera toward it, and a rig of the kind `'rail'` follows the point of its rail nearest to the target. Like `rig:frame` and `camera:update`, it raises `A camera moves forward by a number of seconds that is finite and not negative.` for any other `dt`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local rig = graphics2d.newCameraRig('zones', camera, {smoothing = 'positionAndLimits', limits = {0, 0, 4000, 1200}, zones = {
    {name = 'cave', area = {0, 0, 900, 600}, zoom = 1.5},
    {name = 'arena', area = {1800, 0, 1200, 900}, zoom = 0.75, offset = {0, -80}},
}})
local player = {x = 100, y = 300}

scene.push({
    update = function(self, dt)
        player.x = player.x + 120 * dt
        rig:update(player.x, player.y, dt)
        camera:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawCircle(player.x, player.y, 20, '#FFFFD040')
    end,
})
```

### rig:frame(points, padding, dt)

Follows the middle of a list of points and zooms the camera until they fit inside the view with `padding` world units around them, within the zoom limits of the camera. Use it for games that keep several players, or a player and a boss, in view. The zoom eases like the position unless the smoothing is `'off'`. Only a rig of the kind `'follow'` frames, and another kind raises `Only a camera rig of the kind "follow" frames points.`. An empty list raises `Framing needs at least one point.`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.minZoom = 0.25
camera.maxZoom = 2
local rig = graphics2d.newCameraRig('follow', camera, {smoothing = 'position'})
local players = {{x = 0, y = 0}, {x = 600, y = 200}}
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
        players[2].x = 600 + math.sin(time) * 900
        rig:frame({{players[1].x, players[1].y}, {players[2].x, players[2].y}}, 120, dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        for _, player in ipairs(players) do
            graphics2d.drawCircle(player.x, player.y, 32, '#FF40A0FF')
        end
    end,
})
```

### rig:snapTo(x, y)

Moves the view to `x`, `y` at once, inside the limits of the camera, without smoothing or look-ahead, and makes `x`, `y` the goal and the last target of the rig, such as after a teleport or when a level starts.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
camera.limits = {0, 0, 2000, 1200}
local rig = graphics2d.newCameraRig('follow', camera, {smoothing = 'position'})
rig:snapTo(-500, -500)
print(camera.x, camera.y)
```

### rig:resetSmoothing()

Puts the view where the rig wants it now, without easing the position or the rotation.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
local rig = graphics2d.newCameraRig('follow', camera, {smoothing = 'position'})
rig:update(900, 600, 0.016)
rig:resetSmoothing()
print(camera.x, camera.y)
```

### rig:align()

Recenters the rig on the last target, as if the target had just been reached, and lets the smoothing ease the view there. Use it when the drag margins should stop holding the view back.

```lua
local graphics2d = require('haylen.graphics2d')

local camera = graphics2d.newCamera()
local rig = graphics2d.newCameraRig('follow', camera, {smoothing = 'position', dragHorizontal = true})
rig:update(300, 0, 0.016)
rig:align()
```

### rig:drawDebug(order)

Draws the box where the target moves without moving the view, with a cross on the last target. It draws in world coordinates, so it belongs in a world canvas, next to [`camera:drawDebug`](#cameradrawdebugorder), and draws nothing for a camera anchored at its top-left corner. The table `order` is an optional [draw order](#draw-order).

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
camera.limits = {-600, -400, 1200, 800}
local rig = graphics2d.newCameraRig('follow', camera, {deadZone = {200, 120}})
local overview = graphics2d.newCamera()
overview.zoom = {0.4, 0.4}
overview.viewport = {1500, 20, 400, 240}
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
        rig:update(math.cos(time) * 500, math.sin(time) * 300, dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF3A7D44')
        graphics2d.beginWorld(overview, {order = 1})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF3A7D44')
        camera:drawDebug()
        rig:drawDebug()
    end,
})
```

### rig:addZone(zone)

Adds a zone to a rig of the kind `'zones'`, in place of the zone of the same name, from a table with these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | required | The name of the zone. |
| `area` | Rect | required | Where the zone is. |
| `limits` | Rect | the area | The limits of the camera inside the zone. |
| `zoom` | number or Vec2 | the zoom of the rig | The zoom inside the zone. |
| `offset` | Vec2 | `{0, 0}` | The offset of the camera inside the zone. |
| `priority` | number | `0` | Where zones overlap, the zone of higher priority wins. |

A zone without a name or without an area of a positive size raises `A camera zone needs a name and an area of a positive size.`, a zoom that is not positive raises `The camera zone "<name>" needs a positive zoom.`, and a rig of another kind raises `Only a camera rig of the kind "zones" has zones.`.

```lua
local graphics2d = require('haylen.graphics2d')

local rig = graphics2d.newCameraRig('zones', graphics2d.newCamera())
rig:addZone({name = 'shop', area = {2400, 0, 600, 400}, zoom = 2, priority = 1})
```

### rig:removeZone(name)

Removes the zone named `name`.

```lua
local graphics2d = require('haylen.graphics2d')

local rig = graphics2d.newCameraRig('zones', graphics2d.newCamera(), {zones = {{name = 'cave', area = {0, 0, 900, 600}}}})
rig:removeZone('cave')
print(rig.zoneCount)
```

### rig:clearZones()

Removes every zone.

```lua
local graphics2d = require('haylen.graphics2d')

local rig = graphics2d.newCameraRig('zones', graphics2d.newCamera(), {zones = {{name = 'cave', area = {0, 0, 900, 600}}}})
rig:clearZones()
```

### rig:setRail(points)

Sets the rail of a rig of the kind `'rail'` from a list `{x1, y1, x2, y2, ...}` or a float buffer. A rail of fewer than two points raises `A camera rail needs two points or more.`, and a rig of another kind raises `Only a camera rig of the kind "rail" has a rail.`.

```lua
local graphics2d = require('haylen.graphics2d')

local rig = graphics2d.newCameraRig('rail', graphics2d.newCamera())
rig:setRail({0, 600, 2000, 600, 3000, 300})
```

### rig:project(x, y)

Returns the point of the rail nearest to `x`, `y`, or the point itself for a rig without a rail.

```lua
local graphics2d = require('haylen.graphics2d')

local rig = graphics2d.newCameraRig('rail', graphics2d.newCamera(), {rail = {0, 600, 2000, 600}})
print(rig:project(500, 100))
```

## Pointer2D

The pointers over a node with a [`pointer2d`](nodes2d.md#pointer2d) component, which the [guide of pointers over nodes](../2d/pointer.md) explains. Every method and property but `component` raises a sentence once the node or its component is gone.

| Property | Type | Meaning |
| --- | --- | --- |
| `component` | [`Component`](nodes.md#component) | The component `pointer2d`. Read-only. |
| `hovered` | boolean | Whether the mouse, a pen that hovers or an aim is over it. Read-only. |
| `pressed` | boolean | Whether a pointer presses it. Read-only. |
| `dragging` | boolean | Whether a pointer drags it. Read-only. |

### graphics2d.pointer(component)

Returns the `Pointer2D` of a [`Component`](nodes.md#component) of the type `pointer2d`. A component of another type raises `A pointer handle needs a "pointer2d" component.`.

```lua
local graphics2d = require('haylen.graphics2d')

local pointer = graphics2d.pointer(lever:addComponent('pointer2d'))
pointer:on('click', function(event) print(event.node.name) end, {owner = self})
```

### graphics2d.point(tree, position, kind, options)

Hands the nodes of a [`NodeTree2D`](nodes2d.md#nodetree2d) a pointer that the app aims at the `position`, a point of the world, such as the cursor of a gamepad, and returns whether a node with a `pointer2d` takes it. The `kind` is `'move'`, `'down'`, `'up'`, `'cancel'` or `'leave'`. The nodes lie over each other by their layers and then in the order of the tree.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `id` | integer | `0` | The number of the pointer among those of its device. |
| `device` | string | `'mouse'` | `'mouse'`, `'touch'` or `'pen'`. |
| `button` | string | `'left'` | The button that goes down or up. |

### pointer:on(event, listener, options)

Calls the listener with one table for every event of the name and returns a [`Connection`](events.md#connection), which ends with the `owner` of the options. An unknown name raises an error that ends with `(unknown value '<name>')`.

| Event | When |
| --- | --- |
| `'enter'`, `'move'`, `'leave'` | A pointer that hovers comes over the component, meets another point or node of it, or goes away. |
| `'press'`, `'release'` | A pointer presses it and lets go, wherever it is by then. |
| `'click'` | A press and its release both met the component, without a drag, a pinch or a long press between them. |
| `'longPress'` | A press rested for the time of the long press of the [gestures](input.md#gestures). No click follows it. |
| `'dragStart'`, `'drag'`, `'dragEnd'` | A press travelled past the slop on a component whose `drag` is not `'none'`, went on, and ended. |
| `'pinchStart'`, `'pinch'`, `'pinchEnd'` | Two fingers pressed a component whose `pinch` is `true`, moved, and one of them lifted. |

| Field | Type | Meaning |
| --- | --- | --- |
| `device` | string | `'mouse'`, `'touch'` or `'pen'`. |
| `id` | integer | The number of the pointer among those of its device. |
| `button` | string | The mouse button of a press. |
| `modifiers` | table | The modifier keys held, the booleans `shift`, `control`, `alt` and `super`. |
| `node` | `Node2D` | The node that the pointer hovers over or clicked, or the one that the press started on for every other event of the press. A component with a `shape` of its own tells its node. |
| `point` | Vec2 | The point of the world that the event is about: the last one that the pointer met, the grabbed point where a drag took it, or the middle of the fingers of a pinch. |
| `clicks` | integer | For a click, how many followed each other quickly, 1 for a single one, and 0 for other events. |
| `cancelled` | boolean | Whether a release, a drag or a pinch ended without the person letting go, such as by `pointer:cancel()` or a node that went off. |
| `travel`, `delta` | Vec2 | The units of the world that a drag or the middle of a pinch moved since it started and since the last event. |
| `scale` | number | How far the fingers of a pinch are apart, as a share of where they started, always above 0, and 1 for other events. Fingers that meet in one point keep the last `scale` and `rotation`. |
| `rotation` | number | How far the fingers of a pinch turned, in radians, clockwise on the screen as the `rotation` of a node. |

A listener may remove the node, cancel the pointer or cast another one.

### pointer:cancel()

Ends every press, drag and pinch on the component as cancelled, and puts a node that a drag moved back where the drag took it. The pointers do nothing more there until they press again.

```lua
if input.pressed('cancel') and pointer.dragging then
    pointer:cancel()
end
```

## PixelCanvas2D

A `PixelCanvas2D` renders pixel art at a low resolution and draws it scaled up, scrolling smoothly while every pixel stays whole, as the [rendering guide](../2d/graphics.md#cameras-and-parallax) explains.

### graphics2d.newPixelCanvas(width, height, options)

Returns a new `PixelCanvas2D` of `width` by `height` pixels. The option `smooth`, `true` by default, shifts the image by the part of a pixel that the camera lies between, while the view of the camera is not turned. A size under one pixel raises `A pixel canvas needs a width and a height of one pixel or more.`, a side longer than the largest texture of the device less a border of one pixel on each side raises `A pixel canvas has at most <largest> pixels on a side on this device, and <width> by <height> pixels is larger.`, and a size that is not a 32-bit integer raises a `bad argument` error that ends with `integer out of range`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local pixels = graphics2d.newPixelCanvas(320, 180)
local camera = graphics2d.newCamera()

scene.push({
    update = function(self, dt)
        camera.x = camera.x + 7 * dt
    end,
    render = function(self)
        pixels:begin(camera, {clear = '#FF101418'})
        graphics2d.drawRect({0, 0, 16, 16}, '#FFFFD040')
    end,
    ui = function(self)
        graphics2d.beginScreen()
        local area = graphics2d.canvasBounds()
        pixels:draw(area.x, area.y, area.width, area.height)
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | integer | read | The size in pixels. |
| `texture` | Texture | read | The image, one pixel larger on every side. |

```lua
local graphics2d = require('haylen.graphics2d')

local pixels = graphics2d.newPixelCanvas(320, 180, {smooth = false})
print(pixels.width, pixels.height, pixels.texture.width)
```

### canvas:begin(camera, options)

Opens a render target canvas of the image through `camera` at whole pixels, with the options of [`graphics2d.beginTarget`](#graphics2dbegintargettarget-camera-options). The viewport of the camera is left out.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local pixels = graphics2d.newPixelCanvas(160, 90)
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        pixels:begin(camera, {sort = 'y'})
        graphics2d.drawCircle(0, 0, 8, '#FFFFFFFF')
    end,
})
```

### canvas:draw(x, y, width, height, order)

Draws the image over the rectangle `x`, `y`, `width`, `height` of the open canvas, such as the screen, with an optional [draw order](#draw-order).

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local pixels = graphics2d.newPixelCanvas(160, 90)

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        pixels:draw(0, 0, 1920, 1080, {layer = -1})
    end,
})
```

### canvas:fraction()

Returns the part of a pixel, on each axis, that the camera lay between at the last `begin`, which the draw shifts the image by. It is 0 on both axes with `smooth` off and while the view of the camera is turned.

```lua
local graphics2d = require('haylen.graphics2d')

local pixels = graphics2d.newPixelCanvas(160, 90)
print(pixels:fraction())
```

## Parallax2D

A `Parallax2D` is a layer that scrolls at its own rate as the camera moves, which suggests depth, for any texture and outside Tiled maps too. It draws its texture at its position moved by its offset, and repeats it on the axes that repeat until it covers the part of the world that the camera shows. Vector and rectangle properties return copies.

### graphics2d.newParallax(texture, properties)

Returns a new `Parallax2D` that draws `texture`. The table `properties` is optional and holds properties of the layer from the table below, each assigned through its setter, so a misspelled key raises `The type "haylen.Parallax2D" has no writable property "<key>".`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local stripes = graphics.newRenderTarget(256, 128)
local clouds = graphics2d.newParallax(stripes.texture, {scrollScale = {0.3, 0.3}, repeatX = true, autoscroll = {-20, 0}, color = '#C0FFFFFF'})
local stripeCamera = graphics2d.newCamera()
stripeCamera.position = {128, 64}

scene.push({
    update = function(self, dt)
        camera.x = camera.x + 120 * dt
        clouds:update(dt)
    end,
    render = function(self)
        graphics2d.beginTarget(stripes, stripeCamera, {clear = '#00000000'})
        graphics2d.drawCircle(80, 64, 50, '#FFFFFFFF')
        graphics2d.drawCircle(150, 70, 40, '#FFFFFFFF')

        graphics2d.beginWorld(camera)
        clouds:draw(camera, {layer = -1})
        graphics2d.drawRect({-2000, 100, 4000, 400}, '#FF3A7D44')
    end,
})
```

### Properties

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `texture` | Texture | the argument | The texture to draw. |
| `source` | Rect | empty | The region of the texture in pixels. An empty rectangle covers the whole texture, and a region that reaches past the texture shows it again by its `wrap`. |
| `position` | Vec2 | `{0, 0}` | Where the layer sits in the world while the camera shows the world origin. |
| `size` | Vec2 | `{0, 0}` | The drawn size of one copy, or the size of the source when zero. |
| `scrollScale` | Vec2 | `{1, 1}` | How much the layer follows the world on each axis. 1 moves with the world, 0 stays still on the screen, and values between look farther away. Values above 1 look closer than the world. |
| `repeatX`, `repeatY` | boolean | `false` | Repeat the texture on that axis to fill the view. A layer that repeats across alone takes a texture with `wrapU = 'repeat'`, never `wrap = 'repeat'`: a texture that wraps down too blends its bottom row into its top edge, which shows as a thin line over a strip of hills whose top is clear. A layer that repeats down alone takes `wrapV` for the same reason. |
| `repeatSize` | Vec2 | `{0, 0}` | The distance between copies, or the drawn size when zero. |
| `autoscroll` | Vec2 | `{0, 0}` | The world units per second that the layer scrolls by itself, such as drifting clouds. |
| `limits` | Rect or nil | `nil` | The camera positions in world units where the layer scrolls. Outside them the layer stays as it was at the edge. |
| `color` | Color | `'#FFFFFFFF'` | Multiplies the texture color. |

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local hills = graphics2d.newParallax(graphics.whiteTexture(), {size = {512, 128}})
hills.source = {0, 0, 1, 1}
hills.position = {0, -200}
hills.scrollScale = {0.2, 1}
hills.repeatX = true
hills.repeatY = false
hills.repeatSize = {600, 128}
hills.limits = {-4000, -1000, 8000, 2000}
hills.color = '#FF6080A0'
print(hills.texture.width, hills.autoscroll.x)
```

### parallax:update(dt)

Advances the autoscroll by `dt` seconds.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local clouds = graphics2d.newParallax(graphics.whiteTexture(), {autoscroll = {-20, 0}})

scene.push({
    update = function(self, dt)
        clouds:update(dt)
    end,
})
```

### parallax:scrolled()

Returns the distance that the autoscroll moved the layer so far, as a `Vec2`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local clouds = graphics2d.newParallax(graphics.whiteTexture(), {autoscroll = {-20, 0}})
clouds:update(2)
print(clouds:scrolled().x)
```

### parallax:offset(camera)

Returns how far the layer is moved from where the world would put it, as `x, y` in world units. The offset also moves anything else with the layer, such as a baked static batch drawn with `graphics2d.drawStatic(batch, x, y)`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local baked = graphics2d.newSpriteBatch(graphics.whiteTexture())
for index = 0, 20 do
    baked:add({x = index * 180, y = 180, width = 12, height = 80, color = '#FF203020'})
end
local fence = baked:bake()
local fenceLayer = graphics2d.newParallax(graphics.whiteTexture(), {scrollScale = {1.3, 1}})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        local x, y = fenceLayer:offset(camera)
        graphics2d.drawStatic(fence, x, y, {layer = 1})
    end,
})
```

### parallax:draw(camera, order)

Draws the layer in the open canvas, moved by how `camera` sees it, with the repeated axes covering the whole [area that the draw may show](#graphics2ddrawbounds), in a render target canvas and under a transform too. The table `order` is an optional [draw order](#draw-order).

A layer without a texture raises `A parallax layer needs a texture to draw.`, and a repeated copy without a size raises `A parallax layer needs a positive size to repeat.`. A position or scroll that is not finite raises `A parallax layer needs a finite position and scroll.`. Copies so small that more than 65536 of them would fill the area raise `A parallax layer would draw more than 65536 copies to fill the view. Give it a larger size or repeat size.`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local hills = graphics.newRenderTarget(512, 256)
local far = graphics2d.newParallax(hills.texture, {position = {0, -200}, scrollScale = {0.2, 1}, repeatX = true, color = '#FF6080A0'})
local near = graphics2d.newParallax(hills.texture, {position = {0, -60}, scrollScale = {0.6, 1}, repeatX = true, repeatSize = {700, 256}})
local hillCamera = graphics2d.newCamera()
hillCamera.position = {256, 128}

scene.push({
    update = function(self, dt)
        camera.x = camera.x + 150 * dt
    end,
    render = function(self)
        graphics2d.beginTarget(hills, hillCamera, {clear = '#00000000'})
        graphics2d.drawCircle(256, 300, 220, '#FFFFFFFF')

        graphics2d.beginWorld(camera)
        far:draw(camera, {layer = -2})
        near:draw(camera, {layer = -1})
        graphics2d.drawRect({camera.x - 2000, 150, 4000, 400}, '#FF3A7D44')
    end,
})
```

## Sprite2D

A sprite is one textured quad. Draw a texture once with `graphics2d.draw`, or keep a `Sprite2D` value that describes the quad and draws it with `sprite:draw()`.

### graphics2d.draw(texture, x, y, options)

Draws `texture` once with its pivot at `x`, `y`. The table `options` is optional:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `source` | Rect | the whole texture | The region of the texture in pixels. A region that reaches past the texture shows it again by its `wrap`: repeated with `'repeat'`, mirrored with `'mirror'`, or its edge texels with `'clamp'`. |
| `width`, `height` | number | `0` | The drawn size before scaling. When both are 0, the size of the source is used. |
| `scaleX`, `scaleY` | number | `1` | Multiply the drawn size. |
| `pivotX`, `pivotY` | number | `0.5` | The point of the sprite that sits at `x`, `y` and that the rotation turns around. |
| `rotation` | number | `0` | The rotation in radians. |
| `tilt` | number | `0` | Lays the turned sprite on a plane that leans away from the viewer by this angle in radians, which shortens its height on the screen by the cosine of the angle. So a circle on the ground spins as an ellipse instead of turning the ellipse. |
| `color` | Color | `'#FFFFFFFF'` | Multiplies the texture color. |
| `flash` | Color | `'#00000000'` | Mixes the result toward this color by its alpha, for hit flashes. |
| `flipHorizontal`, `flipVertical` | boolean | `false` | Mirror the image horizontally or vertically. |
| `flipDiagonal` | boolean | `false` | Mirrors the image across its diagonal from the top-left corner. With `flipHorizontal` and `flipVertical` it turns the image by quarter turns, the way Tiled turns tiles. |
| `partColors` | table | white parts | The colors of the parts when the draw has a `partMask`, as [recoloring by parts](#recoloring-by-parts) explains. |
| `effect` | table | none | Dissolves the sprite or draws an outline and a glow around it, as [sprite effects](#sprite-effects) explains. |
| `x`, `y` | number | the arguments | Replace the position arguments. |
| `layer`, `depth`, `sortOffset`, `sortId`, `visibility`, `blend`, `material`, `normalMap`, `specular`, `shininess`, `emission`, `lightMask`, `unshaded`, `distortion` | | | The [draw order](#draw-order). |

A texture that is not valid raises `Cannot draw a sprite without a texture.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local sheet = assets.texture('sprites/knight/idle.png')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(sheet, 400, 300, {source = {0, 0, 192, 192}, scaleX = 2, scaleY = 2, flipHorizontal = true, flash = '#80FFFFFF'})
    end,
})
```

A tilted sprite lies on the ground under a character, such as a magic circle that keeps turning flat:

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local circle = assets.texture('effects/magic-circle.png', {filter = 'linear'})
local turned = 0

scene.push({
    update = function(self, dt)
        turned = turned + dt
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(circle, 400, 420, {width = 240, height = 240, rotation = turned, tilt = 1.1, blend = 'additive'})
    end,
})
```

### graphics2d.newSprite(texture, properties)

Returns a new `Sprite2D` of `texture`. The table `properties` is optional and holds properties of the sprite from the table below, each assigned through its setter, so a misspelled key raises `The type "haylen.Sprite2D" has no writable property "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local hero = graphics2d.newSprite(assets.texture('sprites/knight/idle.png'), {
    x = 300,
    y = 200,
    source = {0, 0, 192, 192},
    layer = 2,
})

scene.push({
    update = function(self, dt)
        hero.rotation = hero.rotation + dt
    end,
    render = function(self)
        graphics2d.beginScreen()
        hero:draw()
    end,
})
```

### Properties

Vector and color properties return copies, so assign a new value instead of changing a field of the returned value.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `texture` | Texture | the argument | The texture to draw. Setting it drops the outline. |
| `x`, `y` | number | `0` | The position of the pivot. |
| `position` | Vec2 | `{0, 0}` | The same position as a vector. |
| `width`, `height` | number | `0` | The drawn size before scaling. When both are 0, the size of the source is used. |
| `scaleX`, `scaleY` | number | `1` | Multiply the drawn size. |
| `pivotX`, `pivotY` | number | `0.5` | The pivot as a share of the size. |
| `rotation` | number | `0` | The rotation in radians. |
| `tilt` | number | `0` | Lays the turned sprite on a plane that leans away from the viewer, as the `tilt` of `graphics2d.draw` does. |
| `color` | Color | `'#FFFFFFFF'` | Multiplies the texture color. |
| `flash` | Color | `'#00000000'` | Mixes the result toward this color by its alpha. |
| `source` | Rect | empty | The region of the texture in pixels. An empty rectangle covers the whole texture, and a region that reaches past the texture shows it again by its `wrap`. Setting it drops the outline. |
| `outline` | list of Vec2 or nil | `nil` | Read only. The corners of the outline of the frame that [`atlas:apply`](animation2d.md#atlasapplysprite-name) gave the sprite, as shares of its source. The sprite draws this polygon instead of its rectangle, so the GPU fills none of the transparent corners of the frame. A sprite drawn smaller than its frame draws a wider polygon, or its rectangle, since the mipmaps spread its pixels, and a sprite with an effect always draws its rectangle. |
| `flipHorizontal`, `flipVertical` | boolean | `false` | Mirror the image. |
| `flipDiagonal` | boolean | `false` | Mirrors the image across its diagonal from the top-left corner. |
| `layer`, `depth`, `sortOffset`, `sortId`, `visibility`, `blend` | | `0`, `0`, `0`, `0`, `1`, `'alpha'` | The [draw order](#draw-order). |
| `material` | Material or nil | `nil` | The custom shader of the sprite. |
| `partMask` | Texture or nil | `nil` | The mask that [recolors](#recoloring-by-parts) the parts of the sprite. |
| `partColors` | table | white parts | The colors of the parts, as `{red = Color, green = Color, blue = Color, yellow = Color}` after the colors of the mask, each white when the table leaves it out. Reading it returns all four. |
| `effect` | table | no effect | The [sprite effect](#sprite-effects), assigned as a table with any of its keys. Reading it returns every key. |
| `normalMap`, `specular`, `shininess`, `emission`, `lightMask`, `unshaded` | | `nil`, `0`, `32`, `0`, `1`, `false` | The lighting in lit canvases, as the [draw order](#draw-order) describes. |
| `distortion` | number | `0` | Bends the image of the canvas instead of drawing colors, as [distortion](#distortion) explains. |

Reading or writing any other key raises `The type "haylen.Sprite2D" has no member "<key>".` or `The type "haylen.Sprite2D" has no writable property "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local hero = graphics2d.newSprite(assets.texture('sprites/hero.png', {filter = 'linear'}))
hero.position = {500, 300}
hero.width, hero.height = 96, 96
hero.scaleX, hero.scaleY = 1.5, 1.5
hero.pivotX, hero.pivotY = 0.5, 1
hero.tilt = 0
hero.flipVertical = false
hero.flipDiagonal = false
hero.depth = hero.y
hero.sortOffset = 0
hero.sortId = 7
hero.visibility = 1
hero.blend = 'alpha'
hero.material = nil
hero.partMask = nil
hero.normalMap = assets.texture('sprites/hero-normal.png', {filter = 'linear'})
hero.specular = 0.5
hero.shininess = 48
hero.emission = 0
hero.lightMask = 1
hero.unshaded = false
hero.distortion = 0
print(hero.x, hero.texture.width, hero.partColors.red:toHex(), hero.effect.dissolve)
```

### sprite:draw()

Draws the sprite in the open canvas with its own draw order.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local sprite = graphics2d.newSprite(assets.texture('sprites/knight/idle.png'), {source = {0, 0, 192, 192}})
sprite.position = {500, 300}
sprite.flipHorizontal = true
sprite.color = '#FFFFC0C0'

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        sprite:draw()
    end,
})
```

## SpriteBatch2D

A `SpriteBatch2D` holds many sprites that share one texture, or up to 8 textures, and draws them in one call. The sprites live in C++, and scripts change only the sprites that move. Indices count from 1. The [rendering guide](../2d/graphics.md#sprites-sprite-batches-and-static-batches) compares batches with single sprites and static batches.

### graphics2d.newSpriteBatch(texture)

Returns a new `SpriteBatch2D` of `texture`. The argument may also be a list of up to 8 textures, whose sprites still draw in one call, as [batches of several textures](#batches-of-several-textures) explain. An empty list raises `A sprite batch needs a texture.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local batch = graphics2d.newSpriteBatch(assets.texture('effects/dust.png'))
for index = 1, 100 do
    batch:add({x = (index % 10) * 70, y = (index // 10) * 70, width = 64, height = 64, source = {0, 0, 64, 64}})
end

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        batch:draw({layer = 1})
    end,
})
```

### Sprite tables

Each sprite of a batch is a table with these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `x`, `y` | number | `0` | The position of the pivot. |
| `width`, `height` | number | `0` | The drawn size. When both are 0, the size of the source is used, which is the whole texture without a source, like `graphics2d.draw`. |
| `source` | Rect | the whole texture | The region of the texture in pixels. A region that reaches past the texture shows it again by its `wrap`: repeated with `'repeat'`, mirrored with `'mirror'`, or its edge texels with `'clamp'`. |
| `pivotX`, `pivotY` | number | `0.5` | The pivot as a share of the size. |
| `rotation` | number | `0` | The rotation in radians. |
| `tilt` | number | `0` | Lays the turned sprite on a plane that leans away from the viewer, as the `tilt` of `graphics2d.draw` does. |
| `color` | Color | `'#FFFFFFFF'` | Multiplies the texture color. |
| `flash` | Color | `'#00000000'` | Mixes the result toward this color by its alpha. |
| `flipHorizontal`, `flipVertical` | boolean | `false` | Mirror the image. |
| `flipDiagonal` | boolean | `false` | Mirrors the image across its diagonal from the top-left corner. |
| `partColors` | table | white parts | The colors of the parts of the sprite when the batch draws with a `partMask`, as [recoloring by parts](#recoloring-by-parts) explains. A batch keeps room for part colors only once a sprite has some. |
| `texture` | integer | `1` | The texture of the batch that the sprite draws from, counted from 1. A sprite without a size takes the size of its texture. |
| `data` | table | `{0, 0, 0, 0}` | Up to four numbers that the material of the draw reads as `haylen_data`, as [batches of several textures](#batches-of-several-textures) explain. A batch keeps room for the texture and the data only once a sprite has some. |

### Sprite fields

Float buffers name the numbers of a sprite with these fields:

| Fields | Meaning |
| --- | --- |
| `x`, `y`, `width`, `height`, `rotation`, `tilt`, `pivotX`, `pivotY` | The keys of the same names of a sprite table. |
| `red`, `green`, `blue`, `alpha` | The channels of the color, from 0 to 1. |
| `sourceX`, `sourceY`, `sourceWidth`, `sourceHeight` | The source rectangle in pixels of the texture. |
| `texture` | The texture of the batch, counted from 1. |
| `data1`, `data2`, `data3`, `data4` | The numbers of the data. |

An unknown name raises an error that ends with `(unknown value '<name>')`, an empty list raises `A sprite layout needs at least one field.`, and a field named twice raises `A sprite layout names each field once, and "<name>" comes twice.`.

### graphics2d.drawBatch(texture, sprites, order)

Draws a list of sprite tables that share `texture` as one batch, without keeping them in a `SpriteBatch2D`. The argument `texture` may also be a list of textures, which each sprite picks from with its `texture` key. Each sprite table takes the keys of [sprite tables](#sprite-tables). The table `order` is an optional [draw order](#draw-order). An empty list draws nothing. Use a `SpriteBatch2D` instead when most sprites stay the same from frame to frame.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local pixel = graphics.whiteTexture()

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        local dots = {}
        for index = 1, 12 do
            local angle = haylen.elapsed() + index * 0.5236
            dots[index] = {x = 960 + math.cos(angle) * 200, y = 540 + math.sin(angle) * 200, width = 12, height = 12, color = '#FFFFD040'}
        end
        graphics2d.drawBatch(pixel, dots, {layer = 1, blend = 'additive'})
    end,
})
```

### graphics2d.drawBatch(texture, buffer, layout, order)

Draws the sprites that a float buffer of [`haylen.collections`](collections.md#float-buffers) holds, without a table for each sprite. The argument `texture` may also be a list of textures, which the `texture` field of each sprite picks from. The table `layout` is a sprite table, with the keys of [sprite tables](#sprite-tables) but `partColors`, that every sprite starts from. It adds `fields`, the [sprite fields](#sprite-fields) that each sprite takes from the buffer, in order. The buffer holds as many sprites as it has whole groups of fields. A layout without `fields` raises `A "drawBatch" call with a float buffer needs the fields each sprite takes, such as "fields = {'x', 'y'}".`. The [performance section of the Lua guide](../core/lua.md#performance) compares it with sprite tables.

```lua
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local count = 5000
local sparks = collections.newFloatBuffer(count * 3)
for index = 1, count do
    sparks:set(index * 3 - 2, math.random(0, 1920), math.random(0, 1080), math.random())
end
local layout = {fields = {'x', 'y', 'alpha'}, width = 3, height = 3, color = '#FFFFD040'}

scene.push({
    update = function(self, dt)
        for slot = 2, count * 3, 3 do
            sparks[slot] = (sparks[slot] + 60 * dt) % 1080
        end
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawBatch(graphics.whiteTexture(), sparks, layout, {blend = 'additive'})
    end,
})
```

### batch:add(sprite)

Appends a [sprite table](#sprite-tables) and returns its index.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
local index = batch:add({x = 10, y = 10, width = 4, height = 4, color = '#FFFF0000'})
```

### batch:set(index, fields)

Changes the sprite at `index`. Only the keys present in `fields` change, and the rest keep their values. An index outside the batch raises a `bad argument` error that ends with `sprite index out of range`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
local index = batch:add({x = 0, y = 0, width = 8, height = 8})
batch:set(index, {x = 120, rotation = 0.5})
```

### batch:get(index)

Returns a copy of the sprite at `index` as a sprite table with every key of [sprite tables](#sprite-tables). A sprite added without a size reports the size it draws with. An index outside the batch raises a `bad argument` error that ends with `sprite index out of range`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
local index = batch:add({x = 10, y = 20, width = 8, height = 8, flipHorizontal = true})
local sprite = batch:get(index)
print(sprite.x, sprite.width, sprite.flipHorizontal, sprite.color:toHex())
```

### batch:reserve(count)

Makes room for `count` sprites at once, so a batch filled in a loop does not grow step by step. A batch holds at most 16777216 sprites, and a larger `count`, here or in `batch:resize`, raises `A sprite batch holds at most 16777216 sprites.`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:reserve(1000)
for index = 1, 1000 do
    batch:add({x = index, y = 0, width = 1, height = 1})
end
```

### batch:resize(count, sprite)

Sets the number of sprites to `count` in one call. New sprites copy the sprite table `sprite`, which takes the keys of [sprite tables](#sprite-tables) but `partColors`, `texture` and `data`, or take the size of the texture without one. Sprites past `count` go away. It is the fast way to fill a large batch that a float buffer then moves. A negative count raises a `bad argument` error that ends with `the count cannot be negative`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:resize(10000, {width = 4, height = 4, color = '#FF80C0FF'})
print(batch:size()) -- 10000
```

### batch:remove(sprites)

Removes the sprite of an index, or those of a list of indices in any order, and the sprites after each one move down by one index. The indices of a list are those before the call, and a list removes in one pass, so it costs far less than a call for each sprite of a large batch. An index outside the batch raises a `bad argument` error that ends with `sprite index out of range`, and one that comes twice an error that ends with `a sprite comes twice`, and then the batch keeps every sprite.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:add({x = 0, y = 0, width = 8, height = 8})
batch:add({x = 20, y = 0, width = 8, height = 8})
batch:add({x = 40, y = 0, width = 8, height = 8})
batch:remove(1)
batch:remove({1, 2})
print(batch:size()) -- 0
```

### batch:clear()

Removes every sprite.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:add({x = 0, y = 0, width = 8, height = 8})
batch:clear()
```

### batch:size()

Returns the number of sprites.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
print(batch:size())
```

### batch:writeFields(buffer, fields, first)

Copies the [sprite fields](#sprite-fields) named in the list `fields` from a float buffer into the sprites, from the sprite `first`, 1 by default, on. Each sprite takes one value for each field, in order, and the copy stops at the end of the buffer or of the batch. The other fields of the sprites keep their values, so a batch built once moves every frame with one call. A `first` below 1 raises an error that contains `sprites are numbered from one`. A `first` more than one past the last sprite raises `Sprite batch index is out of range.`, and a `first` just past the last sprite copies nothing.

```lua
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local count = 20000
local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:resize(count, {width = 2, height = 2})
local positions = {}
for index = 1, count * 2 do
    positions[index] = math.random(0, 1080)
end
local buffer = collections.newFloatBuffer(count * 2)
local fields = {'x', 'y'}

scene.push({
    update = function(self, dt)
        for slot = 2, count * 2, 2 do
            positions[slot] = (positions[slot] + 30 * dt) % 1080
        end
        buffer:set(1, positions)
        batch:writeFields(buffer, fields)
    end,
    render = function(self)
        graphics2d.beginScreen()
        batch:draw()
    end,
})
```

### batch:readFields(buffer, fields, first)

Copies the named fields of the sprites into a float buffer, the other way around from `batch:writeFields`, with the same rules for `first`.

```lua
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:add({x = 10, y = 20, width = 4, height = 4})
local buffer = collections.newFloatBuffer(2)
batch:readFields(buffer, {'x', 'y'})
print(buffer[1], buffer[2]) -- 10.0 20.0
```

### batch:draw(order)

Draws every sprite in the open canvas as one batch. The table `order` is an optional [draw order](#draw-order). Large batches convert their sprites on worker threads.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local stars = graphics2d.newSpriteBatch(graphics.whiteTexture())
for index = 1, 500 do
    stars:add({x = math.random(0, 1920), y = math.random(0, 1080), width = 2, height = 2})
end

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        stars:draw({blend = 'additive'})
    end,
})
```

### batch:bake()

Copies the sprites into a [`StaticSpriteBatch2D`](#staticspritebatch2d) on the GPU, which draws every frame without uploading sprite data again. Later changes to the batch do not reach the baked copy. An empty batch raises `A static batch needs a texture and at least one sprite.`. A batch with several textures or with sprite data raises `A sprite batch with several textures or sprite data does not bake. Draw it as a sprite batch instead.`. The part colors of the sprites do not reach the copy, which draws without a part mask.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local floor = graphics2d.newSpriteBatch(graphics.whiteTexture())
for column = 0, 31 do
    floor:add({x = column * 64, y = 900, width = 62, height = 62, pivotX = 0, pivotY = 0, color = '#FF6A5030'})
end
local baked = floor:bake()

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawStatic(baked)
    end,
})
```

## StaticSpriteBatch2D

A `StaticSpriteBatch2D` is the copy on the GPU that `batch:bake()` makes. It draws in one draw call without uploading anything, and its offset moves it without baking again.

### graphics2d.drawStatic(batch, x, y, order)

Draws a static batch. The numbers `x` and `y` shift the whole batch without baking it again and are 0 by default, which lets parallax layers reuse one batch. The table `order` is the fourth argument, so pass the offsets before it. A draw order in place of `x` raises a `number expected` error.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local clouds = graphics2d.newSpriteBatch(assets.texture('effects/dust.png'))
for index = 0, 9 do
    clouds:add({x = index * 180, y = 100, width = 64, height = 64, source = {0, 0, 64, 64}})
end
local baked = clouds:bake()
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawStatic(baked, camera.x * 0.5, 0, {layer = -1})
    end,
})
```

### staticBatch:size()

Returns the number of sprites in the batch.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:add({x = 100, y = 100, width = 50, height = 50})
print(batch:bake():size())
```

### staticBatch:bounds()

Returns a `Rect2D` that covers every sprite with its rotation and its tilt.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:add({x = 100, y = 100, width = 50, height = 50})
print(batch:bake():bounds().width)
```

### staticBatch:texture()

Returns the `Texture` the batch draws with.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
batch:add({x = 100, y = 100, width = 50, height = 50})
print(batch:bake():texture() == graphics.whiteTexture())
```

## TileLayer2D

A `TileLayer2D` shows a frame in each of its cells: a region of one of its textures named by an id from 1, where 0 is an empty cell. Cells are kept in chunks of `chunkSize` by `chunkSize` cells in a hash map, so negative cells work, and a sparse or endless world costs memory only where cells were set. Each chunk bakes into one static batch for each texture its cells use, the first time it draws after one of its cells changed. So changing a cell bakes only its chunk again, and a draw leaves out the chunks outside [the area it may show](#graphics2ddrawbounds). Chunks draw row by row from the top. Maps made in the Tiled editor draw through a [`TileMapRenderer2D`](#tilemaprenderer2d) instead, which adds orientations, animated tiles and objects.

### graphics2d.newTileLayer(textures, options)

Returns a new `TileLayer2D`, a grid of cells that code fills, such as a generated cave or a streamed world. The argument `textures` is a texture or a list of them, and `options` is an optional table:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `cellWidth`, `cellHeight` | number | `32` | The size of a cell in world units, which must be positive and finite. |
| `chunkSize` | integer | `32` | The cells along each side of a chunk, from 1 to 256. |

Other keys raise `Unknown option "<key>".`, no texture raises `A tile layer needs at least one texture.`, and a size outside the ranges raises `A tile layer needs a positive cell size and a chunk size from 1 to 256 cells.`.

```lua
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local layer = graphics2d.newTileLayer(assets.texture('tiles/cave.png'), {cellWidth = 16, cellHeight = 16, chunkSize = 32})
layer:defineFrame(1, {source = {0, 0, 16, 16}})
layer:defineFrame(2, {source = {16, 0, 16, 16}})

local ids = collections.newFloatBuffer(256 * 256)
for index = 1, #ids do
    ids[index] = math.random() < 0.4 and 1 or 2
end
layer:setCells(-128, -128, 256, ids)

local camera = graphics2d.newCamera()
scene.push({
    update = function(self, dt)
        camera.x = camera.x + 60 * dt
        if math.random() < 0.1 then
            layer:setCell(math.random(-128, 127), math.random(-128, 127), 0)
        end
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        layer:draw({layer = 1})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `chunkCount` | integer | read | The chunks that hold at least one cell. |
| `batchCount` | integer | read | The static batches that the baked chunks hold. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local layer = graphics2d.newTileLayer(assets.texture('tiles/cave.png'))
layer:defineFrame(1, {source = {0, 0, 32, 32}})
layer:setCell(0, 0, 1)
print(layer.chunkCount, layer.batchCount)
```

### layer:defineFrame(id, frame)

Defines or redefines the frame `id`, from 1 to 1048576, with a table of these keys:

| Key | Default | Meaning |
| --- | --- | --- |
| `texture` | `1` | The position of a texture in the list of the layer. |
| `source` | required | The `Rect2D` of the frame in that texture. |
| `width`, `height` | the size of `source` | The size it draws at. |
| `offsetX`, `offsetY` | `0` | Move the frame from the top-left corner of its cell, so a tall tree stands on its cell. |

Redefining a frame bakes the chunks that show it again. An id outside the range raises `A frame of a tile layer has an id from 1 to 1048576, not <id>.`. A texture below 1 raises a `bad argument` error that ends with `textures are numbered from one`, and a texture past the list raises `A frame of a tile layer uses one of its <count> textures.`. A `source` without a positive size, or a number that is not finite, raises `A frame of a tile layer needs a source with a positive size, and finite numbers.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local layer = graphics2d.newTileLayer({assets.texture('tiles/ground.png'), assets.texture('tiles/trees.png')})
layer:defineFrame(1, {source = {0, 0, 32, 32}})
layer:defineFrame(2, {texture = 2, source = {0, 0, 32, 64}, offsetY = -32})
```

### layer:setCell(column, row, id)

Sets the frame of a cell, where 0 empties it. A chunk that loses its last cell is removed. A frame that was never defined raises `The tile layer has no frame <id>.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local layer = graphics2d.newTileLayer(assets.texture('tiles/cave.png'))
layer:defineFrame(1, {source = {0, 0, 32, 32}})
layer:setCell(-3, 5, 1)
layer:setCell(-3, 5, 0)
```

### layer:cell(column, row)

Returns the frame of a cell, 0 for an empty one.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local layer = graphics2d.newTileLayer(assets.texture('tiles/cave.png'))
layer:defineFrame(1, {source = {0, 0, 32, 32}})
layer:setCell(2, 2, 1)
print(layer:cell(2, 2), layer:cell(9, 9))
```

### layer:setCells(column, row, width, buffer)

Sets the cells of a rectangle whose top-left cell is `column`, `row` from a [`FloatBuffer`](collections.md#float-buffers) of frame ids, in rows of `width` cells. It fills a large area with one call across the Lua boundary. A buffer that is not whole rows raises `The frames of a rectangle of a tile layer come in whole rows of its width.`. An id that is not a whole number from 0 to 1048576 raises `The frames of a rectangle of a tile layer are whole numbers from 0 to 1048576.`, and a rectangle that ends past the cell 2147483647 raises `A rectangle of a tile layer reaches past the cell 2147483647.`. A frame that was never defined raises `The tile layer has no frame <id>.`. A refused rectangle changes no cell.

```lua
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')

local layer = graphics2d.newTileLayer(assets.texture('tiles/cave.png'))
layer:defineFrame(1, {source = {0, 0, 32, 32}})
local ids = collections.newFloatBuffer(16, 1)
layer:setCells(0, 0, 4, ids)
```

### layer:clear()

Empties every cell.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local layer = graphics2d.newTileLayer(assets.texture('tiles/cave.png'))
layer:clear()
```

### layer:draw(order, offsetX, offsetY)

Draws the chunks in view into the open canvas with an optional [draw order](#draw-order), moved by an offset in world units, which also gives the layer parallax.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local layer = graphics2d.newTileLayer(assets.texture('tiles/cave.png'))
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        layer:draw({layer = -1}, camera.x * 0.5, 0)
    end,
})
```

## TileMapRenderer2D

A `TileMapRenderer2D`, named `haylen.TileMapRenderer2D` in messages, draws a map of [`haylen.tiled`](tiled.md). It follows the edits of its map, so a game edits the map and the renderer draws what changed, and a [`world:addTileCollision`](physics2d.md#worldaddtilecollisionmap-options) of the same map collides with it. The [Tiled guide](../2d/tiled.md) explains how maps are drawn.

### graphics2d.newTileMapRenderer(map)

Returns a new `TileMapRenderer2D` of a [`Map2D`](tiled.md#map2d) of `haylen.tiled`, which draws the text objects of the map with the default font of the engine. A loaded map asset is no map, so make one with [`tiled.newMap`](tiled.md#tilednewmapasset) first. Several renderers of one map draw it independently, such as a minimap and the main view.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local map = tiled.newMap(assets.load('maps/island.tmj'))
local renderer = graphics2d.newTileMapRenderer(map)
local camera = graphics2d.newCamera()
camera.limits = map.pixelBounds
camera:snapTo(map.pixelBounds.width / 2, map.pixelBounds.height / 2)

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

### Drawing rules

The methods `renderer:draw` and `renderer:drawLayer` follow these rules:

- **Tile layers** bake into static batches, in blocks of 32 by 32 cells, each block the first time it comes into view. When a camera is given, only the blocks inside [the area that the draw may show](#graphics2ddrawbounds) are drawn. That is the visible area around the camera on a world canvas, and the size of the target around it on a render target canvas, through the clips and transforms pushed around the draw. An edit of the map, such as `map:setTile`, bakes only the regions of the cells it changed again, on the next draw, and a layer that joins or leaves the map joins or leaves the drawing. Animated tiles are drawn every frame, with the frame that matches the time of the renderer.
- **Object layers** draw their visible tile objects and text objects. Other shapes are data for the app and for collision. Objects sort by their y position, unless the draw order of the layer is `index`. Tile objects are placed by the object alignment of their tileset, which is bottom-left by default, or bottom-center on isometric maps.
- **Text objects** use the default font of the engine, with their size, color, wrapping, alignment, rotation, opacity, bold, italic, underline and strikeout. Their font family names a font that the renderer does not hold, and their kerning stays on.
- **Image layers** draw their image at the offset of the layer. A layer that repeats on an axis covers the visible area of the camera, so it needs a camera. Without one, drawing raises `Repeated image layers need the visible area of the view.`. Images so small in the view that more than 65536 copies would fill it raise `The image layer "<name>" would draw more than 65536 copies to fill the view. Give it a larger image or show a smaller part of the map.`.
- **Parallax**: A layer with a parallax factor other than 1 shifts by the distance between the camera position and the parallax origin of the map, times one minus the factor. On a map drawn with an offset, the parallax origin moves with the map.
- **Order and blends**: Every layer draws with the draw order given to `renderer:draw` or `renderer:drawLayer`, with the blend replaced by the blend mode of the layer. Later map layers cover earlier ones, because they draw later. A layer whose blend mode mixes with the colors below it draws into a [group](#graphics2dbegingroupoptions), which works only in a canvas without ambient light. In a lit canvas, such a layer raises `A group that blends with what lies below draws in a canvas without ambient light.`.
- **Y sorting**: With the option `ysort`, tile layers bake and draw row by row, where a row is the cells that stand on the same y. That is a row of an orthogonal map and a diagonal of an isometric one. Object layers draw object by object. Every row and every object takes as its depth the y it stands on, the bottom of its cells or of its object. It also sorts by that y in canvases that sort by `'y'`. So entities drawn in the same layer of a canvas that sorts by y or by depth pass behind and in front of trees, walls and other map objects.
- **Placement**: The options `x` and `y` place the origin of the map in the world, so several maps share one camera. Culling, parallax and repeated images follow the placed map.

### renderer:draw(camera, options)

Draws every visible layer of the map, in map order, into the active canvas, as the [drawing rules](#drawing-rules) describe.

The argument `camera` is optional. With it, parallax layers follow its position, and culling and repeated images use [the area that the draw may show](#graphics2ddrawbounds). Without it, nothing is culled, and parallax layers shift as if the camera stood at the world origin.

The table `options` is optional. It takes the [draw order](#draw-order) keys `layer`, `depth`, `sortOffset`, `visibility` and `blend` where each layer replaces `blend` with its own blend mode. It also takes `x` and `y`, the world position of the origin of the map, 0 by default, and `ysort`, which draws tile and object layers sorted by the y they stand on. Another key raises `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local renderer = graphics2d.newTileMapRenderer(tiled.newMap(assets.load('maps/island.tmj')))
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        renderer:draw(camera, {layer = 0, x = 0, y = 0})
    end,
})
```

### renderer:drawLayer(name, camera, options)

Draws one layer, with the children of a group layer. The layer keeps the offset, parallax, tint and visibility that it inherits from the groups above it. The arguments `camera` and `options` work as in `renderer:draw`. Drawing layers one by one lets the app place its own sprites between them. An unknown name raises `The map has no layer named "<name>".`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local renderer = graphics2d.newTileMapRenderer(tiled.newMap(assets.load('maps/island.tmj')))
local camera = graphics2d.newCamera()
local hero = graphics2d.newSprite(assets.texture('sprites/knight/idle.png'), {source = {0, 0, 192, 192}, x = 800, y = 600, layer = 1})

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        renderer:drawLayer('ground', camera, {layer = 0})
        hero:draw()
        renderer:drawLayer('decorations', camera, {layer = 2})
    end,
})
```

With `ysort`, a layer of trees and walls shares one layer with the entities, and every entity sorts among its rows by its feet:

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local renderer = graphics2d.newTileMapRenderer(tiled.newMap(assets.load('maps/island.tmj')))
local camera = graphics2d.newCamera()
local hero = graphics2d.newSprite(assets.texture('sprites/knight/idle.png'), {source = {0, 0, 192, 192}, x = 800, y = 600, pivotY = 0.7, sortOffset = 50, layer = 1})

scene.push({
    update = function(self, dt)
        hero.y = 600 + math.sin(os.clock()) * 200
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {sort = 'y'})
        renderer:drawLayer('ground', camera, {layer = 0})
        renderer:drawLayer('decorations', camera, {layer = 1, ysort = true})
        hero:draw()
    end,
})
```

### renderer:update(dt)

Moves the time of animated tiles on by `dt` seconds. Call it from the `update` callback of a scene. A time that is negative or not finite raises `The tiles of a map update by a finite time step of zero or more seconds, while they were given <time>.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local renderer = graphics2d.newTileMapRenderer(tiled.newMap(assets.load('maps/island.tmj')))

scene.push({
    update = function(self, dt)
        renderer:update(dt)
    end,
})
```

## Mesh2D

A mesh is a set of textured triangles. Draw triangles once with `graphics2d.drawMesh`, or keep a `Mesh2D` with its texture, its vertices and its triangles between draws. A deformation reads the rest positions once with `mesh:readPositions`. Then it writes the moved ones every frame with `mesh:setPositions`, one call each across the Lua boundary. A draw copies the vertices into the streaming buffer of the renderer without building anything again.

### graphics2d.drawMesh(texture, vertices, indices, order)

Draws textured triangles. The argument `texture` can be `nil` for solid colors. Each vertex is a table with `x`, `y`, `u`, `v` and `color`, where `u` and `v` are texture coordinates from 0 to 1. Every field is optional: `color` is white by default and the others 0. The list `indices` names vertices in groups of three, counted from 1. The table `order` is an optional [draw order](#draw-order), which also takes `fadeEdges`. The outline of the triangles, the edges that only one triangle holds, fades over one pixel of the destination like the edges of every other shape: it moves half a pixel in and fades to nothing half a pixel out. Vertices at the same place count as one, so triangles that keep vertices of their own along a seam fade only their outside. The option `fadeEdges = false` keeps the edges hard, for triangles that already fade their own edges or that meet other meshes edge to edge. An index below 1 raises a `bad argument` error that ends with `mesh indices start at 1`, a count of indices that is not a multiple of three raises `A mesh lists its triangles as three indices each, and <count> is not a multiple of three.`, and an index past the last vertex raises `Mesh index refers to a vertex that does not exist.`

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local texture = assets.texture('effects/dust.png')
local vertices = {
    {x = 100, y = 100, u = 0, v = 0},
    {x = 300, y = 100, u = 1, v = 0},
    {x = 300, y = 200, u = 1, v = 1, color = '#FFFF8080'},
    {x = 100, y = 200, u = 0, v = 1},
}

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawMesh(texture, vertices, {1, 2, 3, 1, 3, 4})
        graphics2d.drawMesh(nil, {{x = 400, y = 100}, {x = 500, y = 100}, {x = 450, y = 180, color = '#FF4040FF'}}, {1, 2, 3}, {layer = 1})
    end,
})
```

### graphics2d.newMesh(texture, vertices, indices)

Returns a new `Mesh2D` that keeps its triangles in C++ between draws, with the vertices and indices that [`graphics2d.drawMesh`](#graphics2ddrawmeshtexture-vertices-indices-order) takes. The argument `texture` can be `nil` for solid colors. A count of indices that is not a multiple of three raises `A mesh lists its triangles as three indices each, and <count> is not a multiple of three.`, and an index past the last vertex raises `Mesh index refers to a vertex that does not exist.`.

```lua
local graphics2d = require('haylen.graphics2d')

local triangle = graphics2d.newMesh(nil, {{x = 0, y = 0}, {x = 100, y = 0}, {x = 50, y = 80, color = '#FF4040FF'}}, {1, 2, 3})
print(triangle.vertexCount, triangle.indexCount)
```

### graphics2d.newGridMesh(texture, columns, rows, options)

Returns a new `Mesh2D` of `columns` by `rows` cells, the start of a free-form deformation such as a waving flag or a squashed jelly. The table `options` is optional:

| Option | Default | Meaning |
| --- | --- | --- |
| `x`, `y`, `width`, `height` | the size of the texture at the origin | The area the grid covers. |
| `source` | the whole texture | The `Rect2D` of the texture that the grid shows. |

Vertices count row by row from the top left, `columns + 1` to a row. Fewer than one column or row, or more than 1048576 cells, raise `A grid mesh needs at least one column and one row and at most 1048576 cells.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local flag = graphics2d.newGridMesh(assets.texture('ui/flag.png'), 16, 4, {x = 0, y = 0, width = 256, height = 128})
print(flag.vertexCount) -- 85
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `vertexCount` | integer | read | The number of vertices. |
| `indexCount` | integer | read | The number of indices, three to a triangle. |
| `bounds` | Rect | read | The rectangle around every vertex. |
| `texture` | Texture or nil | read and write | The image the mesh draws, `nil` for solid colors. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local flag = graphics2d.newGridMesh(assets.texture('ui/flag.png'), 8, 2)
flag.texture = assets.texture('ui/flag-torn.png')
print(flag.vertexCount, flag.indexCount, flag.bounds.width)
```

### mesh:setPositions(positions, first)

Moves the vertices from the vertex `first`, 1 by default, to the x and y pairs of `positions`, a [`FloatBuffer`](collections.md#float-buffers) or a list of numbers. Pairs past the last vertex raise `The positions of a mesh come in x and y pairs for the vertices it has, <count>, from the first one given.`, and a `first` below 1 raises a `bad argument` error that ends with `vertices count from 1`.

```lua
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local flag = graphics2d.newGridMesh(assets.texture('ui/flag.png'), 16, 4, {x = 0, y = 0, width = 256, height = 128})
local rest = collections.newFloatBuffer(flag.vertexCount * 2)
flag:readPositions(rest)
local moved = collections.newFloatBuffer(#rest)
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
        for index = 1, #rest, 2 do
            local x = rest[index]
            moved[index] = x
            moved[index + 1] = rest[index + 1] + math.sin(time * 4 + x * 0.05) * x * 0.06
        end
        flag:setPositions(moved)
    end,
    render = function(self)
        graphics2d.beginScreen()
        flag:draw(200, 150, {layer = 1})
    end,
})
```

### mesh:readPositions(buffer, first)

Copies the positions of as many vertices as `buffer` holds pairs into it, from the vertex `first`, 1 by default, with the same errors as `mesh:setPositions`.

```lua
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')

local triangle = graphics2d.newMesh(nil, {{x = 0, y = 0}, {x = 100, y = 0}, {x = 50, y = 80}}, {1, 2, 3})
local positions = collections.newFloatBuffer(6)
triangle:readPositions(positions)
print(positions[5], positions[6]) -- 50.0 80.0
```

### mesh:setVertex(index, vertex)

Changes the fields that the table `vertex` gives of one vertex, from `x`, `y`, `u`, `v` and `color`. A vertex the mesh lacks raises a `bad argument` error that ends with `the mesh has no such vertex`.

```lua
local graphics2d = require('haylen.graphics2d')

local triangle = graphics2d.newMesh(nil, {{x = 0, y = 0}, {x = 100, y = 0}, {x = 50, y = 80}}, {1, 2, 3})
triangle:setVertex(3, {y = 120, color = '#FFFF8040'})
```

### mesh:vertex(index)

Returns a table with every field of one vertex: `x`, `y`, `u`, `v` and `color`. A vertex the mesh lacks raises a `bad argument` error that ends with `the mesh has no such vertex`.

```lua
local graphics2d = require('haylen.graphics2d')

local triangle = graphics2d.newMesh(nil, {{x = 0, y = 0}, {x = 100, y = 0}, {x = 50, y = 80}}, {1, 2, 3})
local top = triangle:vertex(3)
print(top.x, top.y, top.color:toHex())
```

### mesh:setIndices(indices)

Replaces the triangles with a list of vertex numbers counted from 1, three to a triangle, with the errors of `graphics2d.newMesh`.

```lua
local graphics2d = require('haylen.graphics2d')

local quad = graphics2d.newMesh(nil, {{x = 0, y = 0}, {x = 100, y = 0}, {x = 100, y = 100}, {x = 0, y = 100}}, {1, 2, 3})
quad:setIndices({1, 2, 3, 1, 3, 4})
```

### mesh:draw(x, y, options)

Draws the mesh into the open canvas with its vertices moved to `x`, `y`, which are 0 by default, without changing the mesh. The table `options` is optional and takes `rotation` in radians, `scaleX` and `scaleY`, which are 0, 1 and 1 by default, `fadeEdges`, `true` by default, which fades the outline of the mesh over one pixel as [`graphics2d.drawMesh`](#graphics2ddrawmeshtexture-vertices-indices-order) does, and the keys of the [draw order](#draw-order).

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local triangle = graphics2d.newMesh(nil, {{x = -50, y = 40}, {x = 50, y = 40}, {x = 0, y = -60}}, {1, 2, 3})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        triangle:draw(400, 300, {rotation = 0.4, scaleX = 2, scaleY = 2, layer = 1})
    end,
})
```

## Path2D

A `Path2D` is a shape made of lines, curves and arcs, which fills and strokes with edges that fade over one pixel of the destination. Its outlines can cross themselves, overlap each other and cut holes, and the fill rule decides what lies inside. The [rendering guide](../2d/graphics.md#paths) explains how a path is tessellated and kept. A path keeps its triangles between draws, so a path that draws again at the same scale only copies them. That holds also when its commands are cleared and given again unchanged, so a path built every frame costs no more than a kept one while it stays the same.

Every command returns the path, so calls chain, such as `path:moveTo(0, 0):lineTo(100, 0):close()`. Angles are in radians, measured clockwise on the screen from the x axis, where y grows downward.

### graphics2d.newPath()

Returns a new empty `Path2D`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local badge = graphics2d.newPath()
badge:moveTo(0, -60):lineTo(52, -30):lineTo(52, 30):lineTo(0, 60):lineTo(-52, 30):lineTo(-52, -30):close()
badge:arc(0, 0, 24, 0, -2 * math.pi):close()

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        badge:fill(200, 200, {color = '#FF3A7BD5'})
        badge:stroke(200, 200, {width = 4, join = 'round', color = '#FFFFFFFF'})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `bounds` | Rect | read | The smallest rectangle that holds every line, curve and arc of the path in its own units, without the width of a stroke. It is empty at the origin for a path without any. |
| `empty` | boolean | read | Whether the path has no command. |

### path:moveTo(x, y)

Starts a new outline at the point. Lines and curves continue from the end of the command before them. After a `close` they continue from the start of the outline that closed, as a new outline.

### path:lineTo(x, y)

Adds a straight line to the point. A path without a point to continue from raises `A path has no point to continue from, so "moveTo" comes before its first line or curve.`, and so do the curves.

### path:quadraticTo(controlX, controlY, x, y)

Adds a quadratic Bézier curve that bends toward the control point and ends at the point.

### path:cubicTo(firstX, firstY, secondX, secondY, x, y)

Adds a cubic Bézier curve with two control points that ends at the point.

```lua
local graphics2d = require('haylen.graphics2d')

local wave = graphics2d.newPath()
wave:moveTo(0, 100):quadraticTo(50, 0, 100, 100):cubicTo(140, 180, 200, 20, 240, 100)
```

### path:arc(x, y, radius, startAngle, sweep)

Adds a part of the circle around `x`, `y`, from `startAngle`, turning clockwise by `sweep`, or counterclockwise when `sweep` is negative. A whole turn is `2 * math.pi`. When an outline is open, a line joins its end to the first point of the arc. Otherwise the arc starts a new outline at its first point, so a closed circle followed by another arc draws two separate circles. A negative radius or a value that is not finite raises `An arc of a path takes a finite radius of zero or more and finite angles.`.

```lua
local graphics2d = require('haylen.graphics2d')

-- A slice of a pie: a line from the center to the arc, the arc, and the close back to the center.
local slice = graphics2d.newPath()
slice:moveTo(0, 0):arc(0, 0, 80, -math.pi / 2, math.pi / 3):close()
```

### path:close()

Joins the end of the open outline to its start. Closed outlines stroke without caps and with a join where they close. A path without an open outline raises `A path closes only an outline it has open, so "close" follows a move, a line, a curve or an arc.`.

### path:clear()

Removes every command and keeps the storage and the triangles of the path. A path given the same commands again after a clear draws its kept triangles without tessellating.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local wave = graphics2d.newPath()
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
    end,
    render = function(self)
        local lift = math.sin(time * 2) * 40
        wave:clear():moveTo(100, 300):quadraticTo(300, 300 - lift, 500, 300):cubicTo(600, 300 + lift, 700, 200, 800, 300)
        graphics2d.beginScreen()
        wave:stroke(0, 0, {width = 6, cap = 'round', color = '#FFF2B23A'})
    end,
})
```

### path:fill(x, y, options)

Fills the outlines of the path into the open canvas, with every outline closed and its points moved to `x`, `y`, which are 0 by default. The curves stay within a quarter pixel of the destination at any zoom, and every edge fades over one pixel, also the edges that crossings and holes make. The table `options` is optional and also takes the keys of the [draw order](#draw-order):

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `color` | Color | white | The color of the fill. |
| `fillRule` | string | `'nonZero'` | The value `'nonZero'` fills every area the outlines wind around, so an outline wound opposite to the one around it cuts a hole. The value `'evenOdd'` fills the areas inside an odd count of outlines, so every overlap cuts a hole whatever the windings. |
| `texture` | Texture | white | An image stretched over the bounds of the path under the color, such as a [gradient](graphics.md#gradients) painted into an image. |
| `rotation` | number | `0` | The turn of the path around `x`, `y`, in radians. |
| `scaleX`, `scaleY` | number | `1` | The scale of the path before it turns. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

-- A star in one outline that crosses itself: the nonzero rule fills its middle, and the even-odd rule leaves it empty.
local star = graphics2d.newPath()
for corner = 0, 4 do
    local angle = -math.pi / 2 + corner * 4 * math.pi / 5
    if corner == 0 then
        star:moveTo(math.cos(angle) * 80, math.sin(angle) * 80)
    else
        star:lineTo(math.cos(angle) * 80, math.sin(angle) * 80)
    end
end
star:close()

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        star:fill(200, 200, {color = '#FFE0A030'})
        star:fill(420, 200, {color = '#FFE0A030', fillRule = 'evenOdd', rotation = 0.3, scaleX = 1.2, scaleY = 1.2})
    end,
})
```

### path:stroke(x, y, options)

Strokes every outline of the path into the open canvas, each closed where the path closes it, with its points moved to `x`, `y`, which are 0 by default. The scale of the options scales the width too. The table `options` is optional and takes `width`, `color`, `join`, `cap`, `miterLimit`, `texture`, `textureMode`, `textureLength`, `dashes` and `dashOffset` as [`graphics2d.drawStroke`](#graphics2ddrawstrokepoints-options) does, `rotation`, `scaleX` and `scaleY` as `path:fill` does, and the keys of the [draw order](#draw-order). Every outline starts the dash pattern and the texture again. The errors of the values are those of `graphics2d.drawStroke`.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local frame = graphics2d.newPath()
frame:moveTo(0, 0):lineTo(200, 0):quadraticTo(240, 0, 240, 40):lineTo(240, 160):lineTo(0, 160):close()

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        frame:stroke(100, 100, {width = 3, join = 'round', dashes = {12, 6}, color = '#FF8FB0FF'})
    end,
})
```

### path:outlines(tolerance)

Returns the outlines of the path as lines that stay within `tolerance` of its curves, 0.25 by default, and a list with one boolean for each outline that tells whether it closes. The outlines are a shape of the [polygon functions](math.md#polygon-operations), a list of outlines that are each a list of points, so they work with `m.polygon`, [`graphics2d.drawPolygon`](#graphics2ddrawpolygonpoints-color-order), the bodies of [`haylen.physics2d`](physics2d.md) and the regions of [`haylen.procedural2d`](procedural2d.md). Points that repeat the point before them are dropped, and so is an outline without a line. A tolerance that is not positive and finite raises `A path flattens within a positive and finite tolerance.`.

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')

local leaf = graphics2d.newPath()
leaf:moveTo(0, 0):quadraticTo(60, -50, 120, 0):quadraticTo(60, 50, 0, 0):close()
local shape, closed = leaf:outlines(0.5)
print(#shape, closed[1], m.polygon.area(shape))
```

## PolygonShape2D

A `PolygonShape2D` is a polygon whose corners round into arcs, such as a star with soft points, a hexagon or a pill, or the morph from one polygon to another. The option `polygon` of [`drawShape`](#graphics2ddrawshaperect-options), [`drawBox`](#graphics2ddrawboxrect-options) and [`drawGlass`](#graphics2ddrawglassrect-options) draws it, and the [`polygon` of a `UiTransform`](ui.md#uitransform) gives it to a node of a GUI. It has no size of its own and fills the rectangle that it draws in, so one shape serves every size. The [rendering guide](../2d/graphics.md#rounded-polygons-and-morphs) explains how it rounds, morphs and draws. Make a shape once and keep it, since it keeps its triangles between draws.

### graphics2d.newPolygon(options)

Returns the shape of a polygon. The table `options` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | `'regular'` | The kind `'regular'` has equal sides, `'star'` alternates its corners between two circles, and `'circle'` is round. These three lie centered in the largest square of the rectangle, the first two with a corner at the top. The kinds `'rectangle'`, `'pill'` and `'custom'`, a polygon of the `vertices`, fill the rectangle. |
| `points` | integer | `6` | The corners of a regular polygon or the outer corners of a star, from 3 to 128. |
| `innerRadius` | number | `0.5` | The radius of the inner corners of a star as a share of the outer ones, above 0 and at most 1. |
| `rounding` | number | `0` | The radius of the corners as a share of half the shorter side of the rectangle. A radius that does not fit the sides beside its corner shrinks. A circle and a pill leave it out. |
| `innerRounding` | number | `rounding` | The rounding of the inner corners of a star. |
| `smoothing` | number | `0` | How much of each arc turns into a curve that leaves the sides without a kink, from 0 to 1. |
| `rotation` | number | `0` | Turns the outline around the middle of the rectangle, in radians, clockwise. |
| `vertices` | list | none | The corners of the kind `'custom'`, from 3 to 128, each a table with `x` and `y`, shares of the width and the height of the rectangle from its top-left corner, and an optional `rounding` and `smoothing` of its own. The sides cannot cross. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local badge = graphics2d.newPolygon({kind = 'star', points = 8, innerRadius = 0.8, rounding = 0.3})
local arrow = graphics2d.newPolygon({kind = 'custom', rounding = 0.2, vertices = {
    {x = 0, y = 0}, {x = 0.7, y = 0}, {x = 1, y = 0.5, rounding = 0.4}, {x = 0.7, y = 1}, {x = 0, y = 1},
}})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawShape({100, 100, 160, 160}, {polygon = badge, color = '#FFFFC93C', borderWidth = 6, borderColor = '#FFFFFFFF'})
        graphics2d.drawBox({320, 100, 240, 160}, {polygon = arrow, background = '#FF2F86F6', shadows = {{y = 6, blur = 18, color = '#50000000'}}})
    end,
})
```

These errors come from a wrong polygon:

| Error | Cause |
| --- | --- |
| `A polygon has 3 to 128 corners, and this one has <count>.` | The `points` or the count of `vertices` is out of range. |
| `The inner radius of a star is a share of its outer radius above 0 and at most 1.` | The `innerRadius` of a star is out of range. |
| `The rounding of a polygon must be zero or more.` | A rounding is negative or not finite. |
| `The smoothing of a polygon goes from 0 to 1.` | A smoothing is out of range. |
| `The rotation of a polygon must be a finite number.` | The `rotation` is not finite. |
| `The vertices of a polygon must be finite numbers.` | A coordinate of a vertex is not finite. |
| `The side of a polygon from its vertex <index> repeats a vertex or meets another side, so it encloses no area of its own.` | The `vertices` repeat a point or their sides cross. |
| `The option "vertices" of a polygon is a list of tables with "x", "y" and an optional "rounding" and "smoothing".` | The `vertices` are not a list. |
| `A polygon is a shape that "graphics2d.newPolygon" or "graphics2d.newMorph" made, or a table with the options of "graphics2d.newPolygon".` | An end of a morph, or the `polygon` of a [`UiTransform`](ui.md#uitransform), is another value. |
| `The progress of a morph must be a finite number.` | The `progress` is not finite. |
| `The option "polygon" takes a shape that "graphics2d.newPolygon" or "graphics2d.newMorph" made.` | The option `polygon` of a shape, a box or a glass is another value, such as a table. |
| `A shape with a polygon draws whole, so it takes no sweep below a full turn.` | A shape or a glass has a `polygon` and a `sweep`. |
| `A glass with a polygon draws with the program of the renderer and takes no material. Draw a glass without the polygon instead.` | A glass has a `polygon` and a `material`. |

### graphics2d.newMorph(start, finish)

Returns the shape that turns from `start` into `finish` as its `progress` goes from 0 to 1. Each end is a shape or a table with the options of [`graphics2d.newPolygon`](#graphics2dnewpolygonoptions). A morph as an end counts as what it shows at the moment of the call, so a change that starts in the middle of another one goes on from there. The ends may have any count of points: the corners that lie closest and point the same way turn into each other.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local tween = require('haylen.tween')

local morph = graphics2d.newMorph({kind = 'circle'}, {kind = 'star', points = 5, innerRadius = 0.6, rounding = 0.3})
tween.to(morph, 0.8, {progress = 1}, {ease = 'backOut', repeatCount = -1, loopMode = 'pingPong'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawShape({100, 100, 200, 200}, {polygon = morph, color = '#FF6FDCA0'})
    end,
})
```

### Properties of PolygonShape2D

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `morph` | boolean | read | Whether the shape is a morph. |
| `progress` | number | read and write | How far the morph has come, from `0`, the start, to `1`, the finish. A progress past either end carries the way on, as a spring that swings past its goal does. It is a native property, so [`haylen.tween`](tween.md#native-properties) animates it without running Lua. A shape that is no morph keeps its form at any progress. |

### polygon:contains(rect, x, y)

Returns whether the point lies inside the shape that fills `rect`, such as for a press on a star.

### polygon:trace(rect, path)

Adds the outline of the shape that fills `rect` to the [`Path2D`](#path2d) `path` as one closed outline of curves, and returns the path, which fills, strokes and carries text like any path. A `rect` without a size, or one so thin for its length that the shape draws nothing in it, adds nothing. A `rect` with a number that is not finite raises `A polygon traces its outline into an area of finite numbers.`, and the path keeps what it held.

```lua
local graphics2d = require('haylen.graphics2d')

local star = graphics2d.newPolygon({kind = 'star', points = 5, rounding = 0.2})
local outline = star:trace({0, 0, 200, 200}, graphics2d.newPath())
print(star:contains({0, 0, 200, 200}, 100, 100), outline.empty)
```

## TextPath2D

A `TextPath2D` is a line that text follows, such as the curve of a banner, the rim of a badge or the edge of a road. The baseline of the first line of the text sits on the path from its start toward its end, and every glyph turns by the direction of the path at its middle, so no glyph bends or stretches. The [rendering guide](../2d/graphics.md#text-on-paths) explains how text follows a path.

### graphics2d.newTextPath(source, options)

Returns a new `TextPath2D` that follows the source: a list of points, a [`Path2D`](#path2d) with one outline, or a `Spline2D` of [`haylen.math`](math.md). The curves and arcs of a path or a spline turn into lines within `tolerance` of them.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `closed` | boolean | `false` | Joins the last point of a list of points to its first, so the text goes on around. A path or a spline keeps its own closing. |
| `tolerance` | number | `0.1` | The largest distance between the curves of a path or a spline and the lines that follow them. |
| `alignment` | string | `'start'` | Puts the text at the `'start'` of the path, around its middle with `'center'` or before its `'end'`. |
| `offset` | number | `0` | Moves the text along the path, toward its end when positive. |
| `distance` | number | `0` | Lifts the text away from the path toward the tops of its glyphs, or below the path when negative. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local rim = graphics2d.newPath():arc(400, 300, 120, math.pi, math.pi)
local badge = graphics2d.newTextPath(rim, {alignment = 'center', distance = 8})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawTextOnPath(nil, 'HARBOR TOWN', badge, {size = 36, color = '#FFFFD166'})
    end,
})
```

### graphics2d.drawTextOnPath(font, text, path, style)

Draws plain text along the path with the font and the style of [`graphics2d.drawText`](#graphics2ddrawtextfont-text-x-y-style), the draw order and the `colors` of ranges of the text included. The `scale` of the style stretches the text along the path and away from it. The path places and turns the text, so a style with an `anchor` or a `rotation` raises an error. The glyphs whose middle falls past the ends of an open path do not draw, and a closed path takes the text around. A y-sorted canvas sorts the text by the point of the path at its middle.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local road = graphics2d.newTextPath({{100, 400}, {300, 300}, {500, 360}, {700, 260}}, {alignment = 'center', distance = 6})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawPolyline({{100, 400}, {300, 300}, {500, 360}, {700, 260}}, 4, '#FF5A5A6E')
        graphics2d.drawTextOnPath(nil, 'Coast road', road, {size = 28, underline = true})
    end,
})
```

### graphics2d.drawTextOnPath(layout, path, style)

Draws a `TextLayout` of [`haylen.text`](text.md) along the path, whose style gives the paint of the text, its colors and the draw order, as [`graphics2d.drawText(layout, x, y, style)`](#graphics2ddrawtextlayout-x-y-style) does. Text laid out once draws every frame without shaping it again.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local text = require('haylen.text')

local ring = graphics2d.newTextPath(graphics2d.newPath():arc(300, 300, 90, 0, 2 * math.pi):close())
local motto = text.layout(nil, 'Around and around we go', {size = 24})

scene.push({
    ui = function(self)
        ring.offset = ring.offset + 1
        graphics2d.beginScreen()
        graphics2d.drawTextOnPath(motto, ring, {color = '#FF9CFF6A'})
    end,
})
```

### graphics2d.drawRichTextOnPath(markup, path, options)

Draws rich text along the path with the options of [`graphics2d.drawRichText`](#graphics2ddrawrichtextmarkup-x-y-options), its effects, images, backgrounds and lines included, whose pieces follow each line of the path they cover.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local arch = graphics2d.newTextPath(graphics2d.newPath():arc(480, 360, 200, math.pi, math.pi), {alignment = 'center'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichTextOnPath('[color=#FFFFD166][b]Grand[/b][/color] [wave]opening[/wave]', arch, {size = 40})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `points` | table | read | The points of the lines of the path as a list of `Vec2`, where a closed path ends with its first point again. |
| `length` | number | read | The length of the path. |
| `closed` | boolean | read | Whether the path closes, so the text goes on around. |
| `alignment` | string | read and write | Where the text sits: `'start'`, `'center'` or `'end'`. |
| `offset` | number | read and write | How far the text moves along the path from where its alignment puts it. |
| `distance` | number | read and write | How far the text lifts away from the path toward the tops of its glyphs. |

### path:frame(distance)

Returns the point of the path at the distance along it and the direction of the path there as `{point, tangent}`, two `Vec2` of which the tangent has length 1. A closed path goes around as often as the distance does, and an open path goes on straight past its ends.

```lua
local graphics2d = require('haylen.graphics2d')

local path = graphics2d.newTextPath({{0, 0}, {300, 400}})
local frame = path:frame(250)
print(frame.point.x, frame.point.y, frame.tangent.x, frame.tangent.y)
```

### path:lineEnd(distance)

Returns the distance along the path where the straight line that holds the distance ends, so a drawing that follows the path can bend only where the path does. Past the end of a lap of a closed path, the result lies past the distance by the same amount.

```lua
local graphics2d = require('haylen.graphics2d')

local path = graphics2d.newTextPath({{0, 0}, {100, 0}, {100, 100}})
print(path:lineEnd(40), path:lineEnd(120))
```

### path:wrap(distance)

Returns the distance from 0 to the length of a closed path that the distance stands for after it goes around, such as `30` for `-10` on a path of length `40`. An open path returns the distance as it is.

```lua
local graphics2d = require('haylen.graphics2d')

local ring = graphics2d.newTextPath({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {closed = true})
print(ring:wrap(-10), ring:wrap(95))
```

### path:textStart(width)

Returns the distance along the path where text of the width starts, by the alignment and the offset of the path, so a script can place its own drawings next to the text.

```lua
local graphics2d = require('haylen.graphics2d')

local path = graphics2d.newTextPath({{0, 0}, {200, 0}}, {alignment = 'center'})
print(path:textStart(80))
```

## RichText

A `RichText` is BBCode markup laid out with a font family. It caches its layout for its width and scale, runs its effects and its typewriter reveal as `text:update(dt)` advances, and draws the moment it has reached. The [text guide](../graphics/text.md#markup) lists every tag and explains the effects and the reveal. A [text of the world](graphics3d.md#text3d) shows one in 3D too, and two values of one rich text are `==`.

### graphics2d.newRichText(markup, options)

Returns a new `RichText` from `markup`, laid out once and drawn every frame with `text:draw(x, y, options)`. The table `options` is optional and takes the [rich text options](#rich-text-options).

Markup errors raise `Rich text markup at line <line>, column <column>: <problem>`, such as `The tag "[b]" is never closed.` or `The markup "[wiggle]" is neither a tag nor a registered text effect.`, as the [text guide](../graphics/text.md#markup) lists. Unknown option keys raise `Unknown option "<key>".`. A `maxWidth` that is not a finite number raises `Rich text needs a finite maximum width.`, a size, scale or line spacing that is not a positive number raises `Rich text needs a positive size, scale and line spacing.`, and a negative reveal speed raises `Rich text cannot reveal at a negative speed.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local family = graphics.newFontFamily({regular = graphics2d.defaultFont()})
local story = graphics2d.newRichText('[b]Welcome[/b], traveler!\nPress [color=gold]Start[/color] to [wave]begin[/wave].', {family = family, size = 36, maxWidth = 600, revealSpeed = 25})
local chapter = graphics2d.newRichText('Chapter [i]One[/i] in [font=title]gold[/font]', {family = family, size = 48, bold = true, fonts = {title = assets.font('fonts/title.ttf')}})

scene.push({
    update = function(self, dt)
        story:update(dt)
    end,
    ui = function(self)
        graphics2d.beginScreen()
        chapter:draw(660, 320)
        story:draw(660, 400)
    end,
})
```

### Rich text options

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `family` | FontFamily or Font | the default font | The family of text without a `[font]` tag. A `Font` becomes the regular face of a family of its own. |
| `size` | number | `32` | The size of text without a `[size]` tag, in canvas units: the height of the em square of the font. |
| `bold` | boolean | `false` | Styles all the text bold, as if inside `[b]`. |
| `italic` | boolean | `false` | Styles all the text italic, as if inside `[i]`. |
| `color` | Color | `'#FFFFFFFF'` | The color of text without a `[color]` tag. |
| `maxWidth` | number | `0` | The width the paragraphs wrap at. 0 never wraps, and the block is as wide as its widest line. |
| `balance` | string | `'lastLine'` | How the wrapped lines of every paragraph share its words, `'lastLine'`, `'allLines'` or `'none'`, like the text style option. |
| `align` | string | `'start'` | The alignment of paragraphs without their own: `'start'`, `'end'`, `'left'`, `'center'`, `'right'` or `'fill'`, where `'start'` and `'end'` follow the direction of each paragraph. |
| `lineSpacing` | number | `1.2` | The distance between lines as a multiple of their height. |
| `lineHeight` | string | `'natural'` | How tall the lines are, `'natural'` or `'uniform'`, like the text style option. |
| `direction` | string | `'auto'` | The direction of paragraphs without a `[p dir]` of their own: `'auto'` takes the direction of the first strong letter of each paragraph, and `'leftToRight'` and `'rightToLeft'` force it. |
| `tableDirection` | string | `'auto'` | The direction that tables lay their columns in where neither a `[p dir]` around them nor `direction` names one: `'auto'` takes the direction of the first paragraph of the table, and `'leftToRight'` and `'rightToLeft'` force it. |
| `language` | string | `''` | The BCP 47 language tag that the text is shaped for, such as `'ar'` or `'hi'`. |
| `scale` | number | `1` | Multiplies every size of the markup and the options. |
| `revealSpeed` | number | `0` | The characters per second that the typewriter reveal shows as `text:update` advances. 0 shows everything at once. |
| `underlineLinks` | boolean | `true` | Whether `[url]` text is underlined. |
| `ligatures` | boolean | `true` | Joins letters into the ligatures of the font, like the text style option. The text of `[code]` never takes ligatures. |
| `code` | boolean | `false` | Lays all of the text out as code, like the text of `[code]` but in the faces the markup picks, as the text style option of the same name does. |
| `pixelSnap` | boolean | `false` | Draws every line on whole pixels of the destination, like the [text style](#text-style) option, with its underlines, strikes, backgrounds and table borders a whole number of pixels thick. A letter that an effect such as `[wave]` moves keeps moving smoothly from its line. |
| `fonts` | table | none | The families or fonts that `[font=name]` tags name, as `{name = family}`, which come before the families of the [font library](graphics.md#graphicsaddfontfamilyname-family-options). A key that is not a string raises `The "fonts" option maps font names to families, so its keys must be strings.`. |

### graphics2d.escapeRichText(text)

Returns the markup that shows the string `text` as it is, with its brackets, so no tag in it works. Text of other people, such as a name or a message of a chat, goes through it before it joins markup of the app.

```lua
local graphics2d = require('haylen.graphics2d')

local line = '[b]' .. graphics2d.escapeRichText('[gg] Ana') .. '[/b] joined.'
print(line) -- [b][lb]gg[rb] Ana[/b] joined.
```

### graphics2d.drawRichText(markup, x, y, options)

Draws `markup` with the top-left corner of its block at `x`, `y`. The table `options` takes the [rich text options](#rich-text-options), `tint`, a `Color` that multiplies every color of the text and is white by default, and the keys of the [draw order](#draw-order). Its effects follow the time the app has run.

The text plugin keeps the layout of every markup and options that a frame draws or measures, compared by their values, with families and fonts compared by identity. A font given where a family goes stands for the same family each time. So text drawn the same way every frame lays out once and its frames allocate nothing. At the end of each frame it forgets the layouts that the frame did not use. The images of `[img]` tags are `texture` assets that live while a layout holds them, so they stay loaded while frames keep drawing the text, go back to the assets with the layouts that a frame no longer uses, and show the new pixels of a file that changes in development. Text whose markup changes often, such as a number that counts every frame, lays out at each change, and a `RichText` changed with `text.markup` costs the same.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText('[outline=3 color=#402000][size=64]Level [color=gold]3[/color][/size][/outline]', 40, 40, {layer = 5, tint = '#FFFFE0C0'})
    end,
})
```

### graphics2d.measureRichText(markup, options)

Returns the width and height of the block that `graphics2d.drawRichText` would draw with the same markup and options. A block that wraps at a `maxWidth` is as wide as `maxWidth`, so its paragraphs align inside it, and the boxes of its lines in [`text:frame()`](#textframe) end where their text ends.

```lua
local graphics2d = require('haylen.graphics2d')

local width, height = graphics2d.measureRichText('[b]Quest complete[/b]\nYou found [color=gold]12 coins[/color].', {size = 28, maxWidth = 400})
print(width, height)
```

### graphics2d.addTextEffect(name, effect, options)

Adds a text effect that runs as `[name]...[/name]` in rich text, in `haylen.graphics2d` and in `ui.richText`, and returns a [`Connection`](signal.md#connection) that removes it. The effect is a function or a table of keys. Every frame, it runs once for each tag over every glyph of the tag. The optional `options` table takes `owner`, a table or a userdata, and the effect ends with its owner, or with the [default owner](../core/lifecycle.md#subscription-scopes) when the options name none, such as the module that registered it. Any other key raises `Unknown option "<key>".`.

A function runs as `effect(run, attributes)`. The table `run` holds `count`, the number of glyphs of the tag, `time`, the seconds the text has run, and one [`FloatBuffer`](collections.md#floatbuffer) for each field of the glyphs, whose values count from 1 up to `count`:

| Buffer | Meaning |
| --- | --- |
| `index` | The place of the glyph, counted from 1 over every character inside the tag, spaces and images included. |
| `character` | The place of its character, counted from 1 in the whole text. |
| `codePoint` | The code point of the character. |
| `x`, `y` | The pen position of the glyph on the baseline. |
| `offsetX`, `offsetY` | The offset of the glyph, which the effect changes. |
| `red`, `green`, `blue`, `alpha` | The color of the glyph from 0 to 1, which the effect changes. |
| `visible` | 1 when the glyph shows and 0 when it hides, which the effect changes. |

The table `attributes` holds the attributes of the tag, with numbers as numbers, and `[name=value]` as `attributes.value`. The run, its buffers and the attributes table are the same tables every frame, and the buffers grow only for a tag longer than any before, so a frame of the effect allocates nothing.

A table plays keys without Lua. It takes `keys`, a list of keys in order of their time, `stagger`, the seconds each glyph starts after the glyph before it, 0 by default, and `loop`, whether the keys play again from the first once the last one passed, `true` by default, or hold the last key. Each key takes `time` in seconds, 0 by default, `offsetX` and `offsetY`, 0 by default, `color`, which multiplies the color of the glyph and is white by default, and `easing`, the [easing curve](tween.md#easing) to the next key, `'linear'` by default. A glyph holds the first key until its time comes, and the attribute `speed` of the tag multiplies the time, such as `[hop speed=2]`.

The effect added last under a name answers it, and the one before it answers again once that one leaves, because its connection ends or is blocked or its owner ends. Text that already shows the tag follows from its next frame. While no effect answers the name, that text shows plain glyphs in the tag, and new markup cannot name it. An error inside the effect stops the app like any script error. An effect runs while its text builds the picture of the moment, so changing or measuring that text from inside the effect raises `A text effect cannot change or lay out the rich text it runs on.`. These raise an error:

| Error | Cause |
| --- | --- |
| `A text effect name must be a single word, not "<name>".` | The name is empty or has spaces, line breaks or one of `=`, `[`, `]` and `/`. |
| `The name "<name>" belongs to a rich text tag, so no effect can take it.` | The name is a tag, such as `b` or `color`. |
| `The name "<name>" belongs to a built-in text effect, so no other effect can take it.` | The name is `wave`, `shake`, `tornado`, `fade`, `rainbow` or `pulse`. |
| `bad argument #2 to 'addTextEffect' (function or table expected, got <type>)` | The effect is neither a function nor a table. |
| `A keyframe text effect needs at least one key.` | The list `keys` is empty. |
| `The keys of a keyframe text effect need times of zero or more seconds, in order.` | A key has a negative time or an earlier time than the key before it. |
| `The offsets of the keys of a keyframe text effect must be finite numbers.` | An `offsetX` or `offsetY` is infinite or not a number. |
| `The stagger of a keyframe text effect must be zero or more seconds.` | The stagger is negative. |

```lua
local graphics2d = require('haylen.graphics2d')

graphics2d.addTextEffect('bounce', function(run, attributes)
    local height = attributes.height or 8
    for glyph = 1, run.count do
        local lift = math.abs(math.sin(run.time * 6 + run.index[glyph] * 0.5)) * height
        run.offsetY[glyph] = run.offsetY[glyph] - lift
    end
end)

graphics2d.addTextEffect('rise', {
    stagger = 0.05,
    loop = false,
    keys = {{time = 0, offsetY = 20, color = '#00FFFFFF', easing = 'cubicOut'}, {time = 0.4}},
})

local title = graphics2d.newRichText('[bounce height=12]Jump![/bounce] [rise]Level 2[/rise]', {size = 64})
```

### graphics2d.addTextIcon(name, texture, options)

Adds an image that `[icon=name]` shows inline, such as an input prompt, and returns a [`Connection`](signal.md#connection) that removes it. The table `options` takes `owner`, a table or a userdata, and the icon ends with its owner, or with the [default owner](../core/lifecycle.md#subscription-scopes) when the options name none. The icon added last under a name answers, and the one before it answers again once that one ends. Text that shows an icon lays out again when an icon comes or ends, and raises the error of a missing icon once no one holds the name.

The options also take `source`, a `Rect2D` of the texture that is the whole texture by default, and `width` and `height`. An icon without a size is as tall as its text and keeps the shape of its region, as one with a `width` or a `height` alone does, and the tag may set its own `width`, `height`, `color` and `valign`. An empty name raises `A text icon needs a name.`, a texture that is not valid raises `The text icon "<name>" needs a texture.`, and a number that is negative, infinite or no number raises `The text icon "<name>" needs a source and a size of finite numbers whose sides are not negative.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local prompts = assets.texture('ui/prompts.png', {filter = 'linear'})
graphics2d.addTextIcon('confirm', prompts, {source = {0, 0, 64, 64}, owner = self})
local hint = graphics2d.newRichText('Press [icon=confirm] to open the chest.', {size = 28})
```

### graphics2d.textEffectNames()

Returns the names of every registered text effect, the built-in ones included.

```lua
local graphics2d = require('haylen.graphics2d')

print(table.concat(graphics2d.textEffectNames(), ', '))
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `markup` | string | read and write | The markup. Setting another one lays the text out again and starts its effects and reveal over, and the one it has already changes nothing. |
| `maxWidth` | number | read and write | The width the paragraphs wrap at, 0 for none. |
| `balance` | string | read and write | How the wrapped lines of every paragraph share its words. |
| `scale` | number | read and write | Multiplies every size of the text. A scale that is not positive raises `Rich text needs a positive scale.`. |
| `family` | FontFamily | read and write | The family of text without a `[font]` tag. Setting a `Font` makes it the regular face of a family of its own. |
| `bold`, `italic` | boolean | read and write | Whether all the text is bold or italic, as if inside `[b]` or `[i]`. |
| `color` | Color | read and write | The color of text without a `[color]` tag. |
| `align` | string | read and write | The alignment of paragraphs without their own, like the `align` option. |
| `direction` | string | read and write | The direction of paragraphs without a `[p dir]` of their own, like the `direction` option. |
| `tableDirection` | string | read and write | The direction that tables lay their columns in, like the `tableDirection` option. |
| `language` | string | read and write | The BCP 47 language tag the text is shaped for. |
| `lineSpacing` | number | read and write | The distance between lines as a multiple of their height. |
| `lineHeight` | string | read and write | How tall the lines are, like the `lineHeight` option. |
| `revealSpeed` | number | read and write | The characters per second that the typewriter reveal shows, 0 for everything at once. |
| `underlineLinks` | boolean | read and write | Whether `[url]` text is underlined. |
| `ligatures` | boolean | read and write | Whether letters outside `[code]` join into the ligatures of the font. |
| `code` | boolean | read and write | Whether all of the text lays out as code. |
| `pixelSnap` | boolean | read and write | Whether every line draws on whole pixels of the destination. |
| `visibleCharacters` | integer | read and write | How many characters show. Setting it moves the reveal there, and a reveal that runs continues from there, while a negative count shows everything. |
| `visibleRatio` | number | read and write | The share of characters that show, from 0 to 1. Values outside that range count as its ends, and NaN raises `The visible ratio of rich text must be a number.`. |
| `characterCount` | integer | read | The characters of the text: one per cluster, which is a letter with its marks, a conjunct or a ligature, and one per image or icon. |
| `revealing` | boolean | read | Whether the reveal still has characters to show. |
| `time` | number | read | The seconds the text has run, which drive its effects. |

The option properties take the values of the [rich text options](#rich-text-options). Setting one to another value lays the text out again, while its effects keep their time and its reveal keeps the count that shows. A text that shows whole stays whole, so a `revealSpeed` set later reveals it only once `visibleCharacters` moves back, and a `revealSpeed` of 0 shows the rest at once. The base `size` and the `fonts` of `[font]` tags stay the ones the text was made with, and `scale` resizes the whole text.

```lua
local graphics2d = require('haylen.graphics2d')

local line = graphics2d.newRichText('Hello [b]there[/b]', {revealSpeed = 20})
line:update(0.25)
print(line.visibleCharacters, line.characterCount, line.revealing, line.time)
line.visibleRatio = 1
line.markup = 'Goodbye'
line.maxWidth = 400
line.scale = 1.5
line.family = graphics2d.defaultFont()
line.bold = true
line.italic = true
line.color = '#FFFFD070'
line.align = 'center'
line.direction = 'leftToRight'
line.language = 'en'
line.lineSpacing = 1.3
line.lineHeight = 'uniform'
line.revealSpeed = 0
line.underlineLinks = false
```

### text:update(dt)

Moves the effects and the reveal `dt` seconds forward. A `dt` that is negative or not finite raises `Rich text moves forward by a number of seconds that is finite and not negative.`. A `[pause=seconds]` tag holds the reveal before the next character, and `[speed=factor]` reveals the text inside it faster or slower. An image that was still loading takes its room once it arrives, at the next update.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local dialogue = graphics2d.newRichText('Wait for it...[pause=1] [shake]Boo![/shake]', {size = 40, revealSpeed = 15})

scene.push({
    update = function(self, dt)
        dialogue:update(dt)
    end,
    ui = function(self)
        graphics2d.beginScreen()
        dialogue:draw(100, 100)
    end,
})
```

### text:draw(x, y, options)

Draws the text with the top-left corner of its block at `x`, `y`. The table `options` is optional and takes `scale`, a `Vec2` that stretches the block from that corner without laying it out again, which suits pulses and pops. It also takes `tint`, a `Color` that multiplies every color of the text, and the keys of the [draw order](#draw-order). A canvas sorted by y sorts the text by the bottom of its block.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local sign = graphics2d.newRichText('[center][b]Village[/b]\n[size=70%]Population 42[/size][/center]', {size = 28, maxWidth = 240})
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        sign:draw(-120, -200, {layer = 3, scale = {1.1, 1.1}, tint = '#FFFFF0D0'})
    end,
})
```

### text:size(maxWidth)

Returns the width and height of the text block. With `maxWidth`, it returns the size the block would take wrapped at that width, without changing the width of the text, which is how a panel measures text before it places it. The layouts of the last few widths stay cached.

```lua
local graphics2d = require('haylen.graphics2d')

local label = graphics2d.newRichText('[size=48]Score[/size] 1200 points this round')
local width, height = label:size()
local narrowWidth, narrowHeight = label:size(200)
print(width, height, narrowWidth, narrowHeight)
```

### text:linkAt(x, y)

Returns the payload of the `[url]` link under a point of the text block, relative to its top-left corner, or `nil`. A link without a payload, such as `[url]https://haylen.dev[/url]`, uses its text. A link that the reveal has not reached is not there yet: all of it answers once its first character shows.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local help = graphics2d.newRichText('Read the [url=manual]manual[/url] or the [hint=Frequently asked questions]FAQ[/hint].', {size = 28})

scene.push({
    update = function(self, dt)
        local x, y = input.mousePosition()
        if input.mousePressed('left') then
            print(help:linkAt(x - 100, y - 100))
        end
    end,
    ui = function(self)
        graphics2d.beginScreen()
        help:draw(100, 100)
    end,
})
```

### text:hintAt(x, y)

Returns the text of the `[hint]` under a point of the text block, relative to its top-left corner, or `nil`. Like a link, a hint answers once its first character shows.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local help = graphics2d.newRichText('Ask the [hint=The old keeper of the lighthouse]keeper[/hint].', {size = 28})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        help:draw(100, 100)
        local x, y = input.mousePosition()
        local hint = help:hintAt(x - 100, y - 100)
        if hint then
            graphics2d.drawText(nil, hint, x + 16, y + 16, {size = 20})
        end
    end,
})
```

### text:frame()

Returns the text as it draws at this moment, with its effects applied and the characters that the reveal has not reached hidden. The table has `size` (`Vec2`), `lineCount` and these lists:

| Field | Entries |
| --- | --- |
| `glyphs` | `char` (the first code point of its character), `index` (the glyph index in its font), `character` (counted from 1), `rect` (the quad), `baseline`, `color`, `visible`, `size` (the text size), `syntheticBold` and `syntheticItalic`, and for a color glyph `image`, the `VectorImage` of its colors, in the order the lines show them. |
| `boxes` | `kind` (`'background'`, `'underline'`, `'strike'`, `'rule'`, `'cellBackground'` or `'cellBorder'`), `rect`, `color` and `visible`. |
| `images` | `rect`, `texture` and `visible` of every image and icon. |
| `links` | `rect`, `link` and `visible` of every piece of a link, several when it wraps. All of them are visible once the first character of the link shows. |
| `hints` | `rect`, `hint` and `visible` of every piece of a hint, visible like the pieces of a link. |
| `characters` | `rect`, `first` and `last`, the code points of the text without markup that it draws, counted from 1, where paragraphs end with a line break, and `rightToLeft` of every character in reading order. |
| `lines` | `rect`, `baseline` and `rightToLeft` of every line. |

```lua
local graphics2d = require('haylen.graphics2d')

local laid = graphics2d.newRichText('[b]Bold[/b] and [url=more]a link[/url]'):frame()
for _, glyph in ipairs(laid.glyphs) do
    print(glyph.char, glyph.rect.x, glyph.syntheticBold)
end
print(#laid.links, laid.links[1].link)
```

## NineSlice2D

A `NineSlice2D` is a frame made of nine regions of a texture, which draws at any size while its corners keep their shape. Make one with `graphics2d.newNineSlice` or with `atlas:slice(name)` of [`haylen.animation2d`](animation2d.md), and draw it with `graphics2d.drawNineSlice`. The [rendering guide](../2d/graphics.md#nine-slices) gives every rule of how the pieces lay out. Vector and rectangle properties return copies, so assign a new value instead of changing a returned one.

### graphics2d.newNineSlice(texture, options)

Returns a new `NineSlice2D` of `texture`. The table `options` is required. Give either `borders`, which cut `source` into nine regions, or `pieces`, which lists the nine regions directly:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `source` | Rect | the whole texture | The region of the texture that holds the frame, used with `borders`. |
| `borders` | table | required without `pieces` | The border sizes in pixels, as `{left, top, right, bottom}`. |
| `pieces` | table | none | Nine `Rect2D` values, row by row from the top-left corner to the bottom-right corner. |
| `fill` | string | `'stretch'` | The value `'stretch'` stretches the edges and the center. The value `'tile'` repeats them at their pixel size times the `borderScale` of the draw, at most 4096 times along a row or a column, so a frame squeezed far below its borders stretches its copies instead. |

These errors come from a wrong nine-slice:

| Error | Cause |
| --- | --- |
| `a nine-slice needs exactly nine pieces` | The `pieces` do not hold nine rectangles. It is the reason of a `bad argument` error. |
| `borders need left, top, right and bottom` | The `borders` do not hold four numbers. It is the reason of a `bad argument` error. |
| `The borders of a nine-slice cannot be negative.` | A border is negative. |
| `The borders of a nine-slice must fit inside its source rectangle, with the left and right borders at most its width and the top and bottom borders at most its height.` | The borders are larger than the source. |
| `unknown value '<name>'` | The `fill` is not `'stretch'` or `'tile'`. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local texture = assets.texture('ui/button.png')
local button = graphics2d.newNineSlice(texture, {borders = {45, 47, 45, 47}})
local tiled = graphics2d.newNineSlice(texture, {source = {0, 0, texture.width, texture.height}, borders = {45, 47, 45, 47}, fill = 'tile'})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawNineSlice(button, {100, 100, 400, 120})
        graphics2d.drawNineSlice(tiled, {100, 300, 400, 120})
    end,
})
```

### graphics2d.drawNineSlice(slice, rect, color, options)

Draws the nine-slice `slice` so it fills `rect`. The corners keep their size, the edges stretch or repeat along their length and the center fills the rest. Every piece samples only its own texels, so linear filtering never bleeds the gaps of an atlas into a frame. The argument `color` is white by default. The table `options` is optional and takes the keys of the [draw order](#draw-order) and `borderScale`, which multiplies the border sizes and is 1 by default. When `rect` is narrower or shorter than the borders of an axis, every border shrinks by the same factor until the borders of that axis meet, so the corners keep their shape, and a `rect` without a positive width and height draws nothing. A `borderScale` that is not positive raises `A nine-slice border scale must be positive.`, and a nine-slice without a texture raises `Cannot draw a nine-slice without a texture.`. The method [`slice:layout`](#slicelayoutrect-borderscale) returns the quads a draw makes.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local banner = graphics2d.newNineSlice(assets.texture('ui/banner.png'), {borders = {100, 68, 84, 111}})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawNineSlice(banner, {660, 200, 600, 400}, '#FFFFFFFF', {layer = 1, borderScale = 0.75})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `texture` | Texture | read and write | The texture the regions come from. |
| `pieces` | table | read and write | The nine source `Rect2D` values, row by row from the top-left corner. Writing needs exactly nine, or it raises a `bad argument` error that ends with `a nine-slice needs exactly nine pieces`. |
| `fill` | string | read and write | `'stretch'` or `'tile'`. |
| `borders` | table | read | The border sizes as `{left, top, right, bottom}`, in the form `graphics2d.newNineSlice` takes: the width of the widest piece of each side column and the height of the tallest piece of each side row. |
| `valid` | boolean | read | The value is `true` when the nine-slice has a texture. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local panel = graphics2d.newNineSlice(assets.texture('ui/banner.png'), {borders = {100, 68, 84, 111}})
print(table.concat(panel.borders, ', '), panel.fill, #panel.pieces, panel.pieces[5].width)
panel.fill = 'tile'
local wide = graphics2d.newNineSlice(panel.texture, {borders = panel.borders, fill = panel.fill})
print(wide.valid)
```

### slice:layout(rect, borderScale)

Returns the quads that `graphics2d.drawNineSlice` draws for `rect` and `borderScale`, which is 1 by default, as a list of `{area = Rect, source = Rect}`. Here `area` is the part of `rect` that a quad covers, and `source` the region of the texture it shows, in pixels. An app that draws frames its own way, such as a GUI library of its own or a frame of meshes, takes the same layout. A `rect` without a positive width and height returns an empty list, and a scale that is not positive raises `A nine-slice border scale must be positive.`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local panel = graphics2d.newNineSlice(assets.texture('ui/panel.png', {filter = 'linear'}), {borders = {16, 16, 16, 16}, fill = 'tile'})
for _, patch in ipairs(panel:layout({0, 0, 300, 120}, 0.5)) do
    print(patch.area.x, patch.area.width, patch.source.x, patch.source.width)
end
```

## Material2D

A `Material2D` shades draws with a custom shader and holds values for the uniforms and textures of the shader, which it sets by the names the shader declares them with. The `material` key of a [draw order](#draw-order), of a sprite and of the `materials` of a post-process applies it. A draw copies the values when it is made. The [shader guide](../graphics/shaders.md) explains how to write and compile shaders. Materials compare equal with `==` when they are the same material.

### graphics2d.newMaterial(shader, uniforms)

Returns a new `Material2D` that shades draws with `shader`, a `Shader` that [`haylen.assets`](assets.md#assetsshaderpath) loads from a `.shader` file compiled by the tooling. The table `uniforms` is optional and holds first values by name, which `material:set` takes one by one. A key of it that is not a string raises a `bad argument` error that ends with `uniform names must be strings`. A shader without the variants that the draws of a material ask for raises `The shader "<name>" holds no variant of one program for every kind of draw. Compile it from a source that declares one "@program" and includes "haylen/material.glsl".`, and no shader raises `A material needs a shader.`. A shader that declares a multisampled texture or a storage buffer of its own raises an error too, since no material binds one, as the table of [errors](#errors) lists.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local ripple = graphics2d.newMaterial(assets.shader('shaders/ripple.shader'), {strength = 0.02, tint = '#FFC0E0FF'})
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        ripple:set('time', haylen.elapsed())
        graphics2d.beginWorld(camera, {clear = '#FF203040', postProcess = {materials = {ripple}}})
        graphics2d.drawRect({-200, -100, 400, 200}, '#FF3A7D44')
        graphics2d.draw(graphics.whiteTexture(), 0, 0, {width = 64, height = 64, material = ripple})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `shader` | Shader | read | The shader of the material. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local shine = graphics2d.newMaterial(assets.shader('shaders/shine.shader'))
print(shine.shader.name, shine == shine)
```

### material:set(name, value)

Sets a uniform or a texture of the shader by name. The value fits the type of the uniform:

| Uniform | Value |
| --- | --- |
| `float`, `int` | A number. Integers round to the nearest one and take numbers from -2147483648 to 2147483647. |
| `vec2`, `ivec2` | A `Vec2`, or a table `{x, y}` or `{x = 0, y = 0}`. |
| `vec3`, `ivec3` | A `Vec3`, a table `{x, y, z}` or `{x = 0, y = 0, z = 0}`, or a `Color`, whose red, green and blue fill a `vec3`. |
| `vec4`, `ivec4` | A `Vec4`, a table `{x, y, z, w}` or `{x = 0, y = 0, z = 0, w = 0}`, a `Color` or a color string. |
| `mat4` | A `Transform2D`, which moves x and y like the transform, or a list of 16 numbers in column order. |
| arrays | A list of every number of every element, such as 12 numbers for `vec4 palette[3]`. |
| texture | A `Texture`, or `nil` for a white texture. A texture of the sample type `depth`, which `@sample_type` names in the shader, takes the `depthTexture` of a render target, one of the sample type `unfilterable_float` takes a texture with the filter `'nearest'`, and every other texture takes a texture of colors that the device [filters](graphics.md#textures-that-the-device-does-not-filter). |

An unknown name raises `The shader "<name>" has no uniform named "<key>".`. A value that does not fit raises an error that names the type and the count of numbers the uniform takes, such as `The uniform "tint" is a "vec4", which takes 4 numbers, not 1.` or `The uniform "palette" is an array of 3 "vec4", which takes 12 numbers, not 4.`. A number that is not finite raises `The uniform "<name>" takes finite numbers.`, and an integer out of its range raises `The uniform "<name>" takes whole numbers from -2147483648 to 2147483647.`. A texture that the shader does not have raises `The shader "<name>" has no texture named "<texture>".`, and a texture of another kind than the shader declares raises `The texture "<name>" of the shader "<shader>" takes a texture of the kind "<kind>", not one of "<kind>".`.

A value equal to the one that the material has changes nothing, so an app can set the same value before every draw and neighboring draws still merge into one draw call.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')

local shine = graphics2d.newMaterial(assets.shader('shaders/shine.shader'))
shine:set('speed', 2)
shine:set('direction', m.vec2(1, 0.5))
shine:set('glint', '#FFFFE080')
shine:set('warp', m.transform2dFromRotation(0.2))
```

### material:get(name)

Returns the value of a uniform or a texture. Uniforms that were never set read as zeros.

| Uniform | Value |
| --- | --- |
| `float`, `int` | A number. |
| `vec2`, `ivec2` | A `Vec2`. |
| `vec3`, `ivec3` | A `Vec3`. |
| `vec4` | A `Color`. |
| Any other uniform, and every array | A list of numbers. |
| texture | The `Texture`, or `nil` when none is set. |

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local shine = graphics2d.newMaterial(assets.shader('shaders/shine.shader'), {speed = 3})
print(shine:get('speed'), shine:get('glint'), shine.shader.name)
```

## DistanceField2D

A `DistanceField2D` holds, for every cell of a grid over an area of the world, the distance to the nearest edge of the shapes of a scene, negative inside closed shapes. It draws soft shadows, glows, outlines and fills of those shapes, custom shaders read it as a texture, and [particles](particles2d.md#emittersetcollisionfieldfield) collide with it. The [rendering guide](../2d/graphics.md#distance-fields) explains how it builds and draws. Fields compare equal with `==` when they are the same field.

### graphics2d.newDistanceField(options)

Returns a new `DistanceField2D` that measures nothing yet, with these options:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `area` | Rect | required | The rectangle of the world that the field covers. |
| `columns` | integer | `256` | The cells across the area, from 2 to 2048. |
| `rows` | integer | `256` | The cells down the area, from 2 to 2048. |

An area without a width and a height raises `A distance field needs an area with a width and a height.`, and a count of cells out of range raises `A distance field has from 2 to 2048 columns and rows, while it was given <columns> by <rows>.`.

```lua
local graphics2d = require('haylen.graphics2d')

local field = graphics2d.newDistanceField({area = {0, 0, 1280, 720}, columns = 320, rows = 180})
print(field.columns, field.cellSize.x)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `area` | Rect | read | The rectangle of the world that the field covers. |
| `columns`, `rows` | integer | read | The cells across and down the area. |
| `cellSize` | Vec2 | read | The size of one cell in world units. |
| `texture` | Texture | read | The distances of the last build, one half float channel in world units that blends between the cells, or an invalid texture before the first build. A custom shader of a [material](#material2d) reads it at `(point - area.xy) / area.zw`. |

```lua
local graphics2d = require('haylen.graphics2d')

local field = graphics2d.newDistanceField({area = {0, 0, 512, 512}})
field:build({circles = {{center = {256, 256}, radius = 64}}})
print(field.area.width, field.texture.width)
```

### field:build(shapes)

Measures the shapes and writes the texture, replacing what the field held. The table `shapes` takes these keys, each a list in world coordinates:

| Key | Type | Meaning |
| --- | --- | --- |
| `occluders` | list of Occluder | [Occluders](lighting2d.md#occluder2d), or tables of their properties, through their position, rotation and scale. A closed occluder has an inside and an open one is only its edges. |
| `circles` | list of Circle | Circles, such as `{center = {x, y}, radius = r}`. |
| `boxes` | list of Rect | Rectangles. |

Shapes outside the area count through the cells of its border. A build that runs every frame allocates nothing once its lists stopped growing. A circle without a positive radius raises `A circle of a distance field needs a center of finite numbers and a positive radius.`, a box without a size raises `A box of a distance field needs a corner of finite numbers, a width and a height.`, and an occluder with too few points raises the error of [`lighting2d.newOccluder`](lighting2d.md#lighting2dnewoccluderproperties).

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')

local field = graphics2d.newDistanceField({area = {0, 0, 640, 360}, columns = 320, rows = 180})
local wall = lighting2d.newOccluder({points = {200, 100, 260, 100, 260, 260, 200, 260}})
field:build({occluders = {wall}, circles = {{center = {420, 180}, radius = 40}}, boxes = {{40, 300, 560, 20}}})
```

### field:buildAsync(shapes, options)

Measures a copy of the shapes on the task pool and returns a promise that resolves with the field once it holds the result and wrote its texture, on the frame thread. The field keeps drawing what it held until then. When builds of one field overlap, the one that began last stays, so the result of an earlier one that ends after it changes nothing. The options take an `owner` and a `cancel`, and a promise that they give up leaves the field as it was.

```lua
local async = require('async')
local graphics2d = require('haylen.graphics2d')

local field = graphics2d.newDistanceField({area = {0, 0, 2048, 2048}, columns = 1024, rows = 1024})
async.spawn(function()
    field:buildAsync({boxes = {{100, 100, 400, 50}, {900, 300, 60, 600}}}):await()
    print(field:distance({0, 0}))
end)
```

### field:distance(point)

Returns the distance from `point` to the nearest edge, blended between the four cells around it and negative inside a closed shape. A point outside the area adds its distance to the area, and a field without shapes answers about a million. A point that is not a number has a distance that is not a number either.

```lua
local graphics2d = require('haylen.graphics2d')

local field = graphics2d.newDistanceField({area = {0, 0, 200, 200}})
field:build({circles = {{center = {100, 100}, radius = 50}}})
print(field:distance({100, 100}), field:distance({180, 100}))
```

### field:normal(point)

Returns the direction away from the nearest shape at `point` as a `Vec2` of length 1, or a zero vector where the field is flat, and a point that is not finite gives a zero vector.

```lua
local graphics2d = require('haylen.graphics2d')

local field = graphics2d.newDistanceField({area = {0, 0, 200, 200}})
field:build({boxes = {{80, 80, 40, 40}}})
local away = field:normal({150, 100})
print(away.x, away.y)
```

### graphics2d.drawDistanceField(field, options)

Draws one quad over the area of the field that shows, from the back: the shadows that the shapes cast from a light, a glow around them, an outline along their edges and a fill inside them. A draw with a `light` marches from each pixel toward the light through the field, and a draw without one skips that work. The table `options` is optional and also takes the keys of the [draw order](#draw-order) but `material`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `fill` | Color | `'#00000000'` | The color inside closed shapes. |
| `outlineColor` | Color | `'#FFFFFFFF'` | The color of the band along every edge. |
| `outlineWidth` | number | `1` | The width of that band in world units, which `0` turns off. |
| `glowColor` | Color | `'#00000000'` | The color of the glow outside the shapes, which fades with the square of the distance. |
| `glowRadius` | number | `0` | How far the glow reaches in world units. |
| `light` | Vec2 | none | The point in the world that casts the shadows of the shapes. Without it the draw has no shadows. |
| `shadowColor` | Color | `'#99000000'` | The color of the shadows. |
| `softness` | number | `0.125` | How soft the edges of the shadows are, as a share of the distance from the shape that casts them. An edge that falls 100 units behind its shape is about 12 units wide with `0.125` and 50 units wide with `0.5`. |

A field that never built raises `A distance field draws once its texture is on the device. Upload the field after it builds.`, a negative outline width or glow radius raises `The outline width and the glow radius of a distance field draw must be zero or more.`, and a softness that is not positive raises `The softness of the shadows of a distance field draw must be positive.`.

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local field = graphics2d.newDistanceField({area = {-320, -180, 640, 360}, columns = 320, rows = 180})
local crates = {lighting2d.newOccluder({points = {-60, -60, 60, -60, 60, 60, -60, 60}})}

scene.push({
    update = function(self, dt)
        crates[1].rotation = crates[1].rotation + dt
        field:build({occluders = crates, circles = {{center = {180, 40}, radius = 36}}})
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawDistanceField(field, {light = {-240, -140}, softness = 0.1, glowColor = '#8060C0FF', glowRadius = 24, fill = '#FF404858', outlineWidth = 2})
    end,
})
```

## Errors

These messages come from the functions and methods of the module, besides the errors of options that [values](#values) lists.

| Message | Cause |
| --- | --- |
| `No canvas is active. Call "beginWorld", "beginScreen" or "beginTarget" before drawing.` | A draw or a canvas query ran without an open canvas. |
| `The <role> of a buffer draw lie in a buffer of the usage "<usage>".` | A buffer of `graphics2d.drawSpriteBuffer`, `graphics2d.drawMeshBuffer` or `graphics2d.drawLightBuffer` is missing or lacks the usage of its role. |
| `The draw record of a buffer draw takes <bytes> bytes of its arguments, from an offset that is a multiple of 4.` | The draw record of a buffer draw does not fit its arguments, or its offset is no multiple of 4. |
| `A sprite buffer draws without a part mask and without a distortion.` | The order of `graphics2d.drawSpriteBuffer` has a part mask or a distortion, and `graphics2d.drawMeshBuffer` raises the same for a mesh buffer. |
| `A light of a light buffer is a point or spot light without shadows, since a canvas places directional lights and shadows for each light it draws.` | `graphics2d.packLight` took a directional light or a light with shadows, and `graphics2d.drawLightBuffer` raises the same for its `light`. |
| `The option "pick" takes the table or the userdata that the inspector selects when a press on the screen picks the draw.` | The option `pick` of a draw holds another type while a pick runs. |
| `A camera viewport needs finite numbers and a positive width and height.` | The viewport of the camera of a canvas is empty or holds a number that is not finite. |
| `A canvas draws through a camera with a finite <property>, while it has <x>, <y>.` | The position, the offset or the shake offset of the camera of a canvas is not finite. |
| `A canvas draws through a camera with a finite rotation, while its view turns by <angle>.` | The `rotation` of the camera of a canvas, or its shake through `maxShakeAngle`, is not finite. |
| `A canvas cannot show the view of a camera at <x>, <y> with the zoom <x>, <y>. Bring the zoom nearer to 1 or the position nearer to 0, 0.` | The zoom or the position of the camera of a canvas is past the range that a view holds. |
| `World canvases only support a clear color with lighting or post-processing.` | A world canvas without `ambientLight` or `postProcess` got a `clear` color. |
| `Screen canvases do not support lighting, post-processing, high dynamic range or tone mapping.` | A screen canvas got `ambientLight`, `postProcess`, `highDynamicRange`, a `toneMapping` or an `exposure`. |
| `A canvas keeps high dynamic range and maps its tones only with lighting or post-processing, whose images hold them.` | A canvas without `ambientLight` or `postProcess` got `highDynamicRange`, a `toneMapping` or an `exposure`. |
| `The exposure and the white point of a canvas must be positive.` | A canvas got an `exposure` or a `whitePoint` that is 0, negative or not a finite number. |
| `The graphics API "<api>" of this device does not render, blend and filter half floats, so no canvas keeps high dynamic range on it. Ask for it only where the renderer reports lighting of high dynamic range.` | A canvas got `highDynamicRange` where `graphics2d.hdrLighting()` is `false`. |
| `Screen canvases do not support a clear color.` | A screen canvas got a `clear` color. |
| `Text on a path takes no anchor or rotation in its style, since the path places and turns it. Use the alignment, the offset and the distance of the path instead.` | A text on a path got an `anchor` or a `rotation`. |
| `A text path needs at least two different points, so its text has a line to follow.` | A text path got fewer than two different points. |
| `A text path follows one outline of a path, and this path has <count>.` | A text path got a path with no outline or with several. |
| `The points of a text path must be finite numbers.` | A text path got a point that is not a finite number. |
| `The points of a text path lie too far apart for a length.` | The length of a text path is past the range of the numbers. |
| `The offset and the distance of a text path must be finite numbers.` | A text path got an `offset` or a `distance` that is not a finite number. |
| `A render target canvas needs a valid render target.` | The target of `graphics2d.beginTarget` is not valid. |
| `A canvas draws into the first color of a render target, of the format "<format>", which the graphics API "<api>" of this device does not blend into. ...` | The first color of the target of `graphics2d.beginTarget` is in a format the device does not blend into. |
| `A glass reads what its canvas drew before it, which a memoryless render target of several samples keeps only inside each pass. ...` | A glass draws into a canvas whose target is memoryless and has several samples. |
| `A draw takes a depth texture only through a material texture of the sample type "depth".` | A draw, a batch or a part mask names the depth texture of a render target. |
| `The texture of a 2D draw is filtered, and this device samples the format "<format>" only without filtering. ...` | A draw, a batch, a light, a part mask or a lookup texture names a texture in a format that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter). |
| `The texture "<name>" of the shader "<shader>" takes the depth texture of a render target.` | `material:set` gives a texture of colors to a texture of the sample type `depth`. |
| `The texture "<name>" of the shader "<shader>" takes a texture of colors, not the depth texture of a render target.` | `material:set` gives the depth texture of a render target to a texture of colors. |
| `The texture "<name>" of the shader "<shader>" is filtered, and this device samples the format "<format>" only without filtering. ...` | `material:set` gives a filtered texture one in a format that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter). |
| `The texture "<name>" of the shader "<shader>" is read without filtering, so it takes a texture with the filter "nearest", also for "minFilter" and "mipFilter".` | `material:set` gives a texture of the sample type `unfilterable_float` one with a `'linear'` filter. |
| `A draw cannot sample the render target that its canvas draws into.` | A draw used the texture of its own target. |
| `The post-processing of a canvas cannot sample the render target that the canvas draws into. ...` | The `colorLut` or a texture of a material of the `postProcess` of a canvas is the texture of its own target, or of the target of the capture that is open. |
| `The "popClip" call has no matching "pushClip".` | The function `graphics2d.popClip` had no clip to remove. |
| `The "popFade" call has no matching "pushFade".` | The function `graphics2d.popFade` had no fade to remove. |
| `A fade needs a length of zero or more and strengths from 0 to 1.` | The `length` of a fade is negative, or one of its strengths is outside `0` to `1`. |
| `A draw takes <count> edges of the fades around it, and the most it takes is 8. Nest fewer fading areas around it.` | Too many fading edges reach into the clip of one draw. |
| `The "popLayerOffset" call has no matching "pushLayerOffset".` | The function `graphics2d.popLayerOffset` had no offset to remove. |
| `The "endGroup" call has no matching "beginGroup".` | The function `graphics2d.endGroup` had no open group. |
| `The "popMask" call has no matching "pushMask".` | The function `graphics2d.popMask` had no open mask. |
| `The function that draws the shape of a mask must stay in its canvas and end every group and mask that it begins.` | The function of `graphics2d.pushMask` opened a canvas or left a group or a mask open. |
| `A group needs an opacity from 0 to 1.` | The `opacity` of a group is out of range. |
| `A group needs a dither of zero or more.` | The `dither` of a group is negative. |
| `A mask needs a dither of zero or more.` | The `dither` of a mask is negative. |
| `A group that blends with what lies below draws in a canvas without ambient light.` | A group with a blend from `'overlay'` on is in a lit canvas. |
| `The blend mode "<name>" mixes with what lies below, which only groups do. Draw inside "beginGroup" with that blend instead.` | A draw that is not a group has a blend from `'overlay'` on. |
| `A draw needs a specular strength and an emission of zero or more.` | The `specular` or `emission` of a draw is negative. |
| `A draw shininess must be from 1 to 255.` | The `shininess` of a draw is out of range. |
| `Image blends, metaballs and distance fields do not take a material.` | An image blend, metaballs or a distance field got a `material`. |
| `A polygon traces its outline into an area of finite numbers.` | The `rect` of `polygon:trace` holds a number that is not finite. |
| `A distance field needs an area with a width and a height.` | The `area` of `graphics2d.newDistanceField` has no size. |
| `A distance field has from 2 to 2048 columns and rows, while it was given <columns> by <rows>.` | The `columns` or `rows` of `graphics2d.newDistanceField` are out of range. |
| `A circle of a distance field needs a center of finite numbers and a positive radius.` | A circle of `field:build` has no radius, or its center is not a number. |
| `A box of a distance field needs a corner of finite numbers, a width and a height.` | A box of `field:build` has no size, or its corner is not a number. |
| `An occluder of a distance field needs points of finite numbers.` | A point of an occluder of `field:build` is not a number. |
| `A distance field draws once its texture is on the device. Upload the field after it builds.` | The function `graphics2d.drawDistanceField` got a field that never built. |
| `The outline width and the glow radius of a distance field draw must be zero or more.` | The `outlineWidth` or `glowRadius` of a distance field draw is negative. |
| `The softness of the shadows of a distance field draw must be positive.` | The `softness` of a distance field draw is not positive. |
| `A draw with a part mask does not take a material.` | A recolored draw got a `material`. |
| `A sprite takes a part mask or an effect, not both.` | A sprite has both. |
| `A sprite with an effect does not take a material.` | A sprite with an effect got a `material`. |
| `A sprite effect needs a dissolve and a dissolve edge from 0 to 1, a dissolve size from 1 to 64 and an outline width and a glow size from 0 to 64.` | A value of a sprite effect is out of range. |
| `Only sprites, sprite batches, nine-slices, shapes and meshes draw as distortion.` | Another draw got a `distortion`. |
| `A baked sprite batch draws without a distortion. Draw a sprite batch to distort with its sprites.` | The function `graphics2d.drawStatic` got a `distortion`. |
| `A baked sprite batch draws without a part mask. Draw a sprite batch to recolor its sprites.` | The function `graphics2d.drawStatic` got a `partMask`. |
| `A vector image draws without a part mask.` | The function `graphics2d.drawVector` got a `partMask`. |
| `Cannot draw a sprite without a texture.` | A sprite has no valid texture. |
| `Cannot draw a nine-slice without a texture.` | A nine-slice has no texture. |
| `Cannot draw a vector image without a document.` | A vector image has no document. |
| `An image blend needs a texture to blend from and one to blend to.` | A texture of `graphics2d.drawImageBlend` is missing. |
| `A static batch needs a texture and at least one sprite.` | The method `batch:bake` ran on an empty batch. |
| `A sprite batch needs a texture.` | The list of `graphics2d.newSpriteBatch` is empty. |
| `A sprite batch holds at most 16777216 sprites.` | A batch would hold more sprites. |
| `Sprite batch index is out of range.` | The `first` of `batch:writeFields` or `batch:readFields` is more than one past the last sprite. |
| `A sprite batch with several textures or sprite data does not bake. Draw it as a sprite batch instead.` | The method `batch:bake` ran on such a batch. |
| `A sprite layout needs at least one field.` | A list of sprite fields is empty. |
| `A sprite layout names each field once, and "<name>" comes twice.` | A list of sprite fields names a field twice. |
| `A "drawBatch" call with a float buffer needs the fields each sprite takes, such as "fields = {'x', 'y'}".` | The layout of `graphics2d.drawBatch` lacks `fields`. |
| `A shape with a polygon draws whole, so it takes no sweep below a full turn.` | A shape or a glass has a `polygon` and a `sweep`. |
| `The option "polygon" takes a shape that "graphics2d.newPolygon" or "graphics2d.newMorph" made.` | The option `polygon` of a shape, a box or a glass is another value, such as a table. |
| `A shape needs corner radii, a border width and a softness of zero or more.` | A value of `graphics2d.drawShape` is negative. |
| `A glass needs corner radii, a border width and a softness of zero or more.` | A value of the shape of `graphics2d.drawGlass` is negative. |
| `A glass needs a blur, a saturation, a brightness, a rim width and a refraction of zero or more.` | A value of the glass of `graphics2d.drawGlass` is negative. |
| `A glass needs a rim from 0 to 1.` | The `rim` of a glass is out of range. |
| `A glass draws in a canvas without ambient light. Draw it in a canvas that begins after the lit one.` | The function `graphics2d.drawGlass` ran in a lit canvas. |
| `The option "filter" of a glass takes no drop shadow, since a glass shows what lies behind it.` | The filter of `graphics2d.drawGlass` has a drop shadow. |
| `The filter function "<name>" needs an amount of zero or more.` | An amount of a filter is negative, or past 1 for `grayscale`, `invert` and `sepia`. |
| `A filter takes one drop shadow. Draw the group inside another group to give it a second one.` | A filter has two drop shadows. |
| `The mask of a group needs a gradient or an image, and only one of them.` | The `mask` of `graphics2d.beginGroup` has both or neither. |
| `The option "radius" of a shape takes one radius for every corner or four, from the top-left corner clockwise.` | The `radius` table of a shape has another length. |
| `Points take either one "color" or "colors" for each point.` | The function `graphics2d.drawPoints` got both. |
| `Points take one color for each of their <count> points.` | The `colors` of `graphics2d.drawPoints` have another count. |
| `The points draw <count> of the <total> they were given.` | The `count` of `graphics2d.drawPoints` is past the points. |
| `Mesh index refers to a vertex that does not exist.` | An index of a mesh is past its vertices. |
| `A mesh lists its triangles as three indices each, and <count> is not a multiple of three.` | The indices of a kept mesh are not whole triangles. |
| `A grid mesh needs at least one column and one row and at most 1048576 cells.` | The size of `graphics2d.newGridMesh` is out of range. |
| `A path has no point to continue from, so "moveTo" comes before its first line or curve.` | A line or a curve came before the first point of a path. |
| `A path closes only an outline it has open, so "close" follows a move, a line, a curve or an arc.` | The method `path:close` had no open outline. |
| `A path takes finite coordinates.` | A point of a path command is not finite. |
| `An arc of a path takes a finite radius of zero or more and finite angles.` | A value of `path:arc` is wrong. |
| `A path flattens within a positive and finite tolerance.` | The tolerance of `path:outlines` is not positive and finite. |
| `The positions of a mesh come in x and y pairs for the vertices it has, <count>, from the first one given.` | The positions of `mesh:setPositions` or `mesh:readPositions` reach past the vertices. |
| `Text needs a finite size, maximum width, maximum height, minimum scale and line spacing.` | A value of a text style is not finite. |
| `The "<property>" of <owner> must be a color of finite numbers.` | A color of a canvas, of post-processing, of a sprite effect, of a distance field draw, of a light, of a text style, of rich text or of a stop of a gradient holds a number that is not finite, such as the result of `0 / 0`. |
| `The "minScale" of a text style is a share of its size above 0 and at most 1.` | The `minScale` of a text style is out of range. |
| `Rich text needs a finite maximum width.` | The `maxWidth` of rich text is not finite. |
| `Rich text needs a positive size, scale and line spacing.` | A size, scale or line spacing of rich text is not positive. |
| `Rich text needs a positive scale.` | The property `text.scale` got a value that is not positive. |
| `Rich text cannot reveal at a negative speed.` | The `revealSpeed` of rich text is negative. |
| `Rich text moves forward by a number of seconds that is finite and not negative.` | The `dt` of `text:update` is wrong. |
| `The visible ratio of rich text must be a number.` | The property `text.visibleRatio` got NaN. |
| `A text effect cannot change or lay out the rich text it runs on.` | An effect changed or measured its own text. |
| `The "fonts" option maps font names to families, so its keys must be strings.` | A key of the `fonts` option is not a string. |
| `A nine-slice border scale must be positive.` | The `borderScale` of a nine-slice is not positive. |
| `The borders of a nine-slice cannot be negative.` | A border of `graphics2d.newNineSlice` is negative. |
| `The borders of a nine-slice must fit inside its source rectangle, with the left and right borders at most its width and the top and bottom borders at most its height.` | The borders are larger than the source. |
| `A metaball radius must be positive.` | The radius of `graphics2d.drawMetaballs` is not positive. |
| `A metaball threshold must be between 0 and 1.` | The `threshold` is out of range. |
| `A metaball outline width must be zero or more and keep the threshold plus the width below 1.` | The `outlineWidth` is out of range. |
| `Lights can only be drawn in a lit canvas, a world or render target canvas with ambient light.` | The function `graphics2d.drawLight` ran in another canvas. |
| `Occluders can only be drawn in a lit canvas, a world or render target canvas with ambient light.` | The function `graphics2d.drawOccluder` ran in another canvas. |
| `A material needs a shader.` | The function `graphics2d.newMaterial` got no shader. |
| `A post-processing material needs a shader.` | An entry of the `materials` of a post-process has no shader. |
| `The shader "<name>" holds no variant of one program for every kind of draw. Compile it from a source that declares one "@program" and includes "haylen/material.glsl".` | The shader of a material lacks the variants of the shader library. |
| `The shader "<name>" has no uniform named "<key>".` | The methods `material:set` or `material:get` named another uniform. |
| `The shader "<name>" has no texture named "<texture>".` | The method `material:set` gives a texture to a name that no texture of the shader has. |
| `The uniform "<name>" is <shape> "<type>", which takes <count> numbers, not <count>.` | The method `material:set` or the table of `graphics2d.newMaterial` gives a uniform another count of numbers. |
| `The uniform "<name>" takes finite numbers.` | The same calls give a uniform an infinite number or one that is not a number. |
| `The uniform "<name>" takes whole numbers from -2147483648 to 2147483647.` | The same calls give a uniform of integers a number out of that range. |
| `The texture "<name>" of the shader "<shader>" takes a texture of the kind "<kind>", not one of "<kind>".` | The method `material:set` gives a texture of another kind, such as a flat texture where the shader declares a cube. |
| `The shader "<name>" declares the multisampled texture "<texture>", which no material binds. Declare it as a "texture2D" to sample a texture of the material.` | The shader of `graphics2d.newMaterial` reads a multisampled texture. |
| `The shader "<name>" reads the storage buffer "<buffer>", which no material binds. A material reads only the storage buffers of the shader library, while a renderer of a plugin draws a shader with storage buffers of its own and binds them through the graphics device.` | The shader of `graphics2d.newMaterial` reads a storage buffer of its own. |
| `The shader "<name>" was compiled with another version of the shader library. Run the app with "haylen app run", which compiles its shaders again.` | A draw first used a shader compiled with another library. |
| `The camera zoom must be a number.` | A zoom of a camera is not a number. |
| `The smallest zoom must be above 0 and not above the largest zoom.` | The `minZoom` of a camera is out of range. |
| `The largest zoom must not be below the smallest zoom.` | The `maxZoom` of a camera is out of range. |
| `The dead zone of a camera rig cannot be negative.` | The `deadZone` of a camera rig is negative. |
| `The drag margins of a camera rig cannot be negative.` | A drag margin of a camera rig is negative. |
| `A camera moves forward by a number of seconds that is finite and not negative.` | The `dt` of `camera:update`, `rig:update` or `rig:frame` is wrong. |
| `Framing needs at least one point.` | The list of `rig:frame` is empty. |
| `Only a camera rig of the kind "follow" frames points.` | A rig of another kind was asked to frame. |
| `A camera rig needs a blend time of zero or more and a positive zoom.` | An option of `graphics2d.newCameraRig` is out of range. |
| `Only a camera rig of the kind "zones" has zones.` | A rig of another kind was given zones or a blend time. |
| `A camera zone needs a name and an area of a positive size.` | A zone lacks a name or an area. |
| `The camera zone "<name>" needs a positive zoom.` | The zoom of a zone is not positive. |
| `Only a camera rig of the kind "rail" has a rail.` | A rig of another kind was given a rail. |
| `A camera rail needs two points or more.` | The rail of a rig has fewer than two points. |
| `A pixel canvas needs a width and a height of one pixel or more.` | The size of `graphics2d.newPixelCanvas` is under one pixel. |
| `A pixel canvas has at most <largest> pixels on a side on this device, and <width> by <height> pixels is larger.` | A side of `graphics2d.newPixelCanvas` with its border is longer than the largest texture of the device. |
| `A parallax layer needs a texture to draw.` | A parallax layer has no texture. |
| `A parallax layer needs a positive size to repeat.` | A repeated parallax layer has no size. |
| `A parallax layer needs a finite position and scroll.` | The position or scroll of a parallax layer is not finite. |
| `A parallax layer would draw more than 65536 copies to fill the view. Give it a larger size or repeat size.` | The copies of a parallax layer are too small. |
| `A tile layer needs at least one texture.` | The function `graphics2d.newTileLayer` got no texture. |
| `A tile layer needs a positive cell size and a chunk size from 1 to 256 cells.` | An option of `graphics2d.newTileLayer` is out of range. |
| `A frame of a tile layer has an id from 1 to 1048576, not <id>.` | The id of `layer:defineFrame` is out of range. |
| `A frame of a tile layer uses one of its <count> textures.` | The texture of a frame is past the list. |
| `The tile layer has no frame <id>.` | A cell names a frame that was never defined. |
| `The frames of a rectangle of a tile layer come in whole rows of its width.` | The buffer of `layer:setCells` is not whole rows. |
| `The frames of a rectangle of a tile layer are whole numbers from 0 to 1048576.` | The buffer of `layer:setCells` holds another value. |
| `A rectangle of a tile layer reaches past the cell 2147483647.` | The rectangle of `layer:setCells` ends past the last cell of a 32-bit integer. |
| `A stroke needs at least two points.` | A stroke has fewer than two points. |
| `a drawing needs a name` | `graphics2d.addDebugDrawer` got an empty name, inside a bad argument error. |
| `The type "haylen.<Type>" has no member "<key>".` | A script read a key that the value does not have. |
| `The type "haylen.<Type>" has no writable property "<key>".` | A script wrote a key that the value does not have or that is read only. |
| `The map has no layer named "<name>".` | The method `renderer:drawLayer` got an unknown layer. |
| `Repeated image layers need the visible area of the view.` | A repeating image layer of a map was drawn without a camera. |
| `A tile layer uses the tile "<id>", which no tileset of the map holds.` | A `TileMapRenderer2D` met a cell whose gid no tileset holds. |
| `A tile object uses the tile "<id>", which no tileset of the map holds.` | A `TileMapRenderer2D` met a tile object whose tile no tileset holds. |
| `The filter function "dropShadow" takes a table, such as {y = 4, blur = 8, color = '#66000000'}.` | The `dropShadow` of a [filter](#filters) is not a table. |
| `The colors of a gradient are a list of colors.` | The `colors` of a gradient are not a list. |
| `A pointer handle needs a "pointer2d" component.` | Raised by `graphics2d.pointer`, as its section explains. |
