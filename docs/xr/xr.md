# 🥽 XR

This guide explains how XR works in Haylen: the runtimes that run sessions, the modes and spaces of a session, the states it goes through, the frame that a runtime predicts for each frame of the app, how the 3D renderer draws the views of a session into the images of its runtime, the hands, planes, meshes and anchors that a session tracks, how the device mixes the views with the world, how a rig moves the person through the world in comfort and where the play area ends, the runtime `inline` that every window has, the runtime `webXr` of the web, and how a plugin adds a runtime of its own or extends the runtimes with an extension. The [`haylen.xr` reference](../lua-api/xr.md) lists every function and option.

## Runtimes

A runtime of XR is the part that talks to the system of a device: WebXR in a browser, the system of a headset or the AR of a phone. The engine keeps every runtime in the registry `haylen.xr.Runtimes` of the plugin contract, which the built-in plugin `haylen.xr` provides. The engine adds the runtime `inline` first, the runtime `simulator` in development runs after it, the runtime of the platform after them, such as `webXr` on the web, [`openXr`](openxr.md) on Windows, Linux and Android or [`compositorServices`](visionos.md) on visionOS, which the platform hands the engine through the service `haylen.xr.SystemRuntime`, and a plugin adds its own runtime with `add` under an owner, so it leaves when the plugin ends.

When the app asks about a mode, the engine asks the runtimes one after another, from the one added last to the first. The first runtime that grants the mode, or that grants it once the person agrees, answers. So a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine. When no runtime grants the mode, the answer is `denied` if a runtime refused it to the app and `unsupported` otherwise, with the sentence of every runtime that says why.

```lua
local async = require('async')
local xr = require('haylen.xr')

async.spawn(function()
    local support = xr.sessionSupportAsync('immersiveVr'):await()
    if support.state == 'unsupported' then
        print('This device shows no headset.', support.message)
    end
end)
```

## The window and the panel

An app keeps its window on every platform, and an immersive session shows next to it. On visionOS the window stays where the person placed it while the immersive space of a session surrounds the person, and plugins show ornaments around the window, as [ornaments](visionos.md#ornaments) describes. On Android XR the app starts as a panel and a session shows through a spatial container next to it, unless the app starts immersive, as [the OpenXR guide](openxr.md#android) describes. On the desktops the window stays on the monitor while the session shows in the headset, and on the web the page stays while the browser shows the session.

## Modes and spaces

A session has one mode for its whole life.

| Mode | What the person sees |
| --- | --- |
| `inline` | The view draws inside the window of the app, like any other view. |
| `immersiveVr` | The views fill a headset and hide the world around the person. |
| `immersiveAr` | The views draw over the world around the person, through the passthrough of a headset or the camera of a phone. |

A space is a frame of reference whose poses are in meters, with `y` up, as every part of 3D in Haylen. The session puts the poses of its views in its own space, which the app names when it asks for the session. An inline session takes `viewer` and an immersive one takes `local` when the app names none.

| Space | Where its origin is |
| --- | --- |
| `viewer` | At the eyes of the person, moving with the head. |
| `local` | Where the person was when the session began, near the head. |
| `localFloor` | Like `local`, on the floor. |
| `stage` | The center of the area that the person set up to walk in, on the floor. |
| `unbounded` | A space that the person walks through without limits, such as a building. |

The method `session:locate(space)` tells where another space is in the space of the session, for the moment that the frame shows.

## States

A session goes through these states, and the bus publishes each change as `xrSessionStateChanged` with the `state` and the `mode`.

| State | Meaning |
| --- | --- |
| `idle` | The runtime opens the session. |
| `ready` | The system made the session. The request answers here. |
| `running` | The runtime paces the frames of the session, and the person does not see them. |
| `visible` | The person sees the frames, without the input, such as under a menu of the system. |
| `focused` | The person sees the frames and the app has the input. |
| `stopping` | The session ends, because the app closed it or the system asked. |
| `lost` | The runtime lost the device, such as a headset that the person unplugged. |
| `ended` | The session ended and let its runtime go. |

A session ends when the app closes it, when its owner ends, when the runtime ends it or when the engine stops. An ended session stays a valid object that reports `ended`, so the app never reads a freed session.

## The frame

A runtime knows when each frame reaches the eyes of the person, and it predicts the pose of the head for that moment. While a session runs, the plugin `haylen.xr` reads the frame of the runtime in the stage `haylen.stage.input`, before the input plugin takes the input of the frame and before the app updates. So the action map reads the controllers of the frame, and the app updates, moves its cameras and draws with the poses of the moment the frame shows, never with the poses of the frame before. The plugin ends the frame in `haylen.stage.endFrame`, and it asks the engine for every frame while a session is open, also in an app whose `window.redraw` is `onChange`.

Each view has a pose, a field of view as four angles in radians from the direction it looks along, a size in pixels and a scale. A headset has a view for each eye, and a phone or a window has one.

The listener of the audio follows the head the same way. A listener that the app places in `update` from the views of the frame, or the `listener3d` component of a node that the app moves there, places every positional voice for the new pose at once, so the mix takes the pose in the frame that shows it and the person hears each sound from where it is in that frame.

```lua
local audio = require('haylen.audio')
local m = require('haylen.math')

local Head = {}

-- Places the listener between the eyes of the views that the runtime predicts for this frame.
function Head.follow(session)
    local views = session.views
    if #views == 0 then
        return
    end

    local position = m.vec3(0, 0, 0)
    for _, view in ipairs(views) do
        position = position + view.position
    end

    local turn = views[1].orientation
    audio.setListener({position = position / #views, forward = turn:rotate(m.forward()), up = turn:rotate(m.up())})
end

return Head
```

```lua
local events = require('haylen.events')

events.on('xrSessionStateChanged', function(changed)
    print('The session of mode ' .. changed.mode .. ' is ' .. changed.state .. '.')
end)
```

## Drawing a session

A runtime shows the frames of a session in images of its own, such as one image of a headset that holds both eyes side by side, an array with a layer for each eye or the window of an inline session. For each view of the frame, the runtime names the image with its graphics API, its color and depth formats, its size, its layer and the viewport of the view in pixels from the top left, through `getTarget` of the session in the plugin contract. The engine reads them with the views in `haylen.stage.input`, only while the person sees the session, and `session.getTargets()` in C++ returns them.

The function `graphics3d.renderSession(world, session, camera, options)` of Lua, `Renderer3D::renderSession` in C++, draws a world through every view of the frame into its image. The camera places the space of the session in the world: each eye looks from the camera moved and turned by the pose of its view, through the four angles of its field of view, and takes the settings, effects and tone mapping of the camera. The eyes that share an image draw as the subcameras of one group camera, which spans every eye and prepares the world once for all of them, as `renderGroup` does, so the shadows, the culling and the sorting of the world happen once for both eyes. A frame that the person does not see draws nothing. The option `mirror` draws the first eye again into the viewport of the camera in the window, such as a desktop that shows what the person in the headset sees, and the option `order` orders the views among the other views of the frame.

```lua
local graphics3d = require('haylen.graphics3d')

function Scene:render()
    if self.session and self.session.shown then
        graphics3d.renderSession(self.world, self.session, self.camera, {mirror = true})
    else
        graphics3d.render(self.world, self.camera)
    end
end
```

The renderer draws into the images of the runtime through render targets over them, which the [RHI guide](../graphics/rhi.md#images-of-other-owners) describes. It keeps each render target while the runtime hands its image out again, as the images of a swapchain come back every few frames, so a session that draws what it drew before makes no new render target, and it lets go of the render targets of an image that no frame named for a few frames, such as those of a session that ended. The renderer hands the session the near and far planes of the camera through `setDepthRange` of the plugin contract in every frame it draws, so a runtime that turns a late frame to the new pose of the head by the depth of the views, such as the compositor of visionOS or a browser with WebGPU, reads that depth right. The camera of a session takes no stereo, since the runtime gives the eyes, and a frame holds at most four views. The renderer refuses the images of a graphics API other than the one that the app draws through with a sentence that names both.

A headset shows a frame at every period of its frame rate, and when the app misses one it shows the frame before again, turned to the new pose of the head. The method `session:stats()` counts those missed periods, and the app keeps its frames on time by drawing fewer pixels: `session:requestViewScale(scale)` asks the runtime for smaller views, which the `scale` of each view tells once the runtime took it, and `session.foveation`, from 0 to 1, lowers the resolution at the edges of the views, which the lenses of the headset blur anyway. A runtime that keeps the size of its views or has no foveation, such as `inline`, raises its sentence.

The eyes draw one after the other into their viewports, through one preparation of the world. The devices of Vulkan, Metal, OpenGL, OpenGL ES and WebGL2 draw both eyes in one draw through the [passes of two views](../graphics/rhi.md#passes-of-two-views), into the two layers of an array, and the runtime `openXr` hands such a device both eyes as the two layers of one image, while the 3D renderer still draws each eye in a pass of its own on every device.

## Composition layers

A composition layer is an image that the app draws once and that shows over the views of a session on a shape of its own: a `quad`, a flat rectangle facing positive z, a `cylinder`, a section of the inside of a cylinder around its y axis, an `equirect`, a section of the inside of a sphere with an equirectangular image, such as a photo or a video of 360 degrees, and a `cube`, the inside of a cube infinitely far around the viewer with an image on each face, such as a sky. A runtime that composes layers samples the image of a layer once on its way to the lenses, instead of drawing it into the views and sampling it again there, so text, menus and video on a layer stay sharper than the same image on a surface of the world. Layers show over the views in the order the app added them, without the depth of the world.

The method `session:addLayer(options)` of Lua, `Session::addLayer` in C++, adds a layer and answers it. Its options name the kind, the layout, the space, the pose and the size of the shape and the pixels of its image, as [the reference](../lua-api/xr.md#sessionaddlayeroptions) lists. A layer in the space of the session stays in the room, and a layer in the space `viewer` follows the head, such as a panel of subtitles. The layout `stereoLeftRight` gives the left eye the left half of the image and the right eye its right half, such as a 3D video side by side. The app draws into `layer.target`, a render target, or into each face of a cube through `layer:faceTarget(face)`, in the render hook of every frame that the person sees, since a runtime may hand out another image of its swapchain in each frame. Moving the layer or changing the size of its shape takes effect in the next frame, while its kind, its layout, its space and the size of its image stay. A layer ends when the app removes it, when its owner ends or when the session ends, and a session holds at most 16 layers.

```lua
local graphics = require('haylen.graphics')
local m = require('haylen.math')

function Scene:enter()
    self.menu = self.session:addLayer({kind = 'quad', position = m.vec3(0, 1.4, -1.2), width = 0.8, height = 0.5, pixelWidth = 1024, pixelHeight = 640, owner = self})
end

function Scene:render()
    local target = self.menu.target
    if target then
        graphics.beginCapture(target)
        self.menuGui:draw()
        graphics.endCapture()
    end
end
```

The runtime `webXr` composes layers where the browser granted the feature `layers`, as the section of that runtime describes. Every other runtime, such as `inline` and a browser without the feature, answers `unsupported` to the layer, and the engine then draws the image of the layer into an image of its own, which `graphics3d.renderSession` lays into the views as an unlit surface of the same shape at the same place, each layer in a view of its own after the world and the layers before it, so the app draws its layers the same way on every runtime and `layer.composed` tells which one it got. The surfaces of a layer infinitely far, a cube and an equirect of a radius of 0, lie around the head halfway to the far plane of the camera, where the eyes see them without parallax. A runtime that composes some kinds and not others draws the layers of the other kinds into the views, under the layers that it composes.

The faces of a cube follow the layout of the cube panoramas of `capturePanorama`, in the order positive x, negative x, positive y, negative y, positive z and negative z, with the rows of each face from the top, as graphics APIs lay out cube textures, so an app fills a sky with six images of a cube or with the faces of a panorama that the renderer captured.

## Sources of input

A source of input is what the person acts with in a session: a controller, a hand that the runtime tracks, the gaze of a headset without controllers, a finger on the screen of a phone or a pinch that the system aims. The session lists the sources of the frame in `session.inputSources`, read with the views in the stage `haylen.stage.input`, each with its number, its hand, the mode of its ray, whether it is a hand that the runtime tracks with no controller in it, the profile of its controller and two locations in the space of the session. The aim is the ray that the source points with, which starts at its position and runs along the negative z axis of its orientation, and the grip is where the hand holds it, which a model of the controller stands at. A source that nobody holds, such as the gaze or a finger on the screen, has no grip. The profile names the kind of controller in the registry of input profiles of XR, such as `oculus-touch-v3`, where the runtime tells it.

| Mode of the ray | Source |
| --- | --- |
| `trackedPointer` | A controller or a tracked hand, which points where the person points it. |
| `gaze` | The head, which points where the person looks. |
| `screen` | A finger on the screen of a phone, whose ray runs from the camera through the place it touches. |
| `transientPointer` | A pointer that exists only while the person acts, such as a pinch that the system aims with the eyes, so the app never learns where the person looks before the pinch. |

The buttons, triggers, sticks and touches of a source reach the action map as an [input device](../input/input.md#devices-of-plugins) of the layout of its hand, `xrLeftHand`, `xrRightHand` or `xrPointer` for a source without a hand, so gameplay binds `<xrRightHand>/trigger` like any other control, in the frame that the runtime reports it. The controls follow the standard mapping of XR controllers on every runtime. The primary action of a source, the select of a pinch, a gaze or a tap, presses its trigger, and a press that starts and ends between two frames still presses it in one frame.

| Control | Kind | Meaning |
| --- | --- | --- |
| `trigger` | `button` | How far the trigger is pressed, from 0 to 1, or the select of a source without buttons. |
| `squeeze` | `button` | How far the grip button is pressed, or the squeeze of a hand. |
| `thumbstick` | `vector2` | The thumbstick, with x to the right and y up. |
| `touchpad` | `vector2` | The place of the thumb on the touchpad, with x to the right and y up. |
| `thumbstickPress`, `touchpadPress` | `button` | The click of the thumbstick and of the touchpad. |
| `primary`, `secondary` | `button` | The two buttons of the face, such as A and B or X and Y. |
| `menu` | `button` | The menu button, which runtimes that keep it for the system never press. |
| `triggerTouch`, `thumbstickTouch`, `touchpadTouch`, `primaryTouch`, `secondaryTouch` | `button` | Whether a finger rests on the control, on controllers that sense it. |

The app runs the motor of a controller through the rumble of its device, with `input.rumbleDevice(source.device, options)`, where a controller has one motor that runs at the stronger of the two strengths. A source without a motor raises the sentence of its runtime. A source leaves the list and its device leaves the input once the person puts the controller down or lifts the finger, and every source leaves while the session does not run.

```lua
local input = require('haylen.input')

function Scene:update(dt)
    for _, source in ipairs(self.session.inputSources) do
        if source.handedness == 'right' and source.grip then
            self.sword.position = source.grip.position
            self.sword.orientation = source.grip.orientation
        end
    end

    if input.controlPressed('<xrRightHand>/trigger') then
        self:swing()
        input.rumbleDevice(self.session.inputSources[1].device, {high = 0.8, seconds = 0.05})
    end
end
```

## Actions of the app

A runtime that keeps bindings of its own, as OpenXR does, reads the actions of the app itself, so the person sees them by name in the screens of the runtime and can move each one to another button. When a session opens, the engine hands the runtime every action of the default action map whose bindings to the controls of the hands all sit in its list `bindings`, carry no dead zone, scale or inversion and name a control that fits its type: a `thumbstick` or a `touchpad` for a `vector` action, and any other control for a `button` or an `axis` action. The runtime binds each one to the same controls of every controller that has them, and the session reads its state in every frame through a [source of the action](../input/input.md#sources-of-actions) that stands in for the layouts `xrLeftHand` and `xrRightHand`. So a button that the person moved away no longer presses the action, while its other bindings, such as keys, still read, and the sources end when the session stops running.

An action whose bindings to the hands use a direction list, a modifier or a control of another kind keeps reading the controls of the hands as the action map binds them, and so does an action that the app defines once the session started, which the runtime cannot add to the bindings it already took. Define the actions before the session opens, so the runtime shows every one of them.

```lua
local input = require('haylen.input')

input.defineAction({name = 'grab', type = 'button', bindings = {'<xrLeftHand>/squeeze', '<xrRightHand>/squeeze', 'key:g'}})
input.defineAction({name = 'move', type = 'vector', bindings = {'<xrLeftHand>/thumbstick', 'stick:left'}})
```

## Controllers and rays

The function `graphics3d.newXrControllers(world, options)` of Lua, `graphics3d::XrControllers3D` in C++, shows the sources of input of a session in a render world and casts their rays, so an app points at what it shows without drawing a controller of its own. A controller that a hand holds shows the model that the runtime draws for it where the runtime has one, and otherwise a model of a controller made for Haylen at its grip. The model of the runtime is the one that the person knows from the system, a file of glTF that loads on the task pool, whose trigger, buttons and stick the runtime moves and hides in every frame. OpenXR gives it through `XR_EXT_render_model` and `XR_EXT_interaction_render_model`, while WebXR, visionOS and the runtimes `simulator` and `inline` have none, and a file that does not load leaves the model of Haylen with a warning in the log. An app that draws its controllers itself asks for the same models with `session:requestModels(extensions)` and reads them in `session.models` and `session:readModelData(id)`, `xr::Session::requestModels`, `getModels` and `readModelData` in C++. In the model of Haylen the trigger turns, the squeeze moves in, the thumbstick tilts and the buttons sink as the person presses them, and each control that a finger presses or touches lights up. A tracked hand, whose `hand` is `true`, shows no controller. The ray of every source starts at its aim and meets the first pickable mesh of the world within its length, and a beam shows it up to that mesh with a dot where it meets it, while the gaze and a finger on a screen show only the dot. Each frame, `controllers:update(session, camera)` places them through the camera that places the space of the session in the world, and `controllers.rays` lists what each ray met, the same hit that `world:raycast` reports, so a press of the trigger picks the mesh under the ray of its hand. Its meshes are not pickable, so no ray meets a controller.

```lua
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')

function Scene:enter()
    self.controllers = graphics3d.newXrControllers(self.world)
end

function Scene:update(dt)
    self.controllers:update(self.session, self.camera)
    for _, ray in ipairs(self.controllers.rays) do
        if ray.hit and input.controlPressed('<xrRightHand>/trigger') then
            self:pick(ray.hit.instance)
        end
    end
end
```

The rays also tell what they do. `controllers:on(event, fn, {owner})` in Lua and `XrControllers3D::onRay` in C++ hear a ray `enter` a pickable mesh, `move` over it, `leave` it, and the trigger or the squeeze of its source `press` and `release`, each with the mesh, the hit with the coordinate of the texture where the ray meets it and the button. A release names the mesh of its press, also once the ray slid off it, so a GUI drawn on a panel of the world takes the coordinate of the texture as the place of its pointer and keeps a press that leaves the panel, as a mouse that drags out of a window does. The listeners run inside the update, after it placed every source.

```lua
local m = require('haylen.math')

self.controllers:on('enter', function(event)
    event.instance.tint = m.color(1, 0.9, 0.6)
end, {owner = self})

self.controllers:on('leave', function(event)
    event.instance.tint = m.color(1, 1, 1)
end, {owner = self})
```

## Hands, planes, meshes and anchors

A session tracks the world around the person through its runtime and through the extensions of XR that plugins add, which the section [extensions](#extensions) explains. All of them publish into the same four lists of the session, so the app reads one hand, one floor or one anchor the same way whoever found it.

- The `hands` are the left hand and then the right hand, each with its 26 joints of the hand skeleton of XR by name, from `palm` and `wrist` to `littleTip`, how far it pinches, from `0` to `1`, and the ray it aims with. A hand that nobody tracks has `tracked` false.
- The `planes` are the flat surfaces of the world, such as the floor, a wall or a table, each with its pose, whose `y` axis is its normal, its alignment, a label such as `floor`, and its outline in the `x` and `z` of its pose.
- The `sceneMeshes` are the meshes of the surfaces of the world, such as a room with its furniture, whose `revision` grows whenever the mesh changes, so the app builds a mesh or a collider of it again only for a new revision.
- The `anchors` are places fixed to the world that the runtime follows as it learns more of the world, so what the app places at one stays where the person saw it.

Each list tells of its changes through the events `xrHandChanged`, `xrPlaneChanged`, `xrSceneMeshChanged` and `xrAnchorChanged`, once a frame before the app updates. The app adds anchors with `session:addAnchor`, which belong to an owner and end with it. A runtime that tracks no anchors, such as `inline`, keeps an anchor of the app where the app put it, so an app places what it shows the same way on every device. The runtime and the extensions publish anchors of their own too, such as the persistent anchors of earlier sessions, whose `persistentId` names them, or an image that the runtime found, whose `label` names it, and only they take those out.

The function `graphics3d.newXrHands(world, options)` of Lua, `graphics3d::XrHands3D` in C++, draws the tracked hands in a render world, with a sphere for each joint and a cylinder for each bone, and the tips of the thumb and the index finger light up as the hand pinches.

```lua
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')

function Scene:enter()
    self.hands = graphics3d.newXrHands(self.world)
    events.on('xrPlaneChanged', function(changed)
        if changed.change == 'added' then
            self:placeTableOn(changed.id)
        end
    end, {owner = self})
end

function Scene:placeTableOn(id)
    for _, plane in ipairs(self.session.planes) do
        if plane.id == id and plane.label == 'floor' then
            self.table = self.session:addAnchor({position = plane.position, owner = self})
        end
    end
end

function Scene:update(dt)
    self.hands:update(self.session, self.camera)
    local pinch = self.session.hands[2].pinch
    self.grabbing = pinch > 0.8
end
```

## Blend modes

A device mixes the views of a session with the world behind them in one of three ways, which `session.blendModes` lists: `opaque` for a headset that shows only the views, `additive` for glasses that add their light to the world, where black shows as the world itself, and `alphaBlend` for a device that shows the world through its cameras where the views are transparent. The app reads `session.blendMode` to choose how it draws, such as a sky in `opaque` and a transparent background otherwise, and sets it where the runtime offers more than one mode. A runtime that keeps its mode raises its sentence for another one, as WebXR does, whose browser picks the mode of the device.

```lua
if session.blendMode == 'opaque' then
    camera.background = sky
else
    camera.clearColor = m.color(0, 0, 0, 0)
end
```

## Comfort and the play area

A rig carries the space of a session through the world of the app, so the person moves through a world larger than the room without walking: `xr.newRig(options)` in Lua and `xr::Rig` in C++. It holds the place of the floor of the space of the session in the world, its turn about the vertical axis and a lift of the height of the eyes. A camera that takes `rig.origin` and `rig.rotation` as its position and rotation draws the session from where the rig stands, and the views, the controllers and the layers follow it, since they all hang from that camera. Every motion of the rig happens around the head of the person, which `session.viewer` reads from the views of the frame, so a turn keeps the head where it is and a teleport puts the feet on the point.

The rig offers the motions that keep a person comfortable, since a world that moves while the body stays still makes many people sick:

- Turning in steps, the default `'snap'`, turns by `snapAngle` each time the stick goes past its threshold, so the person never sees the world turn. A smooth turn, `'smooth'`, turns at `turnSpeed` in proportion to the stick.
- A smooth move goes along the floor where the head looks, at `moveSpeed` for a stick pushed all the way.
- A teleport puts the feet of the person on a point that the app chose and checked, such as the landing of the [arc of a teleport](../3d/navigation.md#teleport-arcs) that the controller aims, which falls onto level ground or a navigation mesh, and turns the head to a yaw when the app names one.
- The vignette darkens the edges of the views while the person turns or moves smoothly, which narrows what the eyes see of the motion. The rig tells its strength in `rig.vignette`, which a camera shows through the vignette of the post effect `lens`, round and over a wide band.
- Recentering puts the person at a point looking along a yaw. A standing person keeps the height that the floor of a session in `localFloor` or `stage` gives, and a seated person, like a session in `local`, which knows no floor, rises to `eyeHeight` through `calibrateHeight`, so a seated person plays a standing game.
- Reduced motion, which the person asks the system for and the rig takes when the app creates it, turns only in steps and darkens the edges at once.

```lua
local m = require('haylen.math')
local input = require('haylen.input')
local xr = require('haylen.xr')

function Scene:enter()
    self.rig = xr.newRig({turning = 'snap', eyeHeight = 1.7})
    self.rig:recenter(self.session, m.vec3(0, 0, 0), 0, 'standing')
end

function Scene:update(dt)
    local dx, dy = input.vector('move')
    self.rig:updateTurn(self.session, input.value('turn'), dt)
    self.rig:move(self.session, m.vec2(dx, -dy), dt)
    self.rig:update(dt)
    self.camera.position, self.camera.rotation = self.rig.origin, self.rig.rotation
    self.camera.post = {effects = {'lens'}, lens = {vignette = self.rig.vignette, vignetteRoundness = 1, vignetteSmoothness = 0.8}}
end
```

A session that asks for the space `stage` knows the bounds of the area that the person set up to walk in, where the runtime has them: `session.bounds` lists the points of their polygon on the floor of that space, and `session:boundsDistance(point)` tells how far a point of the space of the session lies inside them, negative outside, so the app shows the walls of the room before the person reaches them. The bus tells `xrBoundsChanged` with the area in square meters when the runtime reports other bounds, such as once the session runs and after the person set the area up again, and `xrBoundsCrossed` once the session knows on which side of the bounds the head stands and whenever the head crosses them.

```lua
local events = require('haylen.events')

events.on('xrBoundsCrossed', function(crossed)
    self.warning.visible = not crossed.inside
end, {owner = self})
```

## The runtime inline

The runtime `inline` runs in every window on every platform. Its session draws one view that fills the window, with the vertical field of view of 90 degrees and the shape of the window. It tracks nothing, so the viewer stays at the origin and it takes only the spaces `viewer` and `local`. It follows the app: `focused` while the app is active, `visible` while the app shows without the focus and `running` in the background. It offers no frame rates, since the window paces its frames, and it has no immersive modes, which the runtime of a headset, a phone or a browser brings.

## The runtime simulator

A development run, such as `haylen app run`, adds the runtime `simulator`, a headset that the keyboard and the mouse drive inside the window, so an app of XR runs and is debugged without a headset. It runs `immersiveVr` sessions, and since the runtime of the platform comes after it, a headset that the platform reaches still serves first. Shipped apps never have it, and `debug.xrSimulator` of `haylen.json` set to `false` leaves it out of development runs too, such as for an app that tests the answers of a device without a headset.

The two eyes draw side by side into the window, each with a vertical field of view of 90 degrees and its half of the window, 64 millimeters apart at a height of 1.6 meters over the floor. Its spaces all stand on that floor, `local` at the height of the eyes, and `stage` holds bounds of 4 by 3 meters, so the warnings of the play area show too. Two controllers stand below and in front of the head with the profile `generic-trigger-squeeze-thumbstick`, and the right one aims at the pointer, so its ray points at what the mouse is over. The simulator reads the keyboard and the mouse beside the app, which still hears them, while the app has the focus.

| Input | What it does |
| --- | --- |
| Right mouse button and the mouse | Turns the head. |
| Right mouse button and `W`, `A`, `S`, `D`, `Q` and `E` | Moves the head forward, left, back, right, down and up. |
| Left mouse button | Pulls the trigger of the right controller. |
| `G` | Squeezes the right controller. |
| `1` and `2` | Press the primary and the secondary buttons of the right controller. |
| `I`, `J`, `K` and `L` | Push the thumbstick of the right controller. |
| Arrow keys | Push the thumbstick of the left controller. |
| `F` and `M` | Pull the trigger and press the menu button of the left controller. |

The simulator composes no layers, which the 3D renderer then draws into the views, takes no frame rate, view scale or foveation, since the window paces and sizes its views, and its controllers have no motors.

## The runtime webXr

The web platform brings the runtime `webXr`, which runs the immersive modes `immersiveVr` and `immersiveAr` through the WebXR API of the browser, while the runtime `inline` keeps the sessions inside the window. It answers `prompt` for a mode that the device runs, since the browser asks the person before a session starts, and `unsupported` with the reason otherwise: a page outside a secure context, a browser without WebXR, a permissions policy that turns off `xr-spatial-tracking`, an app that draws through WebGPU in a browser without `XRGPUBinding`, the binding of WebXR and WebGPU, and an app that runs in the Worker mode, since browsers offer WebXR only to pages.

The site of an app whose `xr.modes` names immersive modes allows `xr-spatial-tracking` for its own origin in the `Permissions-Policy` that its `headers.json` names, together with the origins that `platforms.web.policy` adds, and a page that another page holds in a frame also needs `allow="xr-spatial-tracking"` on that frame. A secure context is a page served over HTTPS or from `localhost`. So a headset that opens a site that `haylen serve` serves from another machine of the local network reaches it over plain HTTP and gets no WebXR, and the site reaches the headset over HTTPS, or through a port of the headset that leads to this machine, such as `adb reverse tcp:8000 tcp:8000` for a headset that runs Android, so the page loads from `localhost`.

A browser starts a session only right after a click, a tap or a key of the person, so the app asks for it when the person presses a button, and the session is `denied` with that sentence otherwise. The space that the app names is a required feature of the session and every other space is optional, so `locate` finds each space that the browser grants. The features of a session take the camelCase names of the engine, which the page turns into the names of WebXR with dashes and back, such as `handTracking` for `hand-tracking`.

```lua
local async = require('async')
local xr = require('haylen.xr')

-- The button of the scene calls this function from its press, so the browser starts the session.
function Scene:enterHeadset()
    async.spawn(function()
        local session, message, failure = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
        if failure then
            self.status.text = message
            return
        end

        self.session = session
    end)
end
```

The session draws through the graphics API of the app, and asks the browser for the optional feature `layers`, which composition layers need. With WebGL2, a session whose browser granted the feature takes a projection layer of `XRWebGLBinding` with a texture for the eyes, and a session without it takes an `XRWebGLLayer` of the WebGL2 context of the window, whose framebuffer holds the eyes side by side, both without antialiasing and without the depth of the eyes, since the 3D renderer resolves its own images into them. With WebGPU, the session asks the browser for the feature `webgpu` and takes a projection layer of `XRGPUBinding` from the WebGPU device of the canvas, with a color texture of the format that the binding prefers and a depth texture of `depth32float` for each eye, which the browser reads to reproject the frame between the `depthNear` and `depthFar` of the render state, which the session takes from the camera that draws the views. The page asks the adapter of WebGPU for one that WebXR can draw with, `xrCompatible`, only where the browser has `XRGPUBinding`, and an app that removes the plugin `haylen.xr` in the `engine` section of its `haylen.json` gets a plain adapter. The composition layers are the quad, cylinder, equirect and cube layers of the binding, which the session lists after its projection layer in the order the app added them and whose images the binding hands out in every frame, a texture of WebGL2 or of WebGPU, or a cube texture for a cube. The scale of the views reaches the browser through `requestViewportScale` of each view, and the foveation through `fixedFoveation` of the layer, where the browser and the device have them. The poses of a frame are those of the animation frame that the browser gives, since WebXR offers no later pose before the frame is sent.

While a session shows, its animation frames play the frames of the app, since a headset may give the page no other frames, and the views of each frame come from the pose of the viewer in the space of the session, with the field of view of each eye and the size of its viewport. A hidden session gives the frames back to the page. The sources of input are the `inputSources` of the session, each with its target ray space and its grip space located in the space of the session in every animation frame, and the buttons and axes of its gamepad where the gamepad has the mapping `xr-standard`. The select and the squeeze of a source without a gamepad, such as the gaze or a tap on the screen, come from the events `selectstart`, `selectend`, `squeezestart` and `squeezeend`. A source is a hand where the browser gives it an `XRHand`. The motor of a controller runs through `pulse` of its haptic actuator, or `playEffect` of its vibration actuator where the browser offers that one. The frame rates of the session are the ones that the browser offers, and the device takes one of them asynchronously. The bounds are the `boundsGeometry` of the space `bounded-floor`, which the session reports once it runs and again after each `reset` of that space.

The runtime publishes what the browser tracks in every animation frame. A hand comes from the `XRHand` of a source, with the 25 joints of WebXR, where the palm is halfway along the metacarpal of the middle finger, and its pinch from the gap between the tips of the thumb and the index finger. The planes come from the `detectedPlanes` of the frame, with the feature `planeDetection`, the meshes from its `detectedMeshes`, with the feature `meshDetection`, and the anchors from its `trackedAnchors`, with the feature `anchors`, under which `session:addAnchor` makes an anchor through `createAnchor` of the frame. A session without the feature `anchors` keeps the anchors of the app where the app put them. The labels of the browser, such as `wall` or `ceiling`, keep their names, with dashes turned into the names of the engine. The blend mode is the `environmentBlendMode` of the session, which the browser picks.

The web module of a plugin reaches WebXR through `context.xr` of its `HaylenPluginContext`: `context.xr.addFeatures(names, {required})` adds features of WebXR by their names in WebXR to every session that the page asks for, optional by default, and `context.xr.on('frame', listener)` calls the listener with `{session, frame, space}` in every animation frame of a session, before the engine plays its frame, so a plugin reads a module of WebXR that the engine does not read, such as hit tests or the light of the world.

```js
export default class LightEstimation {
    start(context) {
        context.xr.addFeatures(['light-estimation']);
        context.xr.on('frame', ({ frame }) => this.read(frame));
    }
}
```

## Runtimes of plugins

A plugin adds a runtime through the registry `haylen.xr.Runtimes` of the plugin contract, in C, C++ or Lua. In C++ the runtime derives `xr::RuntimeProvider` and its sessions derive `xr::SessionProvider`. A runtime answers `getSupport` once through its callback, opens a session in the state `idle` and reports every later state through the callback of the session on the frame thread. Its first state after `idle` answers the request, and the kinds `denied`, `unsupported` and `failed` of the event of a session refuse the request with the message of the runtime. The session publishes what the runtime tracks through the `xr::TrackingClient` that `open` hands it, with `setHand`, `setPlane`, `setMesh` and `setAnchor` and their `remove` calls, under numbers of its own, and the engine gives each a number of the app. A runtime that tracks no anchors answers `addAnchor` with `unsupported`, and the engine keeps the anchors of the app itself.

```cpp
class HeadsetRuntime final : public haylen::xr::RuntimeProvider {
  public:
    std::string_view getName() noexcept override {
        return "headset";
    }

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) override {
        const haylen::core::ContractCallback answer(done);
        const auto state = mode == haylen::xr::RuntimeClient::Mode::ImmersiveVr ? haylen::xr::RuntimeClient::SupportState::Granted : haylen::xr::RuntimeClient::SupportState::Unsupported;
        answer.invoke(haylen::xr::RuntimeClient::Support::toC({.state = state}).header);
    }

    haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) override;
};
```

The plugin adds it once it starts, under an owner of `haylen.core.Lifetimes`, so the runtime leaves when the plugin ends that owner.

```cpp
owner = engine.getClient<haylen::core::LifetimesClient>().create({});
handle = engine.getClient<haylen::xr::RuntimesClient>().add(headset.getClient(), owner);
```

## Extensions

An extension of XR adds to the runtimes what they do not track themselves, such as the hands of a camera, the planes of a vendor or the persistent anchors of a cloud service, without being a runtime of its own. A plugin adds it through the registry `haylen.xr.Extensions` of the plugin contract, in C, C++ or Lua. When a session opens, the engine asks every extension for the features that it needs of the runtime with `listFeatures`, each required or optional, and joins them to the features of the app. Once the session opens, it calls `start` with the session and an `xr::TrackingClient` of the extension, `update` in every frame once the runtime predicted it, and `stop` when the session or the extension ends, which takes out everything that it published. An extension that throws in a frame leaves the session, and the app sees its sentence as an error of the engine.

An extension reaches the objects of the runtime through `getNative` of the session, which answers the handle of a name that the runtime documents, such as the session and the instance of the system, and `notFound` for a name that it does not know. The runtime `openXr` hands out the instance, the session and the space of OpenXR, as the [OpenXR guide](openxr.md#objects-for-plugins) lists. The runtimes `inline` and `simulator` and the runtime `webXr` hand out none, since a page reaches WebXR through `context.xr` of its web module.

```cpp
class PlanesExtension final : public haylen::xr::ExtensionProvider {
  public:
    std::string_view getName() noexcept override {
        return "planes";
    }

    void listFeatures(std::string_view, haylen::xr::RuntimeClient::Mode, HaylenSink features) noexcept override {
        const HaylenXrExtensionFeature planes = haylen::xr::ExtensionClient::Feature::toC({.name = "planeDetection", .required = false});
        features.write(features.user, &planes);
    }

    void start(haylen::xr::SessionClient session, haylen::xr::TrackingClient published) override {
        tracking = published;
    }

    void update(haylen::xr::SessionClient, const haylen::xr::SessionClient::Frame&) override {
        tracking->setPlane({.id = 1, .pose = floorPose, .alignment = haylen::xr::TrackingClient::PlaneAlignment::Horizontal, .label = "floor"}, floorOutline);
    }

    void stop(haylen::xr::SessionClient) noexcept override {
        tracking.reset();
    }

  private:
    std::optional<haylen::xr::TrackingClient> tracking;
};
```

The plugin adds it once it starts, under an owner, as it adds a runtime.

```cpp
handle = engine.getClient<haylen::xr::ExtensionsClient>().add(planes.getClient(), owner);
```

## C++

C++ reaches XR through the service `xr::Xr`, which `Engine::getService<xr::Xr>()` returns. The function `requestSession` takes the options of the session, the owner and the function that receives the answer, a session or the refusal with its sentence. The function `checkRequest` throws `std::invalid_argument` for a second immersive session while one is open, since the person sees one immersive world at a time.

```cpp
haylen::xr::Xr& xr = engine.getService<haylen::xr::Xr>();
xr.requestSession({.mode = haylen::xr::Session::Mode::Inline}, getLifetime(), [this](haylen::xr::Xr::Opening opening) {
    session = std::move(opening.session);
});
```

The renderer draws a session with `Renderer3D::renderSession`, from the render hook of a scene or of a plugin, as the section [drawing a session](#drawing-a-session) describes.

```cpp
void render(haylen::core::Engine& engine) {
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    renderer.renderSession(world, *session, camera, {.mirror = true});
}
```

A rig of C++ is an `xr::Rig` that the app keeps, whose reduced motion the app hands it from `Engine::getAccessibility`, the events of the bounds are `xr::Xr::BoundsChanged` and `xr::Xr::BoundsCrossed`, and the events of what the session tracks are `xr::Xr::HandChanged`, `PlaneChanged`, `SceneMeshChanged` and `AnchorChanged`.

```cpp
void update(haylen::core::Engine& engine, float seconds) {
    rig.setReducedMotion(engine.getAccessibility().getSettings().reducedMotion);
    rig.updateTurn(*session, turnAxis, seconds);
    rig.move(*session, moveAxis, seconds);
    rig.update(seconds);
    camera.position = rig.getOrigin();
    camera.rotation = rig.getRotation();
}
```
