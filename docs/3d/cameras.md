# 🎥 3D cameras

This guide explains the cameras of 3D: where a camera stands and looks, the three projections, how a view keeps its shape when the window changes, physical cameras with their lens and exposure, the part of the destination a view covers, what a view clears, first-person views, oblique planes, jitter, and how points of the world and of the screen turn into each other. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#camera3d) lists every property and method.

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
| `orthographic` | Things keep their size at every distance, as in technical drawings, strategy games and isometric views. | `orthographicSize`, the meters the view spans. |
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

The field of view of a perspective is `2 * atan(side / (2 * focalLength))`, where the side of the sensor follows `fovAxis`. The defaults give the exposure value of about 14.6 of a scene under the sun, so a scene lit by lights in physical units looks right with them. Without a physical camera, the camera uses `exposure`, a plain factor that is `1` by default. The method `appliedExposure` gives the exposure that applies. After the exposure, the `toneMapping` of the camera, AgX by default, takes the light to the colors of the screen, as the [rendering guide](rendering.md#tone-mapping) explains.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4)})
camera.physical = {focalLength = 85, aperture = 2.8, shutterTime = 1 / 60, iso = 400}
print(camera:verticalFieldOfView(16 / 9), camera:appliedExposure())
```

## The part of the destination a view covers

The `viewport` is the part of the destination that the view covers, from `(0, 0)` at the top-left to `(1, 1)` at the bottom-right. Two cameras with the left and the right halves draw a split screen, and a small viewport in a corner draws a rear-view mirror. The `scissor` is the part outside which the view draws nothing, the viewport when it has none.

A viewport may reach past the edges of the destination, such as a pane of the UI that scrolls half off the screen or a pane that a GUI laid out in the frame before the window turned. The view keeps the projection of its whole viewport, so what it shows does not squeeze or move, and it draws only the part that lies inside the destination and the scissor, the way a graphics API clips a viewport. A view whose viewport and scissor lie wholly outside the destination draws nothing and costs nothing. A scissor may reach past the edges as well, and the destination cuts it.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local viewport = require('haylen.viewport')

local world = graphics3d.newRenderWorld()
local camera = graphics3d.newCamera({position = m.vec3(0, 1, 5)})

-- The pane starts a quarter of its width left of the screen, and the view draws its right three quarters.
local visible = viewport.visibleRect()
local pane = {x = visible.x - 200, y = visible.y, width = 800, height = visible.height}
camera.viewport = {x = (pane.x - visible.x) / visible.width, y = 0, width = pane.width / visible.width, height = 1}
graphics3d.render(world, camera)
```

The `layers` of a camera are bits, and the camera draws only what shares a bit with them, such as a camera of a minimap that skips the effects of the player.

## What a view clears

The property `clear` says what the view holds before it draws:

| Value | Meaning |
| --- | --- |
| `color` | Clears to `clearColor` and to the farthest depth. The default. |
| `image` | Clears like `color` and then shows the image of `background` where no opaque or masked surface lies, behind the blended surfaces. |
| `depth` | Keeps the colors that the destination holds and clears only the depth, so the view draws over what lies under it, such as a weapon over the world. |
| `none` | Keeps the colors and the depth that the view drew last. |

### Background images

A background image is a flat picture behind the world, such as a painted backdrop, a photo under a product or a frame of a video. The `background` of the camera holds the `image`, how it fits the view and its `intensity`. The fit `stretch` fills the view and loses the aspect of the image, `cover`, the default, keeps the aspect and fills the view, cutting the edges of the image that do not fit, and `contain` keeps the aspect and shows the whole image, with the clear color in the bars beside or above it. The image is light, like the color of an unlit surface: its colors times the intensity, which the exposure and the tone mapping of the view then take. A camera with a physical exposure, which darkens light by a lot, raises the intensity to keep the image bright.

```lua
local graphics3d = require('haylen.graphics3d')
local assets = require('haylen.assets')

local camera = graphics3d.newCamera({clear = 'image', clearColor = {r = 0, g = 0, b = 0, a = 1}})
camera.background = {image = assets.load('images/sunset.png'), fit = 'contain'}
```

The image draws in the sky queue of the view, after the opaque and masked surfaces and before the blended ones, at the farthest depth, so it costs only the pixels that no surface covers.

## First-person views

The hands and the tools of a first-person view, a view model, stay in front of the camera and keep their shape however close the camera comes to a wall. A second camera draws them: it stands where the first camera stands, sees only their layer through its `layers`, takes a field of view and near and far planes of its own, and clears only the depth with `clear = 'depth'`. Its view draws after the view of the world, with a higher `order`, so the tool covers the world but never meets its depth and never sinks into a wall, while the field of view of the world camera can change, such as when it zooms, without stretching the tool. Both cameras draw the same world, so the tool takes the lights of the world. A tool that should cast no shadow on the world takes `castsShadows = false`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local tool = world:add({mesh = blade, materials = {steel}, layers = 2, castsShadows = false})
local eye = graphics3d.newCamera({position = m.vec3(0, 1.6, 2), fieldOfView = 1.2, layers = 1})
local held = graphics3d.newCamera({fieldOfView = 0.8, nearPlane = 0.05, farPlane = 5, clear = 'depth', layers = 2})

function scene:render()
    held.position, held.rotation = eye.position, eye.rotation
    tool.transform = eye.worldMatrix * m.compose({0.22, -0.18, -0.45})
    graphics3d.render(world, eye)
    graphics3d.render(world, held, {order = 1})
end
```

## Depth

The renderer gives depth the most precision that each graphics API allows. Where clip space runs from 0 to 1, as on Metal, Direct3D, Vulkan and WebGPU, and on OpenGL, OpenGL ES and WebGL2 with clip control, depth is reversed in a buffer of floats: the near plane is at 1 and the far plane at 0, which keeps far surfaces apart. Where clip space runs from -1 to 1, depth runs from the near plane at -1 to the far plane at 1, since a reversed range gains nothing there. The [depth section of the coordinates guide](coordinates.md#depth) explains why. The method `projectionMatrix(width, height)` gives the projection of a view of that many pixels with the depth of the GPU device that draws the app.

A view that spans a huge range of distances, such as a planet seen from orbit with the cockpit a meter in front of the camera, loses the precision of far surfaces where clip space runs from -1 to 1, as on WebGL2 and on OpenGL ES without clip control. A camera with `logarithmicDepth` set to `true` spreads its depth by the logarithm of the distance, from the near plane to the far plane, so surfaces stay apart by the same share of their distance at every distance: two walls half a meter apart five kilometers away keep their order with a near plane of one centimeter. The view ends at `farPlane` as any view does, so the camera needs a finite far plane past its near plane, and it takes no `obliquePlane`, whose depth logarithmic depth replaces. Every surface of the view writes its own depth, from the distance that the `w` of clip space at each of its pixels gives, which grows with the distance. Every program that draws the surface rasterizes that position alike, while a value that the vertex stage hands the fragment stage may reach two programs with other roundings, so the depth prepass and the surfaces that draw their depth first match their own depth exactly. Writing the depth turns off the early depth test of the GPU, so the option costs more on a phone, and the reversed depth in floats of the other graphics APIs keeps far surfaces apart without it. An `orthographic` camera keeps the depth of its projection with `logarithmicDepth`, since that depth already runs evenly from the near plane to the far plane, so its surfaces write no depth of their own and its planes take any values.

```lua
local graphics3d = require('haylen.graphics3d')

local orbit = graphics3d.newCamera({nearPlane = 0.05, farPlane = 2e7, logarithmicDepth = true})
```

## Oblique planes

An `obliquePlane` replaces the near plane with a plane of the world, so nothing between the camera and the plane draws. A mirror or a water surface draws its reflection through a camera behind the plane, and the plane keeps whatever lies between that camera and the surface out of the reflection. The plane faces away from the camera, which lies behind it.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local reflection = graphics3d.newCamera({position = m.vec3(0, -2, 6), target = m.vec3(0, 0, 0)})
reflection.obliquePlane = m.plane(m.vec3(0, 1, 0), 0)
```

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

The columns and rows are those of the display, in the turn the person sees it, so the pixels of the window must be the pixels of the display: a window whose `maxPixelDensity` caps its pixels below those of the display stretches the lines across each other. A display or a pair of glasses that takes the eyes the other way around takes `swapEyes = true`, which gives the right eye the left half, the upper half, the red or the first line.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {eyeSeparation = 0.064, convergence = 3, layout = 'interlacedLines'}})
local left = camera:eyeViewMatrix('left')
local right = camera:eyeProjectionMatrix('right', 960, 1080)

function scene:render()
    graphics3d.render(world, camera)
end
```

## Samples

The `samples` of a camera, 1, 2, 4 or 8, are the samples of each pixel of its views, which smooth the edges of surfaces, and a camera without them takes the count the renderer picks for the device. The [rendering guide](rendering.md#smooth-edges) explains how they resolve.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), samples = 8})
camera.samples = nil
```

## Effects

The `effects` of a camera name the effects of the screen that its views run on their surfaces before they light themselves, in order, such as `ambientOcclusion`, `contactShadows`, `screenReflections` and `screenGlobalIllumination`, which the [rendering guide](rendering.md#effects-of-the-screen) explains. A camera with effects cannot take an `obliquePlane`, whose plane bends the depth that the effects read distances from.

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

## From C++

The same camera is `haylen::graphics3d::Camera3D` in `haylen/3d/graphics/Camera3D.hpp`. Its settings are public fields, and the methods that use them throw `std::invalid_argument` with a sentence for a value they cannot use. The struct `DepthConvention3D` of `haylen/3d/graphics/DepthConvention3D.hpp` gives the range and direction of depth of a GPU device from its capabilities.

```cpp
#include <any>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Mat4.hpp"

class Showroom final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine& engine, const std::any&) override {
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
