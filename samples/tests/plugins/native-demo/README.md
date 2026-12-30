# 🔌 Native Demo

A Haylen plugin that exercises every capability of native plugins with the APIs of each platform alone: calls on the main thread and on a background thread, typed failures, timeouts and cancellation, bytes both ways and an image drawn natively, video and audio streams, events, retained events and batched events, parameters with defaults, a native banner over the app that reserves its edge, a native screen that covers the app, screens of the plugin whose end reaches the next app after a restart, the file picker of the platform, the prompts of the system before the capabilities they guard, local notifications, the native code of the plugin `native-base` that it depends on, URLs that open the app and the errors that stop it, an engine part in C++ with a process part from the same library, tests of the process part, an editor module and a tool extension. It also simulates the SDKs that real plugins bring, with the same APIs alone: a camera with photos and a microphone, the location and a map, the share sheet and other apps, and a fake store, fake ads and a fake sign-in, whose sheets are screens of the plugin. It is a plugin of the [test project](../../README.md), whose Plugins category, the tests from `PLG-001` to `PLG-035`, exercises every capability, and [the plugin guide](../../../../docs/platform/plugins.md#demo-plugin) walks through it as the reference for writing a plugin on each platform. Its Lua API is the same on every platform.

## Installation

```sh
haylen plugin add samples/tests/plugins/native-demo my-app
```

The plugin depends on the plugin [`native-base`](../native-base/README.md), which the app lists too, so add it first with `haylen plugin add samples/tests/plugins/native-base my-app`. The command `plugin add` copies the plugin into `plugins/native-demo/` of the app and lists it in the `plugins` section of its `haylen.json`. Every [parameter](#parameters) that the entry leaves out takes its default, and the values of the app go under `parameters`:

```json
{
    "plugins": {
        "native-base": {},
        "native-demo": {"parameters": {"greeting": "Hello from my app", "tickInterval": 0.5}}
    }
}
```

## Platforms

| Platform | Native part | What it uses |
| --- | --- | --- |
| iOS, iPadOS, Mac Catalyst, visionOS | `apple/`, Swift | `NativeDemoCamera.swift` and `NativeDemoMicrophone.swift` with AVFoundation for the camera and the microphone, `NativeDemoDevice.swift` with Core Location, a MapKit view over the app, `UIActivityViewController` and the links of other apps, `NativeDemoStore.swift` with the fake store, ads and sign-in as screens of the plugin in alerts of `NativeDemoSheet.swift`, UIKit views over the app, a presented view controller, `UIDocumentPickerViewController`, a UIKit and a SwiftUI screen, the latter in a window of its own on Mac Catalyst, `CVPixelBuffer`s drawn with CoreGraphics and floats from dispatch queues for the streams, `NativeDemoAccess.swift`, which asks the system for the camera and the microphone with `AVCaptureDevice.requestAccess(for:)`, for the location with `requestWhenInUseAuthorization` of a `CLLocationManager` and for notifications with `requestAuthorization(options:)` of `UNUserNotificationCenter` right before the plugin uses them, `UNUserNotificationCenter` for the notification, `NativeBase` of the plugin `native-base` for `dependency`, with `AVFoundation.framework` and `UserNotifications.framework` in `apple.framework` contributions of `plugin.json` and the plugin class as the delegate of the notification center, `CFBundleURLTypes`, `scene(_:openURLContexts:)`, `context.require` for the requirements, CoreGraphics with ImageIO for the image and `NativeDemoGamepad.swift` with the `GCVirtualController` of GameController on iPhones and iPads, which Mac Catalyst and visionOS lack, so `showVirtualController` fails there with the code `unsupported`, and the [native views](#native-views) `video`, a UIKit view of the moving island that CoreGraphics draws, and `page`, a `WKWebView` of a page of the plugin, through `context.views`. |
| tvOS | `apple/`, Swift | The same, without a file picker, a camera, a microphone for apps, a share sheet and notifications that show, so `pickFile`, `startCamera`, `takePhoto`, `startMicrophone`, `share`, `notify` and `showVirtualController` fail with the code `unsupported`, and without a web view, so the native view `page` fails with the reason. |
| macOS app | `apple/`, Swift | The simulations of iOS with `NSSharingServicePicker`, `NSWorkspace` and `NSAlert` sheets, with the entitlements of the hardened runtime that the camera, the microphone and the location need, AppKit views over the app, a sheet, `NSOpenPanel`, an AppKit sheet and a SwiftUI window for the screens, the streams, the prompts of the system, the notification and `dependency` as on iOS, `CFBundleURLTypes`, `application(_:open:)`, CoreGraphics with ImageIO for the image and the native views as on iOS with AppKit. A Mac has no virtual controller of GameController, so `showVirtualController` fails with the code `unsupported`. |
| Android | `android/`, a Kotlin library module | `NativeDemoDevice.kt` with Camera2, `AudioRecord` and `LocationManager`, a drawn map in `NativeDemoMap.kt`, the share sheet and other apps through intents, `NativeDemoStore.kt` with the fake store, ads and sign-in as screens of the plugin in dialogs, the permissions `RECORD_AUDIO`, `ACCESS_FINE_LOCATION` and `ACCESS_COARSE_LOCATION` next to the others, views of the overlay over the app, a full screen `Dialog`, an `AppCompatActivity` of its own for the confirm screen, `ActivityResultContracts.OpenDocument` through the Activity Result API, `NativeDemoAccess.kt`, which adds the screens `cameraPermission`, `microphonePermission`, `locationPermission` and `notificationsPermission` with `ActivityResultContracts.RequestMultiplePermissions` and checks the permissions again before the plugin uses them, `NativeBase` of the module of `native-base` for `dependency`, an intent filter of `HaylenLinkActivity` of `dev.haylen:haylen-links` for the URL scheme and the taps on notifications, an alarm and `NotificationManagerCompat` for the notification, `HaylenRequirements` for the permissions, a `Bitmap` and a `Canvas` for the image and the video stream, the streams of the context, and the [native views](#native-views) `video`, a `View` of the moving island that a `Canvas` draws, and `page`, a `WebView` of a page of the plugin, through `context.views()`. Android has no virtual controller of GameController, so `showVirtualController` fails with the code `unsupported`. |
| Web | `web/native-demo.js`, `web/simulations.js`, `web/demo-shared.js`, `web/screen.html` and `web/view.html` | `getUserMedia` with an audio worklet for the camera and the microphone, the Geolocation API, a drawn map in the overlay, the Web Share API, links of other apps, and `<dialog>` elements for the fake store, ads and sign-in as screens of the plugin, all through `context.require` for a secure context and the API, DOM elements in the overlay, a modal `<dialog>`, a popup and a redirect to `screen.html` for the confirm screen, an `<input type="file">`, the hash of the page address, a `<canvas>` with `toBlob` for the image and the video stream, timers of the page for the tone and the bursts, the prompts of `getUserMedia`, of the Geolocation API and of `Notification.requestPermission` before it uses them, the Notification API for the notification, the class `NativeBase` imported from `haylen-plugin:native-base` for `dependency`, `context.require` for the requirements, and the [native views](#native-views) `video`, a `<canvas>` of the moving island, and `page`, an `<iframe>` of `view.html`, through `context.views.add`. A page has no virtual controller of GameController, so `showVirtualController` fails with the code `unsupported`. |
| Desktop player, Windows, Linux | The desktop half of `engine/`, in C++ | Threads of the system and the services of the contract, with a PNG encoder of its own, the video and audio streams of `haylen.platform.Streams`, the data views of `haylen.platform.DataViews` and a window of its own for the confirm screen over the window of `haylen.platform.Desktop`: a sheet with AppKit on macOS, an owned window with Win32 on Windows and a transient window with Xlib on Linux. The same windows show the fake store, ads and sign-in, and the shell of the system opens other apps. The views of engine parts show on the desktops only inside the GUIs, as the [native views](#native-views) `video` and `page`, so `showBanner`, `setBannerVisible`, `removeBanner`, `showScreen`, `showMap` and `pickFile` fail with the code `unsupported`, and so do the camera, the microphone, the location and `share`, whose desktop APIs differ on each system, `showVirtualController`, which only iPhones and iPads have, and `nativeParameters`, which the Lua API answers with `parameters()`. The links of the scheme reach the app of the desktops as `linkOpened` of the engine alone, without the event `urlOpened` of the plugin. |

Every platform links in `engine/`, the engine part of the plugin, a plugin of the engine contract with its entry `haylen_plugin_native_demo`, which registers the type `native-demo.Engine` as the engine starts it and adds the transport `native-demo.Loopback` and the matchmaker `native-demo.Lobbies` to the network and the save backend `native-demo.Saves` to the storage. On macOS, Windows and Linux its desktop half adds the handlers of the methods of the plugin to `haylen.platform.BridgeHandlers` and the openers of its screens to `haylen.platform.ScreenOpeners`, unless `getPlugins` of `haylen.platform.NativeCalls` lists a native part of the plugin in the language of the platform, as the Swift part of the macOS app of the target `macos` is, so the desktop player and the Windows and Linux apps answer through it. The other systems take the half of `engine/unavailable/`, which adds nothing, since their native parts answer there. The apps link it in, and the desktop player loads it as a library, so `haylen.types.describe('native-demo.Engine')` finds the type wherever the plugin runs, and `haylen.net` opens the peers and the lobbies of the plugin by those names. The loopback transport opens a server and its clients inside the app, with the players `1`, `2` and so on in the order they opened, a client after its server, and carries every message of up to 64 KiB at once. The matchmaker keeps its lobbies in the memory of the app, with the IDs `lobby-<n>`, the invite codes `DEMO<n>` and the members `member-<n>` named `Player <n>`, and data of texts, numbers and booleans that searches filter by. Both are written with the C tables of `haylen/contract/c/HaylenNet.h` alone, as a plugin of a store or of a cloud service writes its own. The save backend keeps the slots that the app pushes to it in the memory of the app too and names each content that it stores, so it compares and stores in one step.

## Parameters

| Parameter | Type | Default | Meaning |
| --- | --- | --- | --- |
| `greeting` | string | `"Hello from the native demo"` | Text of the native banner. |
| `bannerColor` | string | `"#264653"` | Background of the native banner and the native screen, as `#RRGGBB`. Another text fails `showBanner` and `showScreen` with the code `invalidColor`. |
| `tickInterval` | number | `1` | Seconds between two `tick` events. |
| `urlScheme` | string | `"haylendemo"` | URL scheme that opens the app, which the `urlScheme` contribution of the plugin registers on Apple platforms, Android, Windows and Linux. |
| `appGroup` | string | `"group.com.haylen.app.tests"` | The app group whose note the widget shows, on iOS. The app lists the same group in `storage.appGroups` of its `haylen.json`. |
| `cameraUsage` | string | `"The Native Demo plugin asks for the camera to show how a plugin asks the system for it and to simulate the camera of an SDK."` | The `NSCameraUsageDescription` of iOS, iPadOS, Mac Catalyst and macOS, which the camera prompt shows. |
| `microphoneUsage` | string | `"The Native Demo plugin records the microphone to simulate the audio capture of an SDK."` | The `NSMicrophoneUsageDescription` of iOS, iPadOS, Mac Catalyst and macOS. |
| `locationUsage` | string | `"The Native Demo plugin reads the location to simulate the location and the map of an SDK."` | The `NSLocationWhenInUseUsageDescription` and `NSLocationUsageDescription` of the Apple platforms. |
| `macDevices` | boolean | `true` | Whether the macOS app signs with the entitlements `com.apple.security.device.camera`, `com.apple.security.device.audio-input` and `com.apple.security.personal-information.location`, which the hardened runtime needs for the camera, the microphone and the location. The parameter has a value on macOS alone, so the other platforms leave the entitlements out. |

## Notes

The contribution `fileType` of the plugin declares its notes, text files that end in `.demonote` with the MIME type `application/x-native-demo-note`, as a type that the app owns. A note that the person opens with the app on iOS, iPadOS, Mac Catalyst, visionOS, macOS, Android, Windows, Linux or an installed web app reaches it as the event [`fileOpened`](../../../../docs/lua-api/events.md#app-and-plugins), so the plugin needs no native part for it.

## Widget

On iOS and iPadOS 17 and later the plugin brings the widget `Note`, whose SwiftUI and WidgetKit sources in `widget/` the contribution `apple.appExtension` adds to the app. The widget runs without the engine and shows the text that the app wrote into the file `widget/note.txt` of the app group of the parameter `appGroup`, as the [storage guide](../../../../docs/core/storage.md#app-groups) describes. The system reads the file when the person adds the widget and again after a quarter of an hour or later.

```lua
local storage = require('haylen.storage')

storage.shared('group.com.haylen.app.tests'):writeText('widget/note.txt', 'Buy bread')
```

## Native views

The plugin adds three views that the `nativeView` nodes of a GUI show, as the [native views guide](../../../../docs/ui/native-views.md) describes. The view `video` draws the moving island, as the element of a node of the `layered` mode, as the picture that Android draws of the view for a node of the `texture` mode or as the frames of a video stream for a node of the `stream` mode. The view `page` shows a page of the plugin, `view.html` in a frame on the web, a page of its own in a `WKWebView` on Apple platforms and in a `WebView` on Android, only in the `layered` mode. A tap on either view sends the event `tapped` with `{mode}`, and the page adds `count`, the taps on its button so far, while `page` also sends `loaded` with `{title}` once the page loaded. The view `rows` is a long list that the system scrolls over what the GUI draws behind it, with its text in the color of the parameter `textColor`, a table of UIKit on iPhone, iPad, Mac Catalyst and Apple Vision Pro and a `RecyclerView` on Android, only in the `layered` mode, and sends `rested` with `{heights, seconds}` once a fling rests: how far it went in heights of the view, and the seconds that the first nine tenths of that way took. The web, Apple platforms and Android add the views through their context, and the engine part adds them on Windows and Linux through the registry `haylen.platform.NativeViewMakers` of the contract: `video` is a child window of Win32 that draws the island on Windows, and the frames of a video stream for a node of the `stream` mode on both, while Linux, which takes no child window of a plugin, fails the `layered` mode with the reason. Apple TV and the desktops, which have no web view, fail `page` with the reason, and every platform without a list for `rows` fails it too.

```lua
local ui = require('haylen.ui')

ui.mount(ui.nativeView{plugin = 'native-demo', view = 'video', height = 240,
    onNativeEvent = function(event) print(event.kind, event.data.mode) end,
    ui.label{text = 'Starting the view'},
})
```

## Process part

The `engine` part of `plugin.json` names two entries of one library: `entry`, `haylen_plugin_native_demo`, the plugin of the engine scope of `engine/NativeDemoEngine.cpp`, and `processEntry`, `haylen_plugin_native_demo_process`, the plugin of the process scope of `engine/NativeDemoProcess.cpp`. The process part starts once with the process before its first app and provides the service `native-demo.Engines`, which counts the engines that start in the process and keeps the fake store, the fake account, the screen that shows and the last error for the next app. Every engine makes an engine part of its own, which requires that service and reports the number of its engine in the answer of [`demo.engineInfoAsync()`](#demoengineinfoasync).

## Tests

The CMake project of `tests/` runs the process part through its entry with the harness of the test kit `haylen::test` of the SDK. The command `plugin test` builds the tests against the desktop SDK of this machine and runs them:

```sh
haylen plugin test samples/tests/plugins/native-demo
```

## Editor module

The `web.editorModule` contribution names `web/native-demo-editor.js`, which a web editor starts through the request `plugins` of the editor contract and the site of an app leaves out. It shows the type `native-demo.Engine` in the inspector, adds the panel `native-demo.tides` with the tides of `content/tides.json` and the command `native-demo.engineType`, which asks the running app for the category of that type.

## Tool extension

The `toolExtension` contribution declares the extension `nativeDemo`, the package `extensions` of the folder `tooling` with its `uv.lock`. Its command `nativeDemoTides` reads `content/tides.json` of the plugin, logs each tide and answers the highest one:

```sh
haylen plugin run nativeDemoTides samples/tests
```

## Lua API

```lua
local demo = require('native-demo')
```

Every function that talks to the native part returns a promise of a call of [haylen.bridge](../../../../docs/lua-api/bridge.md#bridgecallasyncmethod-payload-options), whose `await` inside a coroutine gives the answer, or `nil`, the message and the failure, a table with `code`, `message` and `data`. Every `on` function returns the connection of the listener, whose `disconnect()` stops it. Without the native part, as in the headless platform of the engine tests, calls fail with the code `noHandler`.

### demo.supported()

Returns whether the native part of the plugin runs on this platform, `bridge.plugin('native-demo').native`.

```lua
local demo = require('native-demo')

if not demo.supported() then
    print('The native part is not available on this platform.')
end
```

### demo.parameters()

Returns the parameters of the plugin, the values of `haylen.json` over the defaults of `plugin.json`. The fields `demo.id` and `demo.version` are the id and the version of the plugin.

```lua
local demo = require('native-demo')

print(demo.id, demo.version, demo.parameters().greeting, demo.parameters().tickInterval)
```

### demo.nativeParametersAsync()

Answers with the parameters as the native part received them from its platform, the same values as `demo.parameters()`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local parameters, message = demo.nativeParametersAsync():await()
    print(parameters and parameters.urlScheme or message)
end)
```

### demo.engineInfoAsync()

Asks the engine part of the plugin, a plugin of the engine contract in C++, which answers `{part, language, engine}` with `'engine'`, `'C++'` and the number of the engine of the app among the engines that started in the process, on every platform. The process part of the plugin, a plugin of the process scope that the `processEntry` of its `engine` part names in the same library, starts once with the process and counts the engines through its service `native-demo.Engines`, so the number grows each time the app restarts in the same process. The handlers that the engine part adds answer before the native parts of the platform, so the answer shows that the app reaches the engine part through the bridge, whether it built the part from its source or linked the binaries of `haylen plugin package`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer = demo.engineInfoAsync():await()
    print(answer.part, answer.language, answer.engine)
end)
```

### demo.windowHandlesAsync()

Asks the engine part which native window the engine hands it through the service `haylen.platform.NativeHandles` of the contract, and answers `{system, handles, frameOnMain}`: the window system, the names of the handles that the part received and whether the frames of the engine run on the main thread of the system. The addresses themselves stay in the native code, which alone can use them, such as to open a dialog over the window of the app.

| Platform | `system` | `handles` |
| --- | --- | --- |
| Android | `'android'` | `window`, `activity`, `javaVm` |
| iOS, iPadOS, Mac Catalyst, tvOS, visionOS | `'uiKit'` | `window`, `view`, `viewController`, `scene` |
| Linux | `'x11'` or `'wayland'` | `window`, `display` |
| macOS | `'appKit'` | `window`, `view` |
| Web | `'web'` | `canvas` |
| Windows | `'win32'` | `window` |
| The headless player | `'none'` | None |

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer = demo.windowHandlesAsync():await()
    print(answer.system, table.concat(answer.handles, ', '))
end)
```

### demo.addArRuntimeAsync(), demo.removeArRuntimeAsync()

Asks the engine part to add its runtime of XR `nativeDemo`, and to remove it again. The runtime runs sessions of augmented reality on every platform without a camera, so the test project shows how a plugin brings the augmented reality of a phone to the engine. It is a runtime of the plugin contract in C++ over the tables of `haylen/contract/c/HaylenXr.h`, which comes before every other runtime while the app holds it and answers `unsupported` for every mode but `immersiveAr`, so the runtimes of the engine and of the platform keep the other modes. The first call answers `{runtime, language}` with `'nativeDemo'` and `'C++'`, and the runtime stays until the second call or until the app stops.

A session of the runtime shows a room that the runtime makes up: a floor of oak planks, a sage wall with a framed picture, warm white walls and a low sideboard of walnut, seen through the camera of a phone held at 1.35 meters that sways slowly in the hands of the person. In every frame it publishes through the tracking of the session:

- The image of its camera, 180 rows in the shape of the window, through `setCameraPixels`, which the view shows behind the world.
- The depth of the room in meters, 45 rows of the distance along the axis of the view, through `setDepth`, which hides what stands behind the sideboard.
- The light of the room, whose brightness and window light drift slowly, with the nine harmonics of a brighter ceiling over a warmer floor, through `setLight`. The camera shows a surface white under 516 lux, so a camera of the app with the exposure `math.pi / 516` shows the surfaces of the app in the light of the room.
- The planes of the floor, the back wall, the two side walls and the top of the sideboard with their labels, once, through `setPlane`.
- The nearest hit of each hit test of the app on those planes, or on the depth of the other surfaces, through `setHits`.

The session enables the features `hitTest`, `planeDetection`, `lightEstimation`, `depthSensing` and `cameraAccess` that the app asks for, takes the spaces `local`, `localFloor` and `unbounded`, and leaves the anchors of the app to the engine, since its room never moves.

```lua
local async = require('async')
local demo = require('native-demo')
local xr = require('haylen.xr')

function Scene:startAr()
    async.spawn(function()
        demo.addArRuntimeAsync():await()
        self.session = xr.requestSessionAsync({mode = 'immersiveAr', space = 'localFloor', optional = {'hitTest', 'lightEstimation', 'depthSensing'}, owner = self}):await()
        print(self.session.runtime)
    end)
end
```

### demo.echoAsync(value)

Sends any JSON value to the native part, which answers on the main thread with `{echo, thread, language}`, where `thread` is `'main'`, or `'frame'` for the desktop half of the engine part, whose handlers run on the frame thread.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer = demo.echoAsync({text = 'hello', list = {1, 2, 3}}):await()
    print(answer.language, answer.thread, answer.echo.text)
end)
```

### demo.computeAsync(limit)

Counts the primes below `limit` off the main thread and answers with `{primes, thread, detail, language}`: on a dispatch queue on Apple platforms, on the background thread of `HaylenHandlerOptions.BACKGROUND` on Android and on a thread of the engine part on the desktops, where `thread` is `'background'`. The web has one thread, so it counts in slices that yield to the page, and `thread` is `'main'`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer = demo.computeAsync(200000):await()
    print(answer.primes, answer.thread, answer.detail)
end)
```

### demo.echoBytesAsync(data)

Sends the bytes of the string `data` to the native part as a byte buffer, marked with `bridge.bytes`, and the native part answers with `{data, size, thread, language}`, where `data` holds the same bytes as a Lua string. Swift reads and answers `Data`, Kotlin a `ByteArray`, JavaScript a `Uint8Array` and C++ the `HaylenBytes` of its call. Without bytes it fails with the code `invalidParams`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local data = string.char(0, 1, 2, 250, 255)
    local echoed = demo.echoBytesAsync(data):await()
    print(echoed.language, echoed.size, echoed.data == data)
end)
```

### demo.generatedImageAsync(width, height)

Draws the picture of the plugin, a small island with a palm and its coconuts under the sun and two clouds, in a sea with waves, in an image of `width` by `height` pixels, from 1 to 2048, and answers with `{png, width, height, drawnWith, language}`, where `png` holds the bytes of a PNG file: drawn with CoreGraphics and written with ImageIO on Apple platforms, drawn in a `Bitmap` and compressed on the background thread on Android, drawn on a `<canvas>` and encoded with `toBlob` on the web, and drawn in memory and encoded by a PNG encoder of the engine part on the desktops. Another size fails with the code `invalidParams`.

```lua
local async = require('async')
local demo = require('native-demo')
local graphics = require('haylen.graphics')

async.spawn(function()
    local image = demo.generatedImageAsync(384, 216):await()
    local texture = graphics.newTexture(image.png)
    print(image.drawnWith, #image.png, texture.width, texture.height)
end)
```

### demo.captureFrameAsync(width, height)

Fills a frame of `width` by `height` RGBA pixels, from 1 to 2048, whose colors move with the index of the frame, the way a camera hands over its frames, and answers with `{frame, width, height, index, language}`. The value `frame` is a [data view](../../../../docs/platform/platform-bridge.md#data-views) that the native part made, whose memory the app reads in place: with `VarnDataView(length:)` in Swift, `VarnDataView.allocate` in Kotlin, `context.VarnDataView.allocate` in JavaScript and `allocate` of `haylen.platform.DataViews` in C++. Another size fails with the code `invalidParams`. In the Worker mode of the web, both calls with data views fail with the code `unsupported`, since the memory of the engine stays in its worker.

```lua
local async = require('async')
local demo = require('native-demo')
local graphics = require('haylen.graphics')

local texture = graphics.newTexture(320, 180, {dynamic = true})

async.spawn(function()
    local shot = demo.captureFrameAsync(320, 180):await()
    texture:update(shot.frame)
    print(shot.language, shot.index, shot.frame.size)
end)
```

### demo.checksumViewAsync(view)

Hands the data view `view` to the native part, which sums its bytes in place, writes `NATIVE` into its first bytes and answers with `{checksum, size, mark, language}`. The app reads the mark back from its own view, since both sides share the memory. A value that is no view fails with the code `invalidParams`.

```lua
local async = require('async')
local dataview = require('dataview')
local demo = require('native-demo')

async.spawn(function()
    local view = dataview.from(string.rep('\1', 64))
    local answer = demo.checksumViewAsync(view):await()
    print(answer.checksum, view:read(0, 6))
end)
```

### demo.failAsync()

Always fails with the message `The native demo failed on purpose.`, the code `demoFailure` and the data `{reason = 'requested', language}`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local _, _, failure = demo.failAsync():await()
    print(failure.code, failure.data.reason, failure.message)
end)
```

### demo.waitAsync(token, options)

Never answers by itself. The argument `options` takes the `owner`, `cancel` and `timeout` of [bridge calls](../../../../docs/lua-api/bridge.md#bridgecallasyncmethod-payload-options). When the timeout passes or the app cancels the call, the native part hears it and sends `waitCancelled` with the `token`.

### demo.on('waitCancelled', listener)

Calls `listener({token, language})` when the native part heard that the app gave up a `wait`.

```lua
local async = require('async')
local haylen = require('haylen')
local demo = require('native-demo')

demo.on('waitCancelled', function(payload) print('The native part stopped waiting for', payload.token) end)
async.spawn(function()
    local _, _, failure = demo.waitAsync(1, {timeout = 0.5}):await()
    print(failure.code)
    local cancellation = haylen.newCancellation()
    demo.waitAsync(2, {cancel = cancellation})
    cancellation:cancel()
end)
```

### demo.setTickingAsync(enabled)

Starts or stops the native timer that sends `tick` every `tickInterval` seconds, and answers with `{enabled, interval}`. Swift runs a `Timer` on the main run loop, Kotlin posts to the main `Handler`, JavaScript uses `setInterval` and C++ a thread of the engine part.

### demo.on('tick', listener)

Calls `listener({count, thread, language})` for every tick.

```lua
local demo = require('native-demo')

demo.on('tick', function(tick) print('Tick', tick.count, 'on the thread', tick.thread) end)
demo.setTickingAsync(true)
```

### demo.burstAsync(count, ticks)

Sends `count` events of the name `burst` 30 times per second for `ticks` ticks, each marked batched, and then `burstDone` with `{events, ticks, language}`, and answers at once with `{count, ticks, language}`. Swift sends from a `Timer`, Kotlin from the main `Handler`, JavaScript from `setInterval` and C++ from a thread of the engine part.

### demo.on('burst', listener), demo.on('burstDone', listener)

The event `burst` calls `listener(list)` once per frame with the list of the `{tick, index, language}` of the events that arrived in that frame, in order, and the event `burstDone` calls `listener({events, ticks, language})` once the last event arrived.

```lua
local demo = require('native-demo')

local lists, events = 0, 0
demo.on('burst', function(list)
    lists = lists + 1
    events = events + #list
end)
demo.on('burstDone', function(done) print(events .. ' of ' .. done.events .. ' events arrived in ' .. lists .. ' lists.') end)
demo.burstAsync(100, 30)
```

### demo.startVideoAsync(), demo.stopVideoAsync(), demo.videoStream()

The method `startVideo` opens the video stream `island` and draws the picture into it 30 times per second with its waves moving and its sun floating, and answers with `{width, height, fps, format, thread, buffers, language}`, where `buffers` names the kind of the buffers of the GPU that the frames come in, or says why they come as pixels. The engine part on the desktops draws BGRA frames of 320 by 180 pixels on a thread of its own into shared textures of Direct3D 11 on the GPU of the app on Windows and into linear DMA-BUFs of GBM on Linux, and pushes pixels until the graphics API of the app says that it imports them, or where it imports none. Apple platforms draw BGRA `CVPixelBuffer`s over IOSurfaces with CoreGraphics on a dispatch queue, Android 13 and later draw RGBA hardware buffers of an `ImageReader` with the GPU on a `HandlerThread` and earlier versions RGBA `Bitmap`s with a `Canvas`, and the web hands over a `<canvas>` of 320 by 180 pixels, whose `VideoFrame` WebGL2 samples on the GPU. The method `stopVideo` stops the frames. The function `videoStream()` returns the [external texture](../../../../docs/lua-api/graphics.md#externaltexture) of the video stream, or `nil` until the native part opened it.

```lua
local async = require('async')
local haylen = require('haylen')
local demo = require('native-demo')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        haylen.spawn(function()
            if demo.startVideoAsync():await() then
                self.video = demo.videoStream()
            end
        end, {owner = self})
    end,
    render = function(self)
        if self.video then
            graphics2d.beginScreen()
            graphics2d.draw(self.video.texture, 40, 40, {pivotX = 0, pivotY = 0})
        end
    end,
    exit = function(self)
        demo.stopVideoAsync()
    end,
})
```

### demo.startToneAsync(frequency), demo.stopToneAsync(), demo.audioStream()

The method `startTone` opens the audio stream `tone` and synthesizes a sine wave of `frequency` hertz into it a tenth of a second ahead of the clock, and answers with `{frequency, sampleRate, channels, format, language}`: 16-bit mono samples at 44100 Hz from a thread of the engine part on the desktops, mono floats at 44100 Hz from a dispatch queue on Apple platforms and from a `HandlerThread` on Android, and `Float32Array` blocks at 44100 Hz from a timer of the page on the web. The method `stopTone` stops the samples. The function `audioStream()` returns the [audio stream](../../../../docs/lua-api/audio.md#audiostream), or `nil` until the native part opened it.

```lua
local async = require('async')
local collections = require('haylen.collections')
local demo = require('native-demo')

async.spawn(function()
    if demo.startToneAsync(440):await() then
        local tone = demo.audioStream()
        tone:play({volume = 0.5})
        local samples = collections.newFloatBuffer(512)
        print(tone.sampleRate, tone:read(samples))
    end
end)
```

### demo.showVirtualControllerAsync(), demo.hideVirtualControllerAsync()

The method `showVirtualController` connects the virtual controller of GameController, a `GCVirtualController` with a left stick and the south button, and answers with `{name, elements, language, gameControllerAlone}`, where `gameControllerAlone` tells whether the view of the app holds the `GCEventInteraction` that hands the buttons of controllers to GameController alone, which the engine adds from iOS 18. The app reads it as one more gamepad, through the same code of the engine that reads every controller of iPhones, iPads and the Apple TV. The plugin draws the stick and the button over the app, with the identifiers `virtual-stick` and `virtual-south`, next to the quick button `virtual-south-quick`, whose touch presses the south button and lets it go before the next frame, and hands their touches to the controller, as GameController asks of an app that draws its own controls, so the UI tests of the test project drive a gamepad on a simulator by touching them. The system lets an app connect one virtual controller at a time. The method `hideVirtualController` takes the controller and its controls away. Only iPhones and iPads with iOS 17 or later have it, and every other platform fails both calls with the code `unsupported`.

```lua
local async = require('async')
local demo = require('native-demo')
local input = require('haylen.input')

async.spawn(function()
    local shown, message = demo.showVirtualControllerAsync():await()
    if shown then
        print(shown.name, input.gamepadConnected(1))
    else
        print(message)
    end
end)
```

### demo.on('loaded', listener)

The native part sends `loaded` with `{language, platform}` retained when it loads, once per process, before any Lua runs on Apple platforms, Android and the web, and when the engine starts the engine part on the desktops. The first listener of the process receives it however late it connects, and an app that restarted in the same process does not receive it again.

```lua
local demo = require('native-demo')

demo.on('loaded', function(payload) print('Loaded', payload.language, payload.platform) end)
```

### demo.showBannerAsync(anchor, reserve)

Shows the native banner, a bar with the `greeting` and a Tap button on the `bannerColor`, 360 by 56 points, dp or page pixels, or places it again. The option `anchor` is `'top'` or `'bottom'` of the safe area, and with `reserve` true the banner reserves its edge, so the safe area of the app shrinks and UI anchored to it moves out of its way. Answers with `{anchor, reserve, visible}`. Another anchor fails with the code `invalidAnchor`.

### demo.setBannerVisibleAsync(visible)

Shows or hides the banner, which reserves its edge only while it shows, and answers with `{anchor, reserve, visible}`. Without a banner it fails with the code `noBanner`.

### demo.removeBannerAsync()

Takes the banner off the app and gives its edge back.

### demo.on('bannerTapped', listener)

Calls `listener({count, language})` whenever the Tap button of the banner is tapped or clicked. Touches and clicks outside the banner reach the app. The views over the app never take the focus, so the remote of a TV and gamepads cannot press the button.

```lua
local async = require('async')
local demo = require('native-demo')
local viewport = require('haylen.viewport')

demo.on('bannerTapped', function(tap) print('Tapped', tap.count) end)
async.spawn(function()
    demo.showBannerAsync('bottom', true):await()
    print('The banner reserves', viewport.reservedInsets().bottom)
    demo.showBannerAsync('top', false):await()
    demo.setBannerVisibleAsync(false):await()
    demo.removeBannerAsync():await()
end)
```

### demo.showScreenAsync(title)

Shows a native screen with `title`, a line of text and a Close button over the whole app, and answers with `{seconds}` once Close, the Menu button of a TV remote, the Back button of Android or Escape on the web closed it. It is a presented view controller on iOS, iPadOS, Mac Catalyst and tvOS, a sheet on macOS, a full screen dialog on Android and a modal `<dialog>` on the web, and the plugin covers the app while it shows, so the app is inactive, halted and muted and `haylen.appCovered()` is true.

```lua
local async = require('async')
local demo = require('native-demo')
local events = require('haylen.events')
local haylen = require('haylen')

events.on('appInactive', function() print('Covered', haylen.appCovered()) end)
async.spawn(function()
    local closed = demo.showScreenAsync('Native screen'):await()
    print('The screen showed for', closed.seconds)
end)
```

### demo.openScreenAsync(options)

Opens the confirm [screen](../../../../docs/platform/plugins.md#plugin-screens) of the plugin, which asks a question with Confirm and Decline, and answers with `{confirmed, via, language}` once the person answers. The engine covers the app before the screen shows and draws nothing under it. It is a UIKit controller presented full screen on iOS, iPadOS, Mac Catalyst and tvOS, whose swipe and Menu button end it with the code `cancelled`, an AppKit sheet in the macOS app, a popup of `web/screen.html` on the web, which the browser blocks unless a click, a tap or a key press asked for it right before, and a window over the window of the app on the desktops: a sheet on macOS, an owned window on Windows and a transient window on Linux, whose Close button and close box end it with the code `cancelled`. On Android it is an `AppCompatActivity` of the plugin that the activity of the app starts through the Activity Result API, whose Back button ends it with the code `cancelled` and which a cancel of the app finishes, and when Android ended the process while it showed, its answer reaches the next app as `screenRestored`. The argument `options` takes `state`, `opaque`, `owner`, `cancel` and `timeout`, like `openScreenAsync` of the plugin handle, and the state comes back with a restored end.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer, _, failure = demo.openScreenAsync({state = {level = 3}}):await()
    print(answer and ('Confirmed ' .. tostring(answer.confirmed) .. ' through ' .. answer.via) or failure.code)
end)
```

### demo.openSwiftUIScreenAsync(options)

Opens the same question in SwiftUI, which only Apple platforms have: a `UIHostingController` over the app on iOS, iPadOS and tvOS and in a window of its own on Mac Catalyst, and an `NSHostingController` in a window of its own in the macOS app. It answers like `demo.openScreenAsync` with `via` naming SwiftUI, and its Close button ends it with the code `cancelled`, which closes it on every platform, the window of Mac Catalyst included. The other platforms fail with the code `noHandler`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer, _, failure = demo.openSwiftUIScreenAsync():await()
    print(answer and answer.via or failure.code)
end)
```

### demo.openRedirectScreenAsync(options)

Opens the confirm screen of the web by leaving the page for `web/screen.html`, which comes back with the answer in the address. The page loads again, so the answer reaches the new app as `screenRestored` with the state. The other platforms fail with the code `unsupported` or `noHandler`.

```lua
local demo = require('native-demo')

demo.openRedirectScreenAsync({state = {level = 3}})
```

### demo.on('screenRestored', listener)

Calls `listener({screen, state, result})`, or `{screen, state, error}` for a failure, for a screen whose app restarted, or whose page loaded again, before it ended. The event is retained, so the first listener receives it however late it connects.

```lua
local demo = require('native-demo')

demo.on('screenRestored', function(ending)
    print(ending.screen, ending.state.level, ending.result and ending.result.confirmed)
end)
```

### demo.pickFileAsync()

Opens the file picker of the platform and answers with `{name}` of the picked file, or `nil` when the person cancels: `ActivityResultContracts.OpenDocument` on Android, whose launcher the plugin registers under a stable key when the activity is created, `UIDocumentPickerViewController` on iOS, iPadOS and Mac Catalyst, `NSOpenPanel` on macOS and an `<input type="file">` on the web. It fails with the code `unsupported` on tvOS and the desktops. The browser opens its chooser only right after a click, a tap or a key press, and fails with the code `noUserGesture` otherwise.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local picked, message = demo.pickFileAsync():await()
    print(message or (picked and picked.name or 'Cancelled'))
end)
```

### The prompts of the system

The camera, the microphone, the location and notifications are capabilities that the systems guard with a prompt, which the plugin asks for itself before it uses each one, through the API of each platform. Swift asks AVFoundation, Core Location and the notification center, and JavaScript asks the browser through `getUserMedia`, the Geolocation API and `Notification.requestPermission`, each right before the capability starts. Android guards them with permissions of the manifest of the plugin, so the Lua API first opens the [screen](../../../../docs/platform/plugins.md#android-screens) `<capability>Permission` of the plugin: an Activity Result contract that shows the permission dialog of the system under the stable key `haylen.native-demo.<capability>Permission`, and that Android answers at once without a dialog where the app holds the permissions already. That is why `demo.startCamera`, `demo.startMicrophone`, `demo.location` and `demo.notify` run inside a task and return the answer, or `nil`, the message and the failure, instead of a promise. A capability that the person refused fails with the code `denied` and a sentence that names it and where the person allows it, a project that lacks a requirement, such as the usage description of the `Info.plist` or the line of the Android manifest, fails with `unsupported` and `data.missing`, and a device without the capability fails with `unsupported` and the reason.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local started, message, failure = demo.startCamera()
    if failure and failure.code == 'denied' then
        print('The person refused the camera: ' .. message)
    end
end)
```

### demo.notify(seconds), demo.on('notificationOpened', listener)

The function `notify` schedules a local notification of the plugin after `seconds`, once the person allowed notifications, and returns `{identifier, seconds, language}` inside a task. The notification shows while the app is in front too, and when the person taps it the native part sends `notificationOpened` retained with `{identifier, title, action, language}`, so a tap that launched the closed app reaches the first listener however late it connects. On Apple platforms it goes through `UNUserNotificationCenter`, which the plugin links through the contribution `apple.framework` of its `plugin.json`, and whose delegate the plugin class becomes when it loads, while the app launches, so it shows its notifications while the app is in front and hears the tap that launched the app, and tvOS fails `notify` with the code `unsupported`, since TVs show no notifications. On Android an alarm posts the notification through `NotificationManagerCompat` on the channel `native-demo`, also when the app was closed, its tap starts `HaylenLinkActivity`, which hands it to the app, and `notify` fails with the code `denied` while the notifications of the app are off. On the web a timer of the page shows a notification of the Notification API, whose click focuses the page and reaches the app, so it shows only while the page is open, and `notify` fails with the code `denied` until the person allows the notifications of the page.

```lua
local async = require('async')
local demo = require('native-demo')

demo.on('notificationOpened', function(tap)
    print('Opened from ' .. tap.identifier)
end)

async.spawn(function()
    local scheduled, message = demo.notify(5)
    print(scheduled and scheduled.identifier or message)
end)
```

### demo.requirementCheckAsync()

Calls a method whose native part needs something that the plugin leaves out of its contributions on purpose, to show how a plugin checks its [requirements](../../../../docs/platform/plugins.md#requirements). On Android it needs the permission `android.permission.READ_CONTACTS`, which the manifest of its module never declares, on Apple platforms the usage description `NSContactsUsageDescription`, which no contribution of its `plugin.json` gives, and on the web the Contact Picker API `navigator.contacts` in a secure context, which only browsers of phones offer. The call fails with the code `unsupported` and `data.missing` lists what is missing as `{kind, name, file, snippet}`, while the log tells once what is missing and how to add it. A web requirement has no file of a project, so its `file` and `snippet` are empty. An app that brings the requirement through `haylen.json`, and a phone browser with the API, get `{met, language}` instead, and the desktops, whose engine part checks no requirements, answer with the code `noHandler`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer, _, failure = demo.requirementCheckAsync():await()
    if answer then
        print('Met in', answer.language)
    elseif failure.data and failure.data.missing then
        for _, missing in ipairs(failure.data.missing) do
            print(missing.kind, missing.name, missing.file, missing.snippet)
        end
    end
end)
```

### demo.dependencyAsync(text)

The plugin names the plugin [`native-base`](../native-base/README.md) in the `dependencies` of its `plugin.json`, so the app lists both and the tooling loads `native-base` first. The method `dependency` calls the helper of `native-base` directly from the native part of this plugin and answers with `{text, language}`, the text that the helper wrote. Swift calls `NativeBase.describe(_:)`, since the Apple sources of every plugin compile into the one app target. Kotlin calls `NativeBase.describe` of the package `com.haylen.plugins.nativebase`, since the Android backend adds the module of `native-base` to the module of this plugin as an `api` dependency. JavaScript imports the class `NativeBase` from `haylen-plugin:native-base`, which the page maps to the module of `native-base`. The desktop half of the engine part reaches another plugin only through Lua, so the desktops answer with the code `noHandler`.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local answer = demo.dependencyAsync('Hello from native-demo'):await()
    print(answer.text) -- Hello from native-demo, as the native part of native-base wrote it on Android.
end)
```

### demo.on('urlOpened', listener)

Calls `listener({url})` for every URL with the `urlScheme` that opens the app, whether it launched the app or reached it while it ran. The native part sends `urlOpened` retained, so the URL that launched the app waits for the first listener. The engine part of the desktops sends no `urlOpened`, and an app hears the links there as `linkOpened` of the engine, as on every platform. The web stands in with the address of the page when it loads with a hash and whenever the hash changes. It also hands that address to the app with `context.openLink`, so the app hears it as `linkOpened` too.

```lua
local demo = require('native-demo')

demo.on('urlOpened', function(opened) print('Opened', opened.url) end)
```

### demo.on('lastError', listener)

The native part receives every error that stops the app, as the event `appErrorRaised` that `on` of its context hears on Apple platforms, Android and the web, and the event `AppErrorRaised` of `haylen.core.Events` on the desktops, and keeps its message. When the next app of the process loads the Lua API, which sends `start`, the native part sends `lastError` retained with `{message, file, line, language}`, so an app restarted from its error screen learns why the one before it stopped.

```lua
local demo = require('native-demo')

demo.on('lastError', function(failure) print('The last app stopped with', failure.message, failure.file, failure.line) end)
```

### demo.on('backgroundTaskFinished', listener, options)

Calls `listener({name, succeeded})` once the system heard how the app finished the [background task](../../../../docs/core/lifecycle.md#background-tasks) `demoRefresh` that the native part started: from a job of `JobScheduler` on Android and from the launch argument `--background-task` on iOS, iPadOS, Mac Catalyst, tvOS and visionOS. The event is retained, so the app that starts after the task hears it, and `options` takes the `owner` of the listener. The other platforms start no task.

```lua
local demo = require('native-demo')

demo.on('backgroundTaskFinished', function(task) print(task.name, task.succeeded) end)
```

### demo.engineReportAsync(report)

Hands the native part the table `report`, what the app does while it runs without an activity or a window. The service of the plugin keeps the last one on Android, which its clients read as JSON, Apple platforms only answer the call, and the other platforms fail with the code `noHandler`.

```lua
local demo = require('native-demo')
local window = require('haylen.window')

demo.engineReportAsync({attached = window.attached()})
```

## Simulations of SDKs

The functions below stand in for the SDKs that real plugins bring. Each answers with what the platform gives and fails with the code `unsupported` and the reason where the platform cannot run it. A purchase, an ad and a sign-in take over the app until they end, so they are [screens](../../../../docs/platform/plugins.md#plugin-screens) of the plugin, which the engine covers the app for, and their `options` take the `state`, `opaque`, `owner`, `cancel` and `timeout` of `handle:openScreenAsync`. The test project shows them in the tests `PLG-016` to `PLG-021`.

### demo.startCamera(facing), demo.stopCameraAsync(), demo.cameraStream(), demo.takePhotoAsync()

Starts the camera once the person allowed it, and returns `{width, height, facing, language}` inside a task once frames flow, as [the prompts of the system](#the-prompts-of-the-system) describe. The native part pushes its frames into the video stream `camera`, which `demo.cameraStream()` returns, and `takePhoto` answers with `{jpeg, width, height, language}`, the newest frame as the bytes of a JPEG file. A device without a camera, Apple TV and the desktops fail with `unsupported`, a refusal of the person with `denied`, and `takePhoto` without a camera with `cameraOff`.

Without `facing`, the default camera of the system starts: `AVCaptureDevice.default(for:)` on Apple platforms, the first camera that Camera2 lists on Android and the camera that the browser picks on the web. The argument `facing`, `'front'` or `'back'`, asks for the camera that faces that way, and only that one: Android picks it by `LENS_FACING`, Apple platforms by the `position` of the wide angle camera and the web with the exact `facingMode` `'user'` or `'environment'`. A device without a camera that faces that way fails with `unsupported` and a sentence that names the facing, such as `This device has no camera that faces front.`, instead of starting another camera. The cameras of a Mac, the persona camera of visionOS and the webcams of computers tell no facing, so there only the default camera starts. The field `facing` of the answer is the way that the system says the camera that started faces, `'front'`, `'back'` or `'unspecified'`, and any other value of the argument raises an error.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local demo = require('native-demo')

async.spawn(function()
    local started, message, failure = demo.startCamera('front')
    if failure and failure.code == 'unsupported' then
        print('No front camera here: ' .. message)
        started, message, failure = demo.startCamera()
    end
    if failure then
        print('No camera', failure.code, failure.message)
        return
    end
    local photo = demo.takePhotoAsync():await()
    local texture = graphics.newTexture(photo.jpeg)
    print(started.facing, started.width, started.height, texture.width, demo.cameraStream().texture.width)
end)
```

### demo.startMicrophone(), demo.stopMicrophoneAsync(), demo.microphoneStream(), demo.on('microphoneLevel', listener)

Starts the microphone once the person allowed it and returns `{sampleRate, channels, language}` inside a task. The native part pushes mono floats into the audio stream `microphone`, which `demo.microphoneStream()` returns and the app plays or reads, and sends `microphoneLevel` with `{level, language}`, the level of the newest samples from 0 to 1, about ten times per second. The plugin adds a request with `record` to the audio session of the app while the microphone runs.

```lua
local async = require('async')
local demo = require('native-demo')

demo.on('microphoneLevel', function(update) print('Level', update.level) end)
async.spawn(function()
    local started = demo.startMicrophone()
    print(started and started.sampleRate)
end)
```

### demo.location(), demo.showMapAsync(anchor, latitude, longitude), demo.removeMapAsync()

The function `location` asks the platform where the device is once the person allowed the location, and returns `{latitude, longitude, accuracy, language}` inside a task, the accuracy in meters, or `nil` and an error with the code `denied` or `locationUnknown`. The call `showMap` places a native map of 360 by 220 points at the `'top'` or `'bottom'` of the app, centered on the place, and answers with `{anchor, latitude, longitude, drawnWith, language}`: MapKit on Apple platforms, and a view that draws the map on Android and the web, as the view of a map SDK would.

```lua
local async = require('async')
local demo = require('native-demo')

async.spawn(function()
    local place = demo.location() or {latitude = -22.9519, longitude = -43.2105}
    demo.showMapAsync('bottom', place.latitude, place.longitude):await()
end)
```

### demo.shareAsync(text, url), demo.openAppAsync(kind)

The call `share` opens the share sheet of the platform with the text and the url, which may be `nil`, and answers with `{shared, language}`, where `shared` tells whether the person shared, or is `nil` on Android, whose share sheet tells nothing. The call `openApp` opens the settings of the app for `'settings'`, a map app at a place for `'maps'` and a new message of the mail app for `'mail'`, and answers with `{opened, language}`. A web page cannot open the settings, and the engine part opens no map app on Windows and Linux, which fail with `unsupported`.

```lua
local demo = require('native-demo')

demo.shareAsync('A text', 'https://example.com')
demo.openAppAsync('mail')
```

### demo.productsAsync(), demo.purchaseAsync(productId, options), demo.restorePurchasesAsync(), demo.on('purchaseUpdated', listener)

The fake store lists three products, `coins.small` and `coins.large`, which the person buys again and again, and `ads.remove`, which the device keeps, each `{id, title, description, price, currency, kind}`. The screen `purchase` shows a sheet with the product and answers with `{productId, transactionId, receipt, language}` once the person buys it, or fails with `cancelled`, and `restorePurchases` answers with the kept purchases, each `{productId, transactionId}`. Every purchase and every restored one sends `purchaseUpdated` with `{productId, transactionId, state, language}`, where `state` is `'purchased'` or `'restored'`. Nothing is charged. The device keeps the purchases in `UserDefaults`, `SharedPreferences` and the local storage of the page, and the engine part for the life of the process.

```lua
local async = require('async')
local demo = require('native-demo')

demo.on('purchaseUpdated', function(update) print(update.productId, update.state) end)
async.spawn(function()
    local purchase, _, failure = demo.purchaseAsync('ads.remove'):await()
    print(purchase and purchase.transactionId or failure.code)
end)
```

### demo.showInterstitialAsync(options), demo.showRewardedAsync(options), demo.on('adRewarded', listener)

The screen `interstitial` shows a fake full-screen ad until the person continues to the app and answers with `{closed, language}`, and the screen `rewarded` asks whether the person watches a fake ad to the end and answers with `{rewarded, amount, currency, language}`, sending `adRewarded` with `{amount, currency, language}` when it grants the reward. The engine covers the app while each shows.

```lua
local demo = require('native-demo')

demo.on('adRewarded', function(reward) print('Earned', reward.amount, reward.currency) end)
demo.showRewardedAsync()
```

### demo.signInAsync(options), demo.currentUserAsync(), demo.signOutAsync(), demo.on('userChanged', listener)

The screen `signIn` lets the person pick a fake account and answers with `{userId, name, email, token, language}`, or fails with `cancelled`. The device keeps the account, which `currentUser` answers with, or `nil`, until `signOut` forgets it. Every sign-in sends `userChanged` with the account, and every sign-out with `nil`. No password and no network take part.

```lua
local async = require('async')
local demo = require('native-demo')

demo.on('userChanged', function(account) print(account and account.name or 'Signed out') end)
async.spawn(function()
    local account = demo.signInAsync():await()
    print(account and account.email)
end)
```

## Native API

| Method or event | Params or payload | Answer |
| --- | --- | --- |
| `native-demo.start` | `{}`, sent by the Lua API when it loads | `null`. Sends `lastError` when the app before it in the process stopped with an error. |
| `native-demo.echo` | `{value}` | `{echo, thread, language}` |
| `native-demo.engineInfo` | `{}` | `{part, language, engine}`. The engine part answers it on every platform. |
| `native-demo.windowHandles` | `{}` | `{system, handles, frameOnMain}`. The engine part answers it on every platform. |
| `native-demo.addArRuntime`, `native-demo.removeArRuntime` | `{}` | `{runtime, language}`, and `null`. The engine part answers them on every platform. |
| `native-demo.echoBytes` | `{data}` with the bytes of `data` | `{data, size, thread, language}` with the same bytes |
| `native-demo.generatedImage` | `{width, height}` | `{png, width, height, drawnWith, language}` with the bytes of `png` |
| `native-demo.captureFrame` | `{width, height}` | `{frame, width, height, index, language}` with the data view `frame` |
| `native-demo.checksumView` | `{view}` with a data view | `{checksum, size, mark, language}`, after it wrote `mark` into the view |
| `native-demo.startVideo`, `native-demo.stopVideo` | `{}` | `{width, height, fps, format, thread, buffers, language}`, and `null` |
| `native-demo.startTone`, `native-demo.stopTone` | `{frequency}`, and `{}` | `{frequency, sampleRate, channels, format, language}`, and `null` |
| `native-demo.burst` | `{count, ticks}` | `{count, ticks, language}` |
| `native-demo.compute` | `{limit}` | `{primes, thread, detail, language}` |
| `native-demo.fail` | `{}` | Fails with `demoFailure` and `{reason, language}`. |
| `native-demo.wait` | `{token}` | Never answers. |
| `native-demo.ticks` | `{enabled, interval}` | `{enabled, interval}` |
| `native-demo.parameters` | `{}` | The parameters of the plugin. |
| `native-demo.showBanner` | `{anchor, reserve}` | `{anchor, reserve, visible}` |
| `native-demo.setBannerVisible` | `{visible}` | `{anchor, reserve, visible}` |
| `native-demo.removeBanner` | `{}` | `null` |
| `native-demo.showScreen` | `{title}` | `{seconds}` |
| `native-demo.showVirtualController`, `native-demo.hideVirtualController` | `{}` | `{name, elements, language, gameControllerAlone}`, and `{}` |
| `native-demo.pickFile` | `{}` | `{name}` or `null` |
| `native-demo.notify` | `{seconds, title, body}` | `{identifier, seconds, language}`, or fails with `denied` while the person has not allowed notifications. |
| `native-demo.dependency` | `{text}` | `{text, language}`, the text that the helper of `native-base` wrote. |
| `native-demo.requirementCheck` | `{}` | `{met, language}`, or fails with `unsupported` and `{missing}` while the project lacks what it needs. |
| `native-demo.engineReport` | The report of the app | `{}`, on Apple platforms and Android alone. |
| `native-demo.loaded` (event, retained) | `{language, platform}` | |
| `native-demo.tick` (event) | `{count, thread, language}` | |
| `native-demo.burst` (event, batched) | `{tick, index, language}` | |
| `native-demo.burstDone` (event) | `{events, ticks, language}` | |
| `native-demo.waitCancelled` (event) | `{token, language}` | |
| `native-demo.bannerTapped` (event) | `{count, language}` | |
| `native-demo.notificationOpened` (event, retained) | `{identifier, title, action, language}` | |
| `native-demo.backgroundTaskFinished` (event, retained) | `{name, succeeded}` | |
| `native-demo.urlOpened` (event, retained) | `{url}` | |
| `native-demo.lastError` (event, retained) | `{message, file, line, language}` | |
| `native-demo.startCamera`, `native-demo.stopCamera` | `{facing}`, and `{}` | `{width, height, facing, language}`, and `null` |
| `native-demo.takePhoto` | `{}` | `{jpeg, width, height, language}` with the bytes of `jpeg` |
| `native-demo.startMicrophone`, `native-demo.stopMicrophone` | `{}` | `{sampleRate, channels, language}`, and `null` |
| `native-demo.location` | `{}` | `{latitude, longitude, accuracy, language}` |
| `native-demo.showMap`, `native-demo.removeMap` | `{anchor, latitude, longitude}`, and `{}` | `{anchor, latitude, longitude, drawnWith, language}`, and `null` |
| `native-demo.share` | `{text, url}` | `{shared, language}` |
| `native-demo.openApp` | `{kind}` | `{opened, language}` |
| `native-demo.products` | `{}` | A list of `{id, title, description, price, currency, kind}` |
| `native-demo.restorePurchases` | `{}` | A list of `{productId, transactionId}` |
| `native-demo.currentUser`, `native-demo.signOut` | `{}` | The account or `null`, and `null` |
| `native-demo.confirm`, `native-demo.swiftUI`, `native-demo.redirect` (screens) | `{title, question}` | `{confirmed, via, language}` |
| `native-demo.purchase` (screen) | `{productId}` | `{productId, transactionId, receipt, language}` |
| `native-demo.interstitial` (screen) | `{placement}` | `{closed, language}` |
| `native-demo.rewarded` (screen) | `{placement}` | `{rewarded, amount, currency, language}` |
| `native-demo.signIn` (screen) | `{scopes}` | `{userId, name, email, token, language}` |
| `native-demo.cameraPermission`, `native-demo.microphonePermission`, `native-demo.locationPermission`, `native-demo.notificationsPermission` (screens of Android) | `{}` | `{capability, granted, language}`, or fails with `denied` once the person refused. |
| `native-demo.microphoneLevel` (event) | `{level, language}` | |
| `native-demo.purchaseUpdated` (event) | `{productId, transactionId, state, language}` | |
| `native-demo.adRewarded` (event) | `{amount, currency, language}` | |
| `native-demo.userChanged` (event) | The account, or `null` | |

| Stream | Kind | Format |
| --- | --- | --- |
| `island` | Video | BGRA frames of 320 by 180 pixels, 30 per second, from C++ and Swift, RGBA frames of the same size from Kotlin, and RGBA frames of the canvas on the web. |
| `tone` | Audio | 16-bit mono samples at 44100 Hz from C++, and float mono samples at 44100 Hz from Swift, from Kotlin and on the web. |
| `camera` | Video | BGRA pixel buffers of 640 by 480 pixels from Swift, RGBA frames of 640 by 480 pixels from Kotlin, and RGBA frames of the video of the camera on the web. |
| `microphone` | Audio | Float mono samples at the rate of the input of the device from Swift and on the web, and at 44100 Hz from Kotlin. |
