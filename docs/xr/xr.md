# 🥽 XR

This guide explains how XR works in Haylen: the runtimes that run sessions, the modes and spaces of a session, the states it goes through, the frame that a runtime predicts for each frame of the app, the runtime `inline` that every window has, the runtime `webXr` of the web and how a plugin adds a runtime of its own. The [`haylen.xr` reference](../lua-api/xr.md) lists every function and option.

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

## The runtime inline

The runtime `inline` runs in every window on every platform. Its session draws one view that fills the window, with the vertical field of view of 90 degrees and the shape of the window. It tracks nothing, so the viewer stays at the origin and it takes only the spaces `viewer` and `local`. It follows the app: `focused` while the app is active, `visible` while the app shows without the focus and `running` in the background. It offers no frame rates, since the window paces its frames, and it has no immersive modes, which the runtime of a headset, a phone or a browser brings.

## The runtime webXr

The web platform brings the runtime `webXr`, which runs the immersive modes `immersiveVr` and `immersiveAr` through the WebXR API of the browser, while the runtime `inline` keeps the sessions inside the window. It answers `prompt` for a mode that the device runs, since the browser asks the person before a session starts, and `unsupported` with the reason otherwise: a page outside a secure context, a browser without WebXR, a permissions policy that turns off `xr-spatial-tracking`, an app that draws through WebGPU, since WebXR draws through WebGL2, and an app that runs in the Worker mode, since browsers offer WebXR only to pages.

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
