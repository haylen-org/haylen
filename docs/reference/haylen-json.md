# 🧾 `haylen.json`

This page lists every key of `haylen.json`, the manifest at the root of every app package, with its type, its default and what it does. The engine reads the keys of the app before any Lua runs, and the tooling reads the keys of the generated projects and the plugins. Every key is optional, and an unknown key or a wrong value stops the app with one of the [errors](#errors-of-haylenjson) below. The [Lua guide](../core/lua.md#haylenjson) explains what the file is for, [`haylen.config`](../lua-api/haylen.md#haylenconfig) gives a script the values that the engine reads, with their defaults, and the schema `tools/haylen/schemas/haylen.schema.json` describes every key for editors.

Colors are written as `"#RRGGBB"` or `"#AARRGGBB"`. A key marked "absent" has no value in `haylen.config` until `haylen.json` sets it, and neither has a section of a plugin, such as `graphics3d`, `physics2d` or `storage`. The keys that only the tooling uses, `category`, `kind`, `cpp`, `platforms`, `profiles`, `textures`, `models` and `xr.modes`, are never in it.

## Identity

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | `"Haylen App"` | The name of the app that people see. An empty name or `null` is the default name too, the same one that the tooling gives the projects of the app, as the [distribution guide](../tools/distribution.md#name) describes. |
| `identifier` | string | The identifier of the location of the package | A unique id in reverse domain form. It also names the folder where [`haylen.storage`](../lua-api/storage.md) and [`haylen.preferences`](../lua-api/preferences.md) keep their files. A package without one takes the identifier of where it comes from, its folder or zip file, the address of a launch or the project of a web editor, by the one rule that the tooling and the player follow, as the [distribution guide](../tools/distribution.md#identifier) describes. |
| `version` | string | `"1.0.0"` | The version of the app that people see, one to three numbers separated by dots, such as `"1.2.0"`. |
| `build` | integer | `1` | The build number of the app, a whole number from 1 to 2100000000 that grows with every upload to a store, such as 1, 2 and 3. Every platform takes its build number from it, as the [distribution guide](../tools/distribution.md) describes. Another value stops the start with `The "build" value <value> in "haylen.json" is not a build number. It is a whole number from 1 to 2100000000 that grows with every upload of the app.` |
| `description` | string | The value of `name` | One sentence about the app. The Windows and Linux templates give it to the executable, the desktop entry, the AppStream metainfo and the packages. |
| `company` | string | The value of `name` | The person or company that publishes the app, in the same places. |
| `copyright` | string | `"Copyright © <company>"` | The copyright notice of the app, which the Windows executable and the installer show. |
| `website` | string | `""` | The address of the website of the app. The AppStream metainfo, the `.deb` package and the Windows installer link to it. |

## Window

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `window.title` | string | The value of `name` | The title of the window. |
| `window.width`, `window.height` | integer | `1280`, `720` | The size of the window when it opens, each at least 1. |
| `window.fullscreen` | boolean | `false` | Starts in fullscreen. |
| `window.maxPixelDensity` | number | `0` | The most framebuffer pixels in each window point, or `0` for every pixel of the display, as [`window.setMaxPixelDensity`](../lua-api/window.md#windowsetmaxpixeldensitycap) describes. |
| `window.resizable` | boolean | `true` | Whether the player may resize a desktop window. [`window.setResizable`](../lua-api/window.md#desktop-windows) changes it later. The canvas of a web page follows the size of the page whatever it says, since the page decides that size. |
| `window.vsync` | boolean | `true` | Waits for the refresh of the display before it shows a frame. [`window.setVsync`](../lua-api/window.md#windowsetvsyncenabled) changes it while the app runs. |
| `window.frameRate` | integer | `0` | The frames per second the app aims for, from 1 to 1000, or `0` for every refresh of the display. [`window.setFrameRate`](../lua-api/window.md#windowsetframerateframespersecond) changes it later. |
| `window.sampleCount` | integer | `1` | The samples of each pixel of the window, `1`, `2`, `4` or `8`. The count `4` works with every graphics API. WebGPU draws a window with `1` or `4`, Vulkan takes the most samples up to the count that the GPU has, and Metal and Direct3D do not start with a count that the GPU lacks, so the window tries the next graphics API. The shapes, the text and the UI have smooth edges without it, and the views of 3D take their samples from `graphics3d`. |
| `window.decorated` | boolean | `true` | Whether the desktop window has a title bar and a border. |
| `window.transparent` | boolean | `false` | Opens the window able to be transparent, and transparent, so the desktop shows through its transparent pixels. It also makes `clearColor` default to `"#00000000"`. Only a window that opened this way can turn transparent again after `window.setTransparent(false)`. |
| `window.alwaysOnTop` | boolean | `false` | Keeps the desktop window above normal windows. A Wayland session without X11 keeps every window at the level its compositor chooses, so the window opens without it and the log says so. |
| `window.showInTaskbar` | boolean | `true` | Whether the window has a taskbar button. On macOS it also decides whether the app has a Dock icon and a menu bar. A Wayland session without X11 lists every window in its taskbar, so `false` opens the window there with a warning of the log. |
| `window.focusable` | boolean | `true` | Whether a click on the window activates the app and gives it the keyboard. |
| `window.mousePassthrough` | boolean | `false` | Lets every click pass through the window to what is behind it, until the app names regions that keep the mouse. |
| `window.keepScreenOn` | boolean | `false` | Keeps the screen on and its saver away while the app shows, as [`window.setKeepScreenOnAsync`](../lua-api/window.md#windowsetkeepscreenonasyncenabled-options) describes. |
| `window.raiseOnLink` | boolean | `true` | Whether a [link](../tools/distribution.md#links-on-windows-and-linux) that opens the app while it runs brings its window forward on Windows and Linux, restored when it was minimized. The system has the last word, as the [desktop guide](../platform/desktop.md#coming-forward-for-a-link) explains. macOS, iOS, iPadOS and Android bring the app forward themselves, whatever the value says. |
| `window.adapter` | string | `"highPerformance"` | The adapter the app draws with: `"highPerformance"`, the most powerful GPU, `"lowPower"`, the GPU that uses the least power, such as the integrated GPU of a laptop that has two, which saves battery for an app that draws little, or `"software"`, the software rasterizer of the graphics API, such as WARP on Direct3D. On Windows the player and the apps ask the drivers of NVIDIA and AMD for the discrete GPU unless this is `"lowPower"`, and Direct3D, Vulkan and WebGPU pick their adapter by it, as [the RHI guide](../graphics/rhi.md#machines-with-two-gpus) explains. |
| `window.position` | string or object | Centered, absent | Where the desktop window opens: `"center"`, a point such as `{"x": 40, "y": 60}` in desktop points, or an anchored placement such as `{"anchor": "bottom", "area": "work", "display": "primary", "offset": [0, -8], "fill": "width"}`, where the display is `"primary"`, a number from 1 or the id of a display. The [desktop guide](../platform/desktop.md#placing-the-window) describes it. `haylen.config` holds it as `{x, y}` or `{anchor, area, display, offset, fill}`. A Wayland session without X11 places every window itself, so the window opens where its compositor puts it and the log says so. |
| `window.statusBar` | string | `"hidden"` | How the status bar of phones and tablets shows when the app launches: `"hidden"`, or `"auto"`, `"light"` or `"dark"` content, as [`window.setStatusBar`](../lua-api/window.md#windowsetstatusbarvalue) describes. |
| `window.graphicsApis` | array of strings | `[]` | The graphics APIs that the window tries first, in order, such as `["vulkan", "openGl"]`. The names are `"metal"`, `"direct3D12"`, `"direct3D11"`, `"vulkan"`, `"openGl"`, `"openGlEs"`, `"webGpu"`, `"webGl2"` and `"port"`. After them the window tries the other APIs of the build in the order of the platform, and it leaves out the APIs that the build lacks, so one list serves every platform. The option `--graphics-api` of the player replaces it. Scripts read the API that draws in [`haylen.graphicsApi`](../lua-api/haylen.md#haylengraphicsapi). |
| `window.systemGestures` | string | `"system"` | How the system gestures at the edges of phones and tablets answer a swipe: `"system"`, `"deferred"` or `"autoHideIndicator"`, as [`window.setSystemGestures`](../lua-api/window.md#windowsetsystemgesturesvalue) describes. |
| `window.redraw` | string | `"always"` | When the app updates and draws: `"always"` in every frame, as a game does, or `"onChange"` only in the frames that something changed in, as an app of forms and lists does, which [`window.setRedraw`](../lua-api/window.md#windowsetredrawvalue) describes. |
| `window.dynamicRange` | string | `"standard"` | The range of light that the window shows: `"standard"`, whose brightest color is the white of the display, or `"extended"`, which shows light brighter than that white on a display of high dynamic range, such as the sun or a glowing sign of a 3D scene, where the GPU device makes a swapchain of extended range. Content drawn in standard range looks the same in both, and [`window.dynamicRange`](../lua-api/window.md#windowdynamicrange) tells which range the window shows and why, as [the RHI guide](../graphics/rhi.md#extended-range) explains. |
| `window.colorSpace` | string | `"srgb"` | The colors that the window shows: `"srgb"`, the colors of every display, or `"displayP3"`, the wider red and green of a display of Display P3, which the colors of 3D scenes reach where the GPU device makes a swapchain of Display P3. The 2D canvases and the UI look the same in both, and [`window.colorSpace`](../lua-api/window.md#windowcolorspace) tells which colors the window shows and why, as [the RHI guide](../graphics/rhi.md#display-p3) explains. |
| `window.externalDisplays` | boolean | `false` | Whether the app shows [outputs](../lua-api/display.md#displayopenid-options) on the external displays of an iPhone or an iPad of iOS 27 and later, whose scene UIKit connects only for an app that registers the scene accessory of external displays. Without it such a display mirrors the app. Every other platform connects external displays on its own, as the [displays guide](../platform/displays.md#content-on-another-display) explains. |
| `window.statusBarColor` | string | Absent | The color, such as `"#FF1E2A44"`, that the engine paints behind the status bar while it shows, as [`window.setStatusBarColor`](../lua-api/window.md#windowsetstatusbarcolorcolor) describes. |

The desktop options of `window` change later through [`haylen.window`](../lua-api/window.md#desktop-windows), and the [desktop guide](../platform/desktop.md) describes them.

## Design, orientation and timing

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `design.width`, `design.height` | number | `1920`, `1080` | The design resolution: the space of units that the app draws in and receives input in, each above 0. |
| `design.scaling` | string | `"expand"` | How the design resolution fits the screen: `"fit"`, `"fill"`, `"stretch"`, `"expand"`, `"pixelPerfect"`, `"fitWidth"` or `"none"`, as [`haylen.viewport`](../lua-api/viewport.md) describes. |
| `orientation` | string | `"landscape"` | The orientation of a mobile app: `"landscape"`, `"portrait"` or `"any"`. The Android backend writes it into the manifest of the project that it generates. On iPhones the `Info.plist` lists the orientations of `orientation`, which the app launches in, while an iPad turns and resizes the window of every app, so its `Info.plist` lists every orientation, and the engine keeps the design of an app of one orientation whole in a window of the other shape on iPads and the large screens of Android, as the [orientation guide](../platform/orientation.md#tablets-turn-and-resize-every-window) and the [distribution guide](../tools/distribution.md) describes. A phone or a tablet that holds a web page the other way shows the turn screen of the page. Desktop windows ignore it. |
| `fixedRate` | number | `60` | Fixed updates per second, above 0. [`haylen.fixedStep()`](../lua-api/haylen.md#haylenfixedstep) returns the length of one step in seconds. |
| `maxFrameTime` | number | `0.25` | The longest frame time in seconds that the clock accepts, above 0, so a stall never causes a burst of fixed steps. |
| `maxFixedSteps` | integer | `8` | The most fixed steps that one frame runs, from 1 to 240. A frame that owes more runs this many and drops the rest of its time, so the game slows down instead of every frame taking longer, as the [lifecycle guide](../core/lifecycle.md#fixed-steps) explains. |
| `clearColor` | string | `"#FF000000"`, or `"#00000000"` for a transparent window | The background color. |

## Splash screen

The splash screen is the launch screen that iOS, tvOS, Mac Catalyst and Android show while the app starts, and the loading page of the web. The backend of each target builds it into the project that it generates, as the [distribution guide](../tools/distribution.md) describes.

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `splash.logo` | string | The Haylen symbol, `''` in `haylen.config` | The image of the launch screen, relative to `content/`, such as `"ui/splash.png"`. |
| `splash.background` | string | The value of `clearColor` | The background color of the launch screen. |
| `splash.darkBackground` | string | The value of `splash.background`, absent in `haylen.config` | The background color of the launch screen while the system uses dark colors. |
| `splash.duration` | number | `0` | The least seconds that the launch screen stays from the launch. It always lasts until the first complete frame of the app. |
| `splash.fadeOut` | number | `0.25` | The seconds that the launch screen takes to fade out into the app. |

## Lifecycle

These options start the values of [`haylen.lifecycle()`](../lua-api/haylen.md#haylenlifecycle), and the [lifecycle guide](../core/lifecycle.md#app-states) explains them.

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `lifecycle.halt` | string | `"background"` | The first app state that halts the app: `"never"`, `"background"` or `"inactive"`. Every state after it halts the app too, so `"inactive"` halts it while its window has no focus and in the background. |
| `lifecycle.muteOnFocusLoss` | boolean | `false` | Mutes the output while the app is not active. |

## Audio

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `audio.session` | string | `"ambient"` | The category of the request of the app in its audio session, `"ambient"`, `"soloAmbient"` or `"playback"`, which counts while a voice of a bus that holds the session plays, as the [audio guide](../audio/audio.md#the-audio-session) describes. Only `"playback"` plays in the background, which the app declares to the system, as the [audio guide](../audio/audio.md#playing-in-the-background) describes. |
| `audio.mixWithOthers` | boolean | `false` | Lets the `"playback"` session play along with other apps. The other sessions refuse `true`. |
| `audio.latency` | string | `"balanced"` | How the output trades latency for power: `"low"`, `"balanced"` or `"powerSaving"`, as [`audio.outputLatency`](../lua-api/audio.md#audiooutputlatency) describes. |
| `audio.limiter` | boolean | `true` | Puts a [limiter](../lua-api/audio.md#limiter) on the `master` bus, so the mix never clips. |
| `audio.channels` | string | `"auto"` | The [channel layout](../audio/audio.md#speakers-and-channel-layouts) of the mix: `"mono"`, `"stereo"`, `"quad"`, `"surround51"`, `"surround71"`, or `"auto"` for the layout that the output reports. |

## Input and UI

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `input.mouseAsTouch` | boolean | `false` | Makes the mouse act as a finger from the start, as [`input.setMouseAsTouch`](../lua-api/input.md#inputsetmouseastouchenabled) describes. |
| `input.touchAsMouse` | boolean | `false` | Makes a finger act as the mouse from the start, as [`input.setTouchAsMouse`](../lua-api/input.md#inputsettouchasmouseenabled) describes. |
| `input.scrollSpeed` | number | `1` | Multiplies every scroll of the wheels and the trackpads from the start by a number above 0, as [`input.setScrollSpeed`](../lua-api/input.md#inputsetscrollspeedspeed) describes. |
| `input.returnHold` | object | none | Turns the gestures of the hold that leaves the app, when another app launches it, on or off whatever the launcher picked, such as `{"escape": false}` for a game whose held Escape aims. Optional keys `escape`, `playPause`, `gamepad`, `fingers` and `back` each take a boolean, and a gesture without one follows the launcher, as [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) lists. |
| `ui.scaleMode` | string | `"design"` | How large the interface draws: `"design"` or `"physical"`, as [`ui.setScaleMode`](../lua-api/ui.md#uisetscalemodemode) describes. |
| `ui.scale` | number | `1` | A factor from `0.25` to `4` that multiplies the size of the interface, as [`ui.setScale`](../lua-api/ui.md#uisetscalefactor) describes. |
| `accessibility.outputMirror` | boolean | `true` | Whether iOS and iPadOS read the GUIs on each output in the window of the app, as one group for each output after its elements, since their screen readers reach no element in the window of an external display, as [`accessibility.setOutputMirrorEnabled`](../lua-api/accessibility.md#accessibilitysetoutputmirrorenabledenabled) describes. |

## Debug

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `debug.stats` | string | `"off"` | The debug statistics that the app starts with: `"off"`, `"compact"` for a line of each compact item in a corner, or `"full"` for the debug overlay, as [`haylen.debug`](../lua-api/debug.md) describes. |
| `debug.statsItems` | list of strings | `["frameRate", "drawCalls", "geometry"]` | The [items](../lua-api/debug.md#compact-items) that the compact statistics show in order: the lines of the engine, `"frameRate"`, `"drawCalls"`, `"geometry"`, `"memory"`, `"counters"`, `"physics2d"`, `"physics3d"`, `"particles2d"` and `"audio"`, and the names of the monitors of the app and its plugins, such as `"Enemies"`. |
| `debug.drawings` | list of strings | `[]` | The [debug drawings](../lua-api/debug.md#drawings) that the app starts with, such as `["physics2d", "bounds2d"]`. |
| `debug.objectEvents` | boolean | `false` | Publishes `objectCreated` and `objectDestroyed` for every counted object, as [`haylen.debug`](../lua-api/debug.md#object-counts-and-events) describes. |
| `debug.console` | boolean | `false` | Turns the [developer console](../lua-api/debug.md#console) on outside development runs, so it runs the lines of the web page and the [inspector](../lua-api/debug.md#inspector) opens. Development runs always have it. |
| `debug.safeArea` | string, number or array | Absent | A safe area to simulate instead of the one of the device: a device name such as `"iphoneDynamicIsland"`, or insets in window points, one number for every side, two for the top and bottom and the sides, or four for the top, right, bottom and left, as [`viewport.setSafeAreaSimulation`](../lua-api/viewport.md#viewportsetsafeareasimulationvalue) describes. |
| `debug.fold` | string or object | Absent | A fold to simulate instead of the one of the device: a preset such as `"book"` or `"tabletop"`, or an object with `axis`, `state` and `hinge`, as [`window.setFoldSimulation`](../lua-api/window.md#windowsetfoldsimulationvalue) describes. |
| `debug.showSafeArea` | boolean | `false` | Shows the debug view of the safe area from the start, as [`ui.setSafeAreaVisible`](../lua-api/ui.md#uisetsafeareavisiblevisible) describes. |
| `debug.xrSimulator` | boolean | `true` | Offers the [XR simulator](../xr/xr.md#the-runtime-simulator) in development runs, a headset that the keyboard and the mouse drive in the window, so `immersiveVr` sessions run without a headset. Shipped apps never have it. |

## Lua

The Lua layer of the engine reads these fields, which load before any Lua runs. In `haylen.config` the section `lua` holds every one of them with its default, and `hashSeed` only when the app sets it.

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `lua.autoloads` | list of strings | `[]` | The modules that load as [autoloads](../lua-api/haylen.md#haylenautoloadname-module) before `source/main.lua`, such as `"state.player-data"`. |
| `lua.reload` | string | `"module"` | How a changed Lua module applies while the app runs in development. `"module"` reloads it in place with the state of the app, and `"restart"` restarts the app, as [hot reload](../core/lua.md#hot-reload) describes. |
| `lua.executionBudget` | number | `5` | The seconds that the code of an app in development may run each time the platform enters the engine, such as for one frame, before the engine stops the app, from 0.1 to 600, as [the execution budget](../core/lua.md#the-execution-budget) describes. |
| `lua.memoryBudget` | number | `1024` | The megabytes that the Lua state of an app in development may hold before the engine stops the app, from 16 to 4096, as [the execution budget](../core/lua.md#the-execution-budget) describes. |
| `lua.hashSeed` | whole number | none | The seed of the hashes of strings, from 0 to 4294967295, which sets the order that `pairs` visits string keys in, so every machine visits them in the same order, as [deterministic Lua](../network/architecture.md#deterministic-lua) describes. Without it, each Lua state takes a seed of its own. |

## Localization

These fields load the texts of the app before any Lua runs, as the [localization guide](../core/localization.md#configuring-the-languages) explains. Tags may be written with `-` or `_` in any case, and `haylen.config` holds them in their canonical form, such as `"pt-BR"`.

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `localization.folder` | string | Absent | The folder under `content/` whose `.json` files load as languages, each named after its language tag, such as `"locale"` for `content/locale/en.json` and `content/locale/pt-BR.json`, as [`localization.loadFolder`](../lua-api/localization.md#localizationloadfolderfolder) loads them. |
| `localization.fallback` | string | The first language of the folder | The language that gives the texts that the current language lacks, and the current language when no language of the app is close to the one wanted. Its file must be in the folder. |
| `localization.language` | string | Absent | The language that the app starts in, as [`localization.setLanguage`](../lua-api/localization.md#localizationsetlanguagetag) picks it. Without it the app follows the languages of the system. |

## Storage

The storage of the engine reads this field before any Lua runs, as the [storage guide](../core/storage.md#app-groups) explains.

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `storage.appGroups` | list of strings | `[]` | The app groups whose files the app shares with the other apps of its developer and with its extensions, such as `"group.com.example.notes"`, each 1 to 128 letters, digits, dots, dashes or underscores that start with a letter or a digit. The function [`storage.shared`](../lua-api/storage.md#storagesharedgroup) opens only these groups. The Apple backend adds them to `com.apple.security.application-groups` of the entitlements of the app, and the web backend has the page load their databases before the app starts. |

## Content, native libraries, the engine and plugins

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `content.updates` | object | Absent | The server of the protected content of a release, with `baseUrl`, `channel`, `"stable"` by default, and `enabled`, `true` by default. Without it the app has no content server. The [delivery settings](../content/content.md#delivery) describe it. |
| `content.delivery` | list of objects | `[]` | The rules that let assets arrive after the start of the app. Each rule has `match`, a pattern of asset paths relative to `content/` or under the prefix `@<id>/` of the content of a plugin, or `group`, the name of a preload group, and either `mode`, which is `"required"`, `"prefetch"` or `"onDemand"`, or `pack`, the name of a pack that a store delivers on its own. The first rule that matches an asset decides. Without rules every asset is required. In `haylen.config` a rule that names a group becomes one rule with `match` for each entry of the group. See [`haylen.content`](../lua-api/content.md) and the [delivery settings](../content/content.md#delivery). |
| `content.groups` | string | Absent | The group manifest that defines the groups the rules name, relative to `content/`, such as `"groups.json"`. |
| `category` | string | Absent | The category that the stores and the app menus show the app in: `"game"`, `"entertainment"`, `"education"`, `"productivity"`, `"utility"`, `"graphics"`, `"music"`, `"video"`, `"social"` or `"developer"`. It is optional, and the tooling maps it to the category of each platform and leaves it out of every generated project of an app without one, as the [distribution guide](../tools/distribution.md#category) lists. The engine checks only its value. |
| `kind` | string | `"lua"` | The kind of the app: `"lua"`, whose code is Lua that the player of the engine runs, `"cpp"`, whose C++ code of the `cpp` section compiles against the engine SDK, or the kind of the language runtime of a plugin of the app, such as `"csharp"`, which runs it, as the [guide of language runtimes](../core/languages.md) describes. The engine checks only its value and asks the runtime of its kind for the application, and the tooling builds the app from it. |
| `cpp` | object | Absent | The C++ code of a C++ app, which the backend of every target compiles: `sources`, the folders and files of its sources relative to the app folder, `includeDirectories`, `definitions` and `lua`, `false` by default, which links the Lua layer for an app whose application runs Lua, as the [distribution guide](../tools/distribution.md#c-apps-and-lua) describes. The engine checks only that it is an object. |
| `platforms` | object | `{}` | The settings and files of the generated projects of the targets, by the name of a section that a backend reads, such as `apple`, `ios` or `android`, as the [distribution guide](../tools/distribution.md) lists. The engine checks only that each section is an object. |
| `native` | object | `{}` | The native libraries that the app ships, by name, each with its prebuilt `files` by platform or a `cmake` project with the `platforms` it builds for, which name the platforms of the installed backends: `macos`, `ios`, `catalyst`, `tvos`, `visionos`, `android`, `windows`, `linux` and the platform of a port, as the [native code guide](../platform/native.md#packaging-libraries-with-an-app) describes. The engine keeps the section as `haylen.json` wrote it. |
| `graphics3d` | object | `{}` | The section of the 3D graphics plugin, which reads it before any Lua runs and refuses an unknown key or a wrong value with a sentence that names the key, as the [rendering guide](../3d/rendering.md#the-camera-of-the-app) explains. `features` lists the features of 3D that the app draws with, `"alphaMask"`, `"contours"`, `"displayModels"`, `"logarithmicDepth"`, `"materialDisplacement"`, `"materialExtensions"`, `"materialTextures"`, `"morphTargets"`, `"outlines"`, `"pathTracing"`, `"readyMaterials"`, `"screenEffects"`, `"shadows"`, `"simpleModels"`, `"skinning"`, `"softShadows"`, `"stereoViews"`, `"transmission"`, `"transparentViews"`, `"vertexColors"`, `"weightedTransparency"` and `"wireframes"`, so the app carries only the variants of the shaders of 3D that they need. Without `features` the app carries every variant, `[]` leaves 3D out of the app, and a draw that needs a feature the list leaves out fails with a sentence that names it. `lights`, a whole number from 1 to 2048 that is 1024 by default, is the most lights that one view takes, those without a position first and then those that shine strongest at the camera, past which the lights of the view are cut. `decalTextureSize`, a power of 2 from 64 to 2048 that is 512 by default, is the side in pixels at which the renderer keeps each texture of a [decal](../3d/decals.md#how-a-view-draws-decals) and each [cookie](../3d/lighting.md#light-cookies) of a light. `maxPoints`, a whole number from 10000 to 100000000 that is 1000000 by default, is the most points that all the [large point clouds](../3d/point-clouds.md#how-many-points-draw) of the app draw together in a frame. The other keys give the camera that every camera of [`graphics3d.newCamera`](../lua-api/graphics3d.md#graphics3dnewcameraoptions) starts from: `quality`, a preset `"low"`, `"medium"` or `"high"` or an object with a `preset`, the values that it changes and the `adaptive` quality of the app, as the [quality](../3d/rendering.md#quality) of the rendering guide lists, picks its antialiasing, samples and resolution scale and what the renderer spends on shadows, lights, reflection probes, light probes and volumetric fog, and an app without it starts with the quality that suits its device, and `antialiasing` (a name, or `null` for none), `samples` (1, 2, 4 or 8), `toneMapping`, `resolutionScale` (0.25 to 4), `upscaling` (`"linear"`, `"nearest"`, `"sharp"` or `"temporal"`) and `sharpness` (0 to 1) set one of them each, such as `{"features": ["shadows"], "quality": "medium", "toneMapping": "aces"}`. |
| `physics2d` | object | `{}` | The section of the 2D physics plugin: the settings that every 2D physics world of the app starts from, with the keys of the options of [`physics2d.world`](../lua-api/physics2d.md#physics2dworldworld-options), `categories`, the names of up to 32 collision categories in the order of their bits, and `backend`, the name of the [backend](../2d/physics.md#backends) that new worlds take, `box2d` or one that a plugin adds, such as `{"gravity": [0, 1200], "categories": ["ground", "player"], "backend": "box2d"}`. Without `backend`, new worlds take the first backend added, the built-in `box2d`. The engine reads it before any Lua runs and refuses an unknown key or a value out of its range with a sentence that names the key, such as `physics2d.subSteps`. |
| `physics3d` | object | `{}` | The section of the 3D physics plugin: the settings that every 3D physics world of the app starts from, with the keys of the options of [`physics3d.world`](../lua-api/physics3d.md#physics3dworldworld-options), such as `{"gravity": [0, -1.62, 0], "velocitySteps": 12, "categories": ["ground", "player"]}`, where `categories` names the collision categories, `maxBodies`, `maxBodyPairs` and `maxContactConstraints` bound the bodies and contacts, and `backend` names the [backend](../3d/physics.md#backends) that new worlds take, `jolt` or one that a plugin adds. Without `backend`, new worlds take the first backend added, the built-in `jolt`. The worlds step at the `fixedRate` of the app. The plugin reads it before any Lua runs and refuses an unknown key or a value out of its range with a sentence that names the key, such as `physics3d.velocitySteps`. |
| `navigation2d` | object | `{}` | The section of the 2D navigation plugin, whose one key `backend` names the [backend](../2d/navigation.md#backends) that new navigation meshes build with and `.navmesh2d` files decode with, `delaunay` or one that a plugin adds, such as `{"backend": "delaunay"}`. Without `backend`, new meshes take the first backend added, the built-in `delaunay`. The plugin reads it before any Lua runs and refuses an unknown key or an empty name with a sentence that names the key, such as `navigation2d.backend`. |
| `navigation3d` | object | `{}` | The section of the 3D navigation plugin, whose one key `backend` names the [backend](../3d/navigation.md#backends) that new navigation meshes bake with and `.navmesh` files decode with, `recast` or one that a plugin adds, such as `{"backend": "recast"}`. Without `backend`, new meshes take the first backend added, the built-in `recast`. The plugin reads it before any Lua runs and refuses an unknown key or an empty name with a sentence that names the key, such as `navigation3d.backend`. |
| `textures` | object | Absent | The compression profiles of the textures of the app, by which every build encodes its images, as [encoding textures](../graphics/rendering.md#encoding-textures) explains. `profiles` maps a name in camelCase to a profile with `formats`, the formats of each platform in the order the build tries them (`"uastc"`, `"etc1s"`, `"astc"`, `"bc"` or `"none"`, `["uastc", "none"]` for a platform it does not name), `quality` from 0 to 1, `mipmaps`, `maxSize` in pixels, `normalMap` and `colorSpace`, `"srgb"` or `"linear"`. `rules` is a list of `{"match", "profile"}`, a pattern of asset paths, such as `ui/**` or `@ocean-kit/**`, and the profile its images take, and the first rule that matches decides. A rule without `profile` keeps its images as they are, and so does an image that no rule matches. An image that holds the light of a model, which a `.gltf` file names beside it as [baked light](../3d/lightmaps.md#what-lightmaps-cost) in the extension `HAYLEN_lightmap` or as a face of an [image-based light](../3d/models.md#image-based-light-of-gltf) in `EXT_lights_image_based`, stays as it is whatever rule matches it, also when another material reads it as an ordinary texture, and the build says so. The tooling refuses a rule that names a profile that `profiles` does not define and a platform that no installed backend builds for. The engine checks only that it is an object. |
| `models` | object | Absent | The profiles of the models of the app, by which every build converts [models of other formats](../3d/models.md#models-in-the-content) into GLB files and prepares its `.glb` and `.gltf` files, as [preparing a model](../3d/models.md#preparing-a-model) explains, with `profiles` and `rules` as in `textures`. A profile takes `scale`, the meters of one unit of a model that converts, 1 by default, `convert`, `true` by default, which `false` turns off to keep the model as it is, `weld`, `optimize`, `quantize`, `tangents` and `lightmapUvs`, each of these five `false` by default, where `lightmapUvs` also takes an object with the `resolution`, the `padding` and the `density` of its [lightmaps](../3d/models.md#lightmap-coordinates), `compress` (`"none"`, the default, or `"meshopt"`), `levels`, the shares of the triangles of each coarser level of detail, `stream`, `false` by default, which gives each of those levels vertices of its own for a model that [streams](../3d/models.md#streaming-a-model), `octree`, which gives the [clouds of points](../3d/models.md#clouds-of-points) an octree with `true`, leaves them as they are with `false` and splits only the clouds of more than 100,000 points without the key, `proceduralShaders`, `false` by default, which compiles the [procedural graphs](../3d/models.md#procedural-graphs) of the materials into surface shaders, one package with thousands of variants for each lit material of an app that leaves out no feature of 3D, `textures`, the profile of `textures` that the images inside the model take, and `animation` with `clips`, a list of `{"name", "start", "end"}` in seconds, `tracks`, a list of `"translation"`, `"rotation"` and `"scale"`, `rootMotion`, `true` by default, `sampleRate`, up to 1000 keys in a second, `maxError`, up to 1 in meters and radians, and `quantize`, `false` by default, which keeps rotations and morph weights in 16-bit steps. A glTF model that no rule matches reaches the package as it is, besides the octrees of its large clouds of points. The engine checks only that it is an object. |
| `xr` | object | `{"openXr": false, "openXrExtensions": []}` | How the app uses XR. An app asks for each session, with its features, its space and its frame rate, through [`xr.requestSessionAsync`](../lua-api/xr.md#xrrequestsessionasyncoptions), and this section holds what must be settled before the app runs. |
| `xr.modes` | list of strings | Absent | The kinds of immersive sessions that the app opens, `"immersiveVr"`, a virtual world that covers the view, and `"immersiveAr"`, the world of the app over the room around the person. The Apple backend adds an immersive space of [visionOS](../xr/visionos.md#turning-it-on) for each of them, which needs `platforms.visionos.minimumSystemVersion` of `26.0` or newer, and the web backend allows XR in the policy of the site. |
| `xr.openXr` | boolean | `false` | Reaches the XR runtime of the system through OpenXR on Windows, Linux and Android, as the [OpenXR guide](../xr/openxr.md) describes. The GPU device of the app starts on the GPU of the headset, and the Android project declares the headsets of OpenXR. |
| `xr.openXrExtensions` | list of strings | `[]` | The extensions of OpenXR that the instance enables besides those of the engine where the runtime offers them, such as `XR_FB_passthrough`, which a plugin reaches through the handles of the session. |
| `engine` | object | `{"add": [], "remove": [], "choose": {}}` | The plugins of the engine that the app adds, the ones that it leaves out and the plugin that it picks for a service that several plugins provide, which the engine applies before any plugin starts and before any Lua runs. `add` lists the optional built-in plugins that are off by default and that the app takes, such as `["haylen.gltf.draco"]`, whose encoder an [export of 3D models](../3d/models.md#writing-nodes-into-a-glb-file) needs to compress with Draco, or `["haylen.procedural3d.manifold"]`, which [cuts and joins meshes](../3d/procedural.md#cutting-and-joining-meshes), while every other plugin of the engine is there without it. `remove` lists plugin ids, such as `["haylen.physics3d", "haylen.video"]`, and `choose` maps the name of a service to the id of the plugin that provides it, such as `{"haylen.physics2d.Backends2D": "my-physics"}`. The Lua module of a plugin that the app leaves out is left out too, so `require` of it raises an error that names the plugin. A removal takes along the optional built-in plugins that build on the plugin, such as `haylen.physics2d.box2d` with `haylen.physics2d`, and the built app links none of the optional built-in plugins that it removes, nor the libraries they bring, such as Box2D, Jolt Physics or Recast. A C++ app says the same in `Application::configurePlugins`, as the [plugins guide](../core/plugins.md#removing-and-choosing-plugins) describes. |
| `plugins` | object | `{}` | The [plugins](../platform/plugins.md) that the app uses, by id in `dash-case`, each with its entry: the values of its parameters under `parameters`, and the `path`, the `git` repository at `ref` or the zip `archive` that the tooling takes it from, such as `{"ads": {"parameters": {"testMode": true}}, "device-camera": {"path": "../plugins/device-camera"}}`. Every id needs `plugins/<id>/plugin.json` in the package, which the tooling places there wherever the plugin comes from, and `haylen.lock` pins a plugin of a git repository to a commit and a plugin of an archive to its SHA-256. The field [`bridge.plugin(id).parameters`](../lua-api/bridge.md#nativeplugin) adds the defaults of their parameters. |
| `<section>` | any | Absent | A section that a plugin of the app reads, under a name in camelCase that the `sections` of its [`plugin.json`](plugin-json.md#sections) describes with a schema, such as `{"maps": {"style": "dark"}}`. The tooling checks it against that schema when the app builds, and a key that is no key of Haylen and no section of a plugin of the app stops the build. The engine keeps it for the plugin, which reads it through the service `haylen.core.AppConfig`, and a script reads it with [`plugins.section`](../lua-api/plugins.md#pluginssectionname). |

## Platforms

The section `platforms` holds the settings and files of the generated project of each target, in sections that the backends read. The [distribution guide](../tools/distribution.md#what-an-app-customizes) explains how the values of the app, its plugins, the SDK and the backend merge. The native code of an app, in Swift, Objective-C, Kotlin, Java or JavaScript, lives in its [plugins](../platform/plugins.md), such as the local plugin `app` in `plugins/app` that `haylen app new` creates, so no section of `platforms` names source files.

| Section | Platforms | Keys |
| --- | --- | --- |
| `apple` | Every Apple platform. | `team`: the development team that signs the apps of devices. `buildSettings`: Xcode build settings of the app target, as [the Apple project](../tools/distribution.md#the-apple-project) describes. `privacy`: keys of the privacy manifest. |
| `ios` | iPhones and iPads. | `devices`: the devices that the app runs on, as [iOS devices](../tools/distribution.md#ios-devices) describe. `infoPlist`: keys of the `Info.plist`. `entitlements`: the entitlements that the app is signed with. |
| `catalyst`, `tvos`, `visionos`, `macos` | That platform. | `infoPlist`: keys of the `Info.plist`. `entitlements`: the entitlements that the app is signed with. |
| `android` | Android. | `manifest`: `permissions` to add, `removedPermissions` that the merged manifest leaves out, `applicationAttributes` of the `<application>` element, `activityAttributes` of the activity and the `features` of the device. `targetSdkVersion`, `xrStart`, `minify` and `gradleProperties`, as [the Android project](../tools/distribution.md#the-android-project) describes. |
| `web` | The web. | `policy`: the sources, features and isolation that the app adds to the policy of its site, as `web.policy` of a plugin does. `manifest`: keys of the web app manifest of the site, such as `icons` and `display`, as `web.manifest` of a plugin does. Both join the values of the plugins, as [the site of a plugin](../platform/plugins.md#the-site-of-a-plugin) describes. |
| `windows` | Windows. | `executableName`, `console` and `executionLevel`, as [Windows](../tools/distribution.md#windows) describes. |
| `linux` | Linux. | `executableName`, as [Linux](../tools/distribution.md#linux) describes. |
| `server` | The dedicated server of every desktop. | `executableName`: the name of the executable of the server and of its container image, the name of the app folder followed by `-server` by default. `files` replaces the `Dockerfile` of the image, as the [dedicated server guide](../network/dedicated-server.md#building-and-publishing-the-server) describes. |

Every section also takes the keys that the core reads:

- `minimumSystemVersion`: the oldest system version of the platform that the app supports, in the section named after the platform, such as `platforms.ios` or `platforms.android`, where Android takes an API level such as `"29"`. A section that serves several platforms, such as `apple`, refuses it with a sentence that names the sections of its platforms.
- `architectures`: the architectures that a build without `--architecture` builds, in the section named after the platform, such as `["arm64-v8a"]` in `platforms.android`. Without it a build takes the default architectures of its target. An `--architecture` that names an architecture outside the list stops with a sentence that names both.
- `afterPrepare`: a Python script of the app that changes the generated project after every preparation, as [scripts after the preparation](../tools/distribution.md#scripts-after-the-preparation) describe.
- `files`: paths of the generated project mapped to files or folders of the app, which take the place of the template file or folder at that path. The Apple backend accepts only paths that its template holds, such as `Info.plist`, `LaunchScreen.storyboard` or `Assets.xcassets`, while the other backends also add new files, such as a drawable of Android.

## Plugins

The key `plugins` maps the id of every plugin that the app uses to its entry, an object with five optional keys:

| Key | Value |
| --- | --- |
| `path` | The folder of the plugin, absolute or relative to the app folder. Next to `git`, it is the folder of the plugin inside the repository, relative to its root, which never leads outside the repository. |
| `git` | The address of the git repository of the plugin, which holds `plugin.json` at its root, or in the folder that `path` names. A local repository is a path, absolute or relative to the app folder. |
| `ref` | The branch, tag or commit of `git`, `HEAD` of the repository when it is left out. |
| `archive` | A zip file that holds the plugin at its root, or in the folder that `path` names, which `haylen.lock` pins by its SHA-256. It is an `https` address, or a path absolute or relative to the app folder, and never comes with `git`. |
| `parameters` | The values of the parameters of the plugin. |

## Profiles

The key `profiles` maps the name of every build profile of the app, in camelCase such as `steam` or `direct`, to what the profile changes in the plugins of the app. Every command that builds, runs, packages or inspects an app picks a profile with `--profile`, and a command without it builds the app with its `plugins` alone, as [build profiles](../tools/distribution.md#build-profiles) describe. Each profile is an object with four optional keys:

| Key | Value |
| --- | --- |
| `plugins` | The plugins that the profile adds, by their id, each with the entry of a plugin of `plugins`. A plugin that `plugins` already lists stops the command, since the profile gives its parameters in `parameters`. |
| `removePlugins` | The ids of the plugins of `plugins` that the profile leaves out. |
| `parameters` | The values that the profile gives the parameters of its plugins, by the id of the plugin, over the values of `plugins`. |
| `formats` | The package formats that the profile ships, such as `["steam"]`, which `haylen app package` makes when it names no format. The Android formats `wear` and `automotive` also build the app for watches or cars, so a profile names at most one of them, as [watches and cars](../tools/distribution.md#watches-and-cars) describe. |

```json
{
    "plugins": {"achievements": {"path": "../plugins/achievements"}},
    "profiles": {
        "steam": {"plugins": {"steamworks": {"path": "../plugins/steamworks", "parameters": {"appId": "480"}}}, "formats": ["steam"]},
        "direct": {"removePlugins": ["achievements"], "plugins": {"updater": {"path": "../plugins/updater"}}, "formats": ["installer"]}
    }
}
```

## Errors of haylen.json

The engine checks `haylen.json` before any Lua runs. A package whose `haylen.json` fails to load shows `The app could not be loaded.` and the reason on the screen. In development the app still runs, so saving a fixed `haylen.json` restarts it.

The commands of `haylen` check the file against its schema before they build or run the app, and name every problem at once in the terminal, such as `The key "window.width" is 0, and it must be at least 1.`. The table lists what the engine says.

| Message | Cause |
| --- | --- |
| `The file "haylen.json" has the unknown key "<key>".` | The file has a key that neither the engine nor the Lua layer reads. A key of a section names its section, such as `The key "window" of "haylen.json" has the unknown key "widht".`, and lists the keys that the section takes when they are few. |
| `The key "<key>" of "haylen.json" needs <what>, not <value>.` | A value is not of the type or in the range that the tables above give. The key names its section and the place of an item in a list, such as `The key "window.width" of "haylen.json" needs a whole number of at least 1, not 0.` or `The key "window.graphicsApis[1]" of "haylen.json" needs "metal", "direct3D11", "direct3D12", "vulkan", "openGl", "openGlEs", "webGl2", "webGpu" or "port", not "glide".`. A name lists the names that the key takes, a color needs `#RRGGBB` or `#AARRGGBB`, a whole number holds no fraction and fits its field, and a number fits a float. |
| `The file "haylen.json" lacks the key "<key>".` | A point of `window.position` lacks its `x` or its `y`. |
| `The "window.graphicsApis" of "haylen.json" names "<value>" twice.` | The list repeats an API. |
| `The "audio.mixWithOthers" option in "haylen.json" needs the "session" value "playback".` | The option `mixWithOthers` is `true` with another session. |
| `The "debug.safeArea" in "haylen.json" is invalid. <reason>` | The simulated safe area is wrong, for the reason that follows. |
| `The "debug.fold" in "haylen.json" is invalid. <reason>` | The simulated fold is wrong, for the reason that follows. |
| `The "lua.reload" value "<value>" in "haylen.json" is unknown. It is "module" or "restart".` | The reload mode has another value. |
| `The "localization.<key>" value "<value>" in "haylen.json" is no language tag. Write a language such as "en", "pt-BR" or "pt_BR".` | The `localization.fallback` or `localization.language` is not a language tag. |
| `The "localization.fallback" of "haylen.json" needs a "localization.folder" that holds its language file.` | The fallback is set without the folder. |
| `The folder "<folder>" of "localization.folder" in "haylen.json" holds no language file. Add a file such as "<folder>/en.json".` | The folder has no `.json` file. The app shows it on the error screen once it starts. |
| `The "localization.fallback" of "haylen.json" names "<language>", whose file the folder "<folder>" lacks.` | The folder has no file of the fallback language. The app shows it on the error screen once it starts. |
| `The value of "lua.autoloads" in "haylen.json" must be a list of module names.` | The autoloads are not a list of strings. |
| `The "lua.autoloads" list in "haylen.json" has an empty module name.` | An autoload has an empty name. |
| `The "lua.executionBudget" value in "haylen.json" must be a number of seconds from 0.1 to 600.` | The execution budget is not a number of seconds in its range. |
| `The "lua.memoryBudget" value in "haylen.json" must be a number of megabytes from 16 to 4096.` | The memory budget is not a number of megabytes in its range. |
| `The "lua.hashSeed" value in "haylen.json" must be a whole number from 0 to 4294967295.` | The seed of the hashes of strings is not a whole number in its range. |
| `The "engine.add" list of "haylen.json" names the plugin "<id>", which the app has without it. Take it out of the list.` | The list `engine.add` names a plugin that is not off by default. |
| `The "engine.add" list of "haylen.json" names the plugin "<id>", which is no plugin of the engine that is off by default. Name one that is, such as "haylen.gltf.draco", or take it out of the list.` | The list `engine.add` names a plugin that the engine does not have. |
| `The "engine.add" list of "haylen.json" names the plugin "<id>", which the program of the app does not hold. Build the app again with "haylen app build".` | The app was built before `engine.add` named the plugin, or the list of `core::AppPlugins::getBuiltIns` of a C++ project leaves it out. |
| `The "engine" section of "haylen.json" names the plugin "<id>" in "add" and in "remove". Name it in one of them.` | The two lists name one plugin. |
| `The "engine.<list>" list of "haylen.json" names the plugin "<id>" twice. Name it once.` | The list `engine.add` or `engine.remove` repeats a plugin. |
| `The "engine.remove" list of "haylen.json" names the plugin "<id>", which the app does not have. Name a plugin of the engine or of the app, such as "haylen.video".` | The list `engine.remove` names a plugin that neither the engine nor the app adds. |
| `The app chooses the plugin "<id>" for the service "<service>", and the plugin set holds no plugin "<id>".` | The section `engine.choose` names a plugin that the app does not have. |
| `The app chooses the plugin "<id>" for the service "<service>", which the plugin does not provide.` | The section `engine.choose` names a plugin that does not provide the service. |
| `The "haylen.json" of the package "<package>" names no "identifier", and the package comes from no folder, file or address that could give it one. The tooling writes the identifier into every app that it builds, so this one is damaged. Build the app again with "haylen app build", or name "identifier" in its "haylen.json".` | A built app lost the identifier that the tooling wrote into its package. |
| `The plugin id "<id>" in "haylen.json" is not in "dash-case", such as "cloud-analytics".` | A plugin id has other characters. |
| `The "ref" of the plugin "<id>" in "haylen.json" picks a branch, tag or commit of a git repository, so it needs "git".` | An entry has a `ref` without `git`. |
| `The plugin "<id>" in "haylen.json" has no "plugins/<id>/plugin.json" in the package.` | The package lacks the manifest of a plugin that `haylen.json` lists. |
| `The plugin "<id>" in "haylen.json" names a "git" repository and an "archive". Name the one it comes from.` | An entry has both `git` and `archive`. |
| `The plugin "<id>" in "haylen.json" comes from a "path", a "git" repository or an "archive", so the package has no "plugins/<id>/plugin.json". Run the app with "haylen app run", which places every plugin in the package wherever it comes from.` | A player runs an app folder directly, which lacks a plugin that `haylen.json` references elsewhere. |

The [delivery settings](../content/content.md#delivery) list the messages of the `content` section.
