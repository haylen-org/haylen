# 🔌 Platform Handlers

A local plugin of the [test project](../../README.md) with the platform handlers of the test `NAT-005`, Platform handlers: suspending Kotlin and a Java handler that throws on Android, async Swift on Apple platforms and JavaScript on the web. They answer with typed errors, fail their calls instead of crashing when they throw, and hear when the app cancels a call or its timeout passes. The project lists it in its `haylen.json` with no parameters, and the backend of each target builds it into the generated project as the [plugin guide](../../../../docs/platform/plugins.md) describes.

## Lua API

```lua
local haylen = require('haylen')
local platformHandlers = require('platform-handlers')

local answer = platformHandlers.greet('Lua'):await()
print(answer.greeting, answer.language)

local connection = platformHandlers.onCancelled(function(stopped) print(stopped.language) end)
local cancellation = haylen.newCancellation()
platformHandlers.slow({cancel = cancellation})
cancellation:cancel()
```

| Function | Meaning |
| --- | --- |
| `platformHandlers.greet(name)` | Calls `platform-handlers.greet`, which answers `{greeting, language}` a moment later. |
| `platformHandlers.refuse()` | Calls `platform-handlers.refuse`, which fails with the code `refused` and the data `{reason = 'requested'}`. |
| `platformHandlers.explode()` | Calls `platform-handlers.explode`, whose handler throws, which fails the call with the code `exception`. |
| `platformHandlers.slow(options)` | Calls `platform-handlers.slow` with the options of `bridge.callAsync`, such as `cancel` and `timeout`. It never answers by itself, and its handler sends `platform-handlers.cancelled` when the call ends early. |
| `platformHandlers.onCancelled(listener)` | Calls `listener` with `{language}` whenever a slow handler stopped, and returns the connection. |

## Platforms

| Platform | Native part |
| --- | --- |
| iOS, Mac Catalyst, tvOS, visionOS, macOS | `apple/PlatformHandlersPlugin.swift`, whose handlers are async functions registered with `register` of the Swift helpers of the engine. |
| Android | The module in `android/`, whose Kotlin `PlatformHandlersPlugin` registers suspending handlers with `HaylenCoroutines.register` of the `haylen-coroutines` library and the Java `ExplodeHandler`. |
| Web | `web/platform-handlers.js`, whose handlers return promises and follow the `AbortSignal` of their call. |
| Desktop player, Windows, Linux | None, so calls fail with the code `noHandler`. |

The plugin needs no setup on any platform.
