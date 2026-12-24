# 🎥 3D cameras

This guide explains the cameras of 3D: where a camera stands and looks, the three projections, how a view keeps its shape when the window changes, physical cameras with their lens and exposure, the part of the destination a view covers, what a view clears, first-person views, oblique planes, clip planes, jitter, how points of the world and of the screen turn into each other, and the controls, shakes and transitions that move a camera. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#camera3d) lists every property and method.

## What a camera is

A camera is a point of view in the world. It has a `position` in meters and a `rotation`, a unit quaternion. Like everything in 3D, it follows the [conventions of 3D](coordinates.md): it looks along its own negative `z` axis, its `x` axis points right and its `y` axis points up. A camera that is not turned looks along `-z` of the world.

The method `lookAt` turns a camera toward a point, and the option `target` of `graphics3d.newCamera` does the same when the camera is made. The properties `forward`, `right` and `up` give the axes of the camera in the world.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), target = m.vec3(0, 1, 0)})
print(camera.forward)
```

A camera is plain data. Making one costs nothing on the GPU, and an app may keep as many as it likes, such as one for the player and one for a minimap.

## Projections

The projection decides how the world flattens onto the view. Each one draws only what lies between the near plane and the far plane, `nearPlane` and `farPlane`, in meters from the camera. A perspective may take a far plane at infinity, `math.huge`, unless its camera uses [logarithmic depth](#depth), which needs a finite far plane.

| Projection | What it shows | Settings |
| --- | --- | --- |
| `perspective` | Things farther away look smaller, as the eye sees them. The default. | `fieldOfView`, the angle the view spans in radians, 60 degrees by default. |
| `orthographic` | Things keep their size at every distance, as in technical drawings, strategy games and isometric views. The camera sees every point from one direction, so equal things also shine alike wherever they stand in the view. | `orthographicSize`, the meters the view spans. |
| `frustum` | A perspective whose four edges are angles of their own, such as the view of one eye of a headset or a view shifted off its center. | `edges`, the angles `left`, `right`, `bottom` and `top` from the direction the camera looks along, negative to the left and below. |
| `screen` | The view through a rectangle of the world, such as a physical screen or a wall of a projection room, from the position of the camera, so the picture on the screen looks right from where a person stands. | `screen`, three corners of the rectangle in meters, and the `position` of the eye. |

```lua
local graphics3d = require('haylen.graphics3d')

local map = graphics3d.newCamera({projection = 'orthographic', orthographicSize = 40})
local eye = graphics3d.newCamera({projection = 'frustum', edges = {left = -0.9, right = 0.7, bottom = -0.8, top = 0.8}})
```

Keep the near plane as far out as the scene allows. Depth has more precision close to the camera, so a near plane of a few centimeters, when nothing comes that close, wastes it.

## Views that keep their shape

A camera has no aspect of its own. Every time the renderer draws through it or a method places a point, the camera takes the aspect of the part of the destination it covers. So a window that changes size, a phone that turns and a screen of another density never stretch the view.

The property `fovAxis` picks which axis keeps its span while the aspect changes. With `vertical`, the default, the view keeps what it shows from its bottom to its top, and a wider window shows more at the sides. With `horizontal`, it keeps its width, which suits an app that must always show the same width, such as a puzzle board on a phone that turns. The axis also applies to `orthographicSize` and to the sensor of a physical camera. A frustum keeps its own angles at every aspect.

## Physical cameras

A physical camera describes a camera of the real world. Set `physical` to a table, and its lens gives the field of view while its settings give the exposure:

| Key | Default | Meaning |
| --- | --- | --- |
| `focalLength` | `50` | The focal length of the lens in millimeters. A longer lens sees a narrower view. |
| `sensor` | `m.vec2(36, 24)` | The width and the height of the sensor in millimeters, a full frame sensor by default. |
| `aperture` | `16` | The f-number of the aperture. |
| `shutterTime` | `0.01` | The seconds the shutter stays open. |
| `iso` | `100` | The sensitivity of the sensor. |

The field of view of a perspective is `2 * atan(side / (2 * focalLength))`, where the side of the sensor follows `fovAxis`. The defaults give the exposure value of about 14.6 of a scene under the sun, so a scene lit by lights in physical units looks right with them. Without a physical camera, the camera uses `exposure`, a plain factor that is `1` by default. The method `appliedExposure` gives the exposure that applies. After the exposure, the `toneMapping` of the `post` chain of the camera, AgX by default, takes the light to the colors of the screen, as the [post-processing guide](post-processing.md#tone-mapping) explains.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4)})
camera.physical = {focalLength = 85, aperture = 2.8, shutterTime = 1 / 60, iso = 400}
print(camera:verticalFieldOfView(16 / 9), camera:appliedExposure())
```

## The part of the destination a view covers

The `viewport` is the part of the destination that the view covers, from `(0, 0)` at the top-left to `(1, 1)` at the bottom-right. Two cameras with the left and the right halves draw a split screen, and a small viewport in a corner draws a rear-view mirror. Each edge of a viewport rounds to the nearest pixel of the destination, so a view draws on whole pixels and two views that share an edge meet without a gap or an overlap, even where the edge falls between two pixels. The `scissor` is the part outside which the view draws nothing, the viewport when it has none.

A viewport may reach past the edges of the destination, such as a pane of the UI that scrolls half off the screen or a pane that a GUI laid out in the frame before the window turned. The view keeps the projection of its whole viewport, so what it shows does not squeeze or move, and it draws only the part that lies inside the destination and the scissor, the way a graphics API clips a viewport. A view whose viewport and scissor lie wholly outside the destination draws nothing and costs nothing. A scissor may reach past the edges as well, and the destination cuts it.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')
local viewport = require('haylen.viewport')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local camera = graphics3d.newCamera({position = m.vec3(0, 1, 5)})

-- The pane starts a quarter of its width left of the screen, and the view draws its right three quarters.
local visible = viewport.visibleRect()
local pane = {x = visible.x - 200, y = visible.y, width = 800, height = visible.height}
camera.viewport = {x = (pane.x - visible.x) / visible.width, y = 0, width = pane.width / visible.width, height = 1}

function Scene:render()
    graphics3d.render(world, camera)
end
```

The `layers` of a camera are bits, and the camera draws only what shares a bit with them, such as a camera of a minimap that skips the effects of the player.

## Several views in one frame

A frame draws as many views as it calls `graphics3d.render`, and each view covers the viewport of its camera in the destination that is open. Three common layouts come from that alone:

- A split screen gives each player a camera with a viewport of its own, such as the left half and the right half, or four quarters for four players.
- A picture in picture draws the main view over the whole screen and a second view in a small viewport of a corner with a higher `order`, such as the rear-view mirror of a car.
- A minimap draws a camera that looks straight down, often `orthographic`, into a render target through `graphics.beginCapture`, and a canvas of 2D draws the texture of the target in a corner of the screen, round or framed as the app likes. Its `layers` leave out what the map should not show, such as the roofs of houses.

```lua
local m = require('haylen.math')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')

local first = graphics3d.newCamera({viewport = {x = 0, y = 0, width = 0.5, height = 1}})
local second = graphics3d.newCamera({viewport = {x = 0.5, y = 0, width = 0.5, height = 1}})
local mirror = graphics3d.newCamera({viewport = {x = 0.35, y = 0.02, width = 0.3, height = 0.15}})
local map = graphics.newRenderTarget(256, 256, {filter = 'linear'})
local above = graphics3d.newCamera({projection = 'orthographic', orthographicSize = 60, position = m.vec3(0, 50, 0), layers = 1})
-- The top of the map points along negative z, since a camera that looks straight down needs a direction for the top of its view.
above:lookAt(m.vec3(0, 0, 0), m.vec3(0, 0, -1))

function Scene:render()
    graphics3d.render(world, first)
    graphics3d.render(world, second)
    graphics3d.render(world, mirror, {order = 1})
    graphics.beginCapture(map)
    graphics3d.render(world, above)
    graphics.endCapture()
    graphics2d.beginScreen({order = 2})
    graphics2d.draw(map.texture, 16, 16, {pivotX = 0, pivotY = 0})
end
```

A view that changes slowly, such as the picture of a security camera or a map, does not need a new image in every frame. A render target keeps its image until something draws into it again, so a camera that draws only when a timer says so updates its target at that interval, and every frame between shows the image it drew last. The views of the frame skip it, so it costs nothing in those frames.

```lua
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local timer = require('haylen.timer')

local monitor = graphics.newRenderTarget(320, 180, {filter = 'linear'})
local due = true
timer.every(0.25, function() due = true end, {owner = Scene})

function Scene:render()
    if due then
        due = false
        graphics.beginCapture(monitor)
        graphics3d.render(world, securityCamera)
        graphics.endCapture()
    end
end
```

## Group cameras

A group camera draws several subcameras into the viewports of one destination with one preparation of the world: the group camera sees the world once for all of them, so the frustum, the levels of detail, the lights, the shadows and the order of the draws come from its sight, and each subcamera draws that list from its own position, projection and viewport. The function `graphics3d.renderGroup(world, group, subcameras, options)` takes the group camera and a list of up to 16 subcameras. The shadows of the lights draw once for the group, and the first subcamera that shows in the destination leads the others, which read its shadows.

The group camera must see everything that every subcamera sees, such as a camera with a wider field of view between the subcameras. A subcamera draws what the group sees with the `layers` of the group. Two uses suit it most:

- A wall of displays or a panel of several cameras that look at the same place from close positions, such as a security desk or a cockpit with three windows, where the views share most of what they see.
- The two eyes of a headset outside a runtime of XR, such as the views that a test or a stream draws side by side, each a subcamera with the `frustum` projection of its eye.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local group = graphics3d.newCamera({position = m.vec3(0, 1.6, 0), fieldOfView = 2.2})
local panes = {}
for index = 0, 2 do
    local pane = graphics3d.newCamera({position = group.position, viewport = {x = index / 3, y = 0, width = 1 / 3, height = 1}})
    pane.rotation = m.fromAxisAngle(m.up(), (1 - index) * 0.7)
    panes[#panes + 1] = pane
end

function Scene:render()
    graphics3d.renderGroup(world, group, panes)
end
```

A group camera takes no stereo, since one sight sees for every subcamera, and neither does a subcamera, so each eye is a subcamera of its own. A list without subcameras or with more than 16 raises `A group camera draws from 1 to 16 subcameras.`, an entry that is no camera raises `Every subcamera of a group camera must be a camera.`, and a stereo group or subcamera raises a sentence that says to give each eye a subcamera of its own.

## What a view clears

The property `clear` says what the view holds before it draws:

| Value | Meaning |
| --- | --- |
| `color` | Clears to `clearColor` and to the farthest depth. The default. |
| `image` | Clears like `color` and then shows the image of `background` where no opaque or masked surface lies, behind the blended surfaces. |
| `environment` | Clears like `color` and then shows the background of the environment of the camera, or of its world, where no opaque or masked surface lies, behind the blended surfaces, as the [environment guide](environment.md#backgrounds) explains. |
| `depth` | Keeps the colors that the destination holds and clears only the depth, so the view draws over what lies under it, such as a weapon over the world. Its surfaces cover what lies under it by their alpha, and the light of additive surfaces and of glows adds to it, as [views over 2D](rendering.md#views-and-2d-canvases) describe. |
| `none` | Keeps the colors and the depth that the view drew last. A view that drew nothing yet, or whose images are new, such as after a change of its size, starts empty, and every image of a capture does. The depth of a frame that cleared does not outlive it, so the first frame after such a one starts at the farthest depth. |

### Background images

A background image is a flat picture behind the world, such as a painted backdrop, a photo under a product or a frame of a video. The `background` of the camera holds the `image`, how it fits the view and its `intensity`. The fit `stretch` fills the view and loses the aspect of the image, `cover`, the default, keeps the aspect and fills the view, cutting the edges of the image that do not fit, and `contain` keeps the aspect and shows the whole image, with the clear color in the bars beside or above it. The image is light, like the color of an unlit surface: its colors times the intensity, which the exposure and the tone mapping of the view then take. A camera with a physical exposure, which darkens light by a lot, raises the intensity to keep the image bright.

```lua
local graphics3d = require('haylen.graphics3d')
local assets = require('haylen.assets')

local camera = graphics3d.newCamera({clear = 'image', clearColor = {r = 0, g = 0, b = 0, a = 1}})
camera.background = {image = assets.load('images/sunset.png'), fit = 'contain'}
```

The `transform` of the background is a `Mat3`, a 2D affine transform that takes the texture coordinates of the fitted image, from 0 at its top left to 1 at its bottom right, to those that the image is read at, so an image turns, flips or crops in place without a copy. Its last row stays 0, 0, 1. The views of a session of augmented reality show the image of the camera of the phone this way, as the [guide of augmented reality](../xr/augmented-reality.md#the-camera-behind-the-world) explains.

```lua
local m = require('haylen.math')

-- Shows the image turned by a quarter turn, with its right edge along the top of the view.
camera.background = {image = picture, fit = 'stretch', transform = m.mat3(0, 1, 0, -1, 0, 0, 1, 0, 1)}
```

The image draws in the sky queue of the view, after the opaque and masked surfaces and before the blended ones, at the farthest depth, so it costs only the pixels that no surface covers.

The `depth` of the background is a flat texture of the distances in meters along the view of what the image shows, with 0 where nothing was measured, such as the depth of a room that a phone measures. The view writes these distances into its depth before its surfaces draw, so a surface behind a wall of the image hides behind it, and the image then draws in that same draw instead of the sky queue. The `depthTransform` takes the texture coordinates of the view, from 0 at its top left to 1 at its bottom right, to those that the depth is read at. A view that clears to a color writes only the depth, which hides the world behind what a see-through display shows. A camera with logarithmic depth or an oblique plane takes no depth of its background.

```lua
local graphics = require('haylen.graphics')

-- A depth of two by two pixels in half floats: a wall at two meters on the left, 0x4000 being 2 as a half float, and nothing measured on the right.
local halves = string.pack('<I2I2I2I2', 0x4000, 0, 0x4000, 0)
local depth = graphics.newTexture(2, 2, {format = 'r16Float', levels = {halves}})
camera.background = {image = picture, fit = 'stretch', depth = depth}
```

### Panoramas around the view

A panorama is a picture of every direction around a point, such as a photo of 360 degrees or a video of a concert filmed from the crowd. The `projection` of the background tells how the image lies around the view: `flat`, the default, fits it to the view as the section above shows, `equirect360` wraps an equirectangular image of the whole turn around the camera, and `equirect180` shows one of the half turn in front, with the clear color behind. Each pixel of the view looks along its own direction into the image, so the panorama turns with the camera and takes no fit. The middle of the image lies along negative `z`, its top straight up and its bottom straight down, and the `rotation` of the background turns it around the up axis in radians, counter-clockwise seen from above.

```lua
local graphics3d = require('haylen.graphics3d')
local video = require('haylen.video')

local concert = video.load('videos/concert-360.mp4', {autoplay = true, loop = true})
local camera = graphics3d.newCamera({clear = 'image'})
camera.background = {image = concert.texture, projection = 'equirect360', rotation = math.pi / 2}
```

The image may be any texture: a picture, the texture of a video, of a render target or of the stream of a plugin, which the view reads in every frame it draws, so a video plays around the camera with no copy. The image lights nothing, and the environment of the camera or of its world keeps the light of the surfaces, so a world inside a video panorama still takes the light of its sky.

A stereo panorama holds a picture for each eye, the left one in the left or upper half and the right one in the other, which the `layout` of the background names, `sideBySide` or `topAndBottom`, while `mono` is one picture for both eyes. Each eye reads its own half: the two views of a headset read the halves of their eyes, a stereo camera gives each of its views the half of the eye that the view shows, and a camera without `stereo` reads the half of its `stereoEye`, `left` by default, so an app that draws each eye with a camera of its own sets the eye of the second camera to `right`. The cameras below show the video `concert` of the example above:

```lua
-- A video of 180 degrees for the two eyes, the left eye in its upper half.
camera.background = {image = concert.texture, projection = 'equirect180', layout = 'topAndBottom'}

-- A camera that draws the view of the right eye alone.
local rightEye = graphics3d.newCamera({clear = 'image', background = camera.background, stereoEye = 'right'})
```

A panorama may also lie on a mesh, such as the inside of a sphere that the world holds, which then moves, scales and hides behind other surfaces like any mesh. The sphere of [`primitives.sphere`](../lua-api/graphics3d.md#primitives) with `inward` looks into itself and keeps the middle of its texture along negative `z`, as the background does, and its `arc` keeps a part of the turn, such as half of it for a video of 180 degrees. The `imageLayout` of the material gives each eye its half of a stereo image on every texture of the material, after the transform of each texture. An unlit material shows the image as it is.

```lua
local dome = graphics3d.primitives.sphere({radius = 20, widthSegments = 64, heightSegments = 32, arc = math.pi, inward = true})
local screen = graphics3d.newMaterial({model = 'unlit', baseColorTexture = concert.texture, imageLayout = 'sideBySide'})
world:add({mesh = graphics3d.newMesh(dome), materials = {screen}})
```

The views of an XR session draw a panorama through the background of the camera or a sphere like any view, and a layer of the session, which the runtime of the headset composes by itself at the full sharpness of its display, shows an equirectangular image too, as the [rendering guide of XR](../xr/rendering.md) explains.

## First-person views

The hands and the tools of a first-person view, a view model, stay in front of the camera and keep their shape however close the camera comes to a wall. A second camera draws them: it stands where the first camera stands, sees only their layer through its `layers`, takes a field of view and near and far planes of its own, and clears only the depth with `clear = 'depth'`. Its view draws after the view of the world, with a higher `order`, so the tool covers the world but never meets its depth and never sinks into a wall, while the field of view of the world camera can change, such as when it zooms, without stretching the tool. Both cameras draw the same world, so the tool takes the lights of the world. A tool that should cast no shadow on the world takes `castsShadows = false`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local tool = world:add({mesh = blade, materials = {steel}, layers = 2, castsShadows = false})
local eye = graphics3d.newCamera({position = m.vec3(0, 1.6, 2), fieldOfView = 1.2, layers = 1})
local held = graphics3d.newCamera({fieldOfView = 0.8, nearPlane = 0.05, farPlane = 5, clear = 'depth', layers = 2})

function Scene:render()
    held.position, held.rotation = eye.position, eye.rotation
    tool.transform = eye.worldMatrix * m.compose({0.22, -0.18, -0.45})
    graphics3d.render(world, eye)
    graphics3d.render(world, held, {order = 1})
end
```

## Depth

The renderer gives depth the most precision that each graphics API allows. Where clip space runs from 0 to 1, as on Metal, Direct3D, Vulkan and WebGPU, and on OpenGL, OpenGL ES and WebGL2 with clip control, depth is reversed in a buffer of floats: the near plane is at 1 and the far plane at 0, which keeps far surfaces apart. Where clip space runs from -1 to 1, depth runs from the near plane at -1 to the far plane at 1, since a reversed range gains nothing there. The [depth section of the coordinates guide](coordinates.md#depth) explains why. The method `projectionMatrix(width, height)` gives the projection of a view of that many pixels with the depth of the GPU device that draws the app.

A view that spans a huge range of distances, such as a planet seen from orbit with the cockpit a meter in front of the camera, loses the precision of far surfaces where clip space runs from -1 to 1, as on WebGL2 and on OpenGL ES without clip control. A camera with `logarithmicDepth` set to `true` spreads its depth by the logarithm of the distance, from the near plane to the far plane, so surfaces stay apart by the same share of their distance at every distance: two walls half a meter apart five kilometers away keep their order with a near plane of one centimeter. Where the device keeps reversed depth in floats, the far depths lie close to 0, where floats step finely, so two walls ten centimeters apart fifty kilometers away keep their order too. The view ends at `farPlane` as any view does, so the camera needs a finite far plane past its near plane, and it takes no `obliquePlane`, whose depth logarithmic depth replaces. Every surface of the view writes its own depth, from the distance that the `w` of clip space at each of its pixels gives, which grows with the distance. Every program that draws the surface rasterizes that position alike, while a value that the vertex stage hands the fragment stage may reach two programs with other roundings, so the depth prepass and the surfaces that draw their depth first match their own depth exactly. Writing the depth turns off the early depth test of the GPU, so the option costs more on a phone, and the reversed depth in floats of the other graphics APIs keeps far surfaces apart without it. An `orthographic` camera keeps the depth of its projection with `logarithmicDepth`, since that depth already runs evenly from the near plane to the far plane, so its surfaces write no depth of their own and its planes take any values.

```lua
local graphics3d = require('haylen.graphics3d')

local orbit = graphics3d.newCamera({nearPlane = 0.05, farPlane = 2e7, logarithmicDepth = true})
```

## Oblique planes

An `obliquePlane` replaces the near plane with a plane of the world, so nothing between the camera and the plane draws. A mirror or a water surface draws its reflection through a camera behind the plane, and the plane keeps whatever lies between that camera and the surface out of the reflection. The plane faces away from the camera, which lies behind it. A view that ends before the plane, such as the reflection of a floor while the camera looks at the sky, shows only its background.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local reflection = graphics3d.newCamera({position = m.vec3(0, -2, 6), target = m.vec3(0, 0, 0)})
reflection.obliquePlane = m.plane3d(m.vec3(0, 1, 0), 0)
```

## Clip planes

The `clipPlanes` of a camera cut everything that it sees, such as the upper floors of a building in the plan of an editor, while the other views of the same world stay whole. Each plane of the list is a `Plane3D` of the world that keeps the points on its front side, where `normal:dot(p) >= distance`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

-- The plan shows what lies under the ceiling of the ground floor.
local plan = graphics3d.newCamera({position = m.vec3(6, 14, 8), target = m.vec3(0, 0, 0)})
plan.clipPlanes = {m.plane3d(m.vec3(0, -1, 0), -2.6)}
```

The `clipMode` of the camera, the limit of 8 planes with those of a material and what a cut costs are those of the [clip planes of a material](materials.md#cutting-surfaces-with-planes), and the planes of a material that also has some cut what the camera kept. The planes of a camera differ from them and from an oblique plane in these ways:

- The [caps](materials.md#caps) of the materials and the clip groups close the cuts of a camera too, and a surface without one shows its inside.
- They cut no shadow. A room without its ceiling stays as dark as the ceiling left it, and only the planes of a material with `clipShadows` cut a shadow.
- They cut the surfaces, the sprites, the texts, the lines, the points, the particles and the trails of the view, and the mesh of a [sky dome](surfaces.md#particles-skies-and-fog) too, while the background of the environment and the clouds of splats stay whole.
- An oblique plane is one plane that moves the near end of the view, so it costs nothing for each pixel, but it bends the depth, so a camera with one takes no effects of the screen and no logarithmic depth. Clip planes work with both, on every projection and for each eye of a stereo camera.
- They cut no [occluder](performance.md#occluders), so the walls of a building that are occluders still hide what stands behind them after a plane opened them. A camera that looks into an opened building sets `occlusionCulling` to `false`.
- `camera:shiftOrigin` moves them with the [origin](world-cells.md#what-the-app-moves-itself) of the world.
- The views of a [group camera](#group-cameras) take the planes of the group.
- The camera of a [mirror or a refractor](#mirrors-refractors-and-portals) keeps the planes of the camera of the frame, so a mirror shows the same cut. The camera that looks out of a portal keeps them too, and they stay where they stand in the world, which is the side of the entrance. An app gives that camera the planes of the other side, or `beyond.clipPlanes = {}` to show it whole.

## Mirrors, refractors and portals

A flat surface that shows another view, a mirror, the face of water or glass that a person looks into, or the entrance of a portal, draws that view into a render target, and the material of the surface reads the texture of the target. The functions `graphics3d.reflect`, `graphics3d.refract` and `graphics3d.throughPortal` make the camera of that view from the camera of the frame and the corners of the surface, `lowerLeft`, `lowerRight` and `upperLeft`, whose front faces the side where the edges from the lower left corner to the lower right corner and to the upper left corner turn counter-clockwise. Each camera that comes back has a `screen` projection through the surface and an oblique plane at the surface, so nothing between its eye and the surface hides the view, and it covers its whole target. It keeps the settings of the camera of the frame but its effects, its path tracing, its logarithmic depth, its jitter, its viewport and its scissor. A camera that stands behind the surface sees nothing through it, so the functions return `nil` and the app skips the view.

- A mirror reflects the eye through its plane. Its image runs from the right edge of the mirror to the left one, as a reflection does, so the mesh of the mirror reads it with `u` from 1 at its left edge to 0 at its right one.
- A mirror without edges, such as the still water of a lake, is a plane, `graphics3d.reflect(camera, m.plane3d(m.vec3(0, 1, 0), 0))`. The camera that comes back keeps the projection of the camera of the frame, a perspective, a frustum, an orthographic one or a screen, and its image covers the same view turned left to right, so the pixel at `x` of the view reads the image at `1 - x`. The [water of a render world](surfaces.md#reflections) does this by itself.
- A refractor looks into what lies behind its surface with an index of refraction, such as 1.33 from air into water. Each point behind the surface shows at the depth that refraction gives it for a view straight onto the surface, such as the floor of a pool that looks closer than it is.
- A portal looks out of its exit as the camera looks into its entrance, scaled by the width of the exit over the width of the entrance, so the exit takes the proportions of the entrance.

The view of a mirror, a refractor or a portal starts at its surface, and so does its [fog](fog.md). The material of the surface adds the fog between the eye and the surface, as every material does, so the fog of the whole way counts once.

```lua
local m = require('haylen.math')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')

local corners = {lowerLeft = m.vec3(-1, 0, -3), lowerRight = m.vec3(1, 0, -3), upperLeft = m.vec3(-1, 2, -3)}
local reflection = graphics.newRenderTarget(512, 512, {filter = 'linear', depthFormat = 'depth32Float'})
local glass = graphics3d.newMesh({
    positions = {corners.lowerLeft, corners.lowerRight, m.vec3(1, 2, -3), corners.upperLeft},
    uv0 = {m.vec2(1, 1), m.vec2(0, 1), m.vec2(0, 0), m.vec2(1, 0)},
    indices = {1, 2, 3, 1, 3, 4},
})
world:add({mesh = glass, materials = {graphics3d.newMaterial({model = 'unlit', baseColorTexture = reflection.texture})}})

function Scene:render()
    local mirrored = graphics3d.reflect(camera, corners)
    if mirrored then
        graphics.beginCapture(reflection)
        graphics3d.render(world, mirrored)
        graphics.endCapture()
    end

    graphics3d.render(world, camera)
end
```

The mesh of a flat mirror lies in the plane where its view starts, so it never hides that view. A surface that leaves the plane, such as water with waves, would cover its own reflection, and the option `without` of `graphics3d.render` leaves out the surfaces of its material. The option `feedsWorld` says that the view draws an image for the world itself, so no debug view takes its place and what follows the camera of the player, such as the square of the wakes of water, takes no notice of it.

```lua
graphics3d.render(world, mirrored, {without = surface, feedsWorld = true})
```

The views of a frame draw before the captures take their images, so a mirror that sees itself, or two mirrors that face each other, show the image that their target held in the frame before, one reflection deeper in every frame, and no pass ever samples the image it draws into. A camera with stereo raises a sentence, as one with an `orthographic` projection does for a surface with corners, since a view through a surface starts from one eye, and each eye of a stereo view takes a camera of its own at the position of that eye.

## Screens that follow the head

A `screen` projection treats a display as a window into the world. Give the camera the corners of the display in the world, `lowerLeft`, `lowerRight` and `upperLeft`, in meters, and move its `position` to where the eyes of the person are, such as the head that a camera or a tracker of a plugin reports. The view then runs from the eyes through the edges of the display, so its corners always land on the corners of the view and the picture shifts as the head moves, the way the world shifts behind a real window. The projection also turns the camera to face the display, so its `rotation` does not count. A room of several displays takes one camera for each, with the same position and the corners of its own display.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local window = graphics3d.newCamera({
    projection = 'screen',
    screen = {lowerLeft = m.vec3(-0.3, 1.0, 0), lowerRight = m.vec3(0.3, 1.0, 0), upperLeft = m.vec3(-0.3, 1.34, 0)},
})
window.position = m.vec3(0.05, 1.2, 0.6) -- The eyes of the person, 60 centimeters in front of the display.
```

The corners must form a rectangle, and the eyes must stand in front of it. Otherwise the camera raises `The corners of the screen of a camera must be finite points of a rectangle, the lower right and the upper left apart from the lower left at a right angle.` or `The eye of a camera with a screen projection must stand in front of its screen.`

## Stereo

A stereo camera sees with two eyes, outside a headset, such as for a 3D television, a projector with glasses or a side by side video. Its `stereo` holds the `eyeSeparation`, the meters between the eyes, 6.4 centimeters by default, and the `convergence`, the distance in meters where the two views meet, 2 meters by default. A point at the convergence distance shows at the same place for both eyes, so it seems to lie on the display, while nearer points come out of it and farther points go into it.

The functions `camera:eyePosition(eye)`, `camera:eyeViewMatrix(eye)` and `camera:eyeProjectionMatrix(eye, width, height)` give each eye, `'left'` or `'right'`, its place and its matrices. Each eye stands half the separation to its side along the right axis of the camera, and its projection shifts toward the middle, so the views meet at the convergence distance without turning the eyes inward, which would bend the depth. A screen projection meets its eyes at its screen instead, since each eye looks through the same display. A stereo camera needs a perspective, a frustum or a screen projection, since an orthographic view shows no depth to the eyes.

The function `graphics3d.render` draws a view for each eye of a stereo camera, from the place of that eye, and lays the two out on the area of the camera by the `layout` of its `stereo`:

- `'sideBySide'`, the default, puts the left eye in the left half and the right eye in the right half, each squeezed to half its width, as 3D televisions, projectors and video players take a side by side picture and stretch each half back to the whole display.
- `'topAndBottom'` puts the left eye in the upper half and the right eye in the lower half, each squeezed to half its height.
- `'anaglyph'` draws the left eye in red and the right eye in green and blue, for glasses with a red and a cyan lens.
- `'parallaxBarrier'` draws both eyes at full size in alternate columns of pixels, the left eye in the first column from the left, as a display with a parallax barrier or lenses shows them without glasses.
- `'interlacedLines'` draws both eyes at full size in alternate rows of pixels, the left eye in the first row from the top, as a passive 3D display with polarized glasses shows them.
- `'lenses'` draws the left eye in the left half and the right eye in the right half for a viewer that holds a phone in front of the eyes behind two lenses, each eye bent against its lens, as [phone viewers](#phone-viewers) explains.

The columns and rows are those of the display, in the turn the person sees it, so the pixels of the window must be the pixels of the display: a window whose `maxPixelDensity` caps its pixels below those of the display stretches the lines across each other. A display or a pair of glasses that takes the eyes the other way around takes `swapEyes = true`, which gives the right eye the left half, the upper half, the red or the first line.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {eyeSeparation = 0.064, convergence = 3, layout = 'interlacedLines'}})
local left = camera:eyeViewMatrix('left')
local right = camera:eyeProjectionMatrix('right', 960, 1080)

function Scene:render()
    graphics3d.render(world, camera)
end
```

### Phone viewers

A phone viewer is a box with two lenses that holds a phone in front of the eyes. Each lens magnifies its half of the display, so the picture fills what the eye sees, but it also bends straight lines like a pincushion and splits the colors near its edge. The layout `'lenses'` draws each eye into an image of its own with the angles that the eye sees through its lens, and then bends the image the other way as it reaches the display, so the lens straightens it again. What lies outside a lens stays black.

The table `lenses` of the `stereo` describes the viewer. The `displayWidth` is the width in meters of the part of the display that the view covers, 14 centimeters by default, and the `displayDistance` how far the display lies behind the lenses, 3.9 centimeters. The `separation` is the distance between the centers of the lenses and `height` how far the centers lie above the middle of the display, as in a viewer whose tray the phone rests on. The `fieldOfView` is the widest angle that a lens shows. The two numbers of `distortion` describe the lens: a point of the display that lies at the tangent `r` from the axis of the lens shows at `r * (1 + x * r^2 + y * r^4)`. The two numbers of `aberration` bend red and blue by a share more or less than green. The angles of the lenses take the place of the projection of the camera, whose near and far planes stay, and the eyes look straight ahead, so the `convergence` changes nothing.

The turn of the head comes from an XR session, such as an inline session of a runtime that a plugin of the motion sensors adds, as the [guide of XR plugins](../xr/plugins.md) explains. The `viewer` of the session holds where the head is, which the camera follows.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local lenses = {displayWidth = 0.146, displayDistance = 0.042, distortion = m.vec2(0.3, 0.4), aberration = m.vec2(-0.006, 0.014)}
local camera = graphics3d.newCamera({stereo = {layout = 'lenses', lenses = lenses}})

function Scene:update()
    local viewer = session.viewer
    if viewer then
        camera.position = viewer.position
        camera.rotation = viewer.orientation
    end
end

function Scene:render()
    graphics3d.render(world, camera)
end
```

In C++, `Camera3D::Lenses` is the `lenses` of `Camera3D::Stereo`, and its `getEyeEdges` gives the angles that each eye sees through its lens.

## Samples

The `samples` of a camera, 1, 2, 4 or 8, are the samples of each pixel of its views, which smooth the edges of surfaces, and a camera without them takes the count the renderer picks for the device. The [rendering guide](rendering.md#smooth-edges) explains how they resolve.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), samples = 8})
camera.samples = nil
```

## Effects

The `effects` of a camera name the effects of the screen that its views run on their surfaces before they light themselves, in order, such as `ambientOcclusion`, `contactShadows`, `screenReflections`, `screenGlobalIllumination` and `voxelGlobalIllumination`, which the [post-processing guide](post-processing.md#effects-of-the-screen) explains. A camera with effects cannot take an `obliquePlane`, whose plane bends the depth that the effects read distances from.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), effects = {'ambientOcclusion'}})
camera.effects = {}
```

## Jitter

The `jitter` moves the whole view by a part of a pixel, right and down. An antialiasing that gathers samples over frames changes it every frame, so each frame samples other points of the pixels. It never changes where the methods of the camera place points.

## Points of the world and of the screen

Three methods turn points of the world and of the screen into each other. They work in the destination, the visible design area of the screen unless the call names another one, such as the pixels of a render target:

- `camera:project(point)` returns the `x` and `y` of the point in the destination and its distance in meters in front of the camera, which is negative behind it. A label over a character draws at that place.
- `camera:unproject(x, y, depth)` returns the point of the world that lands on `x` and `y` at `depth` meters in front of the camera.
- `camera:ray(x, y)` returns the [`Ray3D`](../lua-api/math.md#ray3d) that the camera sees through the point, from the near plane and without an end, which a ray cast of the physics or of a spatial structure follows to find what lies under the pointer.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 5, 10), target = m.vec3(0, 0, 0)})
local x, y = input.mousePosition()
local ray = camera:ray(x, y)
local labelX, labelY, depth = camera:project(m.vec3(0, 1, 0))
```

## Camera controls

A camera control moves a camera from the input of the person, so an app gets the camera of a model viewer, an editor, a map, a shooter or a third-person game without writing one. Every control reads the mouse, touch, the keyboard, gamepads and TV remotes in one way, so the same app works on a phone, a desktop and a television: a drag or one finger turns, a second button or two fingers pan, the wheel or a pinch zooms, and the keys, the sticks and the arrows of a remote move. Call `control:update(dt)` once a frame in the update of the scene. A control starts from where its camera stands when it is made, and `control:attach()` starts it again from the camera after the app placed the camera in code. An app that gathers the input itself, such as through its action map, hands `update` a table of the input of the frame, as the [reference](../lua-api/graphics3d.md#controlupdatedt-input) lists. A press that the UI holds, such as a drag on a slider, never moves the camera. Every control eases its camera toward where the input sends it and lands on that place exactly, so a camera that nothing moves any longer stays the same in every frame, whatever the time of each frame. The [effects of the screen](post-processing.md#effects-of-the-screen) and the [temporal antialiasing](rendering.md#antialiasing) need that to gather a still view into a still image.

### Orbit, map, arcball and trackball

The function `graphics3d.newOrbitControl` turns the camera around a target at a distance, and its `mode` picks how it turns:

- `'orbit'` keeps the camera upright with its pitch between two limits, as a model viewer or a showroom does.
- `'map'` drags the target over the ground with the first button or one finger and turns with the second button or two fingers, as a map or a strategy view does, with the pitch kept between a low and a steep angle.
- `'arcball'` turns the camera freely around the target, upside down too, as a tool that inspects a part from every side does.
- `'trackball'` turns freely as well and keeps spinning after a flick until its `inertia` runs out.

The camera eases toward where the input sends it over `smoothing` seconds, so a jump of the target glides instead of cutting. A zoom never takes the distance past `minDistance` and `maxDistance`, and `targetBounds` keeps the target inside a box, so a pan never loses the scene. The wheel and a pinch zoom toward the target, or toward the pointer or the middle of the fingers with `view`, the rectangle of the screen that the view fills, as a map and an editor do, so what lies under the pointer stays there. An orthographic camera spans less as the control comes closer, so the zoom works in both projections. Setting `target` and `distance` moves the goal, and `graphics3d.framingDistance` gives the distance at which a camera sees all of a sphere, so a tap on an object frames it.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(3, 2, 3), target = m.vec3(0, 0.5, 0)})
local viewer = graphics3d.newOrbitControl(camera, {target = m.vec3(0, 0.5, 0), minDistance = 1, maxDistance = 10})

local function frame(instance)
    viewer.target = instance.bounds.center
    viewer.distance = graphics3d.framingDistance(camera, instance.bounds, 16 / 9)
end
```

### Framing a box beside a panel

A view often has a panel, a caption or a toolbar over part of it, and what the person looks at belongs in the part that stays free. The function `graphics3d.framing(camera, box, aspect, options)` places the camera so every corner of a box lies inside an `area` of the view, from `(0, 0)` at the top-left to `(1, 1)` at the bottom-right, with `padding` kept clear on each side as a share of the area. It keeps the turn and the field of view of the camera, and it answers the `position` of the camera, the `target` in the middle of the box on the direction the camera looks along, the `distance` between them and the `edges` of a frustum projection whose middle is the middle of the area. A camera with those edges looks straight at the box although the box sits off the middle of the view, so an orbit control that turns around the target keeps the box in the free part from every side. The [reference](../lua-api/graphics3d.md#graphics3dframingcamera-box-aspect-options) lists the fields. The function answers the place alone, so a control or a cut of the app takes the camera there.

An orbit control slides there by itself: `control:frame(box, aspect, options)` takes the same box, aspect and options and eases the target, the distance and the edges over the `smoothing` of the control, while the person still turns and zooms. Framing without an area shows the box in the whole view, and the camera takes its perspective again once it arrives, such as after the panel closed.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(4, 3, 6), target = m.vec3(0, 0.5, 0)})
local viewer = graphics3d.newOrbitControl(camera, {smoothing = 0.2})
local box = m.box3d({-1, 0, -1}, {1, 1.2, 1})

local function openPanel(width, height, panelWidth)
    viewer:frame(box, width / height, {area = {x = panelWidth / width, y = 0, width = 1 - panelWidth / width, height = 1}})
end

local function closePanel(width, height)
    viewer:frame(box, width / height)
end
```

### Fly and first person

The function `graphics3d.newFlyControl` moves the camera where it looks. The mode `'fly'` is the free camera of an editor, which climbs with Q and E, and `'firstPerson'` walks over the ground at the height of the camera, where only the look turns up and down. With `rotateWithoutButton`, the mouse turns the look without a button, as an app that holds the pointer needs. The mode `'free'` has six degrees of freedom, as a spacecraft or a drone does: the camera turns and climbs along its own axes, rolls with Z and C or the shoulder buttons at `rollSpeed`, and never stops at straight up. The zoom changes the `speed`, so the wheel tunes how fast the camera flies. The control moves the camera alone and knows nothing of walls or the ground, so a game moves its character with its physics and sets the `position` of the control to the head of the character, with a `speed` of `0` so the control itself walks nowhere, or follows the character with a follow control. The `position` belongs to the control, so a shake or a transition that moves the camera after it never moves the control.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 5, 10)})
local editor = graphics3d.newFlyControl(camera, {speed = 8, fastFactor = 4})
```

The head of a person who walks rises and falls with each step. The options `bobHeight` and `bobSway` give the first person that motion, in meters up and down and to each side, and `stepLength` is the ground that one step covers. The bob follows the distance that the control moved, so it keeps the pace of the character, stops where the walk stops and is off by default. Some people feel sick from it, so it stays still while the system asks for reduced motion, which an app also asks for with `reducedMotion` in the input of the frame.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local eyes = graphics3d.newFlyControl(camera, {mode = 'firstPerson', speed = 0, rotateWithoutButton = true, bobHeight = 0.03, bobSway = 0.015})

local function followHero(dt)
    eyes.position = hero.position + m.vec3(0, 1.65, 0)
    eyes:update(dt)
end
```

### Follow

The function `graphics3d.newFollowControl` follows a target from behind on a spring arm, as the camera of a third-person game does. The arm turns around a `pivot` above the target, such as the head of a character, the pivot eases after the target, and the zoom changes the length of the arm. The option `follow` names an object with a `worldPosition`, such as the node of the player, which the control reads at each update. A wall between the character and the camera would hide the character, so the control hands its `probe`, a function of the app, the ray along the arm, and the function answers where something hits it, such as through a ray cast of the physics. The arm then shortens at once to stay `margin` meters in front of the hit and grows back over `armSmoothing` seconds, so a pillar that passes never makes the camera jump in and out. The property `armLength` reads the length that the arm reached.

```lua
local graphics3d = require('haylen.graphics3d')

local chase = graphics3d.newFollowControl(camera, {follow = hero, distance = 4, probe = function(ray)
    local hit = physicsWorld:raycast(ray)
    return hit and hit.distance
end})
```

### Rail

The function `graphics3d.newRailControl` moves the camera along a [`Spline3D`](../lua-api/math.md#spline3d), as the dolly of a film or the camera of a ride does. With a target, the camera stays at the point of the rail closest to the target and looks at it, such as a camera on a track beside a runner, and once the target leaves, it goes on from there. Without one, the keys and the sticks drive the camera along the rail, it looks along the rail, and `distance` places it a number of meters along it. A closed rail wraps around, and an open rail stops at its ends.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local ride = graphics3d.newRailControl(camera, m.spline3d({{0, 2, 0}, {10, 4, -10}, {20, 2, 0}, {10, 1, 10}}, {closed = true}), {speed = 6})
```

### Controls of plugins

A plugin adds a kind of control under a name that starts with its id, such as the dolly of a film set, through the registry `haylen.graphics3d.CameraControls3D` of the [plugin contract](../core/plugins.md). The function `graphics3d.newCameraControl(name, camera, options)` makes one, and it then moves its camera at each `control:update(dt)` as the controls of the engine do, with the same input. The options that say how to read the devices, `target` and `follow` belong to every kind, and the kind reads the others as its own settings. A control leaves its camera where it is once its plugin removes the kind.

```lua
local graphics3d = require('haylen.graphics3d')

local dolly = graphics3d.newCameraControl('film-set.Dolly', camera, {follow = actor, height = 1.2})

local function update(dt)
    dolly:update(dt)
end
```

In C++, the plugin derives `graphics3d::CameraControl3DProvider`, makes a control for each camera in `create` and answers where the camera goes in `update`:

```cpp
#include <cstdint>
#include <map>
#include <string_view>

#include "haylen/3d/graphics/CameraControl3DProvider.hpp"
#include "haylen/3d/graphics/CameraControls3DClient.hpp"

class Dolly final : public haylen::graphics3d::CameraControl3DProvider {
  public:
    using Client = haylen::graphics3d::CameraControl3DClient;

    std::uint64_t create(const Client::Pose& pose, const Client::Options&) override {
        heights[++last] = pose.position.y;
        return last;
    }

    void attach(std::uint64_t control, const Client::Pose& pose) override {
        heights[control] = pose.position.y;
    }

    void shiftOrigin(std::uint64_t control, haylen::math::DVec3 offset) override {
        heights[control] -= static_cast<float>(offset.y);
    }

    Client::Pose update(std::uint64_t control, const Client::Pose& pose, const Client::Input& input, float deltaTime) override {
        Client::Pose moved = pose;
        moved.position = pose.position + pose.rotation.rotate({input.move.x * 2.0F * deltaTime, 0.0F, input.move.z * 2.0F * deltaTime});
        moved.position.y = heights[control];
        return moved;
    }

    void destroy(std::uint64_t control) noexcept override {
        heights.erase(control);
    }

  private:
    std::map<std::uint64_t, float> heights;
    std::uint64_t last = 0;
};
```

The plugin adds it in its `start` with `engine.getClient<haylen::graphics3d::CameraControls3DClient>().add("film-set.Dolly", dolly.getClient(), owner)`.

### Shake

A [`CameraShake3D`](../lua-api/graphics3d.md#camerashake3d) shakes the camera by its trauma, a number from 0 to 1. Each hit adds to it with `shake:addTrauma`, and it fades by `decay` each second. The shake turns and moves the camera by smooth noise whose strength is the square of the trauma, so a small hit nudges the view, many hits in a row shake it hard, and the motion reads as a camera that shakes rather than as noise. Call `shake:apply(camera, dt)` once a frame after the control placed the camera. The camera holds still while the person asked the system for less motion, and the trauma fades all the same, as the [accessibility guide](accessibility.md#less-motion) explains.

### Transitions

A [`CameraTransition3D`](../lua-api/graphics3d.md#cameratransition3d) glides from one control to another. Make it from the camera just before the switch, so it keeps where the camera was, then switch the control. Each frame after the new control placed the camera, `transition:apply(camera, dt)` blends the position and the turn from where the camera was into where the control puts it, over the `duration` and the `easing`, until `finished` is `true`.

The lens glides too: the `fieldOfView`, the `orthographicSize`, the `exposure` and the [physical camera](#physical-cameras). Controls leave most of the lens alone, so set it once at the switch, and the transition goes there. A value that you change while the camera glides becomes the new goal. Between a physical camera and a plain one, the transition gives the plain one the lens and the settings that show the same view, so nothing jumps at either end.

Two things change at once instead of gliding. The camera takes its `projection` and its `fovAxis` as they are, and between two different ones it also takes its `fieldOfView`, its `orthographicSize` and its focal length and sensor in the first frame, since a perspective and an orthographic view have no view between them. The position, the turn and the exposure still glide. A lens also never passes its goal, so an easing such as `backOut` swings only the position and the turn past it.

```lua
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local shake = graphics3d.newCameraShake()
local control = editor
local glide

local function inspect(point)
    glide = graphics3d.newCameraTransition(camera, {duration = 0.8, easing = 'cubicInOut'})
    camera:lookAt(point)
    control = graphics3d.newOrbitControl(camera, {target = point})
end

scene.push({
    update = function(self, dt)
        control:update(dt)
        if glide and not glide.finished then
            glide:apply(camera, dt)
        end
        shake:apply(camera, dt)
    end,
})
```

## Cameras on nodes

A camera that rides on something, such as the cockpit of a ship, a security camera on a turning mast or the cameras that a glTF file places, lives on a node through the `camera3d` component. The component keeps a camera whose position and rotation come from the world transform of its node, and `graphics3d.camera(component, into)` reads it at the moment the app draws, so the view follows the node however its parents move. Its projection, field of view and planes are properties that tweens and saves reach, and `graphics3d.setCamera` gives it the rest, such as its effects or its exposure. A new component starts from the camera of the `graphics3d` section of `haylen.json`, and the cameras of a model keep that camera with the projection of the file.

```lua
local tree = nodes3d.tree(scene.world(self))
local mast = tree:add({name = 'mast', position = m.vec3(0, 4, 0)})
local head = mast:add({name = 'head', rotation = m.fromAxisAngle(m.vec3(1, 0, 0), -0.4)})
local lens = head:addComponent('camera3d', {fieldOfView = 0.6})
local camera = graphics3d.newCamera()
local yaw = 0

function MyScene:update(dt)
    yaw = yaw + dt * 0.3
    mast.rotation = m.fromAxisAngle(m.up(), yaw)
end

function MyScene:render()
    graphics3d.render(graphics3d.renderWorld(scene.world(self)), graphics3d.camera(lens, camera))
end
```

In C++, `Graphics3DPlugin::getCameraType` names the component type, `Graphics3DPlugin::getCamera` reads the camera of a component at its node and `Graphics3DPlugin::setCamera` gives a component its camera.

## From C++

The same camera is `haylen::graphics3d::Camera3D` in `haylen/3d/graphics/Camera3D.hpp`. Its settings are public fields, and the methods that use them throw `std::invalid_argument` with a sentence for a value they cannot use. The struct `DepthConvention3D` of `haylen/3d/graphics/DepthConvention3D.hpp` gives the range and direction of depth of a GPU device from its capabilities. The controls derive from `haylen::graphics3d::CameraControl3D`, whose `readInput` gathers the input of a frame from the devices and whose `update` moves a camera, so an app writes a control of its own the same way, while the ones of plugins come from `Graphics3DPlugin::createCameraControl` as a `PluginCameraControl3D`: `OrbitControl3D`, `FlyControl3D`, `FollowControl3D` and `RailControl3D` take a struct of options, and `CameraShake3D` and `CameraTransition3D` apply to a camera after its control.

```cpp
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Mat4.hpp"

class Showroom final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
        camera.position = {0.0F, 2.0F, 6.0F};
        camera.lookAt({0.0F, 1.0F, 0.0F});

        const auto convention = haylen::graphics3d::DepthConvention3D::of(engine.getGraphics().getGpu().getCapabilities());
        projection = camera.getProjectionMatrix({1920.0F, 1080.0F}, convention.depthRange, convention.reversedDepth);
    }

  private:
    haylen::graphics3d::Camera3D camera;
    haylen::math::Mat4 projection;
};
```
