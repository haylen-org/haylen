# 📖 `haylen.graphics3d`

The module `haylen.graphics3d` holds the cameras of 3D, in meters and radians. The [cameras guide](../3d/cameras.md) explains projections, views that keep their shape, physical cameras, depth and how points of the world and of the screen turn into each other.

```lua
local graphics3d = require('haylen.graphics3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`graphics3d.newCamera(options)`](#graphics3dnewcameraoptions) | A new camera | [Camera3D](#camera3d) |

## Camera3D

A point of view in the world, which looks along its negative `z` axis with `y` up. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | `Vec3` | `(0, 0, 0)` | Where the camera stands, in meters. |
| `rotation` | `Quat` | identity | How the camera turns. |
| `projection` | string | `'perspective'` | `'perspective'`, `'orthographic'` or `'frustum'`. |
| `fieldOfView` | number | `math.pi / 3` | The angle a perspective spans along `fovAxis`, in radians, above 0 and below pi. |
| `fovAxis` | string | `'vertical'` | `'vertical'` or `'horizontal'`, the axis that keeps the field of view, the orthographic size and the sensor while the aspect changes. |
| `orthographicSize` | number | `10` | The meters an orthographic view spans along `fovAxis`, above 0. |
| `edges` | table | `left` and `bottom` of `-math.pi / 4`, `right` and `top` of `math.pi / 4` | The angles `left`, `right`, `bottom` and `top` of a frustum, from the direction the camera looks along. A table that leaves an edge out keeps its angle. |
| `nearPlane` | number | `0.1` | The distance in meters of the nearest things the camera draws. |
| `farPlane` | number | `1000` | The distance in meters of the farthest things the camera draws, which a perspective takes as `math.huge`. |
| `physical` | table or `nil` | `nil` | A physical camera with `focalLength`, `sensor`, `aperture`, `shutterTime` and `iso`, whose defaults and meaning the [guide](../3d/cameras.md#physical-cameras) lists, and which gives the field of view and the exposure. `nil` takes `fieldOfView` and `exposure` back. |
| `exposure` | number | `1` | The factor that light takes on its way to the screen without a physical camera, above 0. |
| `obliquePlane` | `Plane` or `nil` | `nil` | A plane of the world that replaces the near plane, which faces away from the camera. |
| `viewport` | `Rect` | `{x = 0, y = 0, width = 1, height = 1}` | The part of the destination the view covers, from 0 to 1 on each axis. |
| `scissor` | `Rect` or `nil` | `nil` | The part of the destination outside which the view draws nothing, the viewport when `nil`. |
| `layers` | integer | `0xFFFFFFFF` | The layers the camera sees, as bits. |
| `clear` | string | `'color'` | `'color'`, `'depth'` or `'none'`, what the view holds before it draws. |
| `clearColor` | `Color` | black | The color that `'color'` clears to. |
| `jitter` | `Vec2` | `(0, 0)` | The offset of the view in pixels, right and down. |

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
- `The viewport and the scissor of a camera must be parts of its destination, from 0 to 1 on each axis, with a width and a height above 0.`
- `The focal length, the sensor, the aperture, the shutter time and the ISO of a physical camera must be finite numbers above 0.`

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

