# 📖 `haylen.native`

The module `haylen.native` loads native libraries for the `ffi` module of Varn, finds their symbols and makes callbacks that native code may call from any thread. Varn's `ffi` declares the C functions and types of a library and calls them. This module finds the file of the library where the app ships it, hands the library the C interface of the engine and brings the calls of native code back to the frame thread. The [native code guide](../platform/native.md) explains when to use it, how to ship libraries with an app and how to call SDKs that have a C API.

```lua
local ffi = require('ffi')
local native = require('haylen.native')
```

The browser loads no native libraries. There `native.available()` returns `false`, and `native.findSymbol` returns `nil`. The function `native.load` raises the error of a library that the app does not link, and `native.callback` raises the error of a platform that makes no native callback, as the table of [errors](#errors) lists.

## Functions

### native.available()

Returns `true` where the platform loads native libraries, which is every platform but the browser.

```lua
local native = require('haylen.native')

if not native.available() then
    print('This build calls JavaScript through haylen.bridge instead.')
end
```

### native.load(name, options)

Loads a library and returns the namespace of Varn's `ffi` whose fields are the functions that `ffi.cdef` declared. Call them with the C types of their parameters and results. The argument `name` is one of these:

- **A path**, which is any name with a folder in it, such as `/opt/sdk/libsdk.so` or `./libsdk.dylib`. It loads as given.
- **A file name** with an extension, such as `game_platform.dll` or `libgame_platform.so`. The function looks for it in the folders below.
- **A library name** without prefix and extension, such as `native-test`. It becomes the file names of the platform: `libnative-test.dylib` and `native-test.framework/native-test` on macOS and Mac Catalyst, `native-test.framework/native-test` on iOS, tvOS and visionOS, `native-test.dll` on Windows, and `libnative-test.so` on Linux and Android.

The function looks for a name in this order, and the first file that loads wins:

1. The folders that the `--native` option of the player adds. The command `haylen app run` passes the folder where the target `player` builds the native libraries of the app and its plugins, and the folder with every [`productLibrary`](../reference/plugin-json.md#product-contributions) of the plugins.
2. The folders of the platform. That is `Contents/Frameworks` of the app bundle and then the folder of the executable on macOS and Mac Catalyst, and `Frameworks` of the app bundle on iOS, tvOS and visionOS. On Windows it is the folder of the executable, and on Linux the folder of the executable and its `lib` folder. On Android it is the libraries of the APK, which the dynamic linker finds by name.
3. The libraries linked into the app, which the app adds with their symbols as its process starts, as the apps of iOS, Mac Catalyst, tvOS and visionOS do with static libraries. For them `native.load` returns `ffi.C`, because their symbols are part of the app. The namespace `ffi.C` finds the added symbols by name without the app exporting them.

Windows loads a library with its wide path. It looks for the libraries that a library depends on in its own folder and in the system folders. A library stays loaded for the rest of the process, even after the app restarts, because native code may still run from it.

The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `global` | boolean | `false` | Makes the symbols of the library visible to the libraries loaded after it, which some SDKs expect from their plugins. |

These are the errors of the function:

- An empty name raises `A native library needs a name or a path.`.
- A library that does not load raises `The native library "<name>" could not be loaded. These are the places it searched:`, followed by every place the function tried and why each one failed, such as `not found` or the message of the dynamic linker. The message ends with `Put the library in one of them or load it by its path.`.
- An unknown option raises `Unknown option "<key>".`.

```lua
local ffi = require('ffi')
local native = require('haylen.native')

ffi.cdef[[
    typedef struct NativeTestPoint { int32_t x; int32_t y; } NativeTestPoint;
    int32_t native_test_add(int32_t a, int32_t b);
    const char* native_test_origin(void);
    NativeTestPoint native_test_point_add(NativeTestPoint a, NativeTestPoint b);
    void native_test_fill(uint8_t* buffer, size_t size, uint8_t seed);
    uint32_t native_test_checksum(const uint8_t* buffer, size_t size);
]]

local lib = native.load('native-test')
print(lib.native_test_add(20, 22))
print(ffi.string(lib.native_test_origin()))

local sum = lib.native_test_point_add(ffi.new('NativeTestPoint', {1, 2}), ffi.new('NativeTestPoint', {x = 10, y = 20}))
print(sum.x, sum.y)

local buffer = ffi.new('uint8_t[?]', 8)
lib.native_test_fill(buffer, 8, 1)
print(lib.native_test_checksum(buffer, 8))
```

### native.findSymbol(name)

Returns the address of the symbol `name` as a light userdata, or `nil` when no library has it. The search covers the symbols of the libraries linked into the app, the libraries loaded so far in the order they loaded, and the app itself. The address goes where C takes a pointer, such as a parameter declared `void*` or a function pointer. The function `ffi.cast` turns it into any typed pointer, and a function pointer made this way is called like a function.

The app itself is what the dynamic linker of the platform sees of it, which depends on the platform and the configuration. On Apple platforms, Android and Linux the search also reaches the libraries of the system that the process links, such as the C library. On Windows it reaches only the executable. A release is what `haylen app build --config Release` builds:

| Platform | Debug | Release |
| --- | --- | --- |
| Apple platforms | Every global symbol with default visibility in the code of the app, its plugins and its Swift packages. Xcode links that code into the library `<App>.debug.dylib`, which keeps every global symbol, and a C++ app keeps it in its executable. The symbols that dependencies of the engine keep visible, which the [build guide](../tools/build.md#settings-of-release-binaries) names, are found too. | No symbol of the code of the app. The linker drops every function that native code never calls, since an executable keeps only what its entry point reaches, and the release strips the executable, which keeps only `__mh_execute_header` and the weak definitions in its exports. |
| Android | Every symbol with default visibility in the library that plays the app, which holds the engine. | Only `JNI_OnLoad`, the `Java_*` functions and `GameActivity_onCreate`, which the version script of the library of the app exports. |
| Windows | Only what the executable exports with `__declspec(dllexport)`. The engine exports `NvOptimusEnablement` and `AmdPowerXpressRequestHighPerformance`, which ask the drivers for the discrete GPU. | The same as Debug. |
| Linux | No symbol, since an executable exports none unless it links with `-rdynamic`. | The same as Debug. |

So native code that Lua finds by name in every configuration lives in a library that `native.load` loads, or adds its symbols as [static libraries](../platform/native.md#static-libraries-on-ios-mac-catalyst-tvos-and-visionos) do.

```lua
local ffi = require('ffi')
local native = require('haylen.native')

native.load('native-test')
local address = native.findSymbol('native_test_add')
local add = ffi.cast('int32_t (*)(int32_t, int32_t)', address)
print(address ~= nil, add(20, 22))
```

### native.callback(declaration, fn, options)

Makes a C function pointer that runs `fn` on the frame thread, and returns a [`NativeCallback`](#nativecallback) whose `pointer` goes to native code. The argument `declaration` is a C function type that returns `void`, with optional parameter names, such as `'void (int32_t code, const char* text)'`. Native code may call the pointer from any thread. The callback copies the arguments at once and returns, and `fn` receives them on the frame thread.

The table `options` is optional:

| Option | Value | Meaning |
| --- | --- | --- |
| `thread` | `'any'` | The default. Every call waits for the start of the next frame, whichever thread made it. The bridge delivers the queue of calls there. |
| `thread` | `'frame'` | A call on the frame thread runs `fn` at once, inside the native call. A call from another thread waits for the next frame. Use it for SDKs that call back while the app pumps them from Lua. |

Each parameter arrives in Lua as follows:

| Declared as | Arrives as |
| --- | --- |
| `bool`, `_Bool` | A boolean. |
| An integer type, such as `int`, `unsigned`, `long long`, `int32_t`, `uint64_t`, `size_t`, `intptr_t` or an `enum` | An integer. Unsigned 64-bit values above the largest Lua integer wrap around. |
| `float`, `double` | A number. |
| `const char*` | A copy of the text, or `nil` for a null pointer. |
| `T name[count]` | A string with the bytes of `count` elements of `T`. The `count` is a number or the name of an integer parameter of the declaration, before or after it, such as `const uint8_t data[size]`. A null pointer arrives as `nil`. |
| Any other pointer, such as `void*`, `char*` or `struct Session*` | A light userdata, or `nil` for a null pointer. |

A copied pointer outlives the native call, but the memory it points to may not. So a call that waits for the next frame reads only memory that native code keeps alive, or declares the bytes it needs as a range. A callback with `thread = 'frame'` that runs inside the native call may read what its pointers point to during `fn`.

An error raised in `fn` stops the app with the error screen, and native code goes on as if `fn` had returned. A range whose count arrives negative does not call `fn`, and it stops the app with `The native callback received the negative length <count> for "<name>".`.

A callback lives until `callback:release()`, even when Lua no longer holds it, because native code may keep its pointer. When the app stops, every callback of the app stops calling Lua. A call that arrives afterwards, even after the app restarted, does nothing. A callback that must return a value to native code at once is a Varn `ffi.cast` callback instead, as the [native code guide](../platform/native.md#callbacks) explains.

A declaration that is not a C function type returning `void`, or that has a parameter of an unknown type, a structure passed by value or a range without a count, raises an error that names the problem. The [errors](#errors) section lists them.

```lua
local ffi = require('ffi')
local native = require('haylen.native')

ffi.cdef[[
    typedef void (*NativeTestReporter)(int32_t value, const uint8_t* data, size_t size);
    typedef void (*NativeTestVisitor)(int32_t index, const char* label);
    void native_test_report_later(NativeTestReporter reporter, int32_t value);
    int32_t native_test_visit(int32_t count, NativeTestVisitor visitor);
]]
local lib = native.load('native-test')

-- The library calls it from a thread of its own, and the function runs at the start of the next frame.
local reporter = native.callback('void (int32_t value, const uint8_t data[size], size_t size)', function(value, data, size)
    print('Reported', value, #data, size)
end)
lib.native_test_report_later(reporter.pointer, 42)

-- The library calls it during native_test_visit on the frame thread, so it runs at once.
local visitor = native.callback('void (int32_t index, const char* label)', function(index, label)
    print('Visited', index, label)
end, {thread = 'frame'})
lib.native_test_visit(3, visitor.pointer)
visitor:release()
```

### Libraries that answer the bridge

A library of `native.load` holds functions that Lua calls through `ffi`. Native code that answers the methods of a plugin, sends its events, feeds its streams or opens its screens is the engine part of the plugin instead, which reaches the engine through the services of the [plugin contract](../tools/contract.md) on every platform, as the [desktop part of plugins](../platform/plugins.md#the-desktop-part) describes.

## NativeCallback

A `NativeCallback`, named `haylen.NativeCallback` in messages, is the C function pointer that [`native.callback`](#nativecallbackdeclaration-fn-options) returns.

### callback:release()

Releases the function pointer. Native code must no longer call it. Releasing twice does nothing.

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `pointer` | light userdata | The C function pointer, which an `ffi` function takes for any pointer parameter, a function pointer included. Reading it after `release` raises `This "haylen.NativeCallback" was already released.`. |
| `released` | boolean | Whether `release` was called. |

The properties are read-only.

```lua
local native = require('haylen.native')

local done = native.callback('void (int status)', function(status)
    print('Finished with', status)
end)
print(done.pointer, done.released) -- The address of the function and false.
done:release()
print(done.released) -- true
```

## Errors

These messages are raised by the functions and methods of the module.

| Message | Cause |
| --- | --- |
| `This platform loads no native library at run time, so the library "<name>" loads only when the app links it, which it does not. Where the platform links native libraries, list it in the "native" section of "haylen.json" with "link": "static" and the symbols that Lua calls. A web page links none, so a web app reaches JavaScript through "haylen.bridge" instead.` | The function `native.load` ran where the platform loads no library at run time, such as the browser, for a library that the app does not link. |
| `This platform makes no native callback, since it writes no code into memory for the function pointer that native code would call. A web app reaches JavaScript through "haylen.bridge" instead.` | The function `native.callback` ran where the platform writes no code into memory, such as the browser. |
| `A native library needs a name or a path.` | The name of `native.load` is empty. |
| `The native library "<name>" could not be loaded. These are the places it searched: <places> Put the library in one of them or load it by its path.` | No place of the search held a library that loads. Each place comes on its own line with the reason it failed. |
| `The option "thread" of "callback" is invalid: unknown value '<thread>'.` | The option `thread` of `native.callback` has another value. |
| `A native callback returns nothing, so its declaration is "void" and the parameters, such as "void (int code, const char* text)".` | The declaration returns another type. |
| `The native callback declaration has the unknown type "<type>".` | A parameter has a type that the declaration does not know. |
| `<parameter> of the native callback declaration is not a C number type, and a callback reads other values only through pointers.` | A parameter is a structure or another value passed by value. |
| `<parameter> of the native callback declaration needs a count or the name of a length parameter between "[" and "]".` | A range has no count. |
| `<parameter> is a range of elements whose size the native callback declaration does not know. Use "uint8_t" or another C number type.` | A range has elements of `void` or of an opaque type. |
| `<parameter> of the native callback declaration has the count "<count>", which is no whole number that memory holds.` | The count between `[` and `]` has letters in it or is too large. |
| `The length "<length>" of the native callback parameter "<name>" must name an integer parameter.` | A range names a length that is not an integer parameter. |
| `The native callback received the negative length <count> for "<name>".` | Native code passed a negative count for a range. This stops the app with the error screen instead of calling the function. |
| `This "haylen.NativeCallback" was already released.` | The code read `pointer` of a callback after `free`. |
| `Unknown option "<key>".` | An options table has a key that the function does not take. |

Other mistakes in the text of a declaration, such as a missing `)` or an unexpected character, raise a message that starts with `The native callback declaration` and names what is wrong.
