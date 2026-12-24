# 📱 Augmented reality

This page covers augmented reality on a phone or a tablet: a session of the mode `immersiveAr` that shows what the app draws over the world that the camera of the device sees, the hit tests that find the surfaces of the room, the light that the runtime estimates, the depth of the room and how a runtime of a plugin publishes them.

## Sessions of augmented reality

A phone reaches augmented reality through a runtime of XR that a plugin adds, such as one over ARKit on iOS and iPadOS or over ARCore on Android, and a browser through the runtime `webXr`. The plugin owns the permission of the camera and asks for it before its runtime opens a session, so the app asks for the mode as it asks for any other, and the runtime answers `denied` when the person refuses the camera. The [XR guide](xr.md) explains how the engine asks the runtimes in order.

```lua
local xr = require('haylen.xr')
local async = require('async')

function Scene:startAr()
    async.spawn(function()
        self.session = xr.requestSessionAsync({mode = 'immersiveAr', space = 'local', owner = self}):await()
    end)
end
```

The views of the session follow the camera of the device, so the app draws its world through them with [`graphics3d.renderSession`](../lua-api/graphics3d.md#graphics3drendersessionworld-session-camera-options), as for a headset. The runtime tracks the planes, the anchors and the other parts of the world that the [guide of the input of XR](input.md#hands-planes-meshes-and-anchors) describes.

## The camera behind the world

A runtime of a phone publishes the image of its camera for each view, which `session.cameras` lists with the view it belongs to and an [`ExternalTexture`](../lua-api/graphics.md#externaltexture) that shows the newest image. The function `graphics3d.renderSession` shows that image behind the world in every view that has one, in place of what the camera clears to, so the surfaces of the app stand in front of the room. The image fills the view through the terms of its texture coordinates that the runtime gives, which turn and crop it to the screen, through the `transform` of the [background of the camera](../3d/cameras.md#background-images). It shows as the camera of the device took it whatever the exposure of the camera, since its light is its colors over that exposure, so the app sets the exposure for the light of the room that the runtime estimates, as the section on the light explains. The tone mapping of the camera takes it as it takes every background, so a camera of augmented reality keeps a tone mapping that leaves the colors of the image as they are.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({exposure = math.pi / 500, post = {toneMapping = 'none'}})

function Scene:render()
    if self.session and self.session.shown then
        graphics3d.renderSession(self.world, self.session, camera)
    end
end
```

The option `cameraImage = false` of `graphics3d.renderSession` leaves the views as the camera clears them, for an app that draws the image of the camera itself, such as through a material of its own.

## Hit tests

A hit test is a ray that the runtime casts into the world in every frame. The method `session:addHitTest` adds one and returns an `XrHitTest`, whose `hits` hold the places where the ray meets the planes, the feature points, the meshes and the depth that the runtime tracks, nearest first, each with its position, its orientation, whose `y` axis is the normal of the surface, its distance and the plane it met. A hit test without options looks ahead from the head, as from the middle of the screen, which is where an app shows where a model would land.

```lua
local m = require('haylen.math')

function Scene:enter()
    self.aim = self.session:addHitTest({owner = self})
end

function Scene:update()
    local hit = self.aim.hits[1]
    self.reticle.visible = hit ~= nil
    if hit then
        self.reticle.position = hit.position
        self.reticle.rotation = hit.orientation
    end
end

function Scene:place()
    local hit = self.aim.hits[1]
    if hit then
        self.chair = self.session:addAnchor({position = hit.position, orientation = hit.orientation, owner = self})
    end
end
```

A ray from a point of the screen that the person touches starts at the head and passes through that point, so the app turns the point into a direction through the field of view of the view, as a ray of a camera does. A hit test ends when the app removes it, when its owner ends or when its session ends, and a session holds at most 64 at once. The runtimes that see no world, `inline`, `simulator`, `openXr` and `compositorServices`, refuse hit tests.

## The light around the person

A runtime of a phone estimates the light of the room, which `session.light` holds: the illuminance in lux and the color of the light from every side, its nine spherical harmonics where the runtime gives them, and the intensity, the color and the direction of the strongest light. The function `graphics3d.renderSession` lights the surfaces of the views with the ambient light of the room by itself: the views take an environment that keeps the sky of the environment of the camera or the world for the reflections and the background, or a dark sky without reflections where neither has one, and whose ambient light is the [`'harmonics'`](../3d/environment.md#ambient-light) of the estimate, turned from the space of the session into the world by the turn of the camera around the up axis, or one color of the illuminance of the estimate where the runtime gives no harmonics. A change of the estimate works out the harmonics again without a bake of the sky, and the option `lightEstimate = false` keeps the ambient light of the environment. The strongest light is the app's to follow, such as through a directional light. The exposure of the camera takes the light of the room to the screen: an exposure of pi over the illuminance that the camera of the runtime shows as white, such as `math.pi / 500` for a room of 500 lux, shows a white surface of the app as white where the room is as bright as that.

```lua
function Scene:update()
    local light = self.session.light
    if light and light.mainIntensity > 0 then
        self.sun.direction = light.mainDirection
        self.sun.color = light.mainColor
    end
end
```

## The depth of the room

A runtime of a phone that measures distances, through a depth sensor or through the motion of its camera, publishes the depth of the room for each view, which `session.depths` lists with its size and a revision that grows with every image. The method `session:depthAt(x, y)` reads the distance in meters along the axis of the view at a point of its viewport, from 0 at its top left to 1 at its bottom right, and answers 0 where the camera measured nothing.

```lua
local meters = self.session:depthAt(0.5, 0.5)
if meters and meters > 0 then
    self.label.text = string.format('%.2f m', meters)
end
```

The views that `graphics3d.renderSession` draws hide the world behind the room by this depth: each eye takes the depth of its view as the `depth` of the background of its camera, which the view writes into its depth before its surfaces, so a virtual chair behind a real table hides behind the table. The depth reaches the GPU once for each new image. The option `depthOcclusion = false` draws the world over the room instead.

```lua
graphics3d.renderSession(self.world, self.session, self.camera, {depthOcclusion = false})
```

## A runtime of a plugin

A plugin brings augmented reality to a platform with a runtime of XR, as the [guide of XR in plugins](plugins.md#runtimes-of-plugins) explains, which publishes what the system of the platform sees through the `xr::TrackingClient` of its session in every frame:

- `setCamera` hands the image of the camera of a view as a `gpu::PlatformFrame` of a buffer of the GPU with its time, such as a `CVPixelBuffer` or an `AHardwareBuffer`, which the GPU converts into the image of the camera without a copy of its pixels on the CPU where the graphics API imports its kind and format, and calls back once the GPU read it, while `setCameraPixels` hands its pixels in RGBA or BGRA, which the engine copies. Each takes the terms `u` and `v` that give the texture coordinates of the image at a point of the viewport of the view, and `removeCamera` takes the image away.
- `setLight` hands the estimate of the light with its harmonics, and `removeLight` takes it away.
- `setDepth` hands the depth of a view in millimeters of 16 bits or meters of 32 bits, with the terms of its texture coordinates, and `removeDepth` takes it away.
- `setHits` hands the hits of a hit test that the engine asked the session for through `addHitTest`, by the number that the session gave it, and the engine names the plane of a hit by the number of the plane that the runtime published.
- `setBody` hands the 22 joints of the body of the person whom the camera sees, each with its turn from the pose of a T, and `removeBody` tells that the runtime lost it.
- `setFace` hands the place of the head and the weights of the 52 expressions, and `removeFace` tells that the runtime lost it.

```cpp
void PhoneSession::publish(const haylen::xr::TrackingClient& tracking, const Frame& frame) {
    tracking.setCameraPixels({.view = 0, .u = frame.across, .v = frame.down}, {.pixels = frame.pixels, .width = frame.width, .height = frame.height, .stride = frame.stride, .timestamp = frame.time});
    tracking.setLight({.ambientIntensity = frame.lux, .ambientColor = frame.color, .mainIntensity = frame.sunLux, .mainColor = frame.sunColor, .mainDirection = frame.sunDirection}, frame.harmonics);
    for (const Ray& ray : rays) {
        tracking.setHits(ray.test, ray.hits);
    }
}
```

On iPhones and iPads such a plugin runs ARKit, whose data fits the contract in a few steps:

- The body comes from an `ARBodyTrackingConfiguration`. Its `ARBodyAnchor` places the hips, and its `ARSkeleton3D` gives the transform of each joint in the space of the hips. The turn of a joint for `setBody` is its turn in the space of the session times the inverse of its turn in `ARSkeletonDefinition.neutralBodySkeleton3D`, which stands in the pose of a T, corrected by half a turn around the up axis where that skeleton looks along positive z.
- The face comes from an `ARFaceTrackingConfiguration`. The `blendShapes` of its `ARFaceAnchor` carry the names of the 52 expressions, whose left and right are those of the person too, and the transform of the anchor is the place of the head, turned by half a turn around the up axis, since the face of ARKit looks along positive z.

A runtime answers `addHitTest` with a number of its own and casts the ray of the request in every later frame, and answers `unsupported` where its system finds no surfaces. Every function of a frame runs on the frame thread, and the engine checks each value, so a size, a stride or a unit that does not fit raises `invalid` with its sentence.
