# 📖 `haylen.bridge`

The module `haylen.bridge` connects Lua to native code. Use it to call a method that native code answers, to listen to events that native code sends and to reach the native part of a plugin. Use it for what the engine does not wrap, such as sign-in, purchases, sharing, opening links or vibrating. The engine wraps some services itself: what the device is and the clipboard live in [`haylen.system`](system.md). The [platform bridge guide](../platform/platform-bridge.md) explains how a call travels and how each platform answers it, the [plugin guide](../platform/plugins.md) shows how plugins use this module, and the [native code guide](../platform/native.md) compares the bridge with the other ways to reach native code.

```lua
local bridge = require('haylen.bridge')
```

## Functions

### Values that cross the bridge

Parameters, results and event payloads cross the bridge as JSON. Lua values become JSON by these rules:

- A table whose keys are the integers from `1` up, with no gaps, becomes an array. Any other table becomes an object, and an empty table becomes an empty object.
- A table that `json.array` or `json.object` of the `json` module marks becomes that kind, so `json.array()` sends an empty array.
- The keys of an object are strings. A number key becomes its text, and a key of another type raises `A <type> key cannot be converted to JSON.`.
- A function, a userdata or another value that JSON cannot hold raises `A <type> cannot be converted to JSON.`. The userdata that cross are the [`Bytes`](#bytes) mark and the views of [`dataview`](#data-views).
- A table nested deeper than 128 levels raises `Value is nested too deeply to convert to JSON.`.

JSON comes back to Lua by the same rules in reverse. A JSON `null` arrives as `nil`, and an integer too large for a Lua integer arrives as a float. Every array arrives with the marker of `json.array`, as the arrays of `json.decode` do, so an empty list stays an array when `json.encode` writes it or when it crosses the bridge again.

A string crosses as text, so it must hold UTF-8 to reach native code. Binary data, such as an image or a recording, crosses as a byte buffer next to the JSON instead. Mark the string with [`bridge.bytes(data)`](#bridgebytesdata), and it crosses as a buffer in its place. Every buffer that native code sends arrives as a Lua string in its place, in results and in events alike. Large data that changes often crosses as a [data view](#data-views) instead, memory that Lua and native code share without a copy.

Results and events reach Lua on the frame thread, at the start of a frame, before the app updates. The [platform bridge guide](../platform/platform-bridge.md#how-a-call-travels) shows the whole road.

### Calls

#### bridge.callAsync(method, payload, options)

Calls the method named `method` and returns a promise at once. The table `payload` holds the parameters, and it defaults to an empty object. Inside a coroutine, such as one that `async.spawn` or [`haylen.spawn`](haylen.md#haylenspawnfn-options) starts, `promise:await()` returns the result, or `nil`, the message and the [failure](#failures) of the call. Pass the promise to the combinators of `async`, such as `async.all` and `async.race`.

The result never arrives during `bridge.callAsync` itself. It arrives at the start of a later frame. Every call gets an id that is unique in the whole process. So an answer that comes after the app restarted, such as after a hot reload, never answers a call of the new app, and the engine drops it.

The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | owner | the default owner | The owner of the call, such as a scene. The call gives up when its owner ends, so no answer reaches an owner that is gone. A call without an owner, which a module makes at its top level in development, belongs to that module. |
| `cancel` | [`Cancellation`](haylen.md#cancellation) | none | The cancellation that gives the call up when the app cancels it. A cancellation that was cancelled already gives the call up before it starts, so native code never hears of it. |
| `timeout` | number | none | Seconds of real time after which the call fails with the code `timeout`. The time counts while the app is paused too, because the native side keeps working. |

A call that gives up fails with the code `cancelled` at the start of the next frame, and the native handler hears that the app gave the call up, so it may stop its work. A call that fails with `cancelled` never stops the app, while a call that fails any other way while nothing awaits its promise stops the app, as an [unobserved rejection](../core/lua.md#asynchronous-code) does.

An empty method name raises `A platform call needs a method name.`. A timeout that is not a positive number or that passes a year raises `The timeout of a bridge call is a positive number of seconds, at most a year.`, a `cancel` that is no cancellation raises `The option "cancel" takes a "haylen.Cancellation", which "haylen.newCancellation" makes, not a <type>.` before the call starts, and an unknown option raises `Unknown option "<key>".`.

```lua
local async = require('async')
local bridge = require('haylen.bridge')

async.spawn(function()
    local account, message, failure = bridge.callAsync('auth.signIn', {prompt = true}, {timeout = 60}):await()
    if account then
        print('Signed in as ' .. account.email .. '.')
    elseif failure.code == 'timeout' then
        print('The sign-in took too long.')
    else
        print('The sign-in failed: ' .. message)
    end
end)
```

A scene gives up the calls it no longer needs through its owner or a cancellation:

```lua
local bridge = require('haylen.bridge')
local haylen = require('haylen')
local scene = require('haylen.scene')

local Shop = haylen.class('Shop')

function Shop:enter()
    self.downloads = haylen.newCancellation()
    haylen.spawn(function()
        local levels = bridge.callAsync('store.downloadLevels', {pack = 2}, {owner = self, cancel = self.downloads}):await()
        print(levels and #levels or 'No levels.')
    end, {owner = self})
end

function Shop:stopDownloads()
    self.downloads:cancel()
end
```

#### bridge.send(method, payload)

Calls the method named `method` when nothing needs its answer, such as an analytics event. The table `payload` defaults to an empty object. The call goes to the same handler as `bridge.callAsync`. It returns nothing, makes no promise, never counts as pending and drops the answer. A failure of a send reaches the log as an error that names the method and the message of the failure. An empty method name raises `A platform call needs a method name.`.

```lua
local bridge = require('haylen.bridge')

bridge.send('analytics.logEvent', {name = 'levelStart', level = 3})
```

### Failures

The failure of a call is a table with three fields, which `promise:await()` returns after `nil` and the message:

| Field | Type | Meaning |
| --- | --- | --- |
| `message` | string | What went wrong, for people. It is the message that `await` returns too. |
| `code` | string | What went wrong, for code: the code that the native handler gave, a number as its digits, or one of the codes below, and `failed` for a handler that gave none. |
| `data` | any JSON value or `nil` | Details that the native handler added, such as a retry delay. |

The engine and the platforms fail calls with these codes:

| Code | When |
| --- | --- |
| `timeout` | The `timeout` of the call passed first. |
| `cancelled` | The owner of the call ended or its cancellation was cancelled. |
| `noHandler` | No handler answers the method. The message is `Nothing answers "<method>" on this platform. Check that "plugins" of "haylen.json" lists the plugin that adds it, that the plugin supports this platform and that the name is right.`. |
| `invalidJson` | Native code answered with text that is not JSON. The message is `The platform returned invalid JSON.`. JSON that nests deeper than 128 levels fails with it too and the message `JSON value is nested too deeply to push to Lua.`. |
| `invalidBytes` | Native code answered with JSON that refers to a byte buffer it did not send, with a message such as `The JSON refers to byte buffer 2, but only 1 came with it.`. |
| `invalidView` | Native code answered with a data view token that names no live view, with a message such as `The JSON names the data view 7, which is no longer alive.`. |
| `exception` | A Java, Kotlin, Swift or JavaScript handler threw an error without a code of its own. The field `data.type` names the class of the exception or the type of the error. |
| `unsupported` | The platform cannot serve the call, or the project of the app lacks what the call needs. That may be a permission of the Android manifest, a usage description of the `Info.plist` or an API of the browser. In the second case `data.missing` lists each missing requirement as `{kind, name, file, snippet}`, as the [plugin guide](../platform/plugins.md#requirements) describes. |
| `denied` | The person refused a permission that the call needs, or revoked it. The message names the permission and how to ask for it again, as the [plugin guide](../platform/plugins.md#permissions) describes. |

A native failure that is a string becomes the message. A failure object gives its `message`, `code` and `data`. A failure without a string `message`, such as `null` or a number, fails with `The native platform call failed without a message.`.

A task that raises a failure whose `code` is `cancelled`, such as the failure of a call that gave up, ends without the error screen, since the app asked for it.

```lua
local async = require('async')
local bridge = require('haylen.bridge')

async.spawn(function()
    local _, message, failure = bridge.callAsync('store.buy', {item = 'coins_100'}):await()
    if failure and failure.code == 'declined' then
        print('Try another card: ' .. message)
    elseif failure then
        print('The method store.buy failed with ' .. tostring(failure.code) .. ': ' .. failure.message)
    end
end)
```

### Byte buffers

#### bridge.bytes(data)

Returns a [`Bytes`](#bytes) value that marks the string `data` to cross the bridge as a byte buffer. Use it in the payload of a call or of a send. Plain strings cross as text, which must be UTF-8, so marking keeps binary data exact. A value that is not a string raises a bad argument error.

```lua
local assets = require('haylen.assets')
local async = require('async')
local bridge = require('haylen.bridge')

local photo = assets.bytes('photos/beach.png')

async.spawn(function()
    -- The photo crosses as bytes, the name stays text, and the thumbnail comes back as a Lua string of bytes.
    local saved, message = bridge.callAsync('gallery.save', {image = bridge.bytes(photo), name = 'beach.png'}):await()
    if saved then
        print('The thumbnail takes ' .. #saved.thumbnail .. ' bytes.')
    else
        print('The method gallery.save failed: ' .. message)
    end
end)
```

### Data views

A view of the Varn module [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md) crosses the bridge as a token that names its memory, so its bytes never move. Put one anywhere in the payload of a call or of a send, and every view that native code sends arrives as a `dataview` value in its place. The functions `texture:update(view)`, `graphics.newTexture(view)`, `graphics.newTexture(width, height, {pixels = view})` and `audio.newSound(view)` read a view in place. A view that was released raises `A data view that was released cannot cross the platform bridge.`. The [platform bridge guide](../platform/platform-bridge.md#data-views) explains who owns a view and how long it lives.

```lua
local async = require('async')
local bridge = require('haylen.bridge')
local dataview = require('dataview')
local graphics = require('haylen.graphics')

local texture = graphics.newTexture(320, 180, {dynamic = true})

async.spawn(function()
    -- The pixels arrive in a view of the memory of native code, which the texture uploads in place.
    local shot, problem = bridge.callAsync('device-camera.capture', {width = 320, height = 180}):await()
    if not shot then
        print(problem)
        return
    end
    texture:update(shot.pixels)

    -- Native code reads this view in place and may write into it.
    local samples = dataview.new(4096)
    bridge.callAsync('audio.analyze', {samples = samples}):await()
end)
```

### Plugins

#### bridge.plugins()

Returns a list with one table per plugin that `haylen.json` lists, each after the plugins that the `dependencies` of its `plugin.json` name and otherwise in the order of their ids. Each table has these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | string | The id of the plugin. |
| `version` | string | The `version` of its `plugin.json`. |
| `native` | boolean | Whether the native part of the plugin runs on this platform. It is `true` when the platform loaded the native part, or when the [engine part](../platform/plugins.md#engine-parts) of the plugin joined the plugin set of the engine. |

A `plugin.json` in the package that is not a JSON object raises `The file "<path>" of the package is not a JSON object.`, and one without a version raises `The file "<path>" of the package has no version.`.

```lua
local bridge = require('haylen.bridge')

for _, plugin in ipairs(bridge.plugins()) do
    print(plugin.id .. ' ' .. plugin.version .. (plugin.native and '' or ' without its native part'))
end
```

#### bridge.plugin(id)

Returns the [`NativePlugin`](#nativeplugin) handle of the plugin `id` that `haylen.json` lists. The Lua modules of a plugin use it to reach its native part. An id that `haylen.json` does not list raises `The plugin "<id>" is not among the plugins of "haylen.json".`.

```lua
local bridge = require('haylen.bridge')

local ads = bridge.plugin('ads')
print(ads.id, ads.version, ads.native, ads.parameters.testMode)
```

#### bridge.screenShowing()

Returns `true` while the [screen](#screens) of a plugin shows over the app, whichever app of the process opened it. It is `true` from the moment the app asked for the screen. A screen that waits for the app to be `'active'` does not show yet, so it does not count. An app that restarted under a screen starts covered, and this function tells it why. The end of that screen arrives as `screenRestored`.

```lua
local bridge = require('haylen.bridge')
local haylen = require('haylen')

if bridge.screenShowing() then
    print('A screen of a plugin still shows. Covered: ' .. tostring(haylen.appCovered()) .. '.')
end
```

### Screens

A screen is native UI of a plugin that takes over the app until it ends with one result, such as a paywall, a sign-in flow or a payment page. The [plugin guide](../platform/plugins.md#plugin-screens) explains how a screen covers the app, waits for it to be active and survives a restart. This section lists the API.

The method `handle:openScreenAsync(name, input, options)` opens the screen `name` with `input`. The input defaults to an empty object and crosses like the payload of a call, bytes included. The method returns a promise at once. Its `await` returns the result of the screen, or `nil`, the message and the [failure](#failures).

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `state` | any JSON value without bytes | none | A value that the platform keeps with the screen, where it survives the end of the process. The platform hands it back with a restored end. |
| `opaque` | boolean | `true` | Whether the screen hides the app completely. The engine draws nothing under an opaque screen and keeps the last frame on screen. Under a screen that lets the app show through, such as a sheet, it draws the halted app once and keeps that frame. On Apple platforms a controller with the automatic presentation style presents full screen for an opaque screen and as a sheet otherwise. |
| `owner` | owner | the default owner | The owner of the screen, which gives the screen up when it ends. |
| `cancel` | [`Cancellation`](haylen.md#cancellation) | none | The cancellation that gives the screen up, and the platform dismisses it. |
| `timeout` | number | none | Seconds of real time after which the screen fails with the code `timeout`, and the platform dismisses it. Without it a screen has no time limit. |

A screen fails with the codes of [failures](#failures) and with these:

| Code | When |
| --- | --- |
| `busy` | Another screen shows or waits to show. An earlier app of the process may have opened it. |
| `notActive` | The app is in the background, went there while the screen waited, or the platform cannot present the screen at that moment. |
| `cancelled` | The owner of the screen ended, its cancellation was cancelled, or the person closed the screen. |
| `noHandler` | No plugin added a screen of that name on this platform: no web module on the web, no plugin class on Apple platforms and Android, and no engine part on Windows and Linux. The message is `Nothing opens the screen "<screen>" of the plugin "<plugin>" on this platform. Check that "plugins" of "haylen.json" lists the plugin, that it supports this platform and that the name is right.`. |
| `unsupported` | The device cannot show the screen the way the plugin asks, such as a window of its own on an iPhone. |
| `popupBlocked` | The browser blocked the popup of a web screen. This happens when the tap that asked for it is too long ago. |

When the app restarts under a screen, or the process ends while it shows, the end of the screen reaches the next app as the retained event `screenRestored` of the plugin. Listen to it with `handle:on('screenRestored', listener)`. The payload has these fields:

| Field | Meaning |
| --- | --- |
| `screen` | The name of the screen. |
| `state` | The value of `options.state`. |
| `result` | The result of the screen, when it ended well. |
| `error` | A table with `message`, `code` and `data`, when the screen failed. |

An empty name raises `A screen of the plugin "<id>" needs a name.`. A timeout that is not a positive number or that passes a year raises `The timeout of a screen is a positive number of seconds, at most a year.`. A state with bytes raises `The state of a screen is JSON without bytes.`, and an unknown option raises `Unknown option "<key>".`.

```lua
local async = require('async')
local bridge = require('haylen.bridge')

local paywall = bridge.plugin('paywall')

-- The app restarted while the paywall showed, so the end arrives with the state that the earlier app gave.
paywall:on('screenRestored', function(ending)
    if ending.result then
        print('Bought ' .. ending.result.product .. ' on level ' .. ending.state.level .. '.')
    end
end)

async.spawn(function()
    local purchase, message, failure = paywall:openScreenAsync('offer', {offering = 'gold'}, {state = {level = 12}, timeout = 300}):await()
    if purchase then
        print('Bought ' .. purchase.product .. '.')
    elseif failure.code == 'cancelled' then
        print('The player closed the paywall.')
    else
        print('The paywall failed: ' .. message)
    end
end)
```

A screen may open right in the answer of other native UI, such as a message box that a plugin shows. That answer arrives while the app is still `'inactive'` on some platforms, so the screen then waits until the app is `'active'`.

## NativePlugin

A `NativePlugin`, named `haylen.NativePlugin` in messages, is the handle of a plugin that [`bridge.plugin(id)`](#bridgepluginid) returns. The Lua API of a plugin talks to its native part through it on every platform. Its methods put the id of the plugin and a dot in front of the names they take, which is how the native parts of plugins register them. The [plugin guide](../platform/plugins.md#the-lua-api-of-a-plugin) shows the Lua API of a whole plugin.

A platform without the native part of the plugin answers its calls with the code `noHandler`. So a plugin checks `handle.native` when it can do without its native part. An empty method or event name raises `A method or event of the plugin "<id>" needs a name.`.

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `id` | string | The id of the plugin, such as `'ads'`. |
| `version` | string | The `version` of its `plugin.json`. |
| `parameters` | table | The parameter values of the plugin in `haylen.json`, over the `default` of every parameter of its `plugin.json`. The native parts receive the same values. |
| `settings` | table | The [settings](../platform/plugins.md#settings-of-a-plugin) that `haylen.json` gives the plugin, as a new table, empty when the app gives none. |
| `native` | boolean | Whether the native part of the plugin runs on this platform. The handle reads it anew every time, since a native library may declare the native part later. |

The properties are read-only.

### handle:callAsync(method, payload, options)

Works like [`bridge.callAsync(id .. '.' .. method, payload, options)`](#bridgecallasyncmethod-payload-options), with the same options, and returns its promise.

### handle:send(method, payload)

Works like `bridge.send(id .. '.' .. method, payload)`.

### handle:on(event, listener, options)

Works like `bridge.on(id .. '.' .. event, listener, options)` and returns a connection.

```lua
-- plugins/ads/source/init.lua
local bridge = require('haylen.bridge')

local handle = bridge.plugin('ads')
local ads = {}

function ads.showBannerAsync(placement, options)
    return handle:callAsync('showBanner', {placement = placement or handle.parameters.placement}, options)
end

function ads.logImpression(name)
    handle:send('logImpression', {name = name})
end

function ads.on(event, listener, options)
    if event ~= 'closed' then
        error('The only event of "ads" is "closed".', 2)
    end
    return handle:on(event, listener, options)
end

return ads
```

### handle:videoStream(name)

Returns the [`ExternalTexture`](graphics.md#externaltexture) of the video stream `name` that the native part of the plugin opened, or `nil` until the native part opens it. From the first call that returns it, the engine keeps its texture current until the app stops. A stream belongs to the process, like the native code that pushes into it. So a stream outlives an app that restarts, and the next app receives the newest frame again. The [plugin guide](../platform/plugins.md#streams) shows how native code pushes frames on each platform.

### handle:audioStream(name)

Returns the [`AudioStream`](audio.md#audiostream) `name` that the native part of the plugin opened, or `nil` until the native part opens it. The native part pushes its samples, so the app plays and reads the stream, and its `push` raises an error.

### handle:openScreenAsync(name, input, options)

Opens the screen `name` of the plugin, which covers the app until it ends, and returns a promise that the result of the screen settles. The [screens](#screens) section lists its options and codes.

## Bytes

A `Bytes` value, named `haylen.Bytes` in messages, is a string marked to cross the bridge as a byte buffer. Make one with [`bridge.bytes(data)`](#bridgebytesdata). The mark holds a copy of the bytes. Only the bridge takes it, so any other conversion to JSON of the engine raises `A userdata cannot be converted to JSON.`.

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `size` | integer | How many bytes the mark holds. It is read-only. |

```lua
local bridge = require('haylen.bridge')

local marked = bridge.bytes('\0\1\2\3')
print(marked.size) -- 4
```

## Events

### bridge.on(event, listener, options)

Calls `listener(payload)` every time native code sends the event named `event`. The payload is the JSON of the event as a Lua value, with its bytes as strings. The function returns a [`Connection`](signal.md#connection) of `haylen.signal`. Its method `disconnect()` stops the listener, and its property `connected` is `true` until then. The listener stays connected when Lua drops the connection object.

The table `options` may hold an `owner`, such as a scene, and the listener ends with it, like the listeners of [`haylen.events`](events.md#owners). A listener without an owner, which a module adds at its top level in development, belongs to that module. So a [hot reload](hot-reload.md) of the module ends it. An unknown option raises `Unknown option "<key>".`. An error raised inside a listener stops the app and shows the error screen with the message and its stack trace.

Only native code sends the events of the bridge, and events that no listener waits for are dropped, unless they are retained or batched as below. The engine sends no events of its own, so the names of events are a contract between the app and its native code. Plugins name their events after their id, such as `ads.closed`. The events that Lua sends to Lua go through [`haylen.events`](events.md).

- **Retained events.** Native code retains an event that may come before the app listens, such as the deep link or the notification that opened the app. A retained event that nothing listens to waits, up to 32 per name, and the oldest is dropped first. The first listener of the name receives the waiting events in order at the start of the next frame, before any newer event of that name. Events wait in the running app, and the app that the process installed hears the ones that nothing in it heard before it stopped or restarted at its next start. An app that another app launched never receives them, and its own end with it.
- **Batched events.** Native code marks an event batched when it sends many per frame, such as the readings of a sensor. The listener then runs once per frame with a list of the payloads of that frame, in order. A retained batch waits as the list of its frame.

The [platform bridge guide](../platform/platform-bridge.md#retained-events) shows how each platform sends retained and batched events.

```lua
local bridge = require('haylen.bridge')

local links = bridge.on('app.link', function(payload)
    print('Opened from ' .. payload.url .. '.')
end)

local function leaveMenu()
    links:disconnect()
end

-- A sensor sends its readings batched, so the listener runs once per frame with every reading of the frame.
bridge.on('motion-sensors.reading', function(readings)
    local last = readings[#readings]
    print(#readings .. ' readings, the last at ' .. last.x .. ', ' .. last.y .. '.')
end)
```

## Errors

These messages are raised by the functions and methods of the module.

| Message | Cause |
| --- | --- |
| `A platform call needs a method name.` | The method name of `bridge.callAsync`, `bridge.send` or a handle is empty. |
| `The timeout of a bridge call is a positive number of seconds, at most a year.` | The option `timeout` of a call is not a positive number or passes a year. |
| `A <type> cannot be converted to JSON.` | A parameter, a result or a payload holds a value that JSON cannot hold. |
| `A <type> key cannot be converted to JSON.` | A table has a key that is neither a string nor a number. |
| `Value is nested too deeply to convert to JSON.` | A table is nested deeper than 128 levels. |
| `Unknown option "<key>".` | An options table has a key that the function does not take. |
| `The plugin "<id>" is not among the plugins of "haylen.json".` | The id of `bridge.plugin` names no plugin of the app. |
| `The file "<path>" of the package is not a JSON object.` | A `plugin.json` of the package is not a JSON object. |
| `The file "<path>" of the package has no version.` | A `plugin.json` of the package has no `version`. |
| `A method or event of the plugin "<id>" needs a name.` | The name given to a method of a handle is empty. |
| `A screen of the plugin "<id>" needs a name.` | The name of `handle:openScreenAsync` is empty. |
| `The timeout of a screen is a positive number of seconds, at most a year.` | The option `timeout` of a screen is not a positive number or passes a year. |
| `The state of a screen is JSON without bytes.` | The option `state` of a screen holds bytes. |
