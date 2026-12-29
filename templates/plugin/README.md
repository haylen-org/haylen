# 🔌 {{TITLE}}

A Haylen plugin that echoes messages through the native code of every platform. Its Lua API is the same on every platform, and `docs/platform/plugins.md` of the Haylen repository explains how plugins work.

## Installation

The command `plugin add` copies the plugin into `plugins/{{ID}}/` of the app:

```sh
haylen plugin add path/to/{{ID}} my-app
```

With `--reference`, the app keeps the plugin where it is, so apps that share the plugin follow its folder:

```sh
haylen plugin add path/to/{{ID}} --reference my-app
```

A plugin in a git repository is added from its address at a branch, tag or commit. With `--reference`, the tooling pins the commit in `haylen.lock` of the app, which a Release build needs, and `haylen plugin update {{ID}}` pins the commit that the ref names later:

```sh
haylen plugin add https://example.com/{{ID}}.git --ref 1.0.0 --reference my-app
```

Each of them lists the plugin in the `plugins` section of `haylen.json`. The values of its [parameters](#parameters) go under `parameters`, and a reference also names the folder of the plugin in `path`, relative to the app:

```json
{
    "plugins": {
        "{{ID}}": {"path": "../{{ID}}", "parameters": {}}
    }
}
```

## Platforms

| Platform | Native part | Setup |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS, macOS | `apple/{{NAME}}Plugin.swift` | None. |
| Android | The library module in `android/` | None. |
| Web | `web/{{ID}}.js` | None. |
| Windows, Linux, and macOS in the desktop player | The engine part of `engine/` | None. The backend builds the engine part with CMake against the installed SDK of the engine, and the app links it in or the desktop player loads it. |

## Engine part

The CMake project of `engine/` is the engine part of the plugin, a plugin of the engine contract that `parts.engine` of `plugin.json` declares with its entry `haylen_plugin_{{SYMBOL}}`. Every app of the plugin links it in on every platform, and the desktop player loads it as a library. It adds the handler of `{{ID}}.echo` to `haylen.platform.BridgeHandlers` wherever `getPlugins` of `haylen.platform.NativeCalls` lists no native part of the plugin, which are the desktop player and the Windows and Linux apps, so the C++ of the plugin answers there through the contract, as the native part of each other platform does. It also hooks the update stage of the frame and writes a line to the log once the first frame of each engine updated. The same library brings the process part of the plugin, a plugin of the process scope that `parts.engine` declares with its entry `haylen_plugin_{{SYMBOL}}_process`, which starts once with the process before its first app and writes a line to the log, where an SDK that starts once for the process starts. It reaches the engine through the plugin contract alone, so `haylen plugin package` ships it as prebuilt binaries for each target instead of its source:

```sh
haylen plugin package path/to/{{ID}} --target ios --target android --output path/to/{{ID}}-release
```

## Tests

The CMake project of `tests/` holds the tests of the engine part, which run it through its entry with the fakes of the services of the plugin contract in place of the engine, from the test kit `haylen::test` of the SDK. The command `plugin test` builds them against the desktop SDK of this machine and runs them:

```sh
haylen plugin test path/to/{{ID}}
```

## Tool extension

The Python package of `tooling/` is a tool extension of the plugin, whose command `{{CAMEL}}Echo` the command `haylen plugin run` starts in the folder of an app that lists the plugin, with the words after `--`, and which answers those words as its result:

```sh
haylen plugin run {{CAMEL}}Echo path/to/app -- hello
```

## Parameters

The plugin has no parameters yet, so its entry in `haylen.json` is an empty object.

## Lua API

```lua
local plugin = require('{{ID}}')
```

### plugin.echoAsync(message)

Sends `message` to the native part of the plugin, which answers with the same message. Returns the promise of a bridge call, whose `await` gives `{message = message}`, or `nil`, the message and the failure `{code, message, data}`.

```lua
local async = require('async')
local plugin = require('{{ID}}')

async.spawn(function()
    local result, message = plugin.echoAsync('hello'):await()
    print(result and result.message or message)
end)
```

### plugin.on('echoed', listener, options)

Calls `listener({message = message})` after every echo and returns the connection of the listener, whose `disconnect()` stops it. The option `owner` ends the listener with its owner, such as a scene.

```lua
local plugin = require('{{ID}}')

local echoes = plugin.on('echoed', function(payload)
    print('Echoed ' .. payload.message)
end)
```

## Native API

| Method or event | Params or payload | Answer |
| --- | --- | --- |
| `{{ID}}.echo` | `{message}` | `{message}` |
| `{{ID}}.echoed` (event) | `{message}` | |
