# 🔌 Native Test

A local plugin of the [test project](../../README.md) with two parts. Its engine part, the engine part of `engine/tests/native/NativeTestPlugin.cpp` that the engine tests add, answers the handlers `native-test.<name>` through the contract on every platform, sends its events from threads of its own, or from the one of the frames in the browser, and opens the screen `panel`, which the test `NAT-003` checks. Its web part stands in for the functions of the test library of the engine, the C++ library of `engine/tests/native/`, in the browser, which loads no native libraries, so the checks of `NAT-001` and `NAT-002` run against its answers there. On every other platform the project loads the library itself. The folder `engine/` holds the CMake project of the engine part, and the folder `native/` the CMake project of the library, `native-test`, and of its static copy for iOS, Mac Catalyst, tvOS and visionOS, `native-test-static`, which the `native` section of the `haylen.json` of the project names. The project lists the plugin in its `haylen.json` with no parameters.

## Lua API

```lua
local nativeTest = require('native-test')
local bridge = require('haylen.bridge')

print(nativeTest.callAsync('add', {a = 20, b = 22}):await())
local echo = bridge.callAsync('native-test.echo', {word = 'hello'}):await()
```

| Function | Meaning |
| --- | --- |
| `nativeTest.callAsync(name, params)` | Calls the function `name` of the library in the browser, which the page answers with its result. |

The web part answers these methods in the browser.

| Method | Answer |
| --- | --- |
| `add`, `scale` | The sum of `a` and `b`, and the product of `value` and `factor`. |
| `origin` | `javascript`. |
| `pointAdd`, `rectGrow` | The sum of the points `a` and `b`, and `rect` grown by `amount` on every side. |
| `fill`, `checksum` | `size` bytes that count up from `seed`, and the FNV-1a hash of `bytes`. |
| `reportLater` | `null`, and a moment later the event `report` with `{value, data}`. |

The engine part answers these methods on every platform, and sends the retained event `ready` with `{plugin, thread}` from a thread of its own as it starts.

| Method | Answer |
| --- | --- |
| `echo` | `{echo, thread}` with the parameters, from a thread of the part, right after the event `echoed` with the same table. |
| `echoBytes` | `{same, reversed, size}` with the bytes of `data` and the same bytes reversed. |
| `burst` | `null`, after `count` batched events `burst` with `{index, byte}`. |
| `fail` | A failure with the code `nativeTestFailure` and the data `{reason = 'requested'}`. |
| `wait` | Nothing until the app gives the call up, and then the event `cancelled` with `{call}`. |

## Platforms

The engine part runs on every platform, and the web part in the browser. The plugin needs no setup.
