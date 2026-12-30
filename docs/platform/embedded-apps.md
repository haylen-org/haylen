# 🪟 Embedded apps

This guide explains how an app runs other apps inside it, such as an editor that runs the app it edits, a launcher that shows a live preview of each app or a tutorial that runs a small app next to its text. It covers what an embedded app has of its own, what it shares with the app around it, how its frames, its picture and its sound reach that app, how a GUI shows it and hands it the input of the player, how the two apps talk, how a failure stays inside the embedded app and what an embedded app cannot do. The reference of [`haylen.embedded`](../lua-api/embedded.md) lists every function, property and event.

## What an embedded app is

An embedded app is a whole app that runs inside another app in the same process. It has an engine, a Lua state, a package, a `haylen.json`, plugins, jobs, timers, scenes, a UI and storage of its own, exactly as if it ran alone. Its window is a surface of the size, pixel density and safe area that the app around it gives, and the app around it draws that surface as a texture, like any other texture. An app runs as many embedded apps as it likes, and an embedded app may run embedded apps of its own.

```lua
local embedded = require('haylen.embedded')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

scene.push({
    enter = function(self)
        self.preview = embedded.newRuntime(storage.root() .. '/projects/racer', {width = 360, height = 640, pixelDensity = 2, owner = self})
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

The plugin `haylen.platform.embedded-runtimes` of the host runs one frame of every embedded app that runs at the start of each frame of the host, in the stage `haylen.stage.preUpdate`, on the frame thread. An app whose `window.redraw` is `onChange` keeps drawing while an embedded app runs, and an embedded app draws only in the frames that the host draws.

An embedded app plays one frame in each frame of the host. So `window.frameRate()` of the embedded app tells the slower of the rate that it asked for and the rate of the host. A host that asks for few frames, such as `window.setFrameRate(4)`, hands the embedded app long frames, and the embedded app plays the whole time of each one, so both run at their usual speed. A frame that takes longer than that, such as the first one after a pause, stays bounded by `maxFrameTime` and `maxFixedSteps`, as it does in the host.

A GPU device takes the images of a frame in one call, before the first pass. So the frame of an embedded app only records what it draws in that stage, and it renders inside the frame of the host:

1. The images that both apps changed, such as the glyphs of their fonts, go to the GPU together.
2. The embedded app renders into its texture.
3. The host renders, so what it draws samples the picture that the embedded app made in the same frame.
4. The frame of the embedded app ends in the stage `haylen.stage.endFrame` of the host. Its reads of the screen, its own `endFrame` hooks and the events that it deferred run there, and so do its restart, its launch of another app and its quit.

The embedded app draws through the GPU device of the host into a texture of the host, with no copy through the CPU. Its canvases, its 3D views and its UI draw as they draw on a window, and the host shows the result through `runtime.texture`, which keeps the last frame while the app is stopped. The function `runtime:captureAsync()` reads that frame back as an image, such as the thumbnail of a project. A resize hands the app a new texture of the new size, and the app hears that its window resized in its next frame.

Its sound plays through one voice of the mixer of the host, on the bus that the option `bus` names, so the host sets the volume of every embedded app or mutes it with that bus. The embedded app keeps its own mixer, buses and effects, whose mix becomes the sound of that voice.

## What it has of its own and what it shares

An embedded app has its own engine and everything that an engine holds. Its storage lives in the folder of its own identifier, so it never reads or writes the files of the host, and an app without an identifier gets one from the path of its package, as every app does.

### The shaders of 3D

A build writes the [shader packages of 3D](../3d/rendering.md#features-of-3d) into the folder `haylen-shaders` of the package of an app. The folder of an app in development has none, and neither has the zip of `haylen app zip` or `haylen app serve`. Such an app still draws in 3D inside another app. The engine looks for the packages in this order, for an embedded app and for one that `haylen.launch` starts alike:

1. The folder `haylen-shaders` of the package of the app itself.
2. The folder of the apps around it, those that embed or launched it. The first app of the process that carries the packages gives them, also when one launched app launches the next, since that app was built for the device.
3. The folder that the SDK keeps for its players, when a player of the SDK runs the app.

The app takes only these packages from the app around it, never another file. It draws with the features of 3D that both apps keep. For example, a host whose `graphics3d.features` is `["shadows"]` holds no shaders for the colors of vertices, so a draw that needs them stops the inner app with a sentence that names the host. Build the inner app, so its package holds its own shaders, or add the feature to the host. A host that opens apps of other people leaves the key `graphics3d.features` out, so it carries every shader.

### Services of the process

It shares with the host the services of the process that every app shares: the system information, the languages, the theme, the battery, the network, the clipboard, and the displays of the device. It never reaches what belongs to the window of the host: the window itself, the screen of the device, the outputs on other displays, the native views, the screens and calls of native plugins, the links that open the app, the accessibility tree of the platform, the audio output and input with their session and route, the crash reports, the background tasks and the events of the process, which reach only the engine of the window. The input of the player, the text input of the platform and the gamepads reach it only through the host while it has the focus, as the next section explains. Where the app asks its window for something, the request holds for its surface alone:

| Request | What the embedded app gets |
| --- | --- |
| Title | Kept in `runtime.title`, which the host shows where it names the app and a `runtimeView` gives screen readers as its label. |
| Fullscreen | Kept in `runtime.fullscreen`, so the host may show the surface over its whole window, and granted. A fullscreen on a named display or in a mode is unsupported. |
| Cursor | Kept in `runtime.cursor`, which a `runtimeView` shows while the pointer is over it. |
| Mouse modes | `normal` and `hidden` are kept in `runtime.mouseMode`, and the modes that hold the pointer in place or inside the window are unsupported. |
| Orientation | The `orientation` of its `haylen.json`, or the lock it asked for, is kept in `runtime.orientation`, which the host turns the surface to. |
| Keeping the screen on | Unsupported, since the screen belongs to the host. |

Each change of these requests reaches the host as the event `window` of the runtime, with every request in one table, so the host follows a fullscreen without reading the properties in every frame.

An embedded app reaches native code through `ffi`, `process` and `haylen.native` only when the option `nativeAccess` asks for it and the host reaches native code itself, in every language of the host, as `haylen.launch` does for the apps it launches.

## Showing it in a GUI

The UI component `runtimeView` shows an embedded app in a GUI and hands it the input of the player, as a window hands an app its input. The property `runtime` names the app by its number, `runtime.id`, so a GUI described in JSON or built again by the app finds the same app. By default the view gives the app its own size, pixel density and safe area, so the app lays out for the space that it has, as a window that resizes. With `fit = 'contain'`, `'cover'` or `'fill'` the app keeps the size that the host gives it, such as a phone screen in an editor, and its picture fits the view whole, fills it or stretches to it, over black.

```lua
local embedded = require('haylen.embedded')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local preview = embedded.newRuntime(storage.root() .. '/projects/racer', {width = 360, height = 640, pixelDensity = 2, owner = self})
preview:start()

self.gui = ui.mount(ui.row{
    ui.column{grow = 1, ui.label{text = 'Racer'}},
    ui.runtimeView{id = 'preview', runtime = preview.id, fit = 'contain', grow = 2, keys = {'f1'}, onKey = function(event)
        if event.down then
            preview:restart()
        end
    end},
}, {owner = self})
```

The mouse, fingers and pens that land on the view reach the app in the pixels of its surface, with the moves of the mouse that hovers it and the wheel over it, and a finger that the app follows never scrolls an area around the view. A press on the view, or a move of the focus onto it with the keyboard, a gamepad or a remote, gives the app the focus, which `runtime.focused` tells. While the app has the focus it hears every key, the characters that the keys type and the gamepads of the host, whose buttons and sticks then reach neither the UI around the view nor the game of the host, and a text field of the app edits through the text input of the host, so the input methods, the composition and the on-screen keyboard of the system work there as in the host. The gamepads stay connected to the app at rest while it lacks the focus, so it reads their names and labels, and its rumble reaches a gamepad only while it has the focus.

When the app loses the focus, because the focus moved to another control, the view stopped drawing, the host paused the app or the window of the host lost the focus, every key, button and finger that went down in the app goes up, so it never holds an input that the person let go of elsewhere. The host keeps a way out: the back button of the platform, such as the back of Android or the Menu button of a TV remote, goes to the host, as do the keys that the property `keys` of the view names and the navigation actions that its `actions` names, which the host hears through the events `key` and `action` of the node. A host that shows a game on a phone often names nothing and shows the view over its whole window while `runtime.fullscreen` is set, with a button of its own that leaves the game.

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

## Development and plugins

An embedded app that the option `developmentServer` of `embedded.newRuntime` opens with the address of a development server plays in development with a session of its own, as an app that `haylen.launch` launches with the same option does: the server sends it the files that the developer saves, which reload in place, the Lua debugger and the console of `haylen app run` reach it, and its package plays under an overlay that takes the files. An editor runs the app that it edits this way while the editor itself plays as it ships. A halt of the debugger in the embedded app holds the frame thread, which the host shares, so the host stops too until the editor lets the app go on, on the platforms where frames halt at all. An app that the embedded app launches with a development server gets a session of its own too, and an embedded app without the option has none.

```lua
local embedded = require('haylen.embedded')
local storage = require('haylen.storage')

local game = embedded.newRuntime(storage.root() .. '/projects/racer', {developmentServer = 'ws://192.168.0.10:8000/haylen/development?token=run', owner = self})
game:start()
```

The engine parts of the native plugins that the program links in, or that the desktop player loads, join the engine of an embedded app for the plugins that its `haylen.json` lists, as they join every engine of the program, each engine with [an object of the part of its own](../core/plugins.md#the-object-of-a-definition), and stay out of an embedded app that does not list them. A plugin that the embedded app lists and whose engine part the program lacks runs its Lua API alone, as on a platform without a native part of the plugin.

An engine part never reaches the services of the window of the host in an embedded app, such as `haylen.platform.Window`, `haylen.platform.NativeCalls` and `haylen.platform.Streams`. A plugin that can work without one of them requires it as [optional](../core/plugins.md#services) and checks its object before it calls it. A plugin that requires one without that mark, or that wraps one, stops the embedded app with a sentence that names the plugin and the service, and the host keeps running.

```cpp
void define(haylen::core::PluginDefinition& definition) override {
    definition.setId("app.presence");
    definition.require(haylen::platform::WindowClient::kName, window, haylen::core::PluginDefinition::Need::Optional);
}

void start(haylen::core::Engine& engine) override {
    if (window.table == nullptr) {
        return;
    }

    followWindow(engine);
}
```

## Failures stay inside

An error of the embedded app shows its error screen in its texture and reaches the host as the event `error`, with the same report as the event `appErrorRaised` of the app that raised it. The host keeps running, and `runtime:restart()` starts the app again. A quit of the embedded app stops it alone and reaches the host as the event `quit` with its status.

The Lua of an embedded app always runs with an execution budget, whether or not the host runs in development: a frame or another entry of the engine whose code runs longer than the option `executionBudget`, or a Lua state that holds more than the option `memoryBudget`, stops the embedded app with an error of the code `executionBudget` or `memory`. The time that an embedded app runs never counts against the budget of the host. A native crash or the memory of the system that runs out still ends the whole process, as it ends any app.

The lines that the embedded app writes to the log on its frame thread reach the host as the event `log`, and the log of the process shows them too.

## Recording and replaying its input

A runtime records what its app hears and plays it back later, so a test repeats the same run of an app and a report of a defect carries the steps that lead to it. The method `runtime:startRecording()` keeps the input of every frame with the seconds that the frame advanced, and `runtime:stopRecording()` returns the recording, whose `recording:encode()` is a JSON document for a file. The method `runtime:playAsync(recording)` hands the app the same input in the same frames, one recorded frame in each frame of the host, while the input of the player stays outside.

An app plays the same frames again when it starts from the same place, so start the recording and the replay right after `runtime:start()` or `runtime:restart()`, and when nothing else that it reads changes: give its random numbers a seed, and let the time of the day, the storage and the network be the same in both runs. The positions of the input count in the pixels of the surface, so the app keeps its size while it records, and a recording plays only on a surface of the same size. Show such an app in a `runtimeView` with a `fit` other than `'resize'`.

A test compares the last frame of the replay with a picture that it keeps. The option `capture` resolves the promise with exactly that frame, and `image:compare` tells whether it matches within a tolerance and where it does not:

```lua
local haylen = require('haylen')
local assets = require('haylen.assets')
local embedded = require('haylen.embedded')
local graphics = require('haylen.graphics')

haylen.spawn(function()
    local app = embedded.newRuntime('/projects/racer', {width = 480, height = 320, pixelDensity = 2, owner = self})
    app:start()
    local recording = embedded.decodeRecording(assets.bytes('recordings/first-level.json'))
    local image = app:playAsync(recording, {capture = true, owner = self}):await()
    local reference = graphics.decodeImage(assets.bytes('recordings/first-level.png'))
    local result = image:compare(reference, {tolerance = 4, share = 0.001})
    if not result.matches then
        print(result.differing .. ' pixels differ.')
    end
end, {owner = self})
```

## Looking inside it

The [developer console](../tools/developer-tools.md#the-developer-console) of an embedded app takes lines from the host through `runtime:runCommandAsync(line)`, while the console of the host takes lines or the option `console` turns it on. In the terminal of `haylen app run`, the command `runtimes` of the host lists its embedded apps, and `runtime 1 guiTree` runs the line `guiTree` in the embedded app with the number 1 and writes the answer to the log, so every command, such as those of the [GUI inspector](../tools/developer-tools.md#the-gui-inspector), reaches an embedded app on every platform.

## What a run leaves behind

An embedded app counts the objects that it makes: the textures, sounds, fonts, GUIs, tweens, bodies and owners of its engine, the values that its Lua binds and the buffers, images and programs of the GPU. Once its engine closed, whatever still lives is a leak, which something outside the app holds, such as a plugin of the process that keeps a texture of an app that ended. The property `runtime.leaks` lists these objects by kind, and the log names them in a warning. The list is empty after a run that let go of everything, which a test of a plugin or of an editor checks after `runtime:stop()`.

## Lifetime

A runtime starts stopped. The method `runtime:start()` reads the package again and starts the app, `runtime:stop()` closes its engine, `runtime:pause()` sends it to the background and `runtime:resume()` brings it back. When the host goes to the background, every embedded app goes with it. The method `runtime:destroy()` ends the app and its texture, which the owner of the runtime also does when it ends, and the host destroys every embedded app it runs when it stops or restarts.

## C++

A C++ app makes an embedded app through the plugin `platform::EmbeddedRuntimesPlugin`, which returns a `platform::EmbeddedRuntime`. Its options also take the application that plays the package, so a C++ host runs a C++ app of its program. Without it the application of the program plays the package, and a program that has none, such as a tool, fails the embedded app with a sentence that asks for the option `createApplication`. The method `handleEvent` hands the app input in the pixels of its surface, `setFocused` gives it the input of the player or takes it away, which releases what went down in it, and `setPlacement` tells it where its picture lies on the screen in framebuffer pixels, which places the text field that it edits for the input methods of the system. The `runtimeView` does all three, and the number of `getId` finds the app through `EmbeddedRuntimesPlugin::find`. Its signals tell of its lines, its errors, its status, its requests of the window, its messages and its quit. The methods `startRecording`, `stopRecording` and `play` record and replay its input as a `platform::EmbeddedRecording`, whose callback runs right after the last recorded frame, so a `capture` that starts there shows that frame, `graphics::ImageComparison` compares it with a reference, `runCommand` runs a line on its console, and `getLeaks` lists what its last run left behind. The embedded app finds `platform::EmbeddedHostPlugin`, which sends messages to the host and hears its messages.

```cpp
void PreviewPlugin::start(haylen::core::Engine& engine) {
    haylen::platform::EmbeddedRuntime::Options options;
    options.package = haylen::io::Package::open("projects/racer");
    options.size = {360.0F, 640.0F};
    options.pixelDensity = 2.0F;
    preview = engine.getService<haylen::platform::EmbeddedRuntimesPlugin>().create(std::move(options));
    preview->failed.connect([](const haylen::core::AppError& error, std::string_view phase) {
        haylen::core::Log::warning("The preview stopped in its {} phase: {}", phase, error.getMessage());
    }, {.owner = getLifetime()});
    preview->start();
}
```

## From a plugin

A plugin of any language runs apps through the service `haylen.platform.EmbeddedApps` of the [plugin contract](../tools/contract.md), whose C++ client is `platform::EmbeddedAppsClient`. The function `open` takes the path of a package or the package itself as a `haylen.io.Package`, such as one that the plugin keeps in memory, with the options of `embedded.newRuntime`, and a listener that hears the status, the lines, the errors, the messages, the requests of the window and the quit of the app as one struct. The handle that it returns goes to `start`, `stop`, `restart`, `pause`, `resume`, `setSurface`, `send` and `close`, and `getState` tells what the app is now. The scripts of the app reach native code only when the plugin asks for it and those of the app around it do, as in Lua.

The function `getTexture` returns the texture of the app as a handle of `haylen.graphics.Textures`, which a draw list draws and which `getInstance` hands to a script. A new size gives the app a new texture. The UI shows the app with its input in a `runtimeView` whose property `runtime` is the `id` of the state, and a plugin that shows the app itself hands it the input with `focus`, `blur`, `setPlacement` and `postInput`.

```cpp
using haylen::platform::EmbeddedAppsClient;

void MiniGames::play(std::string_view path) {
    apps = engine.getClient<EmbeddedAppsClient>();
    game = apps.open({.path = path, .surface = {.size = {360.0F, 640.0F}, .pixelDensity = 2.0F}}, haylen::core::ContractCallback::make<EmbeddedAppsClient::Event>([this](const EmbeddedAppsClient::Event& event) { hear(event); }), owner);
    apps.start(game);
    texture = apps.getTexture(game, owner);
}

void MiniGames::hear(const EmbeddedAppsClient::Event& event) {
    if (event.kind == EmbeddedAppsClient::EventKind::Message && event.name == "score") {
        saveScore(event.data);
    }
}
```

A plugin of the embedded app talks to the app around it through `haylen.platform.HostApp`, with `send` and `listen`. No plugin provides that service in an app that no other app runs, so a plugin that also works alone requires it as [optional](../core/plugins.md#services).

A plugin whose functions hand native code to scripts, such as the calls of a system library, asks `hasNativeAccess` of `haylen.core.App` first and refuses them to an app without that access, as the engine refuses `ffi`, `process` and `haylen.native`.

## Limits

Embedded apps draw through the GPU device of the host. A lost device gives way to a new one, on which the host and its embedded apps go on with their state, as the [RHI guide](../graphics/rhi.md#lost-devices) describes. Each app hears its own `graphicsRestored` with the textures, the render targets and the buffers of that app that came back empty.

The app around an embedded app hands it the text of its field after every edit, without the part that an input method still composes. So the field of an embedded app does not underline what is being composed, and an undo in it may stop at letters in the middle of a word that the person composed, such as one of Japanese. In the app itself, and in every app that runs alone, a composed word is one step.
