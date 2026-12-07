# 📖 `haylen.graphics3d`

The module `haylen.graphics3d` holds the cameras, the meshes, the materials, the render worlds and the lights of 3D, in meters and radians, and draws worlds through cameras. The [cameras guide](../3d/cameras.md) explains projections, views that keep their shape, physical cameras, depth and how points of the world and of the screen turn into each other, and the [meshes guide](../3d/meshes.md) explains attributes, indices, submeshes, normals, tangents and dynamic meshes.

```lua
local graphics3d = require('haylen.graphics3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`graphics3d.newCamera(options)`](#graphics3dnewcameraoptions) | A new camera | [Camera3D](#camera3d) |
| [`graphics3d.newMesh(options)`](#graphics3dnewmeshoptions) | A new mesh on the GPU | [Mesh3D](#mesh3d) |
| [`graphics3d.newMaterial(options)`](#graphics3dnewmaterialoptions) | A new material | [Material3D](#material3d) |
| [`graphics3d.newRenderWorld()`](#graphics3dnewrenderworld) | An empty render world | [RenderWorld3D](#renderworld3d) |
| [`graphics3d.render(world, camera, options)`](#graphics3drenderworld-camera-options) | Nothing | [Views](#views) |
| [`graphics3d.colorFormat()`](#graphics3dcolorformat) | A string | [Views](#views) |
| [`graphics3d.features()`](#graphics3dfeatures) | A list of strings or `nil` | [Views](#views) |
| [`graphics3d.capture(world, camera, options)`](#graphics3dcaptureworld-camera-options) | A promise of a table | [Views](#views) |
| [`graphics3d.newAmbientOcclusion(options)`](#graphics3dnewambientocclusionoptions) | A new ambient occlusion | [AmbientOcclusion3D](#ambientocclusion3d) |
| [`graphics3d.newContactShadows(options)`](#graphics3dnewcontactshadowsoptions) | New contact shadows | [ContactShadows3D](#contactshadows3d) |
| [`graphics3d.newScreenReflections(options)`](#graphics3dnewscreenreflectionsoptions) | New reflections of the screen | [ScreenReflections3D](#screenreflections3d) |
| [`graphics3d.newScreenGlobalIllumination(options)`](#graphics3dnewscreenglobalilluminationoptions) | A new global illumination of the screen | [ScreenGlobalIllumination3D](#screenglobalillumination3d) |
| [`graphics3d.tier()`](#graphics3dtier) | A string | [Effects](#effects) |
| [`graphics3d.addEffect(name, effect, options)`](#graphics3daddeffectname-effect-options) | A `Connection` | [Effects](#effects) |
| [`graphics3d.addToneMapping(name, shader, options)`](#graphics3daddtonemappingname-shader-options) | A `Connection` | [Tone mappings](#tone-mappings) |
| [`graphics3d.addAntialiasing(name, antialiasing, options)`](#graphics3daddantialiasingname-antialiasing-options) | A `Connection` | [Antialiasing](#antialiasing) |
| [`graphics3d.newTemporalAntialiasing(options)`](#graphics3dnewtemporalantialiasingoptions) | A new temporal antialiasing | [TemporalAntialiasing3D](#temporalantialiasing3d) |
| [`graphics3d.newFxaa(options)`](#graphics3dnewfxaaoptions) | A new fast approximate antialiasing | [Fxaa3D](#fxaa3d) |
| [`graphics3d.newSmaa(options)`](#graphics3dnewsmaaoptions) | A new subpixel morphological antialiasing | [Smaa3D](#smaa3d) |
| [`graphics3d.addPostEffect(name, effect, options)`](#graphics3daddposteffectname-effect-options) | A `Connection` | [Effects of the lens](#effects-of-the-lens) |
| [`graphics3d.newBloom(options)`](#graphics3dnewbloomoptions) | A new bloom | [Bloom3D](#bloom3d) |
| [`graphics3d.newLensFlares(options)`](#graphics3dnewlensflaresoptions) | New lens flares | [LensFlares3D](#lensflares3d) |
| [`graphics3d.newLightShafts(options)`](#graphics3dnewlightshaftsoptions) | New light shafts | [LightShafts3D](#lightshafts3d) |

## Camera3D

A point of view in the world, which looks along its negative `z` axis with `y` up. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | `Vec3` | `(0, 0, 0)` | Where the camera stands, in meters. |
| `rotation` | `Quat` | identity | How the camera turns. |
| `projection` | string | `'perspective'` | `'perspective'`, `'orthographic'`, `'frustum'` or `'screen'`, which looks through the `screen` from the `position` and faces it, whatever the `rotation`. |
| `fieldOfView` | number | `math.pi / 3` | The angle a perspective spans along `fovAxis`, in radians, above 0 and below pi. |
| `fovAxis` | string | `'vertical'` | `'vertical'` or `'horizontal'`, the axis that keeps the field of view, the orthographic size and the sensor while the aspect changes. |
| `orthographicSize` | number | `10` | The meters an orthographic view spans along `fovAxis`, above 0. |
| `edges` | table | `left` and `bottom` of `-math.pi / 4`, `right` and `top` of `math.pi / 4` | The angles `left`, `right`, `bottom` and `top` of a frustum, from the direction the camera looks along. A table that leaves an edge out keeps its angle. |
| `nearPlane` | number | `0.1` | The distance in meters of the nearest things the camera draws. |
| `farPlane` | number | `1000` | The distance in meters of the farthest things the camera draws, which a perspective may take as `math.huge` unless `logarithmicDepth` is `true`. |
| `logarithmicDepth` | boolean | `false` | Whether the depth of the view grows with the logarithm of the distance from `nearPlane` to a finite `farPlane`, as the [guide](../3d/cameras.md#depth) explains. An `orthographic` camera keeps the depth of its projection, which already runs evenly along the distance, and takes any planes. A view with a far plane that does not lie past a near plane above 0 raises `A camera with logarithmic depth needs a near plane above 0 meters and a finite far plane past it, where its view ends.`, and one with an `obliquePlane` raises `A camera with logarithmic depth cannot take an oblique plane, since logarithmic depth replaces the depth that the oblique plane clips with.` |
| `physical` | table or `nil` | `nil` | A physical camera with `focalLength`, `sensor`, `aperture`, `shutterTime` and `iso`, whose defaults and meaning the [guide](../3d/cameras.md#physical-cameras) lists, and which gives the field of view and the exposure. `nil` takes `fieldOfView` and `exposure` back. |
| `exposure` | number | `1` | The factor that light takes on its way to the screen without a physical camera, above 0. |
| `autoExposure` | table or `nil` | `nil` | The automatic exposure of the view, with `minStops`, `-4`, and `maxStops`, `4`, the range around `exposure` that it stays in, `compensation`, `0`, the stops it adds to middle gray, and `speedUp`, `3`, and `speedDown`, `1`, the stops each second it moves toward a brighter and a darker image, as [automatic exposure](../3d/rendering.md#automatic-exposure) describes. A table takes the defaults for what it leaves out, and `nil` turns it off. |
| `toneMapping` | string | `'agx'` | The name of the tone mapping that takes the light of the view to the colors of the screen: `'agx'`, `'aces'`, `'reinhard'`, `'cineon'`, `'neutral'` or `'none'`, which clips the light at 1 and keeps exact colors, as the [rendering guide](../3d/rendering.md#tone-mapping) explains, or one that [`graphics3d.addToneMapping`](#graphics3daddtonemappingname-shader-options) added. |
| `toneSettings` | `Vec4` | `(0, 0, 0, 0)` | Four numbers that the tone mapping of the view reads as `tone_settings`, such as the settings of a tone mapping of the app. |
| `agxLook` | string | `'base'` | The look of `'agx'`: `'base'`, `'punchy'` with more contrast and saturation, or `'golden'` with warm highlights and calmer colors. |
| `whitePoint` | number | `4` | The light that `'reinhard'` takes to white, 1 or more. |
| `grading` | table | changes nothing | The grading of the colors of the view, with `temperature`, `tint`, `hue`, `saturation`, `contrast`, `brightness`, `lift`, `gamma`, `gain`, `lut`, a color table of the asset type `colorLut`, and `lutStrength`, as [color grading](../3d/rendering.md#color-grading) describes. A table takes the defaults for what it leaves out, and `nil` takes them all back. |
| `obliquePlane` | `Plane` or `nil` | `nil` | A plane of the world that replaces the near plane, which faces away from the camera. |
| `viewport` | `Rect` | `{x = 0, y = 0, width = 1, height = 1}` | The part of the destination the view covers, from 0 to 1 on each axis. It may reach past the edges, and the view then draws only the part inside the destination. |
| `scissor` | `Rect` or `nil` | `nil` | The part of the destination outside which the view draws nothing, the viewport when `nil`. It may reach past the edges too. |
| `layers` | integer | `0xFFFFFFFF` | The layers the camera sees, as bits. |
| `clear` | string | `'color'` | `'color'`, `'image'`, `'depth'` or `'none'`, what the view holds before it draws, as the [guide](../3d/cameras.md#what-a-view-clears) explains. A camera that clears to `'image'` without a background image raises `A camera that clears to an image needs a background image. Set the image of its background, or clear to a color.` when it draws. |
| `clearColor` | `Color` | black | The color that `'color'` and `'image'` clear to. |
| `background` | table | no image, `fit` of `'cover'` and `intensity` of `1` | The background image that `'image'` shows behind the surfaces of the view: `image`, a flat texture, `fit`, `'stretch'`, `'cover'` or `'contain'`, and `intensity`, the factor of its light, 0 or more, as the [guide](../3d/cameras.md#background-images) explains. A table takes the defaults for what it leaves out, and `nil` takes them all back. A texture of another kind raises `The background image of a camera must be a flat texture, not one of the kind "<kind>".`, and another intensity raises `The intensity of the background of a camera must be a finite number of at least 0.` |
| `depthPrepass` | boolean | `false` | Whether the view draws the depth of its opaque surfaces before it lights them, as the [rendering guide](../3d/rendering.md#depth-prepass) explains. |
| `transparency` | string | `'sorted'` | How the view draws its blended surfaces that write no depth: `'sorted'` from back to front, or `'weighted'` in any order, mixed by their alpha and their distance, as the [rendering guide](../3d/rendering.md#weighted-transparency) explains. |
| `jitter` | `Vec2` | `(0, 0)` | The offset of the view in pixels, right and down, to which an antialiasing that gathers samples over frames adds its own. |
| `antialiasing` | string or `nil` | `nil` | The name of the antialiasing that smooths the edges of the view after its samples resolve: `'temporal'`, `'fxaa'`, `'smaa'` or one that [`graphics3d.addAntialiasing`](#graphics3daddantialiasingname-antialiasing-options) added, as the [rendering guide](../3d/rendering.md#antialiasing) explains, or `nil` for none. A name that no antialiasing holds raises `No antialiasing of 3D views has the name "<name>". Add the antialiasing with "addAntialiasing" before a camera names it.` when the camera draws. |
| `samples` | integer or `nil` | `nil` | The samples of each pixel of the view, 1, 2, 4 or 8, which smooth the edges of surfaces, or `nil` for the count the renderer picks for the device, 4 where the device draws 4, and 1 under an `antialiasing` that gathers samples over frames, such as `'temporal'`. Another count raises `The samples of a camera must be 1, 2, 4 or 8.`, and a count the device does not draw raises `This device draws no <count> samples in the formats of this 3D view. Leave the samples of the camera unset for the count the device draws, <count>.` |
| `resolutionScale` | number | `1` | How many pixels the view draws against the pixels of its area, from 0.25 to 4: above 1 it averages them down as supersampling does, and below 1 it stretches them, as the [rendering guide](../3d/rendering.md#resolution-scale) explains. Another value raises `The resolution scale of a camera must be a number from 0.25 to 4.`, and a view that the scale takes past the largest image of the device raises `A 3D view of <width> by <height> pixels at the resolution scale <scale> draws <width> by <height> pixels, more than this device holds in an image, <size> pixels on a side. Lower the resolution scale of the camera.` when it draws. |
| `colorFormat` | string or `nil` | `nil` | The format of the image that the view draws its light into: `'rgba16Float'`, half floats with alpha, `'rg11B10Float'`, packed floats without alpha at half the memory, so the view covers what lies under it, or `'rgba8Srgb'`, 8 bits that keep the light compressed as `x / (1 + x)`, where opaque surfaces take the colors of floats while translucent surfaces and the edges that samples smooth mix the compressed light, so a translucent surface over bright light comes out darker, as the [rendering guide](../3d/rendering.md#color-formats) measures. `nil` takes the format of [`graphics3d.colorFormat`](#graphics3dcolorformat). Another format raises `A camera draws its light into "rgba16Float", "rg11B10Float" or "rgba8Srgb", not into "<format>".`, and a format the device does not draw, blend and filter raises `This device draws no 3D views into "<format>". Leave the color format of the camera unset for the format the device draws, "<format>".` when the camera draws. |
| `outputColorSpace` | string | `'srgb'` | The colors that the view writes into its destination: `'srgb'`, `'displayP3'` with the wider primaries of Display P3 and the curve of sRGB, or `'linear'` without the curve, as the [rendering guide](../3d/rendering.md#output-color-space) explains. |
| `screen` | table | a screen of 1.6 by 0.9 meters around the origin that faces positive `z` | The corners `lowerLeft`, `lowerRight` and `upperLeft` of the rectangle of a `'screen'` projection, in meters. A table that leaves a corner out keeps its place. Corners that do not form a rectangle raise `The corners of the screen of a camera must be finite points of a rectangle, the lower right and the upper left apart from the lower left at a right angle.` |
| `effects` | table | `{}` | The names of the effects of the screen that the view runs on its surfaces, in order, such as `'ambientOcclusion'`, as the [rendering guide](../3d/rendering.md#effects-of-the-screen) explains. A name that no effect holds raises `No effect of 3D views has the name "<name>". Add the effect with "addEffect" before a camera names it.` when the camera draws, and a camera with effects and an `obliquePlane` raises `A camera with effects cannot take an oblique plane, since the oblique plane bends the depth that the effects read the distance of each surface from.` |
| `postEffects` | table | `{}` | The names of the effects of the lens that the view runs on its light after its antialiasing, in order, such as `'bloom'`, as the [rendering guide](../3d/rendering.md#effects-of-the-lens) explains. A name that no effect of the lens holds raises `No effect of the lens of 3D views has the name "<name>". Add the effect with "addPostEffect" before a camera names it.` when the camera draws. |
| `stereo` | table or `nil` | `nil` | The eyes of a stereo camera, `eyeSeparation`, `0.064`, and `convergence`, `2`, in meters, the `layout` that `graphics3d.render` lays them out by on the display, `'sideBySide'`, `'topAndBottom'`, `'anaglyph'`, `'parallaxBarrier'` or `'interlacedLines'`, `'sideBySide'` by default, and `swapEyes`, `false`, which gives the right eye the place of the left one, whose meaning the [guide](../3d/cameras.md#stereo) explains. A table that leaves a field out takes its default, and `nil` makes the camera see with one eye. A value that is not above 0 raises `The eye separation and the convergence of a stereo camera must be finite numbers of meters above 0.` |

These properties are read-only:

| Property | Type | Meaning |
| --- | --- | --- |
| `forward` | `Vec3` | The direction the camera looks along. |
| `right` | `Vec3` | The right axis of the camera. |
| `up` | `Vec3` | The up axis of the camera. |
| `worldMatrix` | `Mat4` | The placement of the camera in the world. |
| `viewMatrix` | `Mat4` | The matrix that takes the world into the space of the camera. |

A value that a check refuses raises its sentence:

- `The field of view of a camera must be an angle above 0 and below pi radians.`
- `The orthographic size of a camera must be a finite number of meters above 0.`
- `The exposure of a camera must be a finite number above 0.`
- `The viewport and the scissor of a camera must be rectangles of finite numbers with a width and a height above 0.`
- `The focal length, the sensor, the aperture, the shutter time and the ISO of a physical camera must be finite numbers above 0.`
- `The white point of a camera must be a finite number of 1 or more.`
- `The stops of the automatic exposure of a camera must be finite numbers, with the least at most the most.`
- `The speeds of the automatic exposure of a camera must be finite numbers of stops each second above 0.`
- `The temperature of the grading of a camera must be from 1667 to 25000 kelvin.`
- `The tint of the grading of a camera must be from -1 to 1, and its hue a finite number of radians.`
- `The saturation and the brightness of the grading of a camera must be finite numbers of 0 or more, and its contrast a finite number above 0.`
- `The lift of the grading of a camera must be finite, its gamma above 0 and its gain 0 or more on each channel.`
- `The strength of the color table of the grading of a camera must be from 0 to 1.`
- `The color table of the grading of a camera must be a volume texture with as many slices as its side, as the asset "colorLut" makes it.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local left = graphics3d.newCamera({viewport = {x = 0, y = 0, width = 0.5, height = 1}})
local right = graphics3d.newCamera({viewport = {x = 0.5, y = 0, width = 0.5, height = 1}, clearColor = m.color(0.1, 0.1, 0.2)})
```

The methods that take a point of the screen work in a destination, which is the visible design area of the screen unless the call names a `Rect` as its last argument, such as `{x = 0, y = 0, width = 512, height = 512}` for the pixels of a render target.

### graphics3d.newCamera(options)

Returns a new [`Camera3D`](#camera3d). The table `options` is optional and takes every property of a camera, with its checks, and `target`, a point that the camera turns to look at once it stands at its `position`. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), target = m.vec3(0, 1, 0), fieldOfView = math.rad(50)})
print(camera.projection) -- perspective
```

### camera:lookAt(target, up)

Turns the camera to look at the `Vec3` `target`, with its up axis as close to `up`, `m.up()` by default, as it can. A target at the position of the camera raises `A camera cannot look at its own position, so the point it looks at must lie apart from it.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(4, 3, 4)})
camera:lookAt(m.vec3(0, 0, 0))
```

### camera:cut()

Starts the history of the views of the camera over in the next frame they draw, as after a cut to another shot, so temporal antialiasing and the effects of the screen take nothing from the frames before. A change of the size of a view starts its history over by itself.

```lua
camera.position = m.vec3(0, 20, 0)
camera:lookAt(m.vec3(0, 0, 0))
camera:cut()
```

### camera:project(point, destination)

Returns three numbers: the `x` and `y` where the `Vec3` `point` lands in the destination, and its distance in meters in front of the camera, which is negative behind it.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
local x, y, depth = camera:project(m.vec3(0, 1, 0))
```

### camera:unproject(x, y, depth, destination)

Returns the `Vec3` of the world that lands on `x` and `y` of the destination at `depth` meters in front of the camera.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
local point = camera:unproject(100, 80, 10)
```

### camera:ray(x, y, destination)

Returns the [`Ray3D`](math.md#ray3d) that the camera sees through `x` and `y` of the destination, from the near plane and without an end.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 5, 10), target = m.vec3(0, 0, 0)})
local ray = camera:ray(input.mousePosition())
```

### camera:viewArea(destination)

Returns the `Rect` of the destination that the viewport of the camera covers, in the units of the destination.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({viewport = {x = 0.5, y = 0, width = 0.5, height = 1}})
print(camera:viewArea({x = 0, y = 0, width = 800, height = 600}).x) -- 400.0
```

### camera:projectionMatrix(width, height)

Returns the `Mat4` projection of a view of `width` by `height` pixels, with the oblique plane and the jitter, in the range and direction of depth of the GPU device that draws the app, as the [depth section](../3d/cameras.md#depth) of the guide describes.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera()
local projection = camera:projectionMatrix(1920, 1080)
```

### camera:verticalFieldOfView(aspect)

Returns the angle in radians that a perspective spans from its bottom to its top in a view of the `aspect`, the width over the height, from its field of view or its physical camera.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({fovAxis = 'horizontal', fieldOfView = math.rad(90)})
print(camera:verticalFieldOfView(16 / 9))
```

### camera:appliedExposure()

Returns the exposure that light takes on its way to the screen: the one of the physical camera when the camera has one, and `exposure` otherwise.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera()
camera.physical = {}
print(camera:appliedExposure())
```

### camera:eyePosition(eye)

Returns the position of the eye, `'left'` or `'right'`, of a stereo camera as a `Vec3`: half the `eyeSeparation` to its side along the right axis of the camera. A camera without `stereo` raises `The camera has no stereo. Give it the eye separation and the convergence of its "stereo" first.`, and an orthographic one raises `A stereo camera needs a perspective, a frustum or a screen projection, since an orthographic view shows no depth to the eyes.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {}})
print(camera:eyePosition('left').x) -- -0.032
```

### camera:eyeViewMatrix(eye)

Returns the `Mat4` that takes the world into the space of the eye, `'left'` or `'right'`, of a stereo camera, with the errors of `camera:eyePosition`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {}})
print(camera:eyeViewMatrix('right'):translation())
```

### camera:eyeProjectionMatrix(eye, width, height)

Returns the projection of the eye, `'left'` or `'right'`, of a stereo camera for a view of `width` by `height` pixels, with the range and direction of depth of the GPU device that draws the app, shifted so the views of the two eyes meet at the `convergence` distance, or at the screen of a `'screen'` projection, with the errors of `camera:eyePosition`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {convergence = 3}})
local projection = camera:eyeProjectionMatrix('left', 960, 1080)
```

## Mesh3D

A mesh on the GPU. Its properties read, and `drawRange` also writes:

| Property | Type | Meaning |
| --- | --- | --- |
| `vertexCount` | integer | The count of its vertices. |
| `indexCount` | integer | The count of its indices. |
| `indexType` | string | `'uint16'` or `'uint32'`. |
| `layout` | string | `'interleaved'` or `'separatePositions'`. |
| `dynamic` | boolean | Whether it takes new vertices and indices. |
| `attributes` | list of strings | The attributes it has on the GPU, such as `{'position', 'normal', 'uv0'}`. |
| `submeshes` | list of tables | Its submeshes, with `firstIndex`, `indexCount` and `material`. |
| `lods` | list of tables | Its levels of detail after the first, with `screenSize` and `submeshes`. |
| `box` | `Box` | The box around its vertices. |
| `sphere` | `Sphere` | The sphere around its vertices. |
| `drawRange` | table or `nil` | The indices it draws of every submesh, `firstIndex`, counted from 1, and `indexCount`, or `nil` for all of them. A range past the indices or of triangles that are not whole raises `The draw range of a mesh must take whole triangles within its <count> indices.` |

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local strip = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(1, 1, 0)}, indices = {1, 2, 3, 3, 2, 4}})
strip.drawRange = {firstIndex = 1, indexCount = 3}
```

### graphics3d.newMesh(options)

Returns a new [`Mesh3D`](#mesh3d) on the GPU from the table `options`. An unknown key raises `Unknown option "<key>".`

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `positions` | list of `Vec3` or bytes | none | The positions of the vertices, which every mesh needs. Bytes hold three 32-bit floats for each vertex, and a [`FloatBuffer`](collections.md#floatbuffer) passes as bytes, such as the triangles of a collision shape or the grid of the sea. |
| `normals` | list of `Vec3` or bytes | none | The normals of the vertices. |
| `tangents` | list of `Vec4` or bytes | none | The tangents of the vertices with the handedness of the bitangent in `w`. |
| `uv0` | list of `Vec2` or bytes | none | The first texture coordinates. |
| `uv1` | list of `Vec2` or bytes | none | The second texture coordinates. |
| `colors` | list of `Color` or bytes | none | The linear colors of the vertices, four 32-bit floats each in bytes. |
| `vertices` | table | none | Interleaved bytes of vertices: `data`, the bytes, `stride`, the bytes from one vertex to the next, and `attributes`, the offset in bytes of each attribute in a vertex by its name, `position`, `normal`, `tangent`, `uv0`, `uv1` or `color`. |
| `indices` | list of integers or bytes | none | The three vertices of each triangle. A list counts the vertices from 1, and bytes count them from 0 in integers of the size of `indexType`, 32 bits when it is not set. Without indices the triangles take the vertices three by three. |
| `indexType` | string | by the vertex count | `'uint16'` or `'uint32'`, the size of the indices on the GPU and of bytes of indices. Without it, the GPU takes 16 bits for up to 65536 vertices and 32 bits for more. |
| `submeshes` | list of tables | one over every index | Ranges of triangles, each with `firstIndex`, counted from 1, `indexCount` and `material`, the material slot counted from 1. |
| `lods` | list of tables | none | The levels of detail after the first, each with `screenSize`, the share of the height of the view below which it draws, and its `submeshes`. |
| `removeDegenerateTriangles` | boolean | `false` | Takes out the triangles that repeat a vertex or whose corners lie on one line. |
| `generateNormals` | number | none | Generates the normals with this smoothing angle in radians, from 0 to pi. |
| `generateTangents` | boolean | `false` | Generates the tangents in the MikkTSpace convention, from the normals and `uv0`. |
| `dynamic` | boolean | `false` | Whether the mesh takes new vertices and indices after it is made. |
| `layout` | string | `'interleaved'` | `'interleaved'` or `'separatePositions'`, how the vertex buffers hold the attributes. |
| `drawRange` | table | none | The indices that the mesh draws, as `mesh.drawRange` takes them. |
| `label` | string | none | The name of the buffers in the tools that capture frames of the GPU. |

A mesh that a check refuses raises the sentence that names the mistake, such as `A mesh needs the positions of its vertices.`, `The index at place 7 of a mesh names a vertex past the last of its 4 vertices.` or `A mesh draws triangles, so it takes its indices three by three, but it has 5.`, and the other sentences of the [checks of a mesh](../3d/meshes.md#the-checks-of-a-mesh). A list of indices with a 0 raises `A list of the indices of a mesh counts its vertices from 1.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local quad = graphics3d.newMesh({
    positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(1, 1, 0), m.vec3(0, 1, 0)},
    uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
    indices = {1, 2, 3, 1, 3, 4},
    generateNormals = math.pi,
    generateTangents = true,
})
print(quad.indexType) -- uint16
```

### mesh:updateVertices(options)

Writes the attributes of a range of the vertices of a dynamic mesh. The table `options` takes the attributes and `vertices` as `newMesh` does, with every attribute of the mesh and no other, and `first`, the first vertex it writes, counted from 1. A mesh that is not dynamic raises `Only a dynamic mesh takes new vertices. Make the mesh with "dynamic" set to true.`, and vertices past the end of the mesh raise `An update of <count> vertices from the vertex <first> reaches past the <count> vertices of the mesh.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local wave = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true})
wave:updateVertices({positions = {m.vec3(0, 1.5, 0)}, first = 3})
```

### mesh:updateIndices(indices, first)

Writes indices of a dynamic mesh from the index at `first`, counted from 1, `1` by default. The indices come as `newMesh` takes them, and bytes in the size of the indices of the mesh. An index that names a vertex past the last one raises `The index at place <place> of an update of a mesh names a vertex past the last of its <count> vertices.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local mesh = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}, dynamic = true})
mesh:updateIndices({1, 3, 2})
```

### mesh:setBounds(box)

Gives the mesh the `Box` around its vertices, and the sphere around that box, such as after an update moved its vertices out of the bounds it had. A box that is not finite or whose largest corner lies below its smallest corner raises `The bounds of a mesh must be a finite box whose largest corner lies on no axis below its smallest corner.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local mesh = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true})
mesh:setBounds(m.box({-1, -1, -1}, {2, 2, 1}))
```

## Material3D

How a surface of a mesh draws. Every handle of one material is the same material, so a change through one handle shows through every instance that draws with it from the next frame, and `==` is `true` for two handles of one material. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `model` | string | `'lit'` | `'lit'` reflects the lights of the world by the metallic and roughness model of glTF, and `'unlit'` shows the color as it is. |
| `baseColor` | `Color` | white | The color of the surface in sRGB, multiplied by the texture and the colors of the vertices. |
| `baseColorTexture` | `Texture` or `nil` | `nil` | The flat texture of the color, which `uv0` of the mesh reads, as every texture of a material does. A texture of another kind raises `The base color texture of a material must be a flat texture, not one of the kind "<kind>".`, and so does every other texture with its own name. |
| `metallic` | number | `0` | From 0 for a dielectric, whose base color is the color it scatters, to 1 for a metal, whose base color tints its reflections. Another value raises `The metallic share of a material must lie from 0 to 1.` |
| `roughness` | number | `0.5` | From 0 for a mirror to 1 for a matte surface. Another value raises `The roughness of a material must lie from 0 to 1.` |
| `metallicRoughnessTexture` | `Texture` or `nil` | `nil` | The linear texture whose blue channel scales `metallic` and whose green channel scales `roughness`. This texture, the normal texture and the occlusion texture hold values, so a texture of another `colorSpace` raises `The metallic and roughness texture of a material holds values, not colors, so it takes a texture of the color space "linear", such as one loaded with the option colorSpace = "linear", not one of "<space>".`, and so do the other two with their own names. |
| `normalTexture` | `Texture` or `nil` | `nil` | The linear texture of normals in the space of the tangents of the surface. |
| `normalScale` | number | `1` | How far the normal texture tilts the surface, any finite number. Another value raises `The normal scale of a material must be a finite number.` |
| `occlusionTexture` | `Texture` or `nil` | `nil` | The linear texture whose red channel darkens the light of the ambient and hemisphere lights. |
| `occlusionStrength` | number | `1` | How much the occlusion texture darkens, from 0 to 1. Another value raises `The occlusion strength of a material must lie from 0 to 1.` |
| `emissiveColor` | `Color` | black | The color the surface gives off in sRGB, whatever lights it. A color that is not finite raises `The emissive color of a material must hold finite numbers.` |
| `emissiveTexture` | `Texture` or `nil` | `nil` | The sRGB texture that multiplies `emissiveColor`. |
| `emissiveStrength` | number | `1` | The light the surface gives off for a white emissive color, in candela per square meter, 0 or more. Another value raises `The emissive strength of a material must be a finite number of 0 or more.` |
| `alphaMode` | string | `'opaque'` | `'opaque'` ignores the alpha, `'mask'` draws only where the alpha reaches `alphaCutoff`, `'hashed'` draws each point where the alpha reaches a threshold of noise, and `'blend'` draws over what lies behind, sorted from back to front. The [rendering guide](../3d/rendering.md#transparency) compares them. |
| `alphaCutoff` | number | `0.5` | The alpha from which a masked surface draws, from 0 to 1. Another value raises `The alpha cutoff of a material must lie from 0 to 1.` |
| `depthWrite` | string | `'auto'` | Whether the surface writes its depth: `'auto'` for every surface but a blended one, `'always'`, `'never'`, or `'prepass'` for a blended surface that draws its depth first and its color only on its nearest layer, as the [rendering guide](../3d/rendering.md#depth-of-transparent-surfaces) explains. |
| `transmission` | number | `0` | The share of the light behind a lit surface that passes through it, from 0 to 1, tinted by the base color, as the [rendering guide](../3d/rendering.md#transmission-and-refraction) explains. Another value raises `The transmission of a material must lie from 0 to 1.`, a transmission above 0 on an unlit material raises `An unlit material lets no light through, so its transmission must be 0. Make it lit, or set its transmission to 0.`, and one on a masked or hashed material raises `A material with transmission takes the alpha mode "opaque" or "blend", since light passes through all of it.` |
| `ior` | number | `1.5` | The index of refraction, which bends the light that passes through and sets how much a dielectric reflects. A value below 1 raises `The index of refraction of a material must be a finite number of 1 or more.` |
| `thickness` | number | `0` | The depth in meters of the volume behind each point of a transmissive surface, along the scale of its instance, 0 for a thin wall. A value below 0 raises `The thickness of a material must be a finite number of 0 or more.` |
| `attenuationColor` | `Color` | white | The color that light takes after it crosses `attenuationDistance` meters of the volume. A color that is not finite raises `The attenuation color of a material must hold finite numbers.` |
| `attenuationDistance` | number | `math.huge` | The meters after which light inside the volume takes the attenuation color. A value that is not above 0 raises `The attenuation distance of a material must be above 0, or infinite for light that keeps its color.` |
| `doubleSided` | boolean | `false` | Whether the back faces draw too. A blended surface draws its back faces before its front faces. |
| `overlay` | boolean | `false` | Whether the surface draws in the overlay queue, after every other surface and over whatever lies in front of it, as the [rendering guide](../3d/rendering.md#the-order-of-the-draws) explains. |

A base color that is not finite raises `The base color of a material must hold finite numbers.`

```lua
local graphics3d = require('haylen.graphics3d')

local glass = graphics3d.newMaterial()
glass.alphaMode = 'blend'
glass.baseColor = {r = 0.8, g = 0.9, b = 1, a = 0.3}
glass.roughness = 0.05
```

### graphics3d.newMaterial(options)

Returns a new [`Material3D`](#material3d). The table `options` is optional and takes every property of a material, with its checks. An unknown key raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local leaves = graphics3d.newMaterial({baseColor = {r = 0.4, g = 0.7, b = 0.3, a = 1}, alphaMode = 'mask', doubleSided = true})
print(leaves.alphaCutoff) -- 0.5
```

## RenderWorld3D

What the 3D renderer draws: mesh instances placed in the world in meters and the lights that light them. The renderer keeps the data of each instance on the GPU and sends only what changed since the frame before. Its properties `size`, the count of its instances, and `lightCount`, the count of its lights, read.

### graphics3d.newRenderWorld()

Returns a new empty [`RenderWorld3D`](#renderworld3d).

```lua
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
print(world.size, world.lightCount) -- 0 0
```

### world:add(options)

Adds a [`MeshInstance3D`](#meshinstance3d) and returns it. The table `options` takes every property of an instance, and `mesh` and `materials` are required. An unknown key raises `Unknown option "<key>".`, a missing mesh raises `A mesh instance needs a mesh.`, an empty list of materials raises `A mesh instance needs at least one material.`, an item that is not a material raises `The item <item> of "materials" is not a material. Make materials with "graphics3d.newMaterial".`, and a transform that is not finite raises `The transform of a mesh instance must hold finite numbers.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local crate = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}, transform = m.compose({0, 0, -5})})
print(world:contains(crate)) -- true
```

### world:remove(instance)

Removes an instance of the world. The instance then reads `valid` as `false`, and its other properties raise `The mesh instance is not in this render world, since it was removed or belongs to another world.` An instance of another world raises `This mesh instance belongs to another render world.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local spark = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
world:remove(spark)
print(spark.valid) -- false
```

### world:teleport(instance, transform)

Moves an instance of the world to the `Mat4` `transform` without motion, as a jump to another place, so temporal antialiasing and the effects of the screen take it as new where it lands instead of smearing it from where it was. Setting `transform` moves the instance with motion. An instance of another world raises `This mesh instance belongs to another render world.`, and a transform that is not finite raises `The transform of a mesh instance must hold finite numbers.`

```lua
world:teleport(player, m.compose({0, 0, 40}))
```

### world:contains(instance)

Returns whether the instance is in this world.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local first = graphics3d.newRenderWorld()
local second = graphics3d.newRenderWorld()
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local rock = first:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
print(first:contains(rock), second:contains(rock)) -- true false
```

### world:setTransforms(instances, buffer, first)

Places many instances in one call from a `FloatBuffer` of [`haylen.collections`](collections.md), 16 floats for each instance of the list from the position `first`, `1` by default, which hold its matrix by columns. Nothing moves when an instance or a matrix is refused. A buffer too short raises `Placing the mesh instances needs 16 floats for each one, <count> in all, and the buffer holds <count> from the first position.`

```lua
local m = require('haylen.math')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local material = graphics3d.newMaterial()
local trees = {}
local buffer = collections.newFloatBuffer(16 * 100)
for index = 1, 100 do
    trees[index] = world:add({mesh = mesh, materials = {material}})
    local base = (index - 1) * 16
    buffer[base + 1], buffer[base + 6], buffer[base + 11], buffer[base + 16] = 1, 1, 1, 1
    buffer[base + 13] = index * 2
end
world:setTransforms(trees, buffer)
```

### world:addLight(options)

Adds a [`LightInstance3D`](#lightinstance3d) and returns it. The table `options` is optional and takes every property of a light, with its checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local sun = world:addLight({intensity = 3, direction = m.vec3(-1, -2, -1)})
local lamp = world:addLight({type = 'point', color = {r = 1, g = 0.7, b = 0.4, a = 1}, intensity = 20, position = m.vec3(0, 2, 0), range = 6})
print(world.lightCount) -- 2
```

### world:removeLight(light)

Removes a light of the world. The light then reads `valid` as `false`, and its other properties raise `The light is not in this render world, since it was removed or belongs to another world.` A light of another world raises `This light belongs to another render world.`

```lua
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local flash = world:addLight({type = 'ambient', intensity = 10})
world:removeLight(flash)
print(flash.valid) -- false
```

### world:containsLight(light)

Returns whether the light is in this world.

```lua
local graphics3d = require('haylen.graphics3d')

local first = graphics3d.newRenderWorld()
local second = graphics3d.newRenderWorld()
local sun = first:addLight()
print(first:containsLight(sun), second:containsLight(sun)) -- true false
```

## MeshInstance3D

A mesh placed in a render world, which keeps its world alive. Its properties read and write the world, and `bounds` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mesh` | `Mesh3D` | required | The mesh it draws. |
| `materials` | list of `Material3D` | required | The material of each submesh slot of the mesh, and the last one for the slots past the list. |
| `transform` | `Mat4` | identity | Its world matrix. |
| `tint` | `Color` | white | The color that multiplies its materials. |
| `layers` | integer | every layer | The layers whose cameras see it, those that share a bit with the `layers` of the camera. |
| `castsShadows` | boolean | `true` | Whether it casts the shadows of the lights that cast them, which a blended material never does. |
| `visible` | boolean | `true` | Whether it draws. |
| `bounds` | `Sphere` | | The sphere around it in the world, which culling reads. |
| `valid` | boolean | | Whether it is still in its world. |

Two handles of one instance of one world are `==`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local marker = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
marker.transform = m.compose({0, 2, 0})
marker.tint = {r = 1, g = 0.2, b = 0.2, a = 1}
print(marker.bounds.center.y) -- 2.5, the middle of the mesh moved 2 meters up
```

## LightInstance3D

A light of a render world, which keeps its world alive and lights every lit surface of it. Its intensity is in physical units, whatever the exposure of the cameras, as the [render worlds guide](../3d/render-worlds.md#lights) explains. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'directional'` | `'directional'`, `'point'`, `'spot'`, `'ambient'`, `'hemisphere'` or `'rectangle'`, as the [render worlds guide](../3d/render-worlds.md#lights) explains. |
| `color` | `Color` | white | The color of the light in sRGB, the color of the sky for a hemisphere light. |
| `groundColor` | `Color` | black | The color of the ground of a hemisphere light in sRGB, which lights the surfaces that face along its direction. |
| `intensity` | number | `1` | Lux for a directional, ambient or hemisphere light, candela for a point or spot light and nits for a rectangle light, 0 or more. Another value raises `The intensity of a light must be a finite number of 0 or more.` |
| `position` | `Vec3` | `(0, 0, 0)` | Where a point or spot light shines from and the center of a rectangle light, in meters. A value that is not finite raises `The position of a light must hold finite numbers.` |
| `direction` | `Vec3` | `(0, -1, 0)` | Where the light travels, kept at a length of 1. A vector of length 0 raises `The direction of a light must be a finite vector longer than 0.` |
| `range` | number | `10` | The distance in meters at which a point, spot or rectangle light fades to nothing, above 0. Another value raises `The range of a light must be a finite number of meters above 0.` |
| `innerConeAngle` | number | `0` | The angle from the direction of a spot light, in radians, where its light starts to fade. |
| `castsShadows` | boolean | `false` | Whether a directional, spot or point light casts the shadows of the instances that cast them, as the [render worlds guide](../3d/render-worlds.md#shadows) explains. A rectangle light casts none and raises `A rectangle light casts no shadows, so it cannot ask to cast them.` A spot light whose `outerConeAngle` reaches `math.pi / 2` raises `The outer angle of a spot light that casts shadows must stay below a right angle, pi / 2 radians, since one shadow map covers its cone.` |
| `shadowCascades` | integer | `4` | The cascades of the shadows of a directional light, from 1 to 4. Another count raises `The shadows of a light take from 1 to 4 cascades.` |
| `shadowDistance` | number | `50` | The distance from the camera in meters where the shadows of a directional light end, above 0. Another value raises `The shadow distance of a light must be a finite number of meters above 0.` |
| `shadowBias` | number | `1` | How far a point moves toward the light before it looks up its shadow, in texels, 0 or more. |
| `shadowNormalBias` | number | `1` | How far a point moves along the normal of its surface before it looks up its shadow, as a share of the reach of the filter of the shadows, which grows as the surface turns away from the light, 0 or more. A bias below 0 raises `The shadow biases of a light must be finite numbers of texels of 0 or more.` |
| `contactShadows` | boolean | `false` | Whether a directional, spot or point light takes the contact shadows of the views whose cameras name `contactShadows`, for the first three such lights of a view, as the [rendering guide](../3d/rendering.md#contact-shadows) explains. |
| `lensFlare` | boolean | `false` | Whether a directional, spot or point light shows the flare of a lens in the views whose cameras name `lensFlares`. |
| `lightShafts` | boolean | `false` | Whether a directional, spot or point light casts the shafts of light in the views whose cameras name `lightShafts`. |
| `outerConeAngle` | number | `math.pi / 4` | The angle from the direction of a spot light, in radians, where its light ends. Angles that do not run from 0 or more to a larger outer angle of at most `math.pi / 2` raise `The cone of a light must run from an inner angle of 0 or more to a larger outer angle of at most a right angle, pi / 2 radians.` |
| `size` | `Vec2` | `(1, 1)` | The width and the height of a rectangle light in meters, above 0. Another value raises `The size of a light must be a finite width and height in meters above 0.` |
| `widthAxis` | `Vec3` | `(1, 0, 0)` | The direction that the width of a rectangle light runs along, turned to cross its `direction` at a length of 1. A vector along the direction raises `The width axis of a rectangle light must be a finite vector that does not lie along its direction.` |
| `visible` | boolean | `true` | Whether it lights its world. |
| `valid` | boolean | | Whether it is still in its world. |

A color that is not finite raises `The colors of a light must hold finite numbers.` Two handles of one light of one world are `==`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local torch = world:addLight({type = 'spot', intensity = 200, position = m.vec3(0, 1.6, 0), direction = m.vec3(0, 0, -1), range = 15, innerConeAngle = 0.2, outerConeAngle = 0.35})
torch.position = m.vec3(2, 1.6, 0)
torch.visible = false
```

## Views

A view draws a render world through a camera into the frame. The [rendering guide](../3d/rendering.md) explains how a view draws, what it costs and how views and 2D canvases share the screen.

### graphics3d.render(world, camera, options)

Draws the `RenderWorld3D` through the `Camera3D` into a view of the screen, or of the capture that `graphics.beginCapture` opened, covering the `viewport` of the camera. A viewport that reaches past the destination keeps the projection of its whole part and draws only what lies inside the destination, and a view wholly outside it draws nothing. A stereo camera draws a view for each eye and lays them out by the `layout` of its `stereo`, as the [guide](../3d/cameras.md#stereo) shows. Call it in the `render` hook of a scene. The view draws the world as it is when the frame ends, so a change later in the same frame shows in this frame too.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `order` | integer | `0` | Views and 2D canvases reach the screen by order, lowest first, and those with the same order in the order they began. |

A call outside the drawing of a frame raises `A 3D view draws only while the frame draws, such as in the render hook of a scene.`, an unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence of the field, such as `The field of view of a camera must be an angle above 0 and below pi radians.` A camera with effects on a device that samples no depth image of the format of the views raises `This device samples no depth image of the format of 3D views, so a camera on it cannot take effects, which read the depth of its surfaces.` A camera that names a tone mapping that nobody added raises `No tone mapping of 3D views has the name "<name>". Add the tone mapping with "addToneMapping" before a camera names it.`, and one whose connection is blocked raises `The tone mapping of 3D views "<name>" is blocked. Unblock its connection before a camera names it.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world = graphics3d.newRenderWorld()
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
world:add({mesh = mesh, materials = {graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.6, b = 0.2, a = 1}})}})
world:addLight({intensity = 3, direction = m.vec3(0, -1, -1)})
local camera = graphics3d.newCamera({position = m.vec3(0, 0.5, 3), clearColor = {r = 0.1, g = 0.12, b = 0.16, a = 1}})

scene.push({
    render = function()
        graphics3d.render(world, camera)
        graphics2d.beginScreen({order = 1})
        graphics2d.drawText(nil, 'Score 10', 16, 16)
    end,
})
```

### graphics3d.colorFormat()

Returns the format that the views of cameras without a `colorFormat` draw their light into on this device: `'rgba16Float'` where the device draws, blends and filters half floats, and `'rgba8Srgb'` elsewhere, where a view keeps its light compressed in 8 bits, as the [rendering guide](../3d/rendering.md#color-formats) explains.

```lua
local graphics3d = require('haylen.graphics3d')

if graphics3d.colorFormat() == 'rgba8Srgb' then
    print('This device draws no light above white.')
end
```

### graphics3d.features()

Returns the features of 3D that `graphics3d.features` of `haylen.json` lists, in the order of their names, or `nil` for an app without the key, which keeps every feature. The app carries only the variants of the shaders of 3D that these features need, and a draw that needs a feature the list leaves out fails at its first draw with `The draw needs the feature of 3D "<feature>", which "graphics3d.features" in "haylen.json" does not list, so the app holds no shaders for it. Add "<feature>" to "graphics3d.features", or remove the key so the app keeps every feature.`, as the [rendering guide](../3d/rendering.md#features-of-3d) explains. The features are `'alphaMask'`, `'logarithmicDepth'`, `'materialTextures'`, `'screenEffects'`, `'shadows'`, `'transmission'`, `'vertexColors'` and `'weightedTransparency'`.

```lua
local graphics3d = require('haylen.graphics3d')

local features = graphics3d.features()
if features then
    print('This app draws 3D with ' .. table.concat(features, ', ') .. '.')
end
```

### graphics3d.capture(world, camera, options)

Draws the `RenderWorld3D` through the `Camera3D` into an image of its own over the next frames and returns a promise of a table with the `Image` as `image`, the count of the tiles that drew it as `tiles` and the sentences that say what the capture draws differently from the screen as `changes`. The image may be larger than the largest image the device holds, since the capture draws it in tiles, each with a guard band of 384 pixels around it, as the [rendering guide](../3d/rendering.md#captures) explains. The capture draws the world and the camera as they are when the call is made, the whole view of the camera without its `viewport` and its `scissor`, and one capture after another. It ends with its owner, and then its promise never settles.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | integer | | The width of the image in pixels, from 1 to 16384. |
| `height` | integer | | The height of the image in pixels, from 1 to 16384. |
| `tileSize` | integer | `0` | The most pixels on a side of each tile, a multiple of 64, or `0` for the largest tile the device draws up to 2048. |
| `owner` | table | The default owner | The owner that the capture ends with. |

A world that is no `RenderWorld3D` or a camera that is no `Camera3D` raises an argument error, an unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence that `graphics3d.render` raises. These raise their sentences:

- `A capture draws one view, so it takes a camera without stereo.`
- `A capture of a 3D view must be from 1 to 16384 pixels on a side.`
- `The tile size of a capture must be a multiple of 64 from 64 to <size>, the largest tile that this device draws with its guard band at the resolution scale <scale>.`
- `This device holds images of <size> pixels on a side, too few for a tile of a capture with its guard band at the resolution scale <scale>. Lower the resolution scale of the camera.`

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local storage = require('haylen.storage')

async.spawn(function()
    local shot = graphics3d.capture(world, camera, {width = 7680, height = 4320}):await()
    for _, change in ipairs(shot.changes) do
        print(change)
    end
    storage.writeTextAsync('screenshots/poster.png', shot.image:encodePngAsync():await()):await()
end)
```

## Effects

The effects of the screen run on the surfaces of a view before they light themselves, in the order that the `effects` of its camera name them, as the [rendering guide](../3d/rendering.md#effects-of-the-screen) explains. The renderer offers the built-in ones as `'ambientOcclusion'`, `'contactShadows'`, `'screenReflections'` and `'screenGlobalIllumination'`, each with its default options. Every effect has the method `effect:support()`, which returns how it runs on this device: a table whose `state` is `'supported'`, `'fallback'` where it runs another way, or `'unsupported'` where views leave it out, and whose `reason` says why for the last two.

### graphics3d.tier()

Returns the tier of the 3D renderer on this device: `'modern'` where buffers serve as storage that shaders read and write, and `'portable'` on WebGL2 and OpenGL ES 3.0, as the [rendering guide](../3d/rendering.md#tiers) explains.

```lua
local graphics3d = require('haylen.graphics3d')

if graphics3d.tier() == 'portable' then
    print(graphics3d.newScreenGlobalIllumination():support().reason)
end
```

### graphics3d.addEffect(name, effect, options)

Offers the effect, an `AmbientOcclusion3D`, `ContactShadows3D`, `ScreenReflections3D` or `ScreenGlobalIllumination3D`, to the cameras of 3D views under the name and returns the `Connection` that removes it. Another value raises an argument error that names an effect of 3D views. The effect leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the effect ends with. |

An empty name raises `An effect of 3D views needs a name.`, a name that a connected effect holds raises `Another effect of 3D views already has the name "<name>". Give the effect another name.`, and an unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local soft = graphics3d.newAmbientOcclusion({radius = 1.5, intensity = 0.6})
local connection = graphics3d.addEffect('softOcclusion', soft, {owner = self})
camera.effects = {'softOcclusion'}
```

## Tone mappings

A tone mapping takes the light of a view to the colors of the screen in the output color space of its camera, as the [rendering guide](../3d/rendering.md#tone-mappings-of-an-app) explains. The renderer offers `'agx'`, `'aces'`, `'reinhard'`, `'cineon'`, `'neutral'` and `'none'`, and an app or a plugin adds its own from a shader source that includes `haylen/output3d.glsl`.

### graphics3d.addToneMapping(name, shader, options)

Offers the tone mapping of the `Shader`, which `haylen app shaders` compiled from a source that includes `haylen/output3d.glsl`, to the cameras of 3D views under the name, and returns the `Connection` that removes it. The tone mapping leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the tone mapping ends with. |

An empty name raises `A tone mapping of 3D views needs a name.`, a name that a connected tone mapping holds, such as `'agx'`, raises `Another tone mapping of 3D views already has the name "<name>". Give the tone mapping another name.`, a shader that is no tone mapping raises `The shader of the tone mapping of 3D views "<name>" holds no variant of one program with the features of a color table and an automatic exposure. Compile a source that includes "haylen/output3d.glsl" with "haylen app shaders", which makes the four variants of a tone mapping.`, and an unknown option raises `Unknown option "<key>".`

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local connection = graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'), {owner = self})
camera.toneMapping = 'soft'
camera.toneSettings = m.vec4(1.5, 0, 0, 0)
```

## Antialiasing

An antialiasing smooths the edges of a view after its samples resolve, before its light reaches its destination, as the [rendering guide](../3d/rendering.md#antialiasing) explains. The renderer offers `'temporal'`, which gathers samples over frames, `'fxaa'`, which smooths the edges of one frame, and `'smaa'`, which turns the stairs of one frame back into lines, each with its default options. Every antialiasing has the method `antialiasing:support()`, which returns how it runs on this device as `effect:support()` does.

### graphics3d.addAntialiasing(name, antialiasing, options)

Offers the antialiasing, a `TemporalAntialiasing3D`, an `Fxaa3D` or a `Smaa3D`, to the cameras of 3D views under the name and returns the `Connection` that removes it. Another value raises an argument error that names an antialiasing of 3D views. The antialiasing leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the antialiasing ends with. |

An empty name raises `An antialiasing of 3D views needs a name.`, a name that a connected antialiasing holds, such as `'temporal'`, raises `Another antialiasing of 3D views already has the name "<name>". Give the antialiasing another name.`, and an unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local steady = graphics3d.newTemporalAntialiasing({feedback = 0.95})
graphics3d.addAntialiasing('steady', steady, {owner = self})
camera.antialiasing = 'steady'
```

## TemporalAntialiasing3D

A temporal antialiasing with options of its own, which offsets the samples of a view by a different share of a pixel in every frame and gathers them in a history that follows the motion of the surfaces. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `feedback` | number | `0.9` | The share of the history that each frame keeps, from 0 up to 1, without 1. A larger share smooths more and takes longer to settle. |
| `varianceClip` | number | `1.25` | How many spreads of the light around a pixel the history may stray from their mean, above 0. A larger value keeps more of the history and leaves more of a trail. |

A value that a check refuses raises its sentence:

- `The feedback of temporal antialiasing must be a number from 0 up to 1, without 1.`
- `The variance clip of temporal antialiasing must be a finite number above 0.`

### graphics3d.newTemporalAntialiasing(options)

Returns a new `TemporalAntialiasing3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local calm = graphics3d.newTemporalAntialiasing({feedback = 0.95, varianceClip = 1})
graphics3d.addAntialiasing('calm', calm)
camera.antialiasing = 'calm'
```

## Fxaa3D

A fast approximate antialiasing with options of its own, which finds the edges that one frame shows by the contrast of their brightness and smooths them. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `edgeThreshold` | number | `0.125` | The contrast, as a share of the brightest light around a pixel, under which the pixel holds no edge, from 0 to 1. |
| `edgeThresholdMin` | number | `0.0312` | The contrast under which dim pixels hold no edge, from 0 to 1. |
| `subpixel` | number | `0.75` | How much a pixel that differs from all its neighbors blends toward them, from 0 to 1. |

A value that a check refuses raises its sentence:

- `The edge thresholds of fast approximate antialiasing must be numbers from 0 to 1.`
- `The subpixel share of fast approximate antialiasing must be a number from 0 to 1.`

### graphics3d.newFxaa(options)

Returns a new `Fxaa3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local crisp = graphics3d.newFxaa({subpixel = 0.25})
graphics3d.addAntialiasing('crisp', crisp)
camera.antialiasing = 'crisp'
```

## Smaa3D

A subpixel morphological antialiasing with options of its own, which turns the stairs that the edges of one frame show back into the lines they came from, as the [rendering guide](../3d/rendering.md#antialiasing) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `threshold` | number | `0.1` | The change of brightness under which a pixel holds no edge, from 0 to 1. |
| `localContrast` | number | `2` | How many times a change around a pixel may be stronger than its own before its edge goes, 1 or more. |
| `searchSteps` | integer | `16` | The most pixels that the search follows an edge each way, from 1 to 64. |
| `cornerRounding` | number | `0.25` | The share of the blend that the sharp corner of a shape keeps, from 0 for square corners to 1 for corners rounded as any stair. |
| `diagonalSteps` | integer | `8` | The most pixels that the search follows a run of stairs one pixel long each way, as a line close to the diagonal draws, from 0 to 20, where 0 takes such a run as stairs of their own. |

A value that a check refuses raises its sentence:

- `The threshold and the corner rounding of subpixel morphological antialiasing must be numbers from 0 to 1.`
- `The local contrast of subpixel morphological antialiasing must be a finite number of at least 1.`
- `The search steps of subpixel morphological antialiasing must be from 1 to 64.`
- `The diagonal steps of subpixel morphological antialiasing must be from 0 to 20.`

### graphics3d.newSmaa(options)

Returns a new `Smaa3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local sharp = graphics3d.newSmaa({threshold = 0.05, cornerRounding = 0})
graphics3d.addAntialiasing('sharp', sharp)
camera.antialiasing = 'sharp'
```

## Effects of the lens

An effect of the lens runs on the light of a view after its antialiasing and after its automatic exposure measured it, in the order that the `postEffects` of its camera name it, as the [rendering guide](../3d/rendering.md#effects-of-the-lens) explains. The renderer offers `'bloom'`, `'lensFlares'` and `'lightShafts'` with their default options. Every effect of the lens has the method `effect:support()`, which returns how it runs on this device as `effect:support()` of the effects of the screen does.

### graphics3d.addPostEffect(name, effect, options)

Offers the effect, a `Bloom3D`, a `LensFlares3D` or a `LightShafts3D`, to the cameras of 3D views under the name and returns the `Connection` that removes it. Another value raises an argument error that names an effect of the lens of 3D views. The effect leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the effect ends with. |

An empty name raises `An effect of the lens of 3D views needs a name.`, a name that a connected effect of the lens holds, such as `'bloom'`, raises `Another effect of the lens of 3D views already has the name "<name>". Give the effect of the lens another name.`, and an unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local soft = graphics3d.newBloom({intensity = 0.08})
graphics3d.addPostEffect('softGlow', soft, {owner = self})
camera.postEffects = {'softGlow'}
```

## Bloom3D

A bloom with options of its own, the glow that bright light spreads around itself. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `intensity` | number | `0.04` | The share of the glow that the view adds to its light, 0 or more. |
| `threshold` | number | `0` | The light under which nothing glows, as a factor of white after the exposure, 0 or more. With 0 every light glows by the same small share. |
| `knee` | number | `0.5` | The share of the threshold over which the glow fades in, from 0 to 1. |
| `radius` | number | `1` | The spread of each step of the glow in pixels of its image, above 0. |
| `levels` | integer | `6` | The count of the images of the chain, each half the size of the one before, from 1 to 8. More levels spread the glow farther. |
| `dirt` | `Texture` or `nil` | `nil` | The flat image of the dirt of the lens, whose bright specks light up where the glow passes. |
| `dirtIntensity` | number | `0` | The share of the glow that the dirt adds, 0 or more. |

A value that a check refuses raises its sentence:

- `The intensity, the threshold and the dirt intensity of a bloom must be finite numbers of at least 0.`
- `The knee of a bloom must be a share from 0 to 1 of its threshold.`
- `The radius of a bloom must be a finite number of pixels above 0.`
- `The levels of a bloom must be from 1 to 8.`
- `The dirt of a bloom must be a flat texture, not one of the kind "<kind>".`

### graphics3d.newBloom(options)

Returns a new `Bloom3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local dusty = graphics3d.newBloom({intensity = 0.06, dirt = assets.texture('images/lens-dirt.png'), dirtIntensity = 3})
graphics3d.addPostEffect('dusty', dusty)
camera.postEffects = {'dusty'}
```

## LensFlares3D

Lens flares with options of their own, the glow, rings and spots that a bright light scatters inside a lens, for each light whose `lensFlare` is `true`. Their properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `intensity` | number | `1` | The share of the light that the flares add to the view, 0 or more. |
| `occlusionRadius` | number | `4` | The radius in pixels of the points around a light whose depth tells whether a surface hides it, 0 or more. |
| `elements` | table | six elements | The list of the elements of each flare, from 1 to 16 tables with the fields below. Reading it returns a new list. |

Each element is a table with these fields:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `0` | Where the element lies on the line from the light through the middle of the view: 0 at the light, 1 at the middle and 2 at the mirror of the light. |
| `size` | number | `0.1` | The width of the element as a share of the height of the view, above 0. |
| `color` | `Color` | white | The sRGB color that the light of the flare takes. |
| `image` | `Texture` or `nil` | `nil` | The flat image of the element, or a soft disc without one. |

A value that a check refuses raises its sentence:

- `The intensity and the occlusion radius of lens flares must be finite numbers of at least 0.`
- `Lens flares take from 1 to 16 elements.`
- `Each element of lens flares must have a finite distance and a finite size above 0.`
- `The image of an element of lens flares must be a flat texture, not one of the kind "<kind>".`

### graphics3d.newLensFlares(options)

Returns new `LensFlares3D`, whose options are their properties. An unknown option or field of an element raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local warm = graphics3d.newLensFlares({intensity = 0.6, occlusionRadius = 6, elements = {
    {distance = 0, size = 0.2, color = m.color(1, 0.8, 0.5, 1)},
    {distance = 1.4, size = 0.06, color = m.color(1, 0.6, 0.3, 1)},
}})
graphics3d.addPostEffect('warmFlares', warm, {owner = self})
camera.postEffects = {'warmFlares'}
```

## LightShafts3D

Light shafts with options of their own, the rays that a bright light casts through a hazy air past the edges of what hides it, for each light whose `lightShafts` is `true`, as the [rendering guide](../3d/rendering.md#light-shafts) explains. Their properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `intensity` | number | `1` | The share of the light that the shafts add to the view, 0 or more. A value below 0 raises `The intensity of light shafts must be a finite number of at least 0.` |
| `radius` | number | `0.25` | The radius of the glow of the open sky around a light, as a share of the height of the view, above 0. Another value raises `The radius of light shafts must be a finite share of the height of the view above 0.` |
| `length` | number | `0.8` | The share of the way from each pixel toward the light that it gathers the glow along, above 0 and at most 1. Another value raises `The length of light shafts must be a share of the way to the light above 0 and of at most 1.` |

### graphics3d.newLightShafts(options)

Returns new `LightShafts3D`, whose options are their properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local golden = graphics3d.newLightShafts({intensity = 1.5, radius = 0.4, length = 1})
graphics3d.addPostEffect('goldenShafts', golden, {owner = self})
camera.postEffects = {'goldenShafts'}
```

## AmbientOcclusion3D

An ambient occlusion with options of its own, which darkens the ambient and hemisphere light where the surfaces around a point hide the sky above it, as the [rendering guide](../3d/rendering.md#ambient-occlusion) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `radius` | number | `0.5` | The distance in meters within which surfaces hide one another, above 0. |
| `intensity` | number | `1` | The strength of the darkening, 0 or more. |
| `bias` | number | `0.05` | The share of the radius by which a surface must lie in front of a point of the hemisphere to hide it, from 0 up to 1, which keeps flat surfaces from darkening themselves. |
| `method` | string or `nil` | `nil` | `'horizons'` or `'hemisphere'`, or `nil` for the horizons on the modern tier and the hemisphere on the portable tier. An unknown method raises an error that names it. |
| `history` | number | `0.9` | The share of the history of the horizons that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The radius of ambient occlusion must be a number of meters above 0.`
- `The intensity of ambient occlusion must be a number of 0 or more.`
- `The bias of ambient occlusion must be a share of its radius from 0 up to 1.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newAmbientOcclusion(options)

Returns a new `AmbientOcclusion3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local occlusion = graphics3d.newAmbientOcclusion({radius = 0.8, method = 'horizons'})
occlusion.intensity = 1.2
graphics3d.addEffect('closeOcclusion', occlusion)
```

## ContactShadows3D

Contact shadows with options of their own, the short shadows where surfaces meet, which hold back the light of the first three lights of a view that ask for `contactShadows`, as the [rendering guide](../3d/rendering.md#contact-shadows) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `length` | number | `0.25` | The length of the rays toward the lights in meters, above 0. |
| `thickness` | number | `0.1` | The thickness in meters that a surface takes behind what the view sees, above 0. |
| `history` | number | `0.8` | The share of the history of the rays that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The length of contact shadows must be a number of meters above 0.`
- `The thickness of contact shadows must be a number of meters above 0.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newContactShadows(options)

Returns new `ContactShadows3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local long = graphics3d.newContactShadows({length = 0.6, thickness = 0.2})
graphics3d.addEffect('longContact', long)
camera.effects = {'longContact'}
```

## ScreenReflections3D

Reflections of the screen with options of their own, which show what the view sees in the surfaces that mirror it, as the [rendering guide](../3d/rendering.md#reflections-of-the-screen) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `10` | The farthest a ray travels in meters, above 0. |
| `thickness` | number | `0.3` | The thickness in meters that a surface takes behind what the view sees, above 0. |
| `maxRoughness` | number | `0.6` | The roughness from which surfaces reflect only the sky, from 0 to 1. |
| `history` | number | `0.9` | The share of the history of the rays that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The distance of the reflections of the screen must be a number of meters above 0.`
- `The thickness of the reflections of the screen must be a number of meters above 0.`
- `The most rough surface that the reflections of the screen reach must have a roughness from 0 to 1.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newScreenReflections(options)

Returns new `ScreenReflections3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local mirror = graphics3d.newScreenReflections({distance = 30, maxRoughness = 0.4})
graphics3d.addEffect('farReflections', mirror)
camera.effects = {'ambientOcclusion', 'farReflections'}
```

## ScreenGlobalIllumination3D

A global illumination of the screen with options of its own, the light that the surfaces a view sees bounce onto one another, which runs on the modern tier and falls back to the light of the sky on the portable tier, as the [rendering guide](../3d/rendering.md#global-illumination-of-the-screen) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `2` | The farthest a ray travels in meters, above 0. |
| `thickness` | number | `0.3` | The thickness in meters that a surface takes behind what the view sees, above 0. |
| `history` | number | `0.95` | The share of the history of the rays that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The distance of the global illumination of the screen must be a number of meters above 0.`
- `The thickness of the global illumination of the screen must be a number of meters above 0.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newScreenGlobalIllumination(options)

Returns a new `ScreenGlobalIllumination3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local bounce = graphics3d.newScreenGlobalIllumination({distance = 4})
graphics3d.addEffect('wideBounce', bounce)
camera.effects = {'ambientOcclusion', 'wideBounce'}
```
