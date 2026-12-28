# 🥽 XR

This guide explains how XR works in Haylen: the runtimes that run sessions, the window that an app keeps beside them, the modes and spaces of a session, the states it goes through, the frame that a runtime predicts for each frame of the app, how the device mixes the views with the world, the runtime `inline` that every window has, the runtime `simulator` and the C++ API. The [input of XR](input.md) covers the sources of input, the controllers and the hands, the [rendering of XR](rendering.md) the views, the composition layers and comfort, [WebXR](webxr.md) the runtime of the web and [XR in plugins](plugins.md) the runtimes and extensions that plugins add. The [checks of XR](../tools/hardware-testing.md#xr) list what runs on the test runtime, the simulators and a headset, and the [`haylen.xr` reference](../lua-api/xr.md) lists every function and option.

## A first session

An app of XR is an app of 3D with two more parts. Its `haylen.json` names the kinds of sessions that it opens and turns on the runtime of headsets on Windows, Linux and Android:

```json
{
    "xr": {
        "modes": ["immersiveVr"],
        "openXr": true
    }
}
```

This `source/main.lua` is a whole app. It shows a box over a floor, first in the window and then in a headset, once the person presses the button:

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local xr = require('haylen.xr')

local Room = {}

function Room:load()
    self.world = graphics3d.renderWorld(scene.world(self))
    self.world.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.world:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})

    local floor = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(10, 10)}))
    local box = graphics3d.newMesh(graphics3d.primitives.box({size = m.vec3(0.5, 0.5, 0.5)}))
    self.world:add({mesh = floor, materials = {graphics3d.newMaterial({baseColor = '#6FA352'})}})
    self.world:add({mesh = box, materials = {graphics3d.newMaterial({baseColor = '#D8432F'})}, transform = m.compose({0, 1, -2})})

    -- The flat view stands at the height of a person.
    self.camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 0), clear = 'environment'})
    -- The camera of the session stands on the floor, since the space "localFloor" already holds the height of the head.
    self.origin = graphics3d.newCamera({position = m.vec3(0, 0, 0), nearPlane = 0.05, clear = 'environment'})
end

function Room:enter()
    ui.mount(ui.xrButton{mode = 'immersiveVr', space = 'localFloor'}, {placement = 'safe', owner = self})
end

function Room:render()
    local session = xr.sessions()[1]
    if session and session.shown then
        graphics3d.renderSession(self.world, session, self.origin)
    else
        graphics3d.render(self.world, self.camera)
    end
end

scene.push(Room)
```

Run it with `haylen app run`. A machine without a headset opens the session in the [runtime simulator](#the-runtime-simulator), which shows both eyes in the window and takes the mouse and the keyboard as the head and the hands. On visionOS the app also names its [oldest system version](visionos.md#turning-it-on).

The words of 3D that these guides use, such as G-buffer or tone mapping, are in the [list of words of 3D](../3d/README.md#words-of-3d).

## Runtimes

A runtime of XR is the part that talks to the system of a device: WebXR in a browser, the system of a headset or the AR of a phone. The engine keeps every runtime in the registry `haylen.xr.Runtimes` of the plugin contract, which the built-in plugin `haylen.xr` provides. The engine adds the runtime `inline` first, the runtime `simulator` in development runs after it, the runtime of the platform after them, such as `webXr` on the web, [`openXr`](openxr.md) on Windows, Linux and Android or [`compositorServices`](visionos.md) on visionOS, which the platform hands the engine through the service `haylen.xr.SystemRuntime`, and a plugin adds its own runtime with `add` under an owner, so it leaves when the plugin ends.

When the app asks about a mode, the engine asks the runtimes one after another, from the one added last to the first. The first runtime that grants the mode, or that grants it once the person agrees, answers. A runtime that fails, leaves the app or lets the question go is passed over. So a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine. When no runtime grants the mode, the answer is `denied` if a runtime refused it to the app and `unsupported` otherwise, with the sentence of every runtime that says why.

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

## Entering and leaving

The component `xrButton` of `haylen.ui` is the usual way into XR. It asks the device whether it runs the mode, says so where it does not, and opens the session inside the press of the person, which a browser asks for. While the session is open, the same button closes it. An app shows it in its menu, and it can also stand on a [panel in the world](../3d/world-guis.md#panels-in-a-headset), where the person finds the way out inside the headset. The [reference](../lua-api/ui.md#uixrbuttonproperties) lists its properties and events.

```lua
local ui = require('haylen.ui')

ui.mount(ui.xrButton{mode = 'immersiveVr', space = 'localFloor', optional = {'handTracking'}}, {placement = 'safe'})
```

An app that opens a session another way calls [`xr.requestSessionAsync`](../lua-api/xr.md#xrrequestsessionasyncoptions).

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

A session ends when the app closes it, when its owner ends, when the runtime ends it or when the engine stops, and an immersive session also ends when the app loses its GPU device, since the images of the session belong to that device. An ended session stays a valid object that reports `ended`, so the app never reads a freed session.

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

## Blend modes

A device mixes the views of a session with the world behind them in one of three ways, which `session.blendModes` lists: `opaque` for a headset that shows only the views, `additive` for glasses that add their light to the world, where black shows as the world itself, and `alphaBlend` for a device that shows the world through its cameras where the views are transparent. The app reads `session.blendMode` to choose how it draws, such as a sky in `opaque` and a transparent background otherwise, and sets it where the runtime offers more than one mode. A runtime that keeps its mode raises its sentence for another one, as WebXR does, whose browser picks the mode of the device.

```lua
if session.blendMode == 'opaque' then
    camera.background = sky
else
    camera.clearColor = m.color(0, 0, 0, 0)
end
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

## A complete app

The sample [`samples/xr/tabletop-island`](../../samples/xr/tabletop-island/README.md) brings the parts of these guides together: a flat mode with the ways into XR over its bar, bare hands and controllers that hold the same things, a GUI on a sign of the world, captions, a teleport on a navigation mesh, turns in steps, and a mode that puts a living island on the table of the person, where an anchor keeps it.

## C++

C++ reaches XR through the service `xr::Xr`, which `Engine::getService<xr::Xr>()` returns. The function `requestSession` takes the options of the session, the owner and the function that receives the answer, a session or the refusal with its sentence. The function `checkRequest` throws `std::invalid_argument` for a second immersive session while one is open, since the person sees one immersive world at a time.

```cpp
haylen::xr::Xr& xr = engine.getService<haylen::xr::Xr>();
xr.requestSession({.mode = haylen::xr::Session::Mode::Inline}, getLifetime(), [this](haylen::xr::Xr::Opening opening) {
    session = std::move(opening.session);
});
```

The renderer draws a session with `Renderer3D::renderSession`, from the render hook of a scene or of a plugin, as the section [drawing a session](rendering.md#drawing-a-session) describes.

```cpp
void render(haylen::core::Engine& engine) {
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    renderer.renderSession(world, *session, camera, {.mirror = true});
}
```

A rig of C++ is an `xr::Rig` that the app keeps, whose reduced motion the app hands it from `Engine::getAccessibility`, the events of the bounds are `xr::Xr::BoundsChanged` and `xr::Xr::BoundsCrossed`, and the events of what the session tracks are `xr::Xr::HandChanged`, `BodyChanged`, `FaceChanged`, `PlaneChanged`, `SceneMeshChanged` and `AnchorChanged`.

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
