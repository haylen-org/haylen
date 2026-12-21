# 🥽 XR

This guide explains how XR works in Haylen: the runtimes that run sessions, the modes and spaces of a session, the states it goes through, the frame that a runtime predicts for each frame of the app, how the 3D renderer draws the views of a session into the images of its runtime, the runtime `inline` that every window has, the runtime `webXr` of the web and how a plugin adds a runtime of its own. The [`haylen.xr` reference](../lua-api/xr.md) lists every function and option.

## Runtimes

A runtime of XR is the part that talks to the system of a device: WebXR in a browser, the system of a headset or the AR of a phone. The engine keeps every runtime in the registry `haylen.xr.Runtimes` of the plugin contract, which the built-in plugin `haylen.xr` provides. The engine adds the runtime `inline` first, the runtime of the platform joins after it, such as `webXr` on the web, which the platform hands the engine through the service `haylen.xr.SystemRuntime`, and a plugin adds its own runtime with `add` under an owner, so it leaves when the plugin ends.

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

A runtime knows when each frame reaches the eyes of the person, and it predicts the pose of the head for that moment. While a session runs, the plugin `haylen.xr` reads the frame of the runtime in the stage `haylen.stage.preUpdate`, before the app updates. So the app updates, moves its cameras and draws with the poses of the moment the frame shows, never with the poses of the frame before. The plugin ends the frame in `haylen.stage.endFrame`, and it asks the engine for every frame while a session is open, also in an app whose `window.redraw` is `onChange`.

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

A runtime shows the frames of a session in images of its own, such as one image of a headset that holds both eyes side by side, an array with a layer for each eye or the window of an inline session. For each view of the frame, the runtime names the image with its graphics API, its color and depth formats, its size, its layer and the viewport of the view in pixels from the top left, through `getTarget` of the session in the plugin contract. The engine reads them with the views in `haylen.stage.preUpdate`, only while the person sees the session, and `session.getTargets()` in C++ returns them.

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

The renderer draws into the images of the runtime through render targets over them, which the [RHI guide](../graphics/rhi.md#images-of-other-owners) describes. It keeps each render target while the runtime hands its image out again, as the images of a swapchain come back every few frames, so a session that draws what it drew before makes no new render target, and it lets go of the render targets of an image that no frame named for a few frames, such as those of a session that ended. The camera of a session takes no stereo, since the runtime gives the eyes, and a frame holds at most four views. The renderer refuses the images of a graphics API other than the one that the app draws through with a sentence that names both.

A headset shows a frame at every period of its frame rate, and when the app misses one it shows the frame before again, turned to the new pose of the head. The method `session:stats()` counts those missed periods, and the app keeps its frames on time by drawing fewer pixels: `session:requestViewScale(scale)` asks the runtime for smaller views, which the `scale` of each view tells once the runtime took it, and `session.foveation`, from 0 to 1, lowers the resolution at the edges of the views, which the lenses of the headset blur anyway. A runtime that keeps the size of its views or has no foveation, such as `inline`, raises its sentence.

The eyes draw one after the other into their viewports, through one preparation of the world. No device of the engine draws both eyes in one draw through multiview yet, so the capability `multiview` of the device stays `false` on every graphics API, as the [RHI guide](../graphics/rhi.md#capabilities) lists.

## The runtime inline

The runtime `inline` runs in every window on every platform. Its session draws one view that fills the window, with the vertical field of view of 90 degrees and the shape of the window. It tracks nothing, so the viewer stays at the origin and it takes only the spaces `viewer` and `local`. It follows the app: `focused` while the app is active, `visible` while the app shows without the focus and `running` in the background. It offers no frame rates, since the window paces its frames, and it has no immersive modes, which the runtime of a headset, a phone or a browser brings.

## The runtime webXr

The web platform brings the runtime `webXr`, which runs the immersive modes `immersiveVr` and `immersiveAr` through the WebXR API of the browser, while the runtime `inline` keeps the sessions inside the window. It answers `prompt` for a mode that the device runs, since the browser asks the person before a session starts, and `unsupported` with the reason otherwise: a page outside a secure context, a browser without WebXR, a permissions policy that turns off `xr-spatial-tracking`, an app that draws through WebGPU in a browser without `XRGPUBinding`, the binding of WebXR and WebGPU, and an app that runs in the Worker mode, since browsers offer WebXR only to pages.

A browser starts a session only right after a click, a tap or a key of the person, so the app asks for it when the person presses a button, and the session is `denied` with that sentence otherwise. The space that the app names is a required feature of the session and every other space is optional, so `locate` finds each space that the browser grants. The features of WebXR take the names of the engine with dashes, such as `handTracking` for `hand-tracking`.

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

The session draws through the graphics API of the app. With WebGL2, the session takes an `XRWebGLLayer` of the WebGL2 context of the window, whose framebuffer holds the eyes side by side, without antialiasing and without the depth of the eyes, since the 3D renderer resolves its own images into it. With WebGPU, the session asks the browser for the feature `webgpu` and takes a projection layer of `XRGPUBinding` from the WebGPU device of the canvas, with a color texture of the format that the binding prefers and a depth texture of `depth32float` for each eye, which the browser reads to reproject the frame. The page asks the adapter of WebGPU for one that WebXR can draw with, `xrCompatible`, only where the browser has `XRGPUBinding`, and an app that removes the plugin `haylen.xr` in the `engine` section of its `haylen.json` gets a plain adapter. The scale of the views reaches the browser through `requestViewportScale` of each view, and the foveation through `fixedFoveation` of the layer, where the browser and the device have them. The poses of a frame are those of the animation frame that the browser gives, since WebXR offers no later pose before the frame is sent.

While a session shows, its animation frames play the frames of the app, since a headset may give the page no other frames, and the views of each frame come from the pose of the viewer in the space of the session, with the field of view of each eye and the size of its viewport. A hidden session gives the frames back to the page. The frame rates of the session are the ones that the browser offers, and the device takes one of them asynchronously.

## Runtimes of plugins

A plugin adds a runtime through the registry `haylen.xr.Runtimes` of the plugin contract, in C, C++ or Lua. In C++ the runtime derives `xr::RuntimeProvider` and its sessions derive `xr::SessionProvider`. A runtime answers `getSupport` once through its callback, opens a session in the state `idle` and reports every later state through the callback of the session on the frame thread. Its first state after `idle` answers the request, and the kinds `denied`, `unsupported` and `failed` of the event of a session refuse the request with the message of the runtime.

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

    haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events) override;
};
```

The plugin adds it once it starts, under an owner of `haylen.core.Lifetimes`, so the runtime leaves when the plugin ends that owner.

```cpp
owner = engine.getClient<haylen::core::LifetimesClient>().create({});
handle = engine.getClient<haylen::xr::RuntimesClient>().add(headset.getClient(), owner);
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
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getRenderer();
    renderer.renderSession(world, *session, camera, {.mirror = true});
}
```
