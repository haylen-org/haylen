# 🪟 Embedded apps

This guide explains how an app runs other apps inside it, such as an editor that runs the app it edits, a launcher that shows a live preview of each app or a tutorial that runs a small app next to its text. It covers what an embedded app has of its own, what it shares with the app around it, how its frames, its picture and its sound reach that app, how the two apps talk, how a failure stays inside the embedded app and what an embedded app cannot do. The reference of [`haylen.embedded`](../lua-api/embedded.md) lists every function, property and event.

## What an embedded app is

An embedded app is a whole app that runs inside another app in the same process. It has an engine, a Lua state, a package, a `haylen.json`, plugins, jobs, timers, scenes, a UI and storage of its own, exactly as if it ran alone. Its window is a surface of the size, density and safe area that the app around it gives, and the app around it draws that surface as a texture, like any other texture. An app runs as many embedded apps as it likes, and an embedded app may run embedded apps of its own.

```lua
local embedded = require('haylen.embedded')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

scene.push({
    enter = function(self)
        self.preview = embedded.newRuntime(storage.root() .. '/projects/racer', {width = 360, height = 640, density = 2, owner = self})
        self.preview:on('error', function(report) print(report.message) end, {owner = self})
        self.preview:start()
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(self.preview.texture, 40, 40, {width = 360, height = 640, pivotX = 0, pivotY = 0})
    end,
})
```

The app around it is the host, and the embedded app sees the host only through the module `haylen.embedded`. The function `embedded.hosted()` tells an app whether a host runs it.

## Frames, picture and sound

The plugin `haylen.platform.embedded-runtimes` of the host runs one frame of every embedded app that runs at the start of each frame of the host, in the stage `haylen.stage.preUpdate`, on the frame thread. So the texture of an embedded app already holds its frame of this frame when the host draws it, and an app whose `window.redraw` is `onChange` keeps drawing while an embedded app runs.

The embedded app draws through the GPU device of the host into a texture of the host, with no copy through the CPU. Its canvases, its 3D views and its UI draw as they draw on a window, and the host shows the result through `runtime.texture`, which keeps the last frame while the app is stopped. The function `runtime:captureAsync()` reads that frame back as an image, such as the thumbnail of a project. A resize hands the app a new texture of the new size, and the app hears that its window resized in its next frame.

Its sound plays through one voice of the mixer of the host, on the bus that the option `bus` names, so the host sets the volume of every embedded app or mutes it with that bus. The embedded app keeps its own mixer, buses and effects, whose mix becomes the sound of that voice.

## What it has of its own and what it shares

An embedded app has its own engine and everything that an engine holds. Its storage lives in the folder of its own identifier, so it never reads or writes the files of the host, and an app without an identifier gets one from the path of its package, as every app does.

It shares with the host the services of the process that every app shares: the system information, the languages, the theme, the battery, the network, the clipboard, and the displays of the device. It never reaches what belongs to the window of the host: the window itself, the text input of the platform, the screen of the device, the outputs on other displays, the native views, the screens and calls of native plugins, the links that open the app, the accessibility tree of the platform, the audio output and input with their session and route, the gamepads, the crash reports, the background tasks and the events of the process, which reach only the engine of the window. Where the app asks its window for something, the request holds for its surface alone:

| Request | What the embedded app gets |
| --- | --- |
| Title | Kept in `runtime.title`, which the host shows where it names the app. |
| Fullscreen | Kept in `runtime.fullscreen`, so the host may show the surface over its whole window, and granted. A fullscreen on a named display or in a mode is unsupported. |
| Cursor | Kept in `runtime.cursor` for the host to show over the surface. |
| Mouse modes | `normal` and `hidden` are kept in `runtime.mouseMode`, and the modes that hold the pointer in place or inside the window are unsupported. |
| Orientation lock | Kept in `runtime.orientation`, which the host turns the surface to. |
| Keeping the screen on | Unsupported, since the screen belongs to the host. |

An embedded app reaches native code through `ffi`, `process` and `haylen.native` only when the option `nativeAccess` asks for it and the host reaches native code itself, as `haylen.launch` does for the apps it launches.

## Messages

The two apps share no Lua values and exchange messages of JSON. The host sends with `runtime:send(name, data)` and hears the messages of the app through the event `message` of the runtime. The embedded app sends with `embedded.send(name, data)` and hears the messages of the host through `embedded.on('message', ...)`. A message that the host sends reaches the app at the start of its next frame, and a message that the app sends reaches the host once the frame of the app ended.

```lua
-- The host.
local runtime = embedded.newRuntime(path, {owner = self})
runtime:on('message', function(name, data)
    if name == 'score' then
        self.best = math.max(self.best, data.points)
    end
end, {owner = self})
runtime:start()
runtime:send('openLevel', {level = 2})
```

```lua
-- The embedded app.
local embedded = require('haylen.embedded')

embedded.on('message', function(name, data)
    if name == 'openLevel' then
        startLevel(data.level)
    end
end)
embedded.send('score', {points = 120})
```

## Failures stay inside

An error of the embedded app shows its error screen in its texture and reaches the host as the event `error`, with the same report as the event `appErrorRaised` of the app that raised it. The host keeps running, and `runtime:restart()` starts the app again. A quit of the embedded app stops it alone and reaches the host as the event `quit` with its status.

The Lua of an embedded app always runs with an execution budget, whether or not the host runs in development: a frame or another entry of the engine whose code runs longer than the option `executionBudget`, or a Lua state that holds more than the option `memoryBudget`, stops the embedded app with an error of the code `executionBudget` or `memory`. The time that an embedded app runs never counts against the budget of the host. A native crash or the memory of the system that runs out still ends the whole process, as it ends any app.

The lines that the embedded app writes to the log on its frame thread reach the host as the event `log`, and the log of the process shows them too.

## Lifetime

A runtime starts stopped. The method `runtime:start()` reads the package again and starts the app, `runtime:stop()` closes its engine, `runtime:pause()` sends it to the background and `runtime:resume()` brings it back. When the host goes to the background, every embedded app goes with it. The method `runtime:destroy()` ends the app and its texture, which the owner of the runtime also does when it ends, and the host destroys every embedded app it runs when it stops or restarts.

## C++

A C++ app makes an embedded app through the plugin `platform::EmbeddedRuntimesPlugin`, which returns a `platform::EmbeddedRuntime`. Its options also take the application that plays the package, so a C++ host runs a C++ app of its program. The method `handleEvent` hands the app input in the pixels of its surface, and its signals tell of its lines, its errors, its status, its messages and its quit. The embedded app finds `platform::EmbeddedHostPlugin`, which sends messages to the host and hears its messages.

```cpp
void PreviewPlugin::start(haylen::core::Engine& engine) {
    haylen::platform::EmbeddedRuntime::Options options;
    options.package = haylen::io::Package::open("projects/racer");
    options.size = {360.0F, 640.0F};
    options.density = 2.0F;
    preview = engine.getService<haylen::platform::EmbeddedRuntimesPlugin>().create(std::move(options));
    preview->failed.connect([](const haylen::core::AppError& error, std::string_view phase) {
        haylen::core::Log::warning("The preview stopped in its {} phase: {}", phase, error.getMessage());
    }, {.owner = getLifetime()});
    preview->start();
}
```

## Limits

An embedded app has no development session of its own, so it runs without hot reload, the Lua debugger and the developer tools, and a launch that names a development server plays its package without one. The engine parts of native plugins, which the executable of an app links in, join only the app of the window, while the Lua of the plugins of an embedded app runs. Embedded apps draw through the GPU device of the host, so they end with the engine of the host when that device is lost.
