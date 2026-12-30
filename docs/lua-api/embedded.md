# 📖 `haylen.embedded`

The module `haylen.embedded` runs apps inside the app, each with an engine, a Lua state, a package and storage of its own, which draws into a texture that the app shows like any texture. An editor runs the app that it edits this way, a launcher shows a live preview of an app, and a tutorial runs a small app next to its text. The same module lets an app that another app runs talk to the app around it. The [embedded apps guide](../platform/embedded-apps.md) explains what an embedded app shares with the app around it and what it does not.

```lua
local embedded = require('haylen.embedded')
```

## Functions

### embedded.newRuntime(path, options)

Makes an [`EmbeddedRuntime`](#embeddedruntime) for the app package at a path of the file system, a folder or a zip file that holds `haylen.json`, such as a project that an editor keeps in the storage of the app. It opens the package at once, and the app starts with [`runtime:start()`](#runtimestart).

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | number | `640`, `360` | The size of the surface of the app in points, which the app sees as the size of its window. |
| `pixelDensity` | number | `1` | The pixels in each point of the surface. The texture holds `width * pixelDensity` by `height * pixelDensity` pixels, up to 8192 on each side. |
| `safeArea` | table | `{left = 0, top = 0, right = 0, bottom = 0}` | The insets of the safe area of the surface in points, which the app reads as the safe area of its window. |
| `arguments` | list of strings | `{}` | The launch arguments of the app, which it reads with `haylen.launchArguments()`. |
| `nativeAccess` | boolean | `false` | Whether the app reaches native code through `ffi`, `process` and `haylen.native`. It does only when the app around it reaches native code too. |
| `executionBudget` | number | `5` | The seconds that the code of the app may run each time the engine enters it, such as for one frame, from 0.1 to 600, before the app stops with an error. |
| `memoryBudget` | integer | `268435456` | The bytes that the Lua state of the app may hold, from 16 to 4096 megabytes, before the app stops with an error. |
| `bus` | string | `'master'` | The bus of the mixer of [`haylen.audio`](audio.md) that the sound of the app plays through. |
| `developmentServer` | string | `''` | The address of a development server, starting with `ws://` or `wss://`, which gives the app a development session of its own with hot reload and the Lua debugger, as the [embedded apps guide](../platform/embedded-apps.md#development-and-plugins) explains. |
| `console` | boolean | the console of the app around it | Whether the [developer console](debug.md#console) of the app runs the lines of [`runtime:runCommandAsync`](#runtimeruncommandasyncline-options). Without the option it does while the console of the app around it takes lines, in development runs and with `debug.console` of its `haylen.json`. |
| `owner` | table or userdata | the [default owner](events.md#owners) | The owner that destroys the app when it ends. Without one the app lasts until [`runtime:destroy`](#runtimedestroy) or until the app around it stops, whether or not Lua still holds it. |

```lua
local embedded = require('haylen.embedded')
local storage = require('haylen.storage')

local preview = embedded.newRuntime(storage.root() .. '/projects/racer', {width = 360, height = 640, pixelDensity = 2, owner = self})
preview:start()
```

### embedded.decodeRecording(bytes)

Reads the bytes that [`recording:encode()`](#recordingencode) wrote and returns an [`EmbeddedRecording`](#embeddedrecording), which [`runtime:playAsync`](#runtimeplayasyncrecording-options) plays.

```lua
local assets = require('haylen.assets')
local embedded = require('haylen.embedded')

local recording = embedded.decodeRecording(assets.bytes('recordings/first-level.json'))
print(recording.frames .. ' frames of ' .. recording.duration .. ' seconds')
```

### embedded.hosted()

Returns `true` when another app runs this app inside it.

```lua
local embedded = require('haylen.embedded')

if embedded.hosted() then
    embedded.send('ready', {version = 1})
end
```

### embedded.send(name, data)

Sends the app that runs this app a message, which it hears through the event `message` of its [`EmbeddedRuntime`](#embeddedruntime) after the frame of this app ends. The data is any value that JSON holds. It raises an error when no app runs this app.

```lua
local embedded = require('haylen.embedded')

embedded.send('score', {points = 120, level = 3})
```

### embedded.on(event, fn, options)

Listens to the event `message` of the app that runs this app, whose listener receives the name and the data of each message at the start of the frame after the app around it sent it. A listener with an `owner` ends with it, and an app that no app runs hears nothing. Returns a `Connection`.

```lua
local embedded = require('haylen.embedded')
local scene = require('haylen.scene')

embedded.on('message', function(name, data)
    if name == 'openLevel' then
        scene.replace(require('scenes.level'), {level = data.level})
    end
end, {owner = self})
```

## EmbeddedRuntime

An `EmbeddedRuntime` is an app that runs inside the app, which [`embedded.newRuntime`](#embeddednewruntimepath-options) makes. Its frames run at the start of every frame of the app around it, so the texture holds the frame of the embedded app before the app around it draws. It reaches the services that every app of the process shares, such as the system information, the network and the clipboard, and never the window, the native views, the links or the audio output of the app around it. An error, a loop that never ends, a leak of its Lua or a quit stops the embedded app alone, while a native crash or the memory of the system that runs out ends the whole process. Two values compare equal with `==` when they refer to the same app.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `id` | integer | read | The number of the app among the embedded apps of the app, which the property `runtime` of a [`runtimeView`](ui.md#uiruntimeviewproperties) names. |
| `focused` | boolean | read | Whether the app has the input of the player, which a `runtimeView` gives it while it has the focus, as the [embedded apps guide](../platform/embedded-apps.md#showing-it-in-a-gui) explains. |
| `state` | string | read | `'stopped'` before the app started and after it stopped or quit, `'running'`, or `'paused'` while it is in the background. |
| `destroyed` | boolean | read | Whether [`runtime:destroy()`](#runtimedestroy) ran. |
| `texture` | Texture or `nil` | read | The texture that the app draws into, which keeps the last frame of the app while it is stopped, and `nil` once the app was destroyed. A resize gives it a new texture. |
| `width`, `height` | number | read | The size of the surface in points. |
| `pixelDensity` | number | read | The pixels in each point of the surface. |
| `safeArea` | table | read | The insets of the safe area of the surface in points, `{left, top, right, bottom}`. |
| `exitStatus` | integer | read | The status that the app quit with, or `0` before it quits. |
| `title` | string | read | The title that the app gives its window, which the app around it shows where it names the app. |
| `fullscreen` | boolean | read | Whether the app asked for fullscreen, which holds for its surface, so the app around it may show the surface over the whole window. |
| `cursor` | string | read | The cursor that the app shows over its surface, with the names of [`window.setCursor`](window.md#windowsetcursorname). |
| `mouseMode` | string | read | `'normal'` or `'hidden'`, as the app asked for the pointer over its surface. |
| `orientation` | string | read | The orientation of the app, `'landscape'`, `'portrait'` or `'any'`, which the app around it turns the surface to. It is the `orientation` of the `haylen.json` of the app once it started, until the app locks another with [`window.lockOrientationAsync`](window.md#windowlockorientationasyncorientation-options), and `'any'` before the first start. |
| `recording` | boolean | read | Whether [`runtime:startRecording()`](#runtimestartrecording) records the input of the app. |
| `playing` | boolean | read | Whether the app plays a recording. |
| `leaks` | list of tables | read | What the last run of the app left behind once its engine closed, as `{name, count, bytes}` for each kind of object, such as `Texture`, `Sound`, `Gui`, `Owner` or `GpuBuffer`. Something outside the app still holds these objects, such as a plugin of the process. The list is empty while the app runs and after a run that let go of everything. |

```lua
local embedded = require('haylen.embedded')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local preview = embedded.newRuntime('/projects/racer', {width = 320, height = 180, pixelDensity = 2})
preview:start()

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        if preview.texture then
            graphics2d.draw(preview.texture, 20, 20, {width = preview.width, height = preview.height, pivotX = 0, pivotY = 0})
        end
        graphics2d.drawText(nil, preview.title .. ' is ' .. preview.state, 20, 210)
    end,
})
```

### runtime:start()

Starts the app from its package, which it reads again, so a change of its files shows. A package that cannot open or a `haylen.json` that is invalid shows the error screen of the app in its texture and reports the event `error`. Raises an error while the app runs.

```lua
local embedded = require('haylen.embedded')

local runtime = embedded.newRuntime('/projects/racer')
runtime:start()
```

### runtime:stop()

Stops the app and closes its engine. The texture keeps the last frame, and the app runs again with `runtime:start()`.

```lua
runtime:stop()
```

### runtime:restart()

Stops the app when it runs and starts it again from its package, as an editor does once the person saved a file.

```lua
runtime:restart()
```

### runtime:pause()

Sends the app to the background, where it runs as the lifecycle options of its `haylen.json` say an app in the background runs. The app runs in the background with the app around it too.

```lua
runtime:pause()
```

### runtime:resume()

Brings the app back to the foreground.

```lua
runtime:resume()
```

### runtime:destroy()

Stops the app and lets go of its texture. The methods `destroy`, `stop`, `stopPlaying`, `stopRecording` and `on` work as before, every other one raises an error, and `texture` is `nil`. The owner of the app destroys it when it ends, and the app around it destroys every app it runs when it stops.

```lua
runtime:destroy()
```

### runtime:resize(width, height, options)

Gives the surface a new size in points, and with the options `pixelDensity` and `safeArea` a new pixel density and safe area, which keep their values when the options leave them out. The app hears that its window resized in its next frame and draws into a new texture of the new size.

```lua
local events = require('haylen.events')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

events.on('windowResized', function()
    local area = viewport.visibleRect()
    runtime:resize(area.width / 2, area.height, {pixelDensity = window.pixelDensity()})
end, {owner = self})
```

### runtime:send(name, data)

Sends the app a message, which it hears through [`embedded.on('message', ...)`](#embeddedonevent-fn-options) at the start of its next frame. The data is any value that JSON holds. Raises an error while the app does not run.

```lua
runtime:send('openLevel', {level = 2})
```

### runtime:captureAsync(options)

Returns a promise that resolves with an `Image` of the last frame of the app, read back from the GPU. The options take an `owner` and a `cancel`, and the promise rejects with the code `cancelled` when either ends first.

```lua
local haylen = require('haylen')
local storage = require('haylen.storage')

haylen.spawn(function()
    local image = runtime:captureAsync({owner = self}):await()
    local png = image:encodePngAsync():await()
    storage.writeTextAsync('previews/racer.png', png):await()
end, {owner = self})
```

### runtime:startRecording()

Records the input that the app hears from its next frame on, with the seconds of each frame and the frame rate of the app around it, until [`runtime:stopRecording()`](#runtimestoprecording): its keys, characters, presses, fingers, pens, wheels and edits of text fields, the focus that it gains and loses, and its gamepads. A recording that starts right after `runtime:start()` or `runtime:restart()` plays back from the same place. Raises an error while the app does not run, records already or plays a recording.

```lua
runtime:restart()
runtime:startRecording()
```

### runtime:stopRecording()

Ends the recording and returns it as an [`EmbeddedRecording`](#embeddedrecording). The positions of a recording count in the pixels of the surface, so an app whose surface took another size since the recording started ends the recording with an error. A capture that starts in the same frame shows the last recorded frame.

```lua
local haylen = require('haylen')
local storage = require('haylen.storage')

local recording = runtime:stopRecording()
haylen.spawn(function()
    storage.writeTextAsync('recordings/first-level.json', recording:encode()):await()
    local reference = runtime:captureAsync({owner = self}):await()
    storage.writeTextAsync('recordings/first-level.png', reference:encodePng()):await()
end, {owner = self})
```

### runtime:playAsync(recording, options)

Plays a recording in the next frames of the app, one recorded frame in each. A frame advances the app by the seconds that it recorded and hands it the input that it heard then, while the input of the player and the gamepads of the app around it reach the app no more. A paused app holds the recording. The function returns a promise that resolves once the last frame played, and rejects with the code `cancelled` when `runtime:stopPlaying()`, a resize or the end of the app stopped it before. An app that quits in the last frame still hands over the image of `capture`, while an app that a listener of its log, its errors or its messages destroys in that frame rejects it the same way. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `capture` | boolean | `false` | Resolves the promise with an `Image` of the last recorded frame instead of `true`, before the app goes on with its live input. |
| `owner` | table or userdata | the default owner | The owner that stops the recording when it ends. |
| `cancel` | Cancellation | none | The cancellation that stops the recording. |

Raises an error while the app does not run, records or plays already, and for a recording of a surface of another size.

```lua
local haylen = require('haylen')
local graphics = require('haylen.graphics')

haylen.spawn(function()
    runtime:restart()
    local image = runtime:playAsync(recording, {capture = true, owner = self}):await()
    local result = image:compare(reference, {tolerance = 4, share = 0.001})
    print(result.matches and 'The app draws the same picture.' or result.differing .. ' pixels differ.')
end, {owner = self})
```

### runtime:stopPlaying()

Stops the recording that plays, which rejects the promise of `runtime:playAsync` with the code `cancelled`. The app lets go of every key, button and finger that the recording left down and hears the player again. It does nothing while no recording plays.

```lua
runtime:stopPlaying()
```

### runtime:runCommandAsync(line, options)

Runs a line on the [developer console](debug.md#console) of the app at the start of its next frame, such as `guiTree`, which lists the nodes of its GUIs. Returns a promise that resolves with a table `{ok, output}`, whether the line worked and what it printed. A line that the app stops before it ran resolves with `ok` as `false`. The options take an `owner` and a `cancel`. Raises an error while the app does not run.

```lua
local haylen = require('haylen')

haylen.spawn(function()
    local answer = runtime:runCommandAsync('guiTree', {owner = self}):await()
    print(answer.output)
end, {owner = self})
```

### runtime:on(event, fn, options)

Listens to an event of the app, which the [events](#events) list. A listener with an `owner` ends with it. Returns a `Connection`.

```lua
runtime:on('error', function(report)
    print(report.file .. ':' .. report.line .. ': ' .. report.message)
end, {owner = self})
```

## EmbeddedRecording

An `EmbeddedRecording` holds the input that an embedded app heard in every frame of a run with the seconds of each frame. An app that starts the same way and reads nothing else that changes from run to run, such as the time of the day, an answer of the network or random numbers without a seed, plays the same frames from it again.

### Properties of a recording

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | integer | read | The size in pixels of the surface of the app that was recorded, which the app that plays the recording has too. |
| `frames` | integer | read | The number of frames, up to 2097152. |
| `duration` | number | read | The seconds that all the frames advance. |

```lua
print(string.format('%d frames of %.1f seconds at %dx%d', recording.frames, recording.duration, recording.width, recording.height))
```

### recording:encode()

Returns the recording as a string that holds a JSON document, for a file of a test or of a report of a defect, which [`embedded.decodeRecording`](#embeddeddecoderecordingbytes) reads.

```lua
local storage = require('haylen.storage')

storage.writeText('recordings/first-level.json', recording:encode())
```

## Events

The method [`runtime:on`](#runtimeonevent-fn-options) listens to these events, which reach Lua on the frame thread after the frame of the embedded app ended, in the order log, error, message and window.

| Event | When | Data |
| --- | --- | --- |
| `log` | The app wrote a line to the log on its frame thread. | A table `{level, text}`, with a level of [`haylen.log`](log.md) and the line as it was printed, with its time and its level. |
| `error` | An error stopped the app, whose error screen shows in its texture. | The report `{code, phase, message, file, line, traceback, frames}` of the error, with the fields of the event `appErrorRaised` of [`haylen.events`](events.md), where `code` is `'executionBudget'` for code that ran longer than the option `executionBudget` and `'memory'` for a Lua state that passed the option `memoryBudget`, and `phase` is `'startup'` for an app whose engine did not start. |
| `stateChanged` | The [`state`](#properties) of the app changed. | The new state. |
| `message` | The app sent a message with [`embedded.send`](#embeddedsendname-data). | The name and the data. |
| `windowChanged` | The app changed what it asks of its window, such as its title or fullscreen. | A table `{title, fullscreen, cursor, mouseMode, orientation}` with the values of the properties of the same names. |
| `quit` | The app quit. | The status that it quit with. |

```lua
local embedded = require('haylen.embedded')

local runtime = embedded.newRuntime('/projects/racer', {owner = self})
local lines = {}
runtime:on('log', function(line) lines[#lines + 1] = line.text end, {owner = self})
runtime:on('quit', function(status) print('The app quit with ' .. status .. '.') end, {owner = self})
runtime:on('message', function(name, data) print(name, data.points) end, {owner = self})
runtime:on('windowChanged', function(requests) print('The app asks for fullscreen: ' .. tostring(requests.fullscreen) .. '.') end, {owner = self})
runtime:start()
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | The options of `embedded.newRuntime`, `embedded.on`, `runtime:resize`, `runtime:captureAsync`, `runtime:playAsync`, `runtime:runCommandAsync` or `runtime:on` hold another key. |
| `No app package is at "<path>". Name a folder or a zip file that holds "haylen.json".` | The path of `embedded.newRuntime` names nothing. |
| `The development server "<address>" is not an address that starts with "ws://" or "wss://".` | The option `developmentServer` of `embedded.newRuntime` names another kind of address. |
| `An embedded app needs a size and a pixel density that are positive numbers.` | A size or a pixel density of `embedded.newRuntime` or `runtime:resize` is zero, negative or not finite. |
| `The surface of an embedded app is <width> by <height> pixels. Give it a size whose sides in pixels run from 1 to 8192.` | The size times the pixel density makes a surface larger than a texture of the app holds. |
| `The execution budget of an embedded app must be from 0.1 to 600 seconds.` | The option `executionBudget` is out of range. |
| `The memory budget of an embedded app must be from 16 to 4096 megabytes.` | The option `memoryBudget` is out of range. |
| `The mixer of the app has no bus "<bus>" for the sound of the embedded app. Name a bus that the app made, such as "master".` | The option `bus` names a bus that the mixer does not have. |
| `The embedded app runs already. Stop it before starting it again.` | The method `runtime:start` ran while the app runs. |
| `The embedded app does not run, so no message reaches it. Start it first.` | The method `runtime:send` ran while the app does not run. |
| `The embedded app does not run, so no input of it can be recorded. Start it first.` | The method `runtime:startRecording` ran while the app does not run. |
| `The embedded app records its input already. End that recording before starting another one.` | The method `runtime:startRecording` ran twice. |
| `The embedded app plays a recording, so its input cannot be recorded. Wait until the recording ends or stop it.` | The method `runtime:startRecording` ran while a recording plays. |
| `The embedded app records no input. Start a recording first.` | The method `runtime:stopRecording` ran without a recording. |
| `The surface of the embedded app took another size during the recording, whose positions count in the pixels of one size. Keep the size of the app while it records.` | The app resized between `runtime:startRecording` and `runtime:stopRecording`. |
| `The embedded app does not run, so it plays no recording. Start it first.` | The method `runtime:playAsync` ran while the app does not run. |
| `The embedded app plays a recording already. Stop it before playing another one.` | The method `runtime:playAsync` ran while a recording plays. |
| `The embedded app records its input, so it plays no recording. End the recording first.` | The method `runtime:playAsync` ran while the app records. |
| `The recording was made on a surface of <width> by <height> pixels, and the surface of the embedded app is <width> by <height>. Give the app the size and the pixel density of the recording.` | The recording of `runtime:playAsync` comes from another size. |
| `The recording of an embedded app was made by another version of Haylen. Record the run again.` | The bytes of `embedded.decodeRecording` hold another format. |
| `The embedded app does not run, so its console runs no line. Start it first.` | The method `runtime:runCommandAsync` ran while the app does not run. |
| `The embedded app was destroyed, so it runs no more. Make another one.` | A method ran after `runtime:destroy`. |
| `The embedded app has no event "<event>". Its events are "log", "error", "stateChanged", "message", "windowChanged" and "quit".` | The method `runtime:on` names another event. |
| `The module "haylen.embedded" has no event "<event>". Its event is "message".` | The function `embedded.on` names another event. |
| `No other app runs this app inside it, so "embedded.send" has no app to send to. Check "embedded.hosted()" first.` | The function `embedded.send` ran in an app that no app runs. |
