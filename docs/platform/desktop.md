# 🖥️ Desktop apps

This guide is for apps that run on Windows, macOS and Linux and want more than a plain window. On the desktop a Haylen window can drop its title bar and border, and let the desktop show through its transparent pixels. It can float above the other windows, stay out of the taskbar and the Dock, refuse the keyboard focus, let clicks pass through to the windows behind it and move when the player drags its content. Together these make apps that live on the desktop: a strip above the taskbar where a little hero walks and fights while the player works, a pet that walks along the bottom of the screen, or an overlay that shows information over other apps. The guide shows how the options fit together and what each system allows. The [`haylen.window` reference](../lua-api/window.md#desktop-windows) lists every function, and `samples/games/taskbar-quest` is a complete game built this way.

## A clock on the desktop

This small app has no title bar. It shows the time on a rounded card in the top right corner of the screen, with the desktop around it, moves when you drag it and closes with Escape. Make an app with `haylen app new desk-clock` and put this in its `haylen.json`:

```json
{
    "name": "Desk Clock",
    "window": {
        "width": 360,
        "height": 120,
        "decorated": false,
        "transparent": true,
        "alwaysOnTop": true,
        "resizable": false,
        "position": {"anchor": "topRight", "area": "work", "offset": [-24, 24]}
    },
    "design": {"width": 360, "height": 120}
}
```

Then put this in its `source/main.lua` and start it with `haylen app run desk-clock`:

```lua
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local window = require('haylen.window')

local Clock = {}

function Clock:enter()
    input.on('mouseDown', function(event)
        if event.button == 'left' then
            window.startDrag()
        end
    end, {owner = self})
    input.on('keyDown', function(event)
        if event.key == 'escape' then
            haylen.quit()
        end
    end, {owner = self})
end

function Clock:ui()
    graphics2d.beginScreen()
    graphics2d.drawShape({0, 0, 360, 120}, {radius = 32, color = '#D9202432'})
    graphics2d.drawText(nil, os.date('%H:%M:%S'), 180, 60, {size = 64, anchor = {0.5, 0.5}})
end

scene.push(Clock)
```

The sections below explain each option and each call of it.

## The window options

The `window` section of `haylen.json` opens the window with these options already in effect. So a frameless window never shows a title bar, not even for its first frame. Each option also changes while the app runs.

```json
{
    "window": {
        "width": 1280,
        "height": 180,
        "decorated": false,
        "transparent": true,
        "alwaysOnTop": true,
        "showInTaskbar": true,
        "focusable": false,
        "mousePassthrough": "whole",
        "resizable": false,
        "position": {"anchor": "bottom", "area": "work", "fill": "width"}
    }
}
```

| Option | What it does | Changes while the app runs with |
| --- | --- | --- |
| `decorated` | The value `false` removes the title bar and the border. | `window.setDecorated` |
| `transparent` | The window opens able to be transparent, and transparent, so the desktop shows through its transparent pixels. | `window.setTransparent`, while the window opened transparent. |
| `alwaysOnTop` | The window floats above normal windows. | `window.setAlwaysOnTop` |
| `showInTaskbar` | The value `false` leaves the window out of the taskbar and the window switcher. On macOS it also removes the Dock icon and the menu bar. | `window.setShowInTaskbar` |
| `focusable` | The value `false` keeps clicks from activating the app or taking the keyboard. | `window.setFocusable` |
| `mousePassthrough` | The value `"whole"` lets every click through, until the app gives regions. | `window.setMousePassthrough` |
| `position` | Where the window opens. | `window.place`, `window.setFrame` |

Every start of the app applies these options again. So an app that restarts from its package, such as after a hot reload, gets the window it asks for, while the window stays where the player moved it.

## Placing the window

### Desktop points

Frames and displays are in desktop points. The origin is the top left corner of the primary display, and y grows down.

- On macOS a desktop point is a point of the system.
- On Windows and Linux a desktop point is a pixel divided by the scale of the primary display. The window size of `haylen.json` scales the same way, so a window of 1280 by 180 points has a frame of 1280 by 180 points on every system.

### Where the window goes

The option `position` of `haylen.json` and the function [`window.place`](../lua-api/window.md#windowplaceposition) take the same values:

- `"center"`, the middle of the work area.
- A point, such as `{"x": 40, "y": 60}`.
- An anchored placement, which names the side or the corner the window touches with `anchor`. It may also name the `area`, the whole display or the work area without the taskbar, the Dock and the menu bar, the `display` by its id or its number, an `offset` in points and a `fill` that stretches the window across the area. The [reference](../lua-api/window.md#windowplaceposition) lists the fields and their defaults.

The function [`display.list()`](../lua-api/display.md#displaylist) returns every display with its id, its whole area in `bounds`, the work area in `workArea`, the number of pixels in a point in `pixelDensity`, its refresh rate and its modes, as the [displays guide](displays.md) explains. The function `window.frame()` returns the content area of the window, `window.setFrame` moves and resizes it, and `display.current()` returns the display that holds most of it.

The function `window.setFullscreenAsync(true, {display = id, mode = mode})` covers a display of the desktop, in its own mode for exclusive fullscreen, as the [displays guide](displays.md#the-window-on-a-display) explains.

Events of [`haylen.events`](../lua-api/events.md#engine-events) follow the desktop. The event `windowMoved` follows every move, by the player, the app or the system. A minimized window keeps the frame it shows again with, so minimizing it moves nothing and an app may save `window.frame()` at any time. The events `displayConnected`, `displayDisconnected` and `displayChanged` follow displays that connect, disconnect or change, and work areas that change when the taskbar or the Dock moves, and `windowDisplayChanged` follows the window onto another display.

```lua
local events = require('haylen.events')
local window = require('haylen.window')

-- Keep the strip above the taskbar when the displays change.
for _, name in ipairs({'displayConnected', 'displayDisconnected', 'displayChanged'}) do
    events.on(name, function()
        window.place({anchor = 'bottom', fill = 'width'})
    end)
end
```

## Transparency

A transparent window lets the desktop show through wherever the app draws nothing. It clears to `#00000000` unless `clearColor` says otherwise.

The engine keeps its colors premultiplied by their alpha, from the first draw to the window. Premultiplied means that each color channel is already multiplied by the coverage of the pixel. So every part of the engine blends correctly over the transparent clear:

- Sprites, text and the UI blend over the transparent clear.
- Lit canvases keep the coverage of the scene through the light map, and add the coverage of emissive light.
- Post-processing grades colors around the coverage, and fades cover the canvas with an opaque color.
- Scene transitions draw their captured scenes premultiplied.

A pixel with half its coverage shows half of the desktop behind it, the way the system composes the window. An additive draw adds its alpha too, so a glow over the desktop covers part of what is behind it.

The option `transparent` of `haylen.json` decides, before the window opens, whether the window can be transparent at all, because it chooses how the system composes the window. Such a window can then turn opaque and transparent again with `window.setTransparent`. While it is opaque, the engine clears the alpha of every frame to 1 and draws no alpha at all, whatever the clear color and the blend modes. So no pixel lets the desktop through, and on macOS the window also gets the background and the shadow of a normal window. A window that opened opaque stays opaque.

```lua
local window = require('haylen.window')

if window.canBeTransparent() then
    window.setTransparent(not window.transparent())
end
```

## Dragging the window

A window without a title bar moves with `window.startDrag()`. The function hands the window to the system for as long as the left mouse button stays down. The system moves the window smoothly, even while the app is busy, and the app hears the release of the button once the drag ends. So call it on the press of the button, never on a click, which comes after the release.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local window = require('haylen.window')

local grip = {x = 0, y = 140, width = 48, height = 40}

scene.push({
    enter = function(self)
        input.on('mouseDown', function(event)
            local inside = event.x >= grip.x and event.x < grip.x + grip.width and event.y >= grip.y and event.y < grip.y + grip.height
            if inside and event.button == 'left' then
                window.startDrag()
            end
        end, {owner = self})
    end,
})
```

## Clicks through the window

The call `window.setMousePassthrough('whole')` lets every click through the window, for an overlay that only shows information. A list of regions lets clicks through everywhere except the regions, which keep the mouse for the app. In a strip the regions are the hero, the enemies, the buttons and the grip, while the empty sky around them passes clicks to the desktop.

Regions are rectangles or polygons in design units, converted with the viewport of the moment, or in framebuffer pixels with `'pixels'`. An app whose clickable things move gives its regions every frame, which costs little.

```lua
local scene = require('haylen.scene')
local window = require('haylen.window')

local hero = {x = 300, y = 110, width = 64, height = 64}
local buttons = {x = 1400, y = 20, width = 180, height = 60}

scene.push({
    update = function(self, dt)
        hero.x = hero.x + 60 * dt
        window.setMousePassthrough({hero, buttons, {{0, 180}, {1600, 180}, {1600, 200}, {0, 200}}})
    end,
})
```

The window keeps the mouse it has while a button is down. So a press that starts on a region also ends in the app, and a drag that starts on the desktop behind is not cut off when it crosses a region.

## Focus and the taskbar

A game that the player keeps next to their work should not take the keyboard when clicked. The option `focusable = false` keeps the app inactive: clicks reach the app, and key presses go to the app the player was typing in. Such a game is played with the mouse. A normal window mode with `window.setFocusable(true)` can bring the keyboard back.

The option `showInTaskbar = false` makes the window a tool window without a taskbar button on Windows and Linux. On macOS it makes the app an accessory app without a Dock icon or a menu bar. The Apple backend gives a macOS app with `showInTaskbar` set to `false` in `haylen.json` the `Info.plist` key `LSUIElement` too, so its Dock icon never appears, not even while it starts. A window out of the taskbar needs a way to quit, such as a button of the UI.

```lua
local window = require('haylen.window')

-- A normal window mode that takes the keyboard and has a taskbar button.
window.setFocusable(true)
window.setShowInTaskbar(true)
```

## Coming forward for a link

A person who opens a link of the app in a browser expects to see the app. While the app runs, its window comes forward on Windows and Linux for every link: a minimized window is restored, and the window takes the keyboard. The app hears the link as [`linkOpened`](../lua-api/events.md#app-and-plugins) either way. Set `raiseOnLink` to `false` in `haylen.json` for an app that handles its links quietly, such as one that only adds a download to its list.

```json
{
    "window": {
        "raiseOnLink": false
    }
}
```

The system decides whether an app may come forward, and Haylen asks once. When Windows refuses, the button of the app blinks in the taskbar. On X11 the window manager decides, and many show a notice that the app is ready instead. A Wayland compositor brings a window forward only for an app that hands it an activation token. The desktop gives that token to the process that it starts for the link, and Haylen passes it on to the app that runs. When the browser or the desktop gives no token, the notice is the usual result. A window that is hidden stays hidden, and a window with `focusable = false` keeps its place, since coming forward takes the keyboard. The option has no effect on macOS, iOS, iPadOS and Android, which bring the app forward themselves.

## Menus and quitting

On macOS the player and the apps of the target `macos`, Lua and C++ alike, are regular apps. They have a Dock icon and come to the front when they start. They have the standard main menu:

- The app menu, with About, Hide (Command+H), Hide Others (Option+Command+H), Show All and Quit (Command+Q).
- The Edit menu, with Undo (Command+Z), Redo (Shift+Command+Z), Cut (Command+X), Copy (Command+C), Paste (Command+V), Delete and Select All (Command+A). These act on the text field that is being edited. They stay disabled while none is, so the keys then reach the app.
- The Window menu, with Minimize (Command+M), Zoom and Enter Full Screen (Control+Command+F). The system enables each one only while the window allows it.

Quit in the menu, Command+Q, Quit in the Dock and logging out all close the window as its close button does. So the app hears `appQuitRequested` and stops through the [lifecycle](../core/lifecycle.md) of the engine, and then its process ends. On Windows, Alt+F4 closes the window the same way, and so do signing out and shutting Windows down. On Linux the shortcut of the window manager does, usually Alt+F4. The command `haylen app check <folder> --target macos` checks that an app ends with the status 0 when its window closes and when the Dock quits it, as [the quit check of an app on a Mac](../tools/testing.md#the-quit-check-of-an-app-on-a-mac) describes.

An app without a taskbar button has neither a Dock icon nor a menu bar on macOS, and a window that refuses the focus never receives these shortcuts. Such apps quit through their own UI, such as a button that calls `haylen.quit()`. The process exits with the status that [`haylen.quit`](../lua-api/haylen.md#haylenquitoptions) gives it, and with 0 when the window closes.

```lua
local haylen = require('haylen')
local ui = require('haylen.ui')

ui.mount(ui.button{text = 'Quit', anchor = 'topRight', margin = 16, onClick = function() haylen.quit() end})
```

## The taskbar strip

A strip above the taskbar puts these pieces together:

1. The file `haylen.json` opens a frameless, transparent window above the others. The window is anchored to the bottom of the work area and fills its width. Its design size is shaped like the strip, with `"expand"` scaling, so the visible width follows the display.
2. The scene draws the ground, the hero and the UI, and leaves the rest of the strip transparent.
3. Every frame, the scene gives the regions of what the player can click. Presses on the ground or on a grip call `window.startDrag()`.
4. A button switches to a normal window and back. The normal window takes `setTransparent(false)`, `setDecorated(true)`, `setAlwaysOnTop(false)`, `setFocusable(true)`, `setMousePassthrough('off')` and a frame in the middle of the screen. The strip comes back with its options, `setTransparent(true)` and `window.place({anchor = 'bottom', fill = 'width'})`.
5. The events of the displays place the strip again when the taskbar moves or a display connects, disconnects or changes.

```json
{
    "name": "Strip",
    "window": {"width": 1280, "height": 200, "decorated": false, "transparent": true, "alwaysOnTop": true, "focusable": false, "resizable": false, "mousePassthrough": "whole", "position": {"anchor": "bottom", "fill": "width"}},
    "design": {"width": 1600, "height": 200, "scaling": "expand"}
}
```

```lua
local window = require('haylen.window')

local function showNormalWindow()
    window.setTransparent(false)
    window.setDecorated(true)
    window.setAlwaysOnTop(false)
    window.setFocusable(true)
    window.setMousePassthrough('off')
    window.place('center')
end

local function showStrip()
    window.setDecorated(false)
    window.setAlwaysOnTop(true)
    window.setFocusable(false)
    window.setTransparent(true)
    window.place({anchor = 'bottom', fill = 'width'})
end

showNormalWindow()
showStrip()
```

## Platforms

| Platform | What works |
| --- | --- |
| macOS | Everything. The window becomes a borderless window that can still take the keyboard when it is focusable. While on top it floats at the level of panels and joins every space. The Dock icon hides through the activation policy of the app. AppKit decides whether a window takes the mouse for the whole window. So passthrough follows the mouse every frame and lets the window ignore it outside the regions, while the app keeps hearing the mouse move over the window. An unfocusable window takes clicks without activating the app. |
| Windows | Everything. With Direct3D 12, the default, and Direct3D 11, transparency renders into a DirectComposition swapchain with premultiplied alpha. With OpenGL the system composes the window itself. With Vulkan the window stays opaque, with a warning in the log, where the driver offers no surface with alpha. A frameless window is a popup without a sizing border, so the app resizes it itself. Passthrough makes the window layered and transparent to clicks outside the regions, following the mouse every frame, while the app keeps hearing the mouse move. The system moves dragged windows in its own move loop, during which the app keeps drawing. An unfocusable window does not activate when clicked. |
| Linux | X11 with a window manager that follows the Extended Window Manager Hints, as the common desktops do. Transparency needs a compositing window manager that offers 32-bit ARGB visuals. Without one the window opens opaque. Decorations follow the Motif hints, and a window manager may ignore them. Passthrough sets the input shape of the window, so the app hears the mouse only over the regions. Desktop points follow `Xft.dpi`, and the work area of each display is the work area of the desktop inside the display. A Wayland session runs the app through XWayland where it has one. A Wayland session without X11 gives the window a desktop of Wayland: the window takes its decorations, whether the person resizes it, its size, its transparency and the clicks outside its regions through the input region of its surface, `window.startDrag()` hands the compositor the press of the left button, which moves the window, and its frame sits at the origin. The compositor places, raises and lists every window itself. So an app whose `haylen.json` asks for `window.position`, `window.alwaysOnTop` or `window.showInTaskbar` set to `false` opens with its other options and one warning of the log that names them, while a place other than the origin, staying above the other windows and leaving the taskbar raise an error with the reason there. |
| Web | The canvas is the window, and the page gives it no desktop. A transparent app has a transparent canvas, and the page that the web backend generates drops its own background. So whatever holds the page shows through, such as an editor that embeds it in a frame. The other options keep their values without effect. The function `window.frame()` returns the canvas, and `display.list()` returns the screens that the browser shows the page. |
| iOS, iPadOS, tvOS, Android | Apps fill the screen, so the desktop options do not apply. The setters keep their values without effect. The function `window.frame()` returns the screen in points, and `display.list()` returns the screen with the external displays attached to it. |

## Shipping a desktop app

The player runs any app during development. The targets of each platform ship it: `macos` of the Apple backend, whose generated Xcode project builds a macOS app, and `windows` and `linux` of the desktop backend, whose generated CMake project builds the executable against the installed desktop SDK of the machine. The command `haylen app run <app> --target windows` builds, installs and runs it, and `haylen app build` builds it alone, as the [distribution guide](../tools/distribution.md) describes.

- The executable takes the name, the version, the description, the company and the copyright of `haylen.json`. The version resource shows them on Windows, and the desktop entry and the AppStream metainfo show them on Linux.
- On Windows the window and its taskbar button take the first icon of the executable, which the project takes from `resources/app.ico`. The key `files` of `platforms.windows` in `haylen.json` puts an icon of the app in its place. On Linux the class of the window is the identifier of `haylen.json`. The identifier names the desktop entry and the icons that the project installs, so the desktop shows them for the window.
- The command `haylen app package <app> --target windows --format installer` makes the installer of the app with Inno Setup, and `--target linux` makes a `.deb` and an AppImage, from a Release build.
- Windows release builds sign the executable, the installer and the uninstaller with the certificate that the environment names. Without a certificate the app stays unsigned, and the build says so.

```sh
haylen app run ~/apps/strip --target windows
haylen app package ~/apps/strip --target linux --format installer
```

## C++

C++ apps reach the same options through `platform::Window`, which `core::Engine::getWindow()` returns. It has `setDecorated`, `setAlwaysOnTop`, `setShowInTaskbar`, `setFocusable`, `getFrame` and `setFrame`, `setMousePassthrough` with regions in framebuffer pixels, `startDrag`, `canBeTransparent`, `isTransparent` and `setTransparent`. The displays and the one that shows the window come from `core::Engine::getDisplays()`, the class `platform::WindowPlacement` reads and resolves the positions of `haylen.json` against them, and `core::AppConfig::Window` holds the options of `haylen.json`.

```cpp
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowPlacement.hpp"

class StripApp final : public haylen::core::Application {
  public:
    void start(haylen::core::Engine& engine) override {
        haylen::platform::Window& window = engine.getWindow();
        const auto placement = haylen::platform::WindowPlacement::fromJson({{"anchor", "bottom"}, {"fill", "width"}});
        window.setFrame(placement.resolve(engine.getDisplays().getAll(), window.getFrame().getSize()));
        window.setMousePassthrough(haylen::platform::Window::Passthrough::Whole, {});
    }
};
```
