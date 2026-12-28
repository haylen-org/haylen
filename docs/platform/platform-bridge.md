# 🌉 Platform bridge

This guide explains the platform bridge, the road between a Lua app and native code. Native code reaches the bridge through [plugins](plugins.md), and the native code of an app is a plugin too, the local plugin `app` in `plugins/app/` that `haylen app new` creates. So this guide is for developers who write the native parts of plugins. That code is Java or Kotlin on Android, Objective-C or Swift on Apple platforms, and JavaScript on the web. It is C or C++ in the engine parts of plugins, and C++ in apps that compile the engine. It shows how a call travels, how events, bytes, timeouts and cancellation work, and how the plugins of each platform add their handlers. The [`haylen.bridge` reference](../lua-api/bridge.md) lists the Lua functions, and the [native code guide](native.md) compares the bridge with native libraries and C++ plugins.

## What the bridge carries

The bridge carries two things:

- **Calls.** The app calls a named method with JSON parameters. A handler answers once with a JSON result, or with a typed error that has a message, a code and data. The answer arrives later, so a call never blocks the app. A call can time out, and the app can cancel it. The handler hears both.
- **Events.** Native code sends a named event with a JSON payload, and the app listens to it. An event can be retained for a listener that comes later, or batched into one list per frame.

Parameters, results and events carry byte buffers next to their JSON, such as images and audio, which never turn into text, and data views, memory that the app and native code share without a copy. Every result and every event reaches the app on the frame thread, at the start of a frame. Plugins also open screens through the bridge: native UI that covers the app until it ends with one result.

The bridge covers what the engine does not wrap, such as sign-in, purchases, sharing, opening links, vibrating or system settings. The engine wraps some services itself, and they never go through the bridge: what the device is and the clipboard in [`haylen.system`](../lua-api/system.md). On the web, the page writes the clipboard only over https or from localhost and right after a key, a mouse press or a finger that lifts, so a copy runs from the release of a tap, as the [clipboard reference](../lua-api/system.md#systemwriteclipboardasynctext-options) explains. The bridge has no methods of its own, so every method name and event name is a contract between an app and the native parts of its plugins.

```lua
local async = require('async')
local bridge = require('haylen.bridge')

bridge.on('app.link', function(payload)
    print('Opened from ' .. payload.url .. '.')
end)

async.spawn(function()
    local answer, err = bridge.callAsync('app.echo', {message = 'Hello.'}, {timeout = 5}):await()
    print(answer and answer.message or err)
end)
```

## How a call travels

```text
Lua bridge.callAsync ─► Bridge::call ─► engine handler of C++, answered at once
                                  ├► haylen.platform.BridgeHandlers ─► handler of an engine part
                                  └► haylen.platform.NativeCalls ─► platform handler
native reply (any thread) ─► BridgeRelay::resolve ─► Bridge::resolve ─► queue
next frame: Engine::frame ─► Bridge::pump ─► callback or Lua promise, on the frame thread
```

Every step carries the JSON text of the payload together with its byte buffers, as [byte buffers](#byte-buffers) describes.

1. The function `bridge.callAsync(method, payload, options)` reaches `platform::Bridge::call` in `engine/src/platform/Bridge.cpp`. The bridge gives the call a numeric id and keeps its callback. With a timeout it also keeps the deadline.
2. A handler added inside the engine answers first. That is a C++ handler of `Bridge::addHandler`, which runs during the call itself.
3. Otherwise the bridge serializes the parameters and hands `(id, method, paramsJson, buffers, views)` to the dispatcher of the engine. The handler that `find` of the registry `haylen.platform.BridgeHandlers` of the [plugin contract](../reference/contract.md) returns for the method, which the engine part of a plugin added, answers next.
4. Otherwise the engine hands the call to the service `haylen.platform.NativeCalls` of the [plugin contract](../reference/contract.md), which the platform provides where it runs native parts of plugins: the bridge of the engine library on Android, `apple::Bridge` on Apple platforms and the page side of the runtime on the web. Each one hands the call to the handler that a plugin added through its context. Windows and Linux provide none, so the call fails there, as [desktop](#desktop) explains.
5. Native code answers once, from any thread. The answer goes through `resolve` of the `platform::BridgeRelay` that the native replies of the process keep, in `engine/src/platform/BridgeRelay.cpp`, to the bridge of the running engine, which the platform plugin attaches when the app starts. Native parts of any language, such as those of a port, answer through the service `haylen.platform.NativeReplies`, which reaches the same relay. The bridge parses the answer and queues it.
6. At the start of every frame, `Engine::frame` calls `Bridge::pump`. The pump runs the queued callbacks, the events and the work that native callbacks posted, on the frame thread. Then it polls the event loop of Varn, before the fixed update and the update.

A method that no handler answers fails with the code `noHandler`. The headless player `haylen-headless` and the dedicated server run no native parts, so there every call that neither the engine nor an engine part answers fails with this code. The device of the engine tests records such a call instead and leaves it pending until the test answers it, as [testing bridge code](#testing-bridge-code) shows.

### One frame per round trip

In Lua, the promise that `bridge.callAsync` returns settles in the pump. A coroutine that awaits it resumes in the poll of the same frame. So an awaited round trip takes one frame when native code answers before the next frame starts. A result never arrives during the `bridge.callAsync` that asked for it, even when an engine handler answers at once.

Code that waits on many calls in a row pays one frame for each. Send them together and await them with `async.all` instead.

```lua
local async = require('async')
local bridge = require('haylen.bridge')

async.spawn(function()
    -- Both calls travel in the same frame, so the answers arrive together.
    local both = async.all({bridge.callAsync('profile.load', {id = 'me'}), bridge.callAsync('store.products')}):await()
    print(both[1].name, #both[2])
end)
```

Every call gets an id that is unique in the whole process. So a native answer that arrives after the app restarted, for example after a hot reload, never answers a call of the new app, and the bridge drops it.

## Performance

The test `PLG-022` of the test project measures the bridge to the native part of the demo plugin. It measures four things. The first is the round trip of one call awaited after the other, and the second the calls per second of 2000 calls sent at once. The third is the work of a frame that sends N calls, and the fourth the work of the frames that receive N batched events 30 times per second. It logs every number with its code, so a run on a device, a simulator or a browser records them. These are the numbers of the Debug build of the test project:

| Measure | iOS simulator, Swift | Android emulator `Pixel_10a`, Kotlin | Chrome without a window, JavaScript |
| --- | --- | --- | --- |
| Frames per second of the run | 58 | 30 | 59 |
| Round trip of an awaited call | 16.67 ms | 34.98 ms | 16.66 ms |
| Calls per second, 2000 at once | 58824 | 25000 | 71429 |
| Frame work with 0, 10, 100 and 1000 calls | 0.56, 0.73, 0.78 and 2.16 ms | 0.70, 0.81, 1.00 and 4.80 ms | 0.90, 1.02, 1.36 and 2.49 ms |
| Frame work with 10, 100 and 1000 batched events 30 times per second | 0.33, 0.55 and 0.31 ms | 0.77, 0.91 and 1.37 ms | 0.65, 0.90 and 1.51 ms |

An awaited call costs one frame of the platform. The emulator draws without a window at about 30 frames per second, so its round trip is twice as long. The calls per second and the work of a frame measure the bridge itself. Batched events cost little whatever their number, because the events of one name reach their listener as one list per frame.

## Events

Native code sends events with `emit` and the app listens with `bridge.on`. Events take the same road as answers: `emit(event, payloadJson, buffers, options)` of the relay queues the event, and `pump` delivers it to every listener of its name. An event with invalid JSON, or whose JSON refers to a buffer it lacks, is logged and dropped. An event that arrives while no app runs is dropped, and so is an event that nothing listens to, unless it is retained.

### Retained events

Some events come before the app listens: the deep link or the notification that opened the app, a purchase that finished while it was closed, or the result of a sign-in that restores itself at launch. Native code sends such events retained.

A retained event that nothing listens to waits in the bridge, up to `Bridge::kRetainedLimit`, which is 32, per name. The oldest is dropped first. The first `on` of its name receives the waiting events in order at the next pump, before any newer event of that name. The events wait in the bridge of the running app, and the app that the process installed hears the ones that nothing in it heard before it stopped at its next start, before any newer event of their name. So the tap on a notification that comes while an engine without a window runs `source/background.lua` reaches the app once its window opens. Such an event belongs to the app that the process installed: it waits while an app that another app launched plays, and the events of a launched app end with it. The bridge itself drops an event that reaches the engine while no app runs, even a retained one. So the Android library, the Apple runtime, the web page and the relay of the native libraries and the web modules, `BridgeRelay::emitOrKeep`, keep the events that native code sends while no app runs, such as while the app launches, up to 32 of each name with the oldest dropped first. They hand them to the next app in order, also when another app launched it, since nothing tells for which app an event came while none ran. An event sent retained before any app ran still reaches its first listener.

### Batched events

Native code that reports something many times per frame, such as a sensor, a location or the progress of a download, marks its events batched. The batched events of one name that reach the bridge before a pump arrive at the listeners once. They arrive as one event whose payload lists their payloads in order, at the place of the first of them.

- In Lua the listener receives a list of payloads.
- In C++ the listener receives a `Bridge::Payload` whose JSON is an array. Its buffers are the buffers of the events in order, and its references point at them.

Events of the same name without the flag still arrive on their own. A batch is retained when any of its events is. It waits as the list of its frame, up to 32 lists per name, and the first listener receives each list in order.

### Where the flags go

Every way to send an event takes both flags:

| Who sends | Retained | Batched |
| --- | --- | --- |
| C++ | The `retain` field of `Bridge::EmitOptions` for `Bridge::emit` and `emit` of `BridgeRelay`. | The `batched` field of `Bridge::EmitOptions`. |
| An engine part, C | `retain` of the event of `emit` of `haylen.platform.NativeReplies`, with `keep` for an event that waits for the next app while no app runs. | `batched` of the same event. |
| Android | `HaylenEmitOptions.RETAIN` in the options of `emit(event, payload, options)` of a plugin context. | `HaylenEmitOptions.BATCHED`, or `new HaylenEmitOptions(retain, batched)` for both, in the same options. |
| Apple, Objective-C | `HaylenEmitOptionRetain` in the options of `emit:payload:options:` of a plugin context. | `HaylenEmitOptionBatched` in the same options. |
| Apple, Swift | `options: .retain` of `emit(_:payload:options:)` of a plugin context, or of the helper `try context.emit(event, payload, options: .retain)`. | `options: .batched`, or `[.retain, .batched]` for both. |
| Web | `{retain: true}` in the options of `context.emit(event, payload, options)` of a plugin module. | `{batched: true}` in the same options. |

## Byte buffers

A payload is JSON with an ordered list of byte buffers next to it. The JSON refers to buffer N with the object `{"$bytes": N}`, an object whose only key is `$bytes` with an integer of 0 or more. A buffer can appear anywhere in the JSON, and more than once. So binary data, such as a photo, a recording or a file, crosses the bridge as bytes, never as base64 text. This works in the parameters of a call, in its result and in an event, retained and batched ones included.

Every entry point is safe from any thread, and each copies the bytes once, into the engine or out of it. Each language uses its own byte type:

| Where | Bytes that the app sends | Bytes that native code sends |
| --- | --- | --- |
| Lua | A string marked with [`bridge.bytes(data)`](../lua-api/bridge.md#bridgebytesdata), since plain strings cross as text. | A Lua string in the place of the reference. |
| C++ | The buffers of `Bridge::Payload{json, buffers}`, which are `std::vector<std::byte>`, for `call`, `send`, handlers and listeners. | The buffers of `Bridge::resolve` and `Bridge::emit`. |
| C | The `HaylenBytes` array of the call that a handler of an engine part receives, valid while it runs. | The `HaylenBytes` arrays of the answers and events of `haylen.platform.NativeReplies`. |
| Java and Kotlin | A `byte[]` value, `ByteArray` in Kotlin, in the `JSONObject` or `JSONArray` of the parameters. | `byte[]` and `ByteBuffer` values anywhere in the value of `reply.success` and of `emit`. A direct `ByteBuffer` crosses JNI without a copy in Java. |
| Objective-C and Swift | An `NSData` value, `Data` in Swift, in the parameters. | `NSData` and `Data` values anywhere in the value of a reply and of `emit`. |
| JavaScript | A `Uint8Array` value in the parameters. | `ArrayBuffer`, `Uint8Array` and every other `ArrayBuffer` view anywhere in the value of a handler and of `emit`. They are copied into wasm memory. |

JSON that refers to a buffer it lacks fails a call with the code `invalidBytes` and a message such as `The JSON refers to byte buffer 2, but only 1 came with it.`. The same JSON drops an event with an error in the log, and it makes `Bridge::call` and `Bridge::send` throw `std::invalid_argument`. A failure carries JSON alone, so the buffers of a failure are dropped. The Swift helpers for `Codable` values carry JSON alone too, so a Swift handler that takes or returns bytes uses `addHandler(_:handler:)` of the context with a reply and dictionaries. Bytes never turn into text there. A `Codable` result that holds `Data` fails its encoding, so the call fails with the code `exception`. Bytes or data views in the parameters of a `Codable` handler fail the call with the code `invalidParams`.

```lua
local async = require('async')
local bridge = require('haylen.bridge')

async.spawn(function()
    -- The string goes out as a buffer, and the buffer that comes back is a Lua string.
    local echoed = bridge.callAsync('photos.echo', {image = bridge.bytes('\137PNG')}):await()
    print(#echoed.image)
end)
```

## Data views

Byte buffers copy their bytes once into the engine or out of it. That is fine for a photo, and too slow for data that changes every frame, such as the frames of a camera. A data view shares the memory instead. It is a view of Varn, the runtime of the engine: memory with an address, a size and an id that no other view of the process ever takes, which every language holds a reference to. The JSON names it with a token, and the bytes never move:

```json
{"frame": {"$view": 7, "pointer": "0x10a3f0000", "size": 230400}}
```

The pointer is hexadecimal text, because an address of 64 bits does not survive the numbers of every language. The [`dataview` reference](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md) of Varn lists what Lua does with a view, and the [embedding guide](https://github.com/varn-org/varn/blob/main/docs/embedding.md#sharing-memory-with-data-views) of Varn describes its C interface.

### Ownership and lifetime

- **Each holder owns one reference.** A Lua value, a C++ `varn::dataview::DataView`, a `varn_dataview*` of C, an Objective-C or Swift `VarnDataView`, a Java or Kotlin `com.varn.VarnDataView` and a JavaScript `VarnDataView` each hold one, from any thread. The memory goes away when the last reference ends, whoever holds it.
- **A token owns nothing.** The sender keeps its view alive until the call that carries the token returns. Every boundary of the bridge takes its own reference before it returns: `Bridge::call`, `send`, `resolve` and `emit`, and the dispatch to native code. So native code may release its view as soon as its reply or its emit returns, and Lua may drop its value once `bridge.callAsync` returns.
- **A payload keeps its views.** The `views` of a `Bridge::Payload` hold the views that its tokens name, so an answer that waits for the next frame, a retained event and a batch keep their memory alive for as long as they wait.
- **Received views belong to their call.** A handler receives the views of its parameters with a reference that its call owns. That reference ends when the handler answers, even after the app gave the call up, and when the opener of a screen returns. A handler that keeps a view longer takes a reference of its own, with `retain` in Java and JavaScript, by keeping the object in Swift and Objective-C, and with `retain` of `haylen.platform.DataViews` in an engine part.
- **The bytes are not synchronized.** Both sides see the same memory, so a writer finishes before it hands a view over. A producer that writes a view again, such as a ring of camera frames, waits until every consumer released it.
- **A token never reaches what it does not name.** A token reaches a view only while the view lives and only with its exact id, address and size. The bridge fails a call with the code `invalidView` and drops an event when a token names a view that is gone. Plain JSON never holds a view, so `haylen.storage`, `json.encode` and the screens state refuse one.

### Data views in each language

| Where | Views that the app sends | Views that native code sends |
| --- | --- | --- |
| Lua | A value of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md), such as `dataview.new(size)`, anywhere in the parameters. | A `dataview` value in the place of the token, which `texture:update(view)`, `graphics.newTexture(view)` and `audio.newSound(view)` read in place. |
| C++ | The token of `varn::dataview::DataViewJson::write(view)` in the JSON of a `Bridge::Payload`. The bridge fills its `views`. | The token in the JSON of `Bridge::resolve` and `Bridge::emit`, and the `views` of the payloads that handlers and listeners receive. |
| C | The views of the call that a handler of an engine part receives, valid while it runs, which `retain` of `haylen.platform.DataViews` keeps. | The token that `getToken` of `haylen.platform.DataViews` gives for a view of `allocate`, in the JSON of `resolve` and `emit`. |
| Java and Kotlin | A `com.varn.VarnDataView` in the `JSONObject` of the parameters, whose `buffer()` is a direct `ByteBuffer` over the memory. | A `VarnDataView` anywhere in the value of `reply.success` and of `emit`, from `VarnDataView.allocate(size)` or `VarnDataView.wrap(directBuffer)`. Its `close()` gives a reference back, so it fits `use` of Kotlin. |
| Objective-C and Swift | A `VarnDataView` in the parameters, whose `bytes` and `length` reach the memory, and whose `data` is an `NSData` that reads it in place. | A `VarnDataView` anywhere in the value of a reply and of `emit`, from `VarnDataView(length:)`, `VarnDataView(bytesNoCopy:length:deallocator:)`, such as the base address of a locked `CVPixelBuffer`, or `VarnDataView(data:)`. |
| JavaScript | A `VarnDataView` in the parameters, whose `bytes()` is a `Uint8Array` over the heap of WebAssembly as it is now. | A `VarnDataView` of `context.VarnDataView.allocate(size)` anywhere in the value of a handler, which hands its reference over to the engine, and of `emit`, after which the page releases its own. |

The heap of WebAssembly grows when the app allocates, which detaches every `Uint8Array` over it, so a page asks `bytes()` again after anything that may allocate. On Android the class `VarnDataView` works once the first activity loaded the engine library, like the streams of plugins.

```lua
local async = require('async')
local dataview = require('dataview')
local graphics = require('haylen.graphics')
local bridge = require('haylen.bridge')

local camera = bridge.plugin('camera-kit')
local texture = graphics.newTexture(640, 480, {dynamic = true})

async.spawn(function()
    -- The native part answers with a view of the pixels it filled, which the texture uploads in place.
    local shot, problem = camera:callAsync('capture', {width = 640, height = 480}):await()
    if not shot then
        print(problem)
        return
    end
    texture:update(shot.pixels)

    -- The native part reads this view in place and may write into it.
    local mask = dataview.new(640 * 480)
    camera:callAsync('applyMask', {mask = mask}):await()
end)
```

### Data views or streams

A view crosses with each call or event, so the app decides when it wants data and holds it for as long as it needs. The [streams](plugins.md#streams) of plugins push video and audio without a call: the engine keeps only the newest video frame, which it copies once on the thread that pushes it, and audio goes through a ring with one writer and one reader. Use a stream for video or audio that plays without pause, and a view for data that the app asks for or works on, such as a frame to analyze, a depth map, a mesh or a large buffer of a file.

## Timeouts and cancellation

A call with a `timeout` fails with the code `timeout` at the first pump after its deadline. The end of the owner of a call or its [cancellation](../lua-api/haylen.md#cancellation) fails a pending call with the code `cancelled` at the next pump. In both cases the bridge tells the native side that the app gave the call up, through `Bridge::Canceller`:

- A handler of an engine part hears it through the `cancel` of its `BridgeHandler`.
- A platform handler hears it through the `cancel` of `haylen.platform.NativeCalls`. It reaches the `onCancel` listeners of the reply on Android, the cancel block of a cancellable handler on Apple platforms and the `AbortSignal` of the handler on the web.
- Windows and Linux fail the calls that reach them during the call itself, so no call of theirs is ever pending.

An answer that comes after a call timed out or was cancelled is dropped, like a second answer to the same call. A call without a timeout waits for its answer as long as the app runs, so every handler answers exactly once. When the app stops or restarts, the bridge tells the native side of every call that is still pending that it was given up, the way a cancellation does. So native work, such as a watch that streams events, stops with the app that started it.

## Screens

Plugins also open screens: native UI that takes over the app until it ends with one result, such as a paywall, a sign-in flow or a payment page. A screen travels like a call, with a cover around it.

```text
Lua handle:openScreenAsync ─► Screens::open ─► ScreenRelay::show, or busy and notActive at the next pump
next frame: Engine::frame ─► cover ─► Screens::present ─► haylen.platform.ScreenOpeners, a screen of an engine part
                                                        └► haylen.platform.Screens ─► platform screen
native end (any thread) ─► ScreenRelay::finish ─► queue
next pump: Screens::pump ─► the promise, or <plugin>.screenRestored for the next app
```

The engine covers the app before the platform shows the screen, and keeps it covered until the screen ends, however it ends. It draws nothing while an opaque screen shows. The screen that shows belongs to the process. So an app that restarts under it starts covered and receives its end as the retained event `<plugin>.screenRestored`, with the state that the earlier app gave. The platform keeps the pending screen where it survives the end of the process, such as the session storage of a page that leaves for a redirect. It hands the end to `ScreenRelay::restore` when the app starts again. A cancel or a timeout fails the call at once and asks the platform through the `cancel` of `haylen.platform.Screens` to dismiss the screen, whose end then reaches no app. The [plugin guide](plugins.md#plugin-screens) describes how screens work and how each platform opens them, and the [reference](../lua-api/bridge.md#screens) lists the options and the codes.

## The JSON contract

- Parameters are a JSON value with its byte buffers. When Lua passes none, they are an empty object. The [reference](../lua-api/bridge.md#values-that-cross-the-bridge) lists how Lua values become JSON.
- A successful result is any JSON value with its byte buffers. A JSON `null` reaches Lua as `nil`.
- A failure carries a JSON string, which becomes the error message, or an object with a `message` string and optional `code` and `data` values, which Lua receives as the `message`, `code` and `data` of the failure. The `code` is a string, a number becomes the string of its digits, and a failure without one has the code `failed`.
- Any other failure payload, such as `null`, a number or an object without a string `message`, fails with `The native platform call failed without a message.`. It keeps the code and the data of an object.
- An answer that is not JSON at all fails with the code `invalidJson` and `The platform returned invalid JSON.`.
- The bridge and the platforms fail calls with codes of their own. The bridge gives `timeout` and `cancelled`, and `noHandler` comes when nothing answers the method. The codes `invalidJson`, `invalidBytes` and `invalidView` come for broken answers. The code `exception` comes when a Java, Kotlin, Swift or JavaScript handler threw an error without a code of its own. The [reference](../lua-api/bridge.md#failures) describes each one.
- Method and event names are free-form strings, usually dotted names such as `auth.signIn`. [Plugins](plugins.md) put their id in front of their method and event names, which use camelCase, such as `ads.showBanner` and `ads.closed`. The plugin handle of Lua and the plugin contexts of native code add the prefix, so neither side writes it.

## Android

The Android library module `engine/platform/android/haylen` holds `dev.haylen.HaylenActivity`, the GameActivity that runs the app, and `dev.haylen.HaylenBridge`, the bridge of the process. That class is internal to the engine library, so a plugin reaches the bridge only through its context, the `HaylenPluginContext` that its `start(context)` receives. The types that a handler speaks live in the package `dev.haylen.plugin` of the library `haylen-plugin-api`, which the `haylen` library brings as an API.

| Member | Meaning |
| --- | --- |
| `HaylenPluginContext.addHandler(String method, HaylenHandler handler)` | Answers `<id>.<method>` with the handler, which runs on the main thread, and returns a `HaylenConnection` whose `disconnect()` removes it. A later handler of the same method replaces it. |
| `HaylenPluginContext.addHandler(String method, HaylenHandlerOptions options, HaylenHandler handler)` | The same, with the thread the handler runs on: `HaylenHandlerOptions.MAIN` or `HaylenHandlerOptions.BACKGROUND`. |
| `HaylenPluginContext.emit(String event, Object payload)` | Sends the event `<id>.<event>` to the app. The form with `HaylenEmitOptions` sends it [retained](#retained-events), [batched](#batched-events) or both. |
| `HaylenHandler.handle(Object params, HaylenReply reply) throws Exception` | The interface of a handler, usable as a lambda. |
| `HaylenReply.success(Object value)` | Answers the call. |
| `HaylenReply.failure(String message)` | Fails the call with a message. |
| `HaylenReply.failure(String message, String code, Object data)` | Fails the call with a code and data, both optional. |
| `HaylenReply.failure(Throwable error)` | Fails the call with a thrown error. A `HaylenFailure` keeps its code and data, and any other error fails with the code `exception`. |
| `HaylenReply.isCancelled()` | Whether the app cancelled the call or its timeout passed. |
| `HaylenReply.onCancel(Runnable listener)` | Runs the listener on the main thread when the app gives the call up, or at once when that already happened. |
| `HaylenFailure(String message, String code, Object data)` | An exception that a handler throws to fail its call with a code and data. |
| `HaylenCoroutines.addHandler(HaylenPluginContext context, String method, suspend (Any?) -> Any?)` | Adds a suspending handler of a plugin, which answers `<id>.<method>`. It comes with the `dev.haylen:haylen-coroutines` library. |

The [Android context](plugins.md#the-android-context) lists every other member of the context.

### How a call runs on Android

1. The engine calls the static `HaylenBridge.dispatch(long, byte[], byte[], byte[][], long[])` of the engine library through JNI on the frame thread. It passes the method name and the parameters as UTF-8 bytes, the byte buffers of the parameters and the handles of their data views. Every text crosses JNI as UTF-8 bytes in both directions. The JNI string functions use a modified UTF-8 that breaks characters outside the Basic Multilingual Plane, such as emoji.
2. A method without a handler fails with the code `noHandler` and `Nothing answers "<method>" on this platform. Check that "plugins" of "haylen.json" lists the plugin that adds it, that the plugin supports this platform and that the name is right.`. Otherwise the frame thread only posts the call to the thread of the handler and goes on.
3. The handler runs on the main thread, or on the one background thread that every handler of `HaylenHandlerOptions.BACKGROUND` shares, in the order the calls arrive. A handler runs also while no activity runs, such as for an app that a plugin holds without a window, so a main thread handler of a plugin that needs the activity reads `activity()` of its context and fails its call while it is `null`.
4. The parameters are parsed with `org.json.JSONTokener` on the thread of the handler. So an object arrives as a `JSONObject`, every reference to a buffer becomes a `byte[]` value in its place, and every token of a data view becomes a `com.varn.VarnDataView`. Parameters that do not parse fail the call.
5. The handler replies at once or later, from any thread. The method `success` takes `null`, strings, numbers, booleans, `JSONObject`, `JSONArray`, maps, collections and arrays, which it converts with `JSONObject.wrap`. It takes `byte[]` and `ByteBuffer` values anywhere inside, which cross JNI as buffers. A direct `ByteBuffer` crosses with its remaining bytes without a copy in Java. A value that is not JSON, such as `NaN` or an object of a class of your own, fails the call with a message that says why. The first answer counts, and later ones are dropped.
6. When the app cancels the call or its timeout passes, the engine calls the static `HaylenBridge.cancel(long)` of the engine library through JNI. It marks the reply cancelled, drops the answer that may still come and runs the `onCancel` listeners on the main thread. A call cancelled before its handler ran never runs it.

The native side attaches each of its threads to the Java VM the first time the thread calls Java, and detaches it when the thread ends, so no call pays for an attachment. An exception that a Java method throws into any call of the engine never stays pending on the frame thread. The engine describes it to logcat, clears it and logs an error that says where logcat shows its stack. A `dispatch` that threw fails its call with the code `exception`.

A handler that throws, a checked exception included, fails its call through `reply.failure(Throwable)` instead of crashing the app. So an unexpected `NullPointerException` becomes a failed call with the code `exception` and the class name in `data.type`. Errors of the virtual machine, such as `OutOfMemoryError`, still end the app.

The method `emit` of a plugin context works from any thread at any time. It converts its payload like `success`, and it logs and drops a payload that is not JSON. While no app runs, the library keeps the events, up to 32 per name with the oldest dropped first, and hands them to the next app in order once it starts. That covers the time before the first activity loads the native library, while an app restarts and between two activities.

R8 keeps the classes that the engine reaches by name through the `consumer-rules.pro` of the module, so handlers need no rules of their own.

### Where Android handlers are added

[Plugins](plugins.md#the-android-part) add their handlers in `start(context)` of their class, which extends `HaylenPlugin`, and the context puts the id of the plugin in front of every name. The native code of an app is such a plugin, the local plugin `app` in `plugins/app/` that `haylen app new` creates, whose class `AppPlugin` in `plugins/app/android/` adds the handler of the method `app.echo` and sends the event `app.echoed` through its context. A plugin writes its class in Kotlin or Java. This class of the plugin `store` answers `store.buy` and sends `store.purchaseUpdated` retained:

```java
package com.example.store;

import dev.haylen.plugin.HaylenEmitOptions;
import dev.haylen.plugin.HaylenFailure;
import dev.haylen.plugin.HaylenPlugin;
import dev.haylen.plugin.HaylenPluginContext;
import java.util.Collections;
import org.json.JSONObject;

public final class StorePlugin extends HaylenPlugin {
    private HaylenPluginContext context;

    @Override
    public void start(HaylenPluginContext context) {
        this.context = context;
        context.addHandler("buy", (params, reply) -> {
            String item = params instanceof JSONObject ? ((JSONObject) params).optString("item", "") : "";
            if (item.isEmpty()) {
                throw new HaylenFailure("The method store.buy needs an item.", "missingItem", null);
            }
            reply.success(new JSONObject().put("item", item).put("receipt", "play-store-token"));
        });
    }

    // A purchase that finished while the app was closed arrives before the app listens, so it waits for the first listener of store.purchaseUpdated.
    void onPurchaseFinished(String item) {
        context.emit("purchaseUpdated", Collections.singletonMap("item", item), HaylenEmitOptions.RETAIN);
    }
}
```

### Kotlin coroutines

`HaylenCoroutines.addHandler(context, method) { params -> result }` adds a Kotlin handler of a plugin written as a suspending function. Each call runs in a coroutine of a scope on `Dispatchers.Main.immediate`, so it runs on the main thread. The return value answers the call, and a function that returns nothing answers `nil`. A thrown exception fails it like `failure(throwable)`. The coroutine is cancelled when the app cancels the call or its timeout passes.

`HaylenCoroutines` lives in `engine/platform/android/haylen-coroutines/src/main/kotlin/dev/haylen/plugin/HaylenCoroutines.kt`, in the `dev.haylen:haylen-coroutines` library. That library depends on `kotlinx-coroutines-android` as an API, so only the plugins that depend on it get coroutines, as the local plugin [`platform-handlers`](../../samples/tests/plugins/platform-handlers) of the test project does.

```kotlin
import dev.haylen.plugin.HaylenCoroutines
import dev.haylen.plugin.HaylenFailure
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import kotlinx.coroutines.delay
import org.json.JSONObject

class ProfilePlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        HaylenCoroutines.addHandler(context, "load") { params ->
            val id = (params as? JSONObject)?.optString("id").orEmpty()
            if (id.isEmpty()) {
                throw HaylenFailure("The method profile.load needs an id.", "missingId", null)
            }
            delay(100)
            mapOf("id" to id, "name" to "Player")
        }
    }
}
```

## Apple platforms

The file `engine/include/haylen/platform/apple/HaylenHandler.h` declares the blocks of a handler for every Apple platform, and `engine/include/haylen/platform/apple/HaylenPluginContext.h` the context through which the Apple part of a plugin adds its handlers and sends its events. The runtime keeps the handlers in `apple::Bridge`, the table of handlers of `engine/src/runtime/apple/Bridge.mm`. These are the blocks and the members of the context that the bridge uses, without their annotations for Swift:

```objc
typedef void (^HaylenReply)(BOOL ok, id _Nullable result);
typedef void (^HaylenCancel)(void);
typedef HaylenCancel _Nullable (^HaylenHandler)(id params, HaylenReply reply);

@interface HaylenPluginContext : NSObject
- (HaylenConnection*)addHandler:(NSString*)method handler:(HaylenHandler)handler;
- (void)emit:(NSString*)event payload:(nullable id)payload options:(HaylenEmitOptions)options;
@end
```

- **Names.** The context puts the id of the plugin in front of every name. So `[context addHandler:@"show" ...]` of the plugin `ads` answers `ads.show`, and `[context emit:@"closed" payload:nil options:HaylenEmitOptionRetain]` sends `ads.closed`.
- **Connections.** The method `addHandler:handler:` returns a `HaylenConnection` whose `disconnect` removes the handler. A later handler of the same method replaces it.
- **Parameters.** They are parsed with `NSJSONSerialization`. So an object arrives as an `NSDictionary`, and every reference to a buffer becomes an `NSData` value in its place. Parameters that do not parse arrive as an empty dictionary.
- **Threads.** Handlers run on the main queue and may reply later from any thread. A plugin adds its handlers in `startWithContext:`, while the app launches, and the context adds more from any thread at any time.
- **Success.** The call `reply(YES, result)` succeeds with `nil` or any value that `NSJSONSerialization` accepts, with `NSData` values anywhere inside, which cross as buffers. A value that it rejects fails the call with `The native handler for "<method>" returned a value that is not JSON.`.
- **Failure.** The call `reply(NO, failure)` fails with a message string, or a dictionary with a `message` string and optional `code` and `data`. Anything else fails with `The native handler for "<method>" failed.`. The first answer counts, and later ones are dropped.
- **Cancellation.** A handler returns a block, or `nil` for work that cannot stop. The block runs on the main queue when the app cancels the call or its timeout passes, and an answer after that is dropped. A call cancelled before its handler ran never runs it.
- **No handler.** A method without a handler fails with the code `noHandler` and `Nothing answers "<method>" on this platform. Check that "plugins" of "haylen.json" lists the plugin that adds it, that the plugin supports this platform and that the name is right.`.
- **Events.** The method `emit:payload:options:` sends an event from any thread, with `NSData` values as buffers. A payload that `NSJSONSerialization` rejects is logged as an error and dropped. Events sent while no app runs, such as while the app launches, before its first frame or while it restarts, wait in the runtime, up to 32 of each name with the oldest dropped first, and reach the next app in order once it starts. So the link or the notification that opened the app is never lost.

The [Apple context](plugins.md#the-apple-context) lists every other member of the context. This class of the plugin `store` answers `store.buy` and sends `store.purchaseUpdated` retained:

```objc
#import "haylen/platform/apple/HaylenPlugin.h"

@interface StorePlugin : NSObject <HaylenPlugin>
@property(nonatomic, nullable) HaylenPluginContext* context;
@end

@implementation StorePlugin

- (void)startWithContext:(HaylenPluginContext*)context {
    self.context = context;
    [context addHandler:@"buy" handler:^HaylenCancel(id params, HaylenReply reply) {
        NSString* item = [params isKindOfClass:NSDictionary.class] ? params[@"item"] : nil;
        if (item == nil) {
            reply(NO, @{@"message" : @"The method store.buy needs an item.", @"code" : @"missingItem"});
            return nil;
        }
        reply(YES, @{@"item" : item, @"receipt" : @"app-store-token"});
        return nil;
    }];
}

// A purchase that finished while the app was closed arrives before the app listens, so it waits for the first listener of store.purchaseUpdated.
- (void)purchaseFinished:(NSString*)item {
    [self.context emit:@"purchaseUpdated" payload:@{@"item" : item} options:HaylenEmitOptionRetain];
}

@end
```

### Swift

Swift plugins use the helpers of `HaylenPluginContext+Async.swift`, which the [plugin guide](plugins.md#swift-helpers) lists. The helper `context.addHandler(method) { (params: Params) async throws -> Result in ... }` answers `<id>.<method>` with an async function. `Params` is `Decodable`, and the helper decodes the parameters with `JSONDecoder`. `Result` is `Encodable`, and the helper encodes it with `JSONEncoder`. The handler runs on the main actor. A thrown `HaylenFailure(message, code:, data:)` fails the call with its code and data, and any other error fails it with the code `exception`. The task of the call is cancelled when the app gives the call up. The call `try context.emit(event, payload, options: [])` sends `<id>.<event>` with an `Encodable` payload.

```swift
import Foundation

@objc(ProfilePlugin)
final class ProfilePlugin: NSObject, HaylenPlugin {
    struct Request: Decodable {
        let id: String
    }

    struct Profile: Encodable {
        let id: String
        let name: String
    }

    func start(with context: HaylenPluginContext) {
        // Answers profile.load for the plugin profile.
        context.addHandler("load") { (request: Request) async throws -> Profile in
            if request.id.isEmpty {
                throw HaylenFailure("The method profile.load needs an id.", code: "missingId")
            }
            try await Task.sleep(nanoseconds: 100_000_000)
            return Profile(id: request.id, name: "Player")
        }
    }
}
```

The engine ships its Swift helpers as source files in the folder `swift` of the Apple SDK, and the Apple backend compiles them into the app target of every generated project. The engine of the SDK is a static library of C, C++ and Objective-C, whose headers Swift reaches through the bridging header `HaylenBridging.h` of the project. A Swift module inside the SDK would have to match the Swift compiler of each app, so the helpers stay source files. The target names its module `HaylenApp`, so Objective-C code calls Swift classes through `#import "HaylenApp-Swift.h"`.

Every target of a generated Apple project compiles its Swift in the Swift 6 language mode, which finds data races when the code compiles. The headers of the engine tell Swift where each block runs. Handlers, their cancel blocks and the handlers of screens run on the main actor. A reply, the context of a plugin and its requirements are `Sendable`, so code on any thread calls them. A closure that a framework of the system calls on a thread of its own, such as the tap of an `AVAudioEngine` input, is marked `@Sendable`, so it does not take the main actor of the code around it. Swift checks at run time that a closure of the main actor runs on the main thread, and stops the app when it does not.

### Where Apple handlers are added

The native code of an app is the local plugin `app` in `plugins/app/` that `haylen app new` creates, and the app target of every Apple platform compiles the Apple sources of every plugin of the app where they lie. The class `AppPlugin` of `plugins/app/apple/AppPlugin.swift` adds the handler of the method `app.echo` and sends the event `app.echoed` through the context of the plugin, as the [Apple part of plugins](plugins.md#the-apple-part) describes.

C++ apps take the same plugins, so their Apple handlers are added the same way, while their C++ code calls the bridge through `haylen::platform::Bridge`.

## Web

The page side of the bridge lives in `engine/platform/web/haylen-page.js`. Every web target links it with `--pre-js`, and a page of the [Worker mode](../tools/build.md#hosting-the-runtime) loads it alone. The page makes one `HaylenPluginContext` for the web module of each plugin, which its `start(context)` receives, as [web modules](plugins.md#web-modules) describes. These members of the context reach the bridge:

| Member | Meaning |
| --- | --- |
| `context.addHandler(method, handler)` | Answers `<id>.<method>` with the handler and returns a connection whose `disconnect()` removes it. A later handler of the same method replaces it. |
| `context.emit(event, payload, options)` | Sends the event `<id>.<event>` to the app. The payload is converted with `JSON.stringify`, with `ArrayBuffer` and `Uint8Array` values as bytes. The option `retain` keeps the event for the first listener of its name, and `batched` sends it in the list of its frame. Events sent while no app runs, before the first app starts or while an app restarts, reach the next app once it starts, up to 32 of each name with the oldest dropped first. |

The runtime calls a handler after the frame that made the call. The handler receives two arguments:

- The parsed parameters, where bytes of the app arrive as `Uint8Array` values.
- A context of the call with the `call` id and a `signal`, an `AbortSignal` that aborts when the app cancels the call or its timeout passes.

The handler returns the result or a promise of it. `ArrayBuffer` and `Uint8Array` values in the result cross as bytes. A thrown error or a rejected promise fails the call with the message of the error and its `code` and `data` properties. An error without a text in `code` fails with the code `exception` and the `name` of the error in `data.type`. That covers a `DOMException`, such as the `NotAllowedError` of a browser API, whose `code` is a number of the DOM. The first answer counts, and an answer after a cancel is dropped. A call cancelled in the frame that made it never runs its handler. A method without a handler fails with the code `noHandler` and `Nothing answers "<method>" on this platform. Check that "plugins" of "haylen.json" lists the plugin that adds it, that the plugin supports this platform and that the name is right.`.

The web build has one thread, so handlers run on the main thread of the browser between frames. An asynchronous handler, such as one that waits for `fetch` or for a sign-in popup, never blocks the app while it waits.

The page starts every web module before the app starts, so a plugin adds its handlers in `start(context)`. The native code of an app on the web is the web module of its local plugin `app`, `plugins/app/web/app.js`, which adds the handler of `app.echo`. A module that needs the script of a service, such as a sign-in, loads it when the player first uses it, so the page starts without it, and reads what the service asks for, such as a client id, from the parameters of the plugin. A page that a plugin or the app isolates with `Cross-Origin-Embedder-Policy: require-corp` blocks a script of another origin that does not allow it.

This web module of the plugin `store` answers `store.buy` and sends `store.purchaseUpdated` retained:

```js
// plugins/store/web/store.js
export default class StorePlugin {
    start(context) {
        this.context = context;
        context.addHandler("buy", (params, call) => this.buy(params, call));
    }

    async buy(params, call) {
        if (!params.item) {
            throw Object.assign(new Error("The method store.buy needs an item."), { code: "missingItem" });
        }
        const response = await fetch("/api/buy", { method: "POST", body: JSON.stringify(params), signal: call.signal });
        const purchase = await response.json();
        // The purchase also waits for the first listener of store.purchaseUpdated.
        this.context.emit("purchaseUpdated", { item: params.item }, { retain: true });
        return purchase;
    }
}
```

## Desktop

macOS runs the Apple parts of plugins, as above. Windows and Linux run no native part of a plugin in the language of the platform. So the engine fails every call that no handler of its own or of an engine part answers with the code `noHandler`, at once on the frame thread, and the failure still reaches the app at the start of the next frame. Apps add methods on these platforms with the handlers of [engine parts](#engine-part-handlers), which a Lua app links in without compiling the engine, or with [C++ handlers](#c-handlers-and-calls).

## Engine part handlers

The engine part of a plugin answers methods in C or C++ on every platform through the services of the [plugin contract](../reference/contract.md). Through them it can:

- Add handlers to `haylen.platform.BridgeHandlers` under an owner, whose `call` receives the parameters with their byte buffers and data views and whose `cancel` hears a call that the app gave up, and answer them from any thread with `resolve` of `haylen.platform.NativeReplies`.
- Send events from any thread with `emit` of `haylen.platform.NativeReplies`, retained, batched or kept for the next app.
- Write to the engine log through `haylen.core.Log` and hear the errors that stop the app through the event `AppErrorRaised` of `haylen.core.Events`.
- Feed the [streams](plugins.md#streams) of a plugin through `haylen.platform.Streams`, open the [screens](plugins.md#desktop-screens) of a plugin over the window of the app through `haylen.platform.ScreenOpeners` and cover the app through `haylen.platform.Covers`.
- Reach the window of the app as its system knows it through `haylen.platform.NativeHandles` and run work on the main thread of the system through `haylen.platform.MainThread`, as [native handles](plugins.md#native-handles-and-the-main-thread) describe.

The handlers end with their owner. They answer after the engine handlers and before the platform handlers. The [desktop part of plugins](plugins.md#the-desktop-part) shows an engine part that answers a method.

## Calls from a plugin

Code that is no script calls plugins through the service `haylen.platform.Bridge` of the plugin contract, on the frame thread, such as the runtime of another [language](../core/languages.md) or an engine part that builds on the native part of another plugin. A call takes the same road as `bridge.callAsync`: the method goes to its handler, and the answer comes in a later frame.

- The function `call` takes the method, the parameters as JSON text with their byte buffers, a timeout and an owner. Its callback runs once with an `Answer`, whose `value` is the JSON text of the result, or of the failure with its `message`, `code` and `data`.
- The function `openScreen` opens a [screen](#screens) of a plugin the same way.
- The function `cancel` gives up a call or a screen by its handle, and so does the end of its owner. The plugin hears it, and the callback never runs.
- The function `listen` hears the events of a name until `removeListener` or the end of its owner.

```cpp
const auto bridge = engine.getClient<haylen::platform::BridgeClient>();
// clang-format off
const HaylenCallback scanned = haylen::core::ContractCallback::make<haylen::platform::BridgeClient::Answer>([](const haylen::platform::BridgeClient::Answer& answer) {
    haylen::core::Log::info("The camera {} with {}.", answer.ok ? "answered" : "failed", answer.value);
});
// clang-format on
static_cast<void>(bridge.call({.method = "camera.scan", .params = R"({"kind": "qr"})", .timeout = 30.0}, scanned));
```

## C++ handlers and calls

The class `haylen::platform::Bridge` in `engine/include/haylen/platform/Bridge.hpp` is the whole bridge, and `engine.getPlatform()` returns the running one.

| Member | Meaning |
| --- | --- |
| `addHandler(std::string method, Bridge::Handler handler, core::Lifetime owner = {})` | Answers a method inside the engine until the `core::Connection` that it returns or the owner ends, or a later handler of the method replaces it. The handler receives the `const Bridge::Payload& params`, JSON with its `std::vector<std::byte>` buffers and the tokens of its data views, and a `Bridge::Reply`. The reply takes a `Bridge::Result{ok, value, error}`, whose `value` is a `Bridge::Payload` and whose `Bridge::Error` has a `message`, a `code` and `data`. An empty method name throws `A platform handler needs a method name and a function.`. |
| `hasHandler(std::string_view method)` | Whether an engine handler answers the method. |
| `call(std::string_view method, const Bridge::Payload& params, Bridge::Callback callback, timeout)` | Calls a method and returns the id of the call. The callback receives the `Bridge::Result` on the frame thread. An optional `std::chrono::steady_clock::duration` fails the call with the code `timeout` once it passes. |
| `cancel(std::uint64_t id)` | Fails a pending call with the code `cancelled` at the next pump, tells native code, and returns whether the call was pending. |
| `getMailbox()` | A `Bridge::Mailbox`, whose `post` queues work for the frame thread from any thread until the bridge is gone. Native callbacks deliver their calls through it. |
| `on(const std::string& event, std::function<void(const Bridge::Payload&)> listener, core::Lifetime owner = {})` | Listens to native events and returns a `core::Connection`. The listener ends with the connection or with the owner. |
| `send(std::string_view method, const Bridge::Payload& params)` | Calls a method whose answer nobody needs, without a pending call. |
| `resolve(std::uint64_t id, bool ok, std::string_view resultJson, buffers = {})` | Answers a call with the byte buffers of its JSON. It is safe from any thread. |
| `emit(std::string_view event, std::string_view payloadJson, buffers = {}, const Bridge::EmitOptions& options = {})` | Sends an event with the byte buffers of its JSON, from any thread. With `options.retain` it waits for the first listener of its name, and with `options.batched` it arrives in the list of its frame. |
| `getPendingCallCount()` | The calls that still wait for an answer. |

The engine gives C++ code two more services next to the bridge. The function `engine.getNativePlugins()` returns the plugins of `haylen.json` as `haylen::platform::NativePlugin` records with `id`, `version`, `parameters` and `native`. The function `engine.getScreens()` returns the `haylen::platform::Screens` that open the screens of plugins, as the [plugin guide](plugins.md#screens-in-c) describes.

A plugin is the usual home for C++ handlers, because its `start` runs with every new engine:

```cpp
class CloudSavePlugin final : public haylen::core::Plugin {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("app.cloud-save");
    }

    void start(haylen::core::Engine& engine) override {
        engine.getPlatform().addHandler("save.cloudSync", [](const haylen::platform::Bridge::Payload& params, haylen::platform::Bridge::Reply reply) {
            if (!params.json.contains("slot")) {
                reply(haylen::core::Failure{.code = "missingSlot", .message = "The method save.cloudSync needs a slot."});
                return;
            }
            reply(haylen::platform::Bridge::Payload{.json = {{"synced", params.json.at("slot")}}});
        });
    }
};
```

A C++ application adds it to its plugin set with `set.add(std::make_unique<CloudSavePlugin>())` in `Application::configurePlugins`, as the [plugins guide](../core/plugins.md#the-plugin-set) describes, and Lua then calls `bridge.callAsync('save.cloudSync', {slot = 2})`. A handler may keep the reply and answer later from another thread. An answer that comes after the engine stopped is dropped. C++ code sends events and calls methods the same way Lua does:

```cpp
engine.getPlatform().emit("app.link", R"({"url": "island://beach"})");
engine.getPlatform().emit("motion-sensors.reading", R"({"x": 1, "y": 2})", {}, {.batched = true});
engine.getPlatform().call("profile.load", {.json = {{"id", "me"}}}, [](haylen::platform::Bridge::Result result) {
    if (!result.isOk()) {
        haylen::core::Log::warning("The method profile.load failed: {}", result.getFailure().message);
        return;
    }
    haylen::core::Log::info("Playing as {}", result.getValue().json.value("name", std::string("a guest")));
});
```

Bytes travel next to the JSON, which refers to each buffer with `haylen::core::JsonBytes::makeReference(index)`. The function `JsonBytes::findReference` reads a reference back:

```cpp
#include "haylen/core/JsonBytes.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/Bridge.hpp"

const std::vector<std::uint8_t> png = engine.getPackage().readAsset("photos/beach.png");
std::vector<std::byte> photo(reinterpret_cast<const std::byte*>(png.data()), reinterpret_cast<const std::byte*>(png.data()) + png.size());
engine.getPlatform().call("gallery.save", {.json = {{"image", haylen::core::JsonBytes::makeReference(0)}, {"album", "Island"}}, .buffers = {std::move(photo)}}, [](haylen::platform::Bridge::Result result) {
    if (result.isOk()) {
        const std::size_t thumbnail = *haylen::core::JsonBytes::findReference(result.getValue().json.at("thumbnail"));
        haylen::core::Log::info("The thumbnail takes {} bytes", result.getValue().buffers[thumbnail].size());
    }
});
```

## Complete example

This example adds the method `app.reducedMotion` to the local plugin `app` of an app, which tells the app whether the player asked the system for less motion, and the event `app.reducedMotionChanged`. Android and the web answer natively. The app turns its camera shake off when the answer says so, and keeps it on where no native code answers.

### Android

The class `AppPlugin` of `plugins/app/android/src/main/kotlin/AppPlugin.kt`, the Android part of the plugin, adds them when it starts:

```kotlin
package com.example.game.app

import android.content.ContentResolver
import android.database.ContentObserver
import android.os.Handler
import android.os.Looper
import android.provider.Settings
import dev.haylen.plugin.HaylenHandlerOptions
import dev.haylen.plugin.HaylenPlugin
import dev.haylen.plugin.HaylenPluginContext
import org.json.JSONObject

// Tells the app whether the player turned the animations of Android off, and when that changes.
class AppPlugin : HaylenPlugin() {
    override fun start(context: HaylenPluginContext) {
        val resolver = context.application().contentResolver
        context.addHandler("reducedMotion", HaylenHandlerOptions.BACKGROUND) { _, reply -> reply.success(motion(resolver)) }

        val observer = object : ContentObserver(Handler(Looper.getMainLooper())) {
            override fun onChange(selfChange: Boolean) {
                context.emit("reducedMotionChanged", motion(resolver))
            }
        }
        resolver.registerContentObserver(Settings.Global.getUriFor(Settings.Global.ANIMATOR_DURATION_SCALE), false, observer)
    }

    companion object {
        fun motion(resolver: ContentResolver): JSONObject = JSONObject().put("reduced", Settings.Global.getFloat(resolver, Settings.Global.ANIMATOR_DURATION_SCALE, 1f) == 0f)
    }
}
```

The handler reads a setting and touches no view, so it runs on the background thread of the bridge. The observer works from API 27, the minimum of the engine. The event reaches the app even when the player changes the setting while the app is in the background.

### Web

The web module of the plugin, `plugins/app/web/app.js`, adds them when it starts:

```js
export default class AppPlugin {
    start(context) {
        const query = window.matchMedia("(prefers-reduced-motion: reduce)");
        context.addHandler("reducedMotion", () => ({ reduced: query.matches }));
        query.addEventListener("change", () => context.emit("reducedMotionChanged", { reduced: query.matches }));
    }
}
```

### Lua

The file `source/main.lua`:

```lua
local async = require('async')
local bridge = require('haylen.bridge')

local motion = {shake = true}

local function applyMotion(answer)
    motion.shake = not answer.reduced
end

-- Only Android and the web answer app.reducedMotion natively, so the call fails with the code noHandler elsewhere and the shake stays on.
async.spawn(function()
    local answer, message, failure = bridge.callAsync('app.reducedMotion'):await()
    if answer then
        applyMotion(answer)
    elseif failure.code ~= 'noHandler' then
        print('The method app.reducedMotion failed: ' .. message)
    end
end)

bridge.on('app.reducedMotionChanged', applyMotion)
```

## Testing bridge code

The device of the engine tests records every call that reaches native code, and a test answers it through the bridge:

```cpp
ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 1; }));
fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, true, R"({"model": "phone"})");
```

The function `test::TestDevice::getPlatformCalls()` of the test support returns the id, the method, the JSON parameters, the byte buffers and the data views of each call, which it holds the way native code does. The function `getCancelledCalls()` returns the ids of the calls that the bridge gave up through a timeout or a cancel. A test answers with buffers the way native code does, such as `resolve(id, true, R"({"png": {"$bytes": 0}})", {pngBytes})`, and sends batched events with `emit(event, json, {}, {.batched = true})`. A C++ test stands in for a native method with `Bridge::addHandler`, whose handler answers inside the engine before any native handler. The native interop tests add the test engine part of `engine/tests/native/`, which adds its handlers to `haylen.platform.BridgeHandlers`. The [testing guide](../tools/testing.md) describes the whole test support.
