# 🖥️ Displays

This guide explains how Haylen sees the displays of a device: the monitors of a desktop, the screen of a phone, a tablet, a watch or a TV, the external displays attached to them and the screens of a browser. It covers what a display is, how its id stays the same, where each platform gets its displays from, how an app follows them as they change, how the window goes fullscreen on a chosen display, how the app shows content on another display and what the screen of a watch adds. The reference of [`haylen.display`](../lua-api/display.md) lists every function and field.

## What a display is

A display is a surface that the device shows pictures on. Each one has an id, a name, its whole area in `bounds`, the part that apps may use in `workArea`, the pixels in a point in `pixelDensity`, the frames per second it shows in `refreshRate`, the brightest light it shows above the white of standard content in `headroom`, and the modes it can run in. One display is primary: the main monitor of a desktop, or the built-in screen of a phone or a tablet.

The app runs in one window, which one display shows. The function `display.current()` returns that display. On a desktop it is the display that holds most of the window.

```lua
local display = require('haylen.display')

local shown = display.current()
print(shown.name, shown.bounds.width .. 'x' .. shown.bounds.height, shown.refreshRate .. ' Hz')
```

## Ids, not numbers

The place of a display in the list changes as other displays connect and disconnect. So the second display of today may be the first one tomorrow. The id of a display stays the same while it stays connected. On the platforms that know a display again, it also stays the same across runs, so an app can save it in its preferences and find the display the next time.

| Platform | Id | Known again across runs |
| --- | --- | --- |
| macOS | The vendor, the model and the serial number of the monitor, such as `0610-a052-00000000`. Two monitors that report the same ones count up with `-2`, `-3` in the order of the screens. | Yes. |
| Windows | The device path of the monitor in the display configuration of Windows, which names the monitor and the port it is on. | Yes. |
| Linux | The name of the connector of RandR, such as `DP-1` or `HDMI-1`, or the name of the Wayland output in a Wayland session without X11, which the compositor gives through `wl_output` version 4 or `xdg-output`, so two monitors of one model keep ids of their own. A compositor that names no output leaves the displays without ids, which the app hears as an error. | Yes, while the monitor stays on its connector. |
| iOS and iPadOS | `main` for the main screen of the device, and `screen-1`, `screen-2` and on for the other screens in the order the app first sees them, such as the inner screen of a foldable iPhone or an external display. | Only `main`. |
| tvOS | `main`, the TV. | Yes. |
| visionOS | `main`, the window of the app, since visionOS has no screens. | Yes. |
| Android | The number of the display that the display manager gives, such as `0` for the built-in screen. | Only `0`. |
| Web | `screen-1`, `screen-2` and on, in the order the page first sees each screen. | No. |

## Points and areas

The displays of a desktop share the points of the desktop, with the origin at the top left corner of the primary display and y down, as the [desktop guide](desktop.md#desktop-points) explains. So `bounds` tells where each monitor sits next to the others, and `window.place` puts the window on any of them. Every other platform gives each display its own points, from its own top left corner, since its displays share no desktop. Browsers place their screens in the CSS pixels of the screen space of the device.

The work area leaves out what the system keeps for itself: the taskbar of Windows, the Dock and the menu bar of macOS, the work area of the window manager of Linux, the safe area of the window of the app on iPhones and iPads, the edges that a TV crops on an external display, the bars of the system of Android, and the space that a browser keeps for the bars of the system.

## Where the displays come from

| Platform | Source | Refresh rate and modes | Headroom |
| --- | --- | --- | --- |
| macOS | The screens of AppKit and the displays of Core Graphics. | The most frames per second of the screen, and every mode that the desktop can run in, the ones of low resolution included. | The current headroom of extended dynamic range of the screen, which grows once a window asks for extended range and follows the brightness of the screen, since AppKit posts `NSApplicationDidChangeScreenParametersNotification` when it changes, and `displayChanged` tells each change. |
| Windows | The monitors of the desktop and the display configuration, which gives the friendly name and the device path. | The rate of the current mode, and every mode in true color. | The peak brightness of the monitor that DXGI tells over the SDR white of the settings of Windows, while Windows drives the monitor in high dynamic range, and 1 otherwise. It follows the SDR white, the brightness of the panel and the switch of high dynamic range from Windows 11 22H2, whose display information of the window tells each change through `AdvancedColorInfoChanged`, and `displayChanged` tells each change. An earlier Windows tells none of them to a desktop app, so the headroom changes only with the monitors and their modes there, and the log says so once. |
| Linux | The monitors of RandR through X11, and their first output, also through XWayland in a Wayland session. A Wayland session without X11 reads the outputs that the compositor announces through SDL. The name of such a display is the description of its output, or the model of its monitor when the compositor gives no description, so two monitors of one model may share it, and a compositor names a virtual output as it likes, as sway calls `HEADLESS-1` "Headless output 2". Its scale is the pixels in a point of the output. | The rate of the mode of the output, and its modes in pixels. | 1, since neither X11 nor SDL tells it. |
| iOS and iPadOS | The screen of the device, and the screen of every scene of the app, such as the scene that UIKit connects for an external display, or a window that Stage Manager moved to an external display. | The most frames per second of the screen, and the sizes of its modes. | The current headroom of extended dynamic range of the screen, from iOS 16. It follows the brightness of the screen of the window, which the engine reads with every frame, since UIKit reports no change of it, and `displayChanged` tells each change. The headroom of another screen is read with every change of the displays. |
| tvOS | The TV. | The most frames per second of the screen. tvOS lists no modes. | The current headroom of extended dynamic range of the TV, from tvOS 16, which the engine follows as on iPadOS. |
| visionOS | The window of the app in the space around the person, with its size in points, the scale of its traits and its safe area as the work area, since visionOS shows apps in windows and has no screens. | None, since visionOS tells neither. | 1, since visionOS tells no headroom of what shows the window. |
| Mac Catalyst | The screen of the window. | As on iPadOS. | As on iPadOS. |
| Android | The display manager, which reports the built-in screen, external displays, cast screens and the secondary screens of a device. | The rate of the display and its modes. | The ratio of the brightest light to the white of standard content, from Android 14 on displays that tell it, and 1 otherwise. |
| Web | The screen of the page, and every screen of the device once the person allows it through the Window Management API. | None, since browsers tell neither. | 1, since browsers tell only whether a screen has high dynamic range. |

## Following the changes

The engine reads the displays when the app starts and again whenever the platform reports a change. On iPhones and iPads the screen that shows the window turns with the interface of the app, so its bounds and its work area change with every turn, such as when a scene opens upright and turns to the orientation of the app right after. Each display that the change touched publishes one event: `displayConnected`, `displayDisconnected` or `displayChanged`. The event `windowDisplayChanged` follows the window as it moves to another display. A window that moves to a display of another scale also changes its framebuffer, which `windowResized` reports, and the viewport follows on its own.

```lua
local display = require('haylen.display')
local events = require('haylen.events')

local function describe()
    for _, shown in ipairs(display.list()) do
        print(shown.id, shown.name, shown.primary and 'primary' or '')
    end
end

describe()
events.on('displayConnected', describe)
events.on('displayDisconnected', describe)
```

## The window on a display

On a desktop the window moves among the displays. The function `window.place` puts it on a display by its id or its number, and `window.setFullscreenAsync(true, {display = id})` covers a display at the mode that the desktop runs in. A mode of the display makes the fullscreen exclusive: the display runs in that mode, such as a lower resolution or another refresh rate, while the window holds it, and goes back to its own mode when the window leaves fullscreen. A window that already covers a display first leaves fullscreen, then moves and covers the new display, and the promise resolves once it covers it, while the frames go on during the animation of the system. A window that moves to a display of another scale keeps its size in points, and its framebuffer follows the scale.

| Platform | Placement | Fullscreen on a display | Exclusive mode |
| --- | --- | --- | --- |
| macOS | Yes. | Yes, in a space of its own, as macOS keeps fullscreen windows. | Yes. |
| Windows | Yes. | Yes. | Yes. |
| Linux | Yes, on X11. A Wayland compositor places windows itself, so a Wayland session without X11 places none. | Yes, on X11 and on Wayland. | Yes, at a mode of the list, in pixels. |
| Web | No, the page has no desktop. | Yes, on any screen once the person let the page see every screen. | No, browsers have no modes. |
| iOS, iPadOS, tvOS, visionOS, Android | No. | The window always fills its display. | No. |

```lua
local display = require('haylen.display')
local window = require('haylen.window')

-- Play on the fastest display in its fastest mode.
local fastest, best = nil, nil
for _, shown in ipairs(display.list()) do
    for _, mode in ipairs(shown.modes) do
        if not best or mode.refreshRate > best.refreshRate then
            fastest, best = shown, mode
        end
    end
end
if fastest then
    window.setFullscreenAsync(true, {display = fastest.id, mode = best})
end
```

## Content on another display

The app runs in one window, and it can show more on the other displays through outputs. An output is a picture of the app on a display other than the one of its window, such as a scoreboard on a TV next to a laptop, the map of a game on a second monitor, or the slides of a talk on a projector while the iPad shows the notes.

The function `display.open(id)` opens an output. The output has a render target of the size of its display in pixels, every pixel of the display, since the [pixel density cap](../graphics/rendering.md#pixel-density) of the app applies to its window alone and the app sizes what it draws into the target itself. The app draws into it with any canvas, such as `graphics2d.beginTarget(output.target, camera)`, lit and post-processed like any render target. An output closes with the `owner` of its options, such as a scene. At the end of every frame the engine shows the target on the display, as large as it fits, with bars of the clear color around it. A frame in which the app draws nothing into the target shows what the target held, so a still picture costs one copy per frame.

```lua
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local outputs = {}
local camera = graphics2d.newCamera()

events.on('displayConnected', function(info)
    outputs[info.display] = display.open(info.display, {clearColor = '#FF000000'})
end)
events.on('outputClosed', function(info)
    outputs[info.display] = nil
end)

scene.push({
    render = function(self)
        for _, output in pairs(outputs) do
            if output.shown then
                camera.x, camera.y = output.width / 2, output.height / 2
                graphics2d.beginTarget(output.target, camera, {clear = '#FF14202C'})
                graphics2d.drawText(nil, 'Score 42', output.width / 2, output.height / 2, {size = 96 * output.pixelDensity})
            end
        end
    end,
})
```

An output opens, shows, may hide and closes, and each step publishes an event. It shows once the platform gave it a surface, which `outputShown` announces with the size of its target and the pixel density of its display. An output that covers its display shows once its window reached that display in fullscreen, as SDL reports it on macOS, Windows and Linux, since a window system may place and size the window a moment after it opened, so `outputShown` never carries the size or the scale of the window before it got there. Until then the window shows the clear color of the output, since Wayland places a window only once it showed a frame. It hides while the platform holds its surface back, which `outputHidden` announces, and the target keeps its picture meanwhile. It closes when the app closes it, the person closes its window, its display leaves the list of displays, or the platform or the graphics API cannot show it there, which `outputClosed` announces with the ending. A display leaves the list when it disconnects or when the system stops showing the desktop on it, such as a monitor that the display settings turn off, and the output ends as `disconnected` after the event `displayDisconnected`. The pointer over the window of an output reaches the app as `outputInput`, in the points of the output, apart from the input of the window of the app. The keyboard stays with the app, and the window of the app keeps the focus while the person types in the window of an output. A GUI shows on an output through a [surface of the UI](../ui/ui.md#guis-on-surfaces), which `ui.newSurface({output = output})` makes: its GUIs lay out in the points of the output inside its work area, draw into its target in every frame and take the pointer over its window by themselves, so a window of an output on a desktop holds a whole interface of its own.

| Platform | Output | Input | Status |
| --- | --- | --- | --- |
| macOS | A window of its own that covers the display, in a space of its own, or a window of the chosen size in the middle of it. | The mouse over the window. | Works with Metal. |
| Windows | A window of its own, as on macOS. | The mouse over the window. | Works with Direct3D 12, Direct3D 11, Vulkan and OpenGL. |
| Linux | A window of its own, as on macOS, on X11 and in a Wayland session. | The mouse over the window. | Works with Vulkan and OpenGL. |
| iOS and iPadOS | A window in the scene that UIKit connects for an external display, such as a TV through a cable or AirPlay. From iOS 27, UIKit connects that scene only for an app that registers the scene accessory of external displays, which the engine does when `window.externalDisplays` of `haylen.json` is `true`, as the next section explains, and the display mirrors the app otherwise. | None, since UIKit gives the scene of an external display no input. | Works with Metal. A display that Stage Manager extends the windows of an iPad to has no such scene, so an output there ends as `unsupported`. |
| tvOS, visionOS, Mac Catalyst | None, since these platforms show an app on the display of its window alone. | None. | Ends as `unsupported`. |
| Android | A `Presentation` of the display manager that covers the display, such as an external display, a cast screen or the secondary screen of a device, with a view whose surface the device draws into. An output that opens in the frame that closes another one on its display takes over its window, since Android shows one presentation on a display at a time. Android shows presentations only on displays other than the built-in one, so an output on the built-in screen of an app that runs on another display ends as `unsupported` with the reason of Android. The window manager of Android takes a display a moment after the display manager reports it, so an output opened right as `displayConnected` arrives may end the same way, and opening it again a moment later shows it. | The touches on the display, where it takes touch. | Works with Vulkan and OpenGL ES. |
| Web | A window of the browser that the page opens on the screen of the output through the Window Management API, which covers the work area of that screen or sits in the middle of it, with a canvas that fills it. A browser opens a window only shortly after a click or a key of the person, so an app opens an output from a button, and a window that the browser blocks ends the output as `unsupported` with the reason. A page cannot make that window fullscreen, since fullscreen needs a gesture inside it. | The mouse over the canvas. | Draws through WebGPU. A WebGL2 context belongs to its one canvas and shares no object with another one, so with WebGL2 the output ends as `unsupported`. |

The engine draws each output through the GPU device of the app, the one that draws the window. A web page draws its outputs in its own frames, and a browser stops the frames of a page that it hides or that another window covers, as Chrome does on macOS. So a window of an output that the person moves over the whole page stops the page and the output until the page shows again. The [architecture guide](../core/architecture.md#outputs-on-other-displays) explains how outputs fit the frame, and the [guide of the render hardware interface](../graphics/rhi.md#surfaces) lists the devices that draw into several surfaces.

## External displays of iPhones and iPads

From iOS and iPadOS 27, UIKit connects the scene of an external display, such as a TV through a cable or AirPlay, only to an app that registers the scene accessory of external displays on the view controller of its window. Without it the display mirrors the app, which is what most apps want. An app that shows its own picture there sets `window.externalDisplays` to `true` in `haylen.json`, and the engine registers the accessory at every start of the app, before any Lua runs. The registration asks the person nothing and needs no key in the `Info.plist`. Earlier releases of iOS connect the scene to every app, and every other platform connects its external displays on its own, so the key changes nothing there. The external display of the iOS simulator, which `xcrun simctl io <device> screenConfig --display=external power on` turns on, shows only the scenes that UIKit connects to an app and mirrors nothing, not even the Home Screen. So on a simulator an app without the key sees only the display of its window, and the mirroring itself shows only on a device with a display attached.

```json
{
    "window": {"externalDisplays": true}
}
```

UIKit may replace the scene of an external display right after it connects it, with a new scene for the same display. The engine reports what UIKit does and never guesses what it will do. So the app hears `displayDisconnected` for the first display and then `displayConnected` for the new one, which has a new id, and an output that the app opened on the first one closes with the ending `'disconnected'`. An app that keeps a picture on the external display opens its output again on the display that connects next.

```lua
local display = require('haylen.display')
local events = require('haylen.events')

local board = nil

events.on('outputClosed', function(info)
    if board and info.output == board then
        board = nil
    end
end)
events.on('displayConnected', function(info)
    if board == nil then
        board = display.open(info.display, {clearColor = '#FF000000'})
    end
end)
```

## Displays from plugins

A plugin can show the app on a surface of its own as one more display, such as the car display, the Dashboard or the instrument cluster of CarPlay, whose scenes the plugin runs as [scenes of plugins](plugins.md#scenes-of-plugins) describes, or the surface that Android Auto hands a navigation app. The display is a display of the engine like any other: `display.list()` lists it after the displays of the system with `origin` set to `'plugin'` and the id of its plugin, the app hears `displayConnected`, `displayChanged` and `displayDisconnected`, and `display.open(id)` opens an output on it that draws into its surface through the GPU device of the app. Its id starts with the id of its plugin and a dot, such as `rides-car.carplay`.

- **What it tells.** Its bounds and pixel density, its work area, the part that nothing covers, such as the map of a car display without the panels and buttons that the system draws over it, and its appearance, `'light'` or `'dark'`, such as the night mode of a car. An output reads them as `output.workArea` and `output.appearance`, and a change publishes `displayChanged`.
- **Lasting across restarts.** A display that a plugin provides lasts for the whole process until the plugin removes it, so an app that starts again, such as after a reload, lists it at once and opens its output again.
- **Showing and hiding.** The plugin tells whether the display shows the app now. Its output hides while it does not, and shows again on the same surface. While it shows, the app stays in the foreground and keeps running its frames, also while the window of the app is in the background, such as a car display while the phone is locked. The app is then inactive, since its window takes no input.
- **Input.** The input of the display reaches the input of the engine with the id of the display, as [input of other displays](../input/input.md#input-of-other-displays) explains, such as a pan of the map or the knob of a car.
- **Controls of the system.** Some systems draw the controls over such a display themselves and take them only from their own templates, such as the buttons of the map template of CarPlay, whose base view receives no touch. The app then draws no control of its own on the display, and renders the images of the controls of the system with the engine instead: it draws them into a render target, reads it back with [`graphics.readTargetAsync`](../lua-api/graphics.md#graphicsreadtargetasynctarget-options), turns each image into a PNG file with [`image:encodePngAsync()`](../lua-api/graphics.md#imageencodepngasyncoptions) and hands the bytes to its plugin, one image for each appearance, so the controls take the style of what the app draws.
- **How a plugin adds it.** A plugin of any language adds, changes and removes its displays through the service `haylen.platform.Displays` of the [plugin contract](../reference/contract.md), with the native handle of its surface. The native part of an Apple plugin calls `addDisplay(_:title:view:)` of its `HaylenPluginContext`, which covers a view of the plugin with the view that the GPU device draws into, as [the Apple context](plugins.md#the-apple-context) describes. The native part of an Android plugin calls `addDisplay(name, title, surface, width, height, density)` of its `HaylenPluginContext` with a `Surface` of the plugin, such as the one of the `SurfaceCallback` of the Car App Library, as [the Android context](plugins.md#the-android-context) describes, and removes the display before its surface ends, since `remove()` returns once the GPU device let go of the surface.
- **Without a window.** A plugin that shows the app on its display while no window of the app exists, such as a car display that starts the app, holds the engine as [the engine without a window](../core/lifecycle.md#the-engine-without-a-window) describes, so the app runs and draws its output with no window at all.

```lua
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local car = nil
local camera = graphics2d.newCamera()

events.on('displayConnected', function(info)
    if info.display == 'rides-car.carplay' then
        car = display.open(info.display)
    end
end)

scene.push({
    render = function(self)
        if car and car.shown then
            local area = car.workArea
            camera.x, camera.y = car.width / 2, car.height / 2
            graphics2d.beginTarget(car.target, camera, {clear = car.appearance == 'dark' and '#FF141B3A' or '#FFE9DFC7'})
            -- The car sits in the middle of the part that the panels leave free.
            graphics2d.drawCircle((area.x + area.width / 2) * car.pixelDensity, (area.y + area.height * 0.7) * car.pixelDensity, 12 * car.pixelDensity, '#FFFFC93C')
        end
    end,
})
```

| Platform | Displays from plugins |
| --- | --- |
| iOS and iPadOS | A view of a plugin, such as the window of the scene of CarPlay, which exists on iOS alone, through `addDisplay` of the Apple context. Works with Metal. Its frames run at the refreshes of the screen of its window while the window of the app is in the background or the app has none, and the display tells the rate of that screen. |
| Mac Catalyst, tvOS | A view of a plugin through `addDisplay` of the Apple context, as on iOS. Works with Metal. |
| visionOS | A view of a plugin through `addDisplay` of the Apple context. Works with Metal. visionOS shows windows without screens, so the frames run at the refreshes that the system paces for the scenes of the app, and the display tells no refresh rate. |
| Android | A `Surface` of a plugin, such as the surface that the Car App Library hands a navigation app on Android Auto and Android Automotive OS, through `addDisplay` of the Android context, or its `ANativeWindow` through the service of the contract. Works with Vulkan and OpenGL ES. Its frames run at the refreshes of the screen of the device while it shows, also without an activity. |
| macOS | The service of the contract with a `CAMetalLayer`, since the Apple context adds displays from the views of UIKit alone. |
| Windows, Linux, web | None, since the service takes the Metal layers of Apple platforms and the windows of Android. |

## Every screen of a browser

A page sees only the screen it shows on, until the person lets it see every screen. Before that, [`display.unlisted()`](../lua-api/display.md#displayunlisted) tells whether the device has more screens, which the browser reports through `screen.isExtended`. The function [`display.requestEveryScreenAsync()`](../lua-api/display.md#displayrequesteveryscreenasyncoptions) asks for them through the Window Management API, which Chrome and Edge offer. A browser asks the person only shortly after a click or a key, so an app asks from a button. The screens that the answer adds reach the app as `displayConnected` events. A browser without the API rejects the promise with the code `unsupported`, and a refusal rejects with the code `denied`. Every other platform resolves at once, since the list already holds every display.

```lua
local async = require('async')
local display = require('haylen.display')
local ui = require('haylen.ui')

ui.mount(ui.button{text = 'Use every screen', onClick = function()
    async.spawn(function()
        local _, message = display.requestEveryScreenAsync():await()
        print(message or ('Screens: ' .. #display.list()))
    end)
end})
```

## The screen of a watch

The watches of Wear OS run Haylen apps through a build of their own, the format `wear` of a [build profile](../tools/distribution.md#watches-and-cars), and their screen is the one display of the app. A watch adds three things to a display:

- A round screen shows nothing in its corners. [`window.round()`](../lua-api/window.md#windowround) tells whether the screen is round, and the [safe area](../lua-api/viewport.md#viewportsaferect) keeps to the largest square inside the circle, or to the insets of the system where they reach further, so the GUIs of an app keep clear of the curve.
- Some round watches cut a flat edge into the bottom of the circle. Android reports it as a cutout of the display or an inset of the system, so it reaches [`viewport.cutouts()`](../lua-api/viewport.md#viewportcutouts) where Android reports its shape, and the safe area keeps clear of it either way.
- The ambient mode keeps the app on a dimmed screen while the person does not look at it. The engine plays a frame only when the mode changes and when the system asks for an update, and [`window.ambient()`](../lua-api/window.md#windowambient) with the event `ambientChanged` tells the app what the screen keeps of it.

The crown and the bezel of a watch reach the app as [rotary input](../input/input.md#rotary-input), which the action map reads and which scrolls the GUIs. The safe area simulation `'watchRound'` of [`viewport.setSafeAreaSimulation`](../lua-api/viewport.md#viewportsetsafeareasimulationvalue) imitates a round watch on any screen.

```lua
local window = require('haylen.window')
local events = require('haylen.events')

events.on('ambientChanged', function(ambient)
    -- A dimmed watch shows the time in gray on black, without animations.
    print(window.round() and 'Round' or 'Square', ambient.active and 'Ambient' or 'Interactive')
end)
```

## C++

C++ code reads the displays through `platform::Displays` of `haylen/platform/Displays.hpp`, which `core::Engine::getDisplays()` returns. Its `getAll()` returns the `platform::Display` values of `haylen/platform/Display.hpp`, `find(id)` returns the display with an id or null, and `getWindowDisplay()` returns the display of the window. Its `requestEveryScreen(callback)` asks to list every display, as `display.requestEveryScreenAsync()` does.

C++ code opens outputs through `platform::Outputs` of `haylen/platform/Outputs.hpp`, which `core::Engine::getOutputs()` returns. Its `open(id, options)` returns a `std::shared_ptr<platform::Output>` with the `getTarget()` that the app draws into, and its `owner` is the `core::Lifetime` that the output closes with.

A plugin of any language opens outputs of its own through the service `haylen.platform.AppOutputs` of the [plugin contract](../reference/contract.md), next to those of the app. Its `open` takes the id of the display, the options and an owner whose end closes the output, and returns the number that `outputShown`, `outputResized`, `outputHidden` and `outputClosed` tell. The plugin draws into the target of `getTarget` through `haylen.graphics2d.Canvases2D`, or it mounts GUIs on a surface of the output, as [GUIs on surfaces](../ui/ui.md#guis-on-surfaces) describes.

```cpp
const auto outputs = engine.getClient<haylen::platform::AppOutputsClient>();
const std::uint32_t board = outputs.open("DP-2", {.fullscreen = true, .size = {1280.0F, 720.0F}}, owner);
const HaylenHandle surface = surfaces.createOnOutput(owner, board, {.name = "scoreboard"});
const HaylenHandle gui = guis.mount(tree, {.surface = surface});
```

A plugin adds its displays through the service `haylen.platform.Displays` of the [plugin contract](../reference/contract.md), with `add`, which takes an owner and answers the handle that `update`, `setPresence`, `postInput` and `remove` take. The display stays across the engines of the process until the plugin removes it or its owner ends, so a display that a phone keeps showing belongs to an owner of the process. The platform reports its own displays through the service `haylen.platform.SystemDisplays`.

```cpp
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/Displays.hpp"

class DisplaysApp final : public haylen::core::Application {
  public:
    void start(haylen::core::Engine& engine) override {
        for (const haylen::platform::Display& display : engine.getDisplays().getAll()) {
            haylen::core::Log::info("{} {} at {} Hz", display.id, display.name, display.refreshRate);
        }
    }
};
```
