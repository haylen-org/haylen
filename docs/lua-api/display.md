# 📖 `haylen.display`

The module `haylen.display` lists the displays of the device: the monitors of a desktop, the screen of a phone, a tablet or a TV, the external displays attached to them and the screens that a browser shows the page. It tells which display shows the window, asks a browser to show every screen and opens outputs: pictures of the app on displays other than the one of its window. The [displays guide](../platform/displays.md) explains how displays work on each platform.

```lua
local display = require('haylen.display')
```

## Displays

### display.list()

Returns every display of the device as a list of tables, in the order of the platform, and then the displays that plugins provide, such as the car display of CarPlay. The list always holds at least one display, and the primary one is flagged. A browser lists only the screen of the page until the person lets the page see every screen, which [`display.requestEveryScreenAsync()`](#displayrequesteveryscreenasyncoptions) asks for.

| Field | Type | Meaning |
| --- | --- | --- |
| `id` | string | The id of the display. It stays the same while the display stays connected, and across runs where the platform knows the display again. The place of a display in the list changes as other displays connect and disconnect, so apps keep ids, not numbers. |
| `name` | string | The name that the system gives the display, or `''` where the system names none, as on iPhones, iPads and Android TVs without one. |
| `bounds` | `Rect2D` | The whole display, in points. |
| `workArea` | `Rect2D` | The part of the display that apps may use, in points: without the taskbar, the Dock and the menu bar of a desktop, the bars of the system of a phone or the edges that a TV crops. |
| `scale` | number | The pixels in a point, such as `2` on a Retina display. |
| `refreshRate` | number | The frames per second that the display shows, or `0` where the platform does not tell it, as browsers never do. |
| `primary` | boolean | `true` for the primary display: the main monitor of a desktop and the built-in screen of a phone or a tablet. |
| `modes` | list | The modes that the display can run in, each a table with `width` and `height` in pixels, `refreshRate` and `scale`. The function [`window.setFullscreenAsync`](window.md#windowsetfullscreenasyncenabled-options) takes one for exclusive fullscreen. The list is empty where the platform has no modes, as on the web. |
| `origin` | string | `'system'` for a display of the device, or `'plugin'` for a display that a plugin provides, as [displays from plugins](../platform/displays.md#displays-from-plugins) describes. |
| `plugin` | string or `nil` | The id of the plugin that provides the display, such as `'rides-car'`. |
| `appearance` | string or `nil` | `'light'` or `'dark'` for a display that tells which colors it shows, such as the night mode of a car, and `nil` where the display does not tell. |

The displays of a desktop share the points of the desktop, from the top left corner of the primary display, as the [desktop guide](../platform/desktop.md#desktop-points) explains. Each display of a phone, a tablet, a TV or Android has its own points from its own top left corner. Browsers place their screens in CSS pixels of the screen space of the device.

```lua
local display = require('haylen.display')

for _, shown in ipairs(display.list()) do
    print(shown.id, shown.name, shown.bounds, shown.scale .. 'x', shown.refreshRate .. ' Hz')
    for _, mode in ipairs(shown.modes) do
        print('', mode.width .. 'x' .. mode.height, mode.refreshRate .. ' Hz')
    end
end
```

### display.current()

Returns the display that shows the window, as a table like those of `display.list()`. On desktops it is the display that holds most of the window. While the window is on a display that the platform has not reported yet, it returns the primary display.

```lua
local display = require('haylen.display')

local shown = display.current()
print('The window is on', shown.name, 'at', shown.refreshRate, 'frames per second.')
```

### display.unlisted()

Returns `true` when the device has displays that `display.list()` leaves out until the person lets the app see every screen. A browser tells that the device has more screens than the page sees before the person lets the page see them, so the app asks with [`display.requestEveryScreenAsync()`](#displayrequesteveryscreenasyncoptions) instead of telling the person that there is a single display. Every other platform lists all of its displays and returns `false`. An iPhone or an iPad without [`window.externalDisplays`](../reference/haylen-json.md#window) in `haylen.json` mirrors the app on an external display and tells nothing of it, so it returns `false` too.

```lua
local display = require('haylen.display')

if #display.list() == 1 and display.unlisted() then
    print('The device has more screens, which the page sees once the person allows it.')
end
```

### display.requestEveryScreenAsync(options)

Asks to list every display of the device and returns a Varn promise that resolves on a later frame, with nothing, once `display.list()` holds them. Only a browser asks: it shows every screen to a page once the person allows it through the Window Management API, which Chrome and Edge offer, and it asks the person only shortly after a click or a key, so an app asks from a button. The screens that the answer adds reach the app as `displayConnected` events too. A refusal of the person rejects with the code `'denied'`, and a browser without the API, outside a secure context or without the feature `window-management` of the permissions policy of the page rejects with the code `'unsupported'`, whose `data.missing` names what the page lacks. Every other platform lists every display already and resolves at once.

| Platform | Answer |
| --- | --- |
| Web | The prompt of `getScreenDetails`, which a page that the person allowed before answers without showing. |
| Every other platform | Resolves at once, since the list holds every display. |

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "display.requestEveryScreenAsync" was cancelled.`, while the browser keeps its prompt, whose answer still adds the screens that the person allows.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local display = require('haylen.display')

async.spawn(function()
    local _, message, failure = display.requestEveryScreenAsync():await()
    if failure then
        print('The app sees only the screen of its page.', failure.code, message)
        return
    end

    print('The app sees ' .. #display.list() .. ' displays.')
end)
```

### display.open(id, options)

Opens an output on the display with the id and returns it as an [`Output`](#output). An output is what the app shows on a display other than the one of its window. The app draws into the render target of the output with any canvas, and the engine shows the target on the display at the end of every frame, as large as it fits, with bars of the clear color around it. The [displays guide](../platform/displays.md#content-on-another-display) explains where outputs work and how they fit the engine.

| Option | Default | Meaning |
| --- | --- | --- |
| `fullscreen` | `true` | On a desktop, `true` opens a window that covers the display, and `false` a window of `width` by `height` points in the middle of it, which the person can move and resize. Other platforms always cover the display. |
| `width`, `height` | `1280`, `720` | The size of the window of a desktop output that is not fullscreen, in points. |
| `title` | `''` | The title of the window of a desktop output. |
| `clearColor` | `'#FF000000'` | The color of the bars around the target. |

The output opens without a target. The event `outputShown` announces that the display shows it, with the size of its target in pixels. A display that is not connected raises `There is no display "<id>" to open an output on. The function "display.list()" lists the displays.`, the display of the window raises `The display "<id>" shows the window of the app, so it shows no output.`, and a display that shows another output raises `The display "<id>" shows another output already.`.

```lua
local display = require('haylen.display')
local events = require('haylen.events')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local board = nil
local camera = graphics2d.newCamera()

events.on('displayConnected', function(info)
    board = display.open(info.display, {clearColor = '#FF101820'})
end)

scene.push({
    render = function(self)
        if board and board.shown then
            camera.x, camera.y = board.width / 2, board.height / 2
            graphics2d.beginTarget(board.target, camera, {clear = '#FF203040'})
            graphics2d.drawCircle(board.width / 2, board.height / 2, 120 * board.scale, '#FFFFD040')
        end
    end,
})
```

### Output

An output of the app on another display, which `display.open` returns.

| Property | Type | Meaning |
| --- | --- | --- |
| `id` | integer | The number of the output, which its events carry as `output`. |
| `display` | string | The id of its display. |
| `state` | string | `'opening'` until the display shows it, `'shown'`, `'hidden'` while the platform holds it back, and `'closed'`. |
| `shown` | boolean | `true` while the display shows it. |
| `ending` | string or `nil` | Once closed, why: `'app'` for `output:close()`, `'person'` for a window that the person closed, `'disconnected'` for a display that went away, or `'unsupported'` where the platform or the graphics API cannot show it there. |
| `width`, `height` | integer | The size of its target in pixels, the size of the drawable of its display, or `0` before it first shows. |
| `scale` | number | The pixels in a point of its display. |
| `workArea` | `Rect2D` | The part of the output that its display leaves free, in its points from its top left corner, such as the map of a car display without the panels that the system draws over it. It is the whole output where nothing covers it, and it follows `displayChanged`. |
| `appearance` | string or `nil` | `'light'` or `'dark'` where the display tells which colors it shows, and `nil` otherwise. It follows `displayChanged`. |
| `target` | `RenderTarget` or `nil` | The render target that the app draws into, `nil` before the output first shows. It changes when the display changes its size. |
| `clearColor` | `Color` | The color of the bars around the target. It can be set. |

### output:close()

Closes the output, which publishes `outputClosed` with the ending `'app'`. Closing a closed output does nothing.

```lua
local display = require('haylen.display')

local second = display.list()[2]
if second and second.id ~= display.current().id then
    local board = display.open(second.id)
    board:close()
end
```

## Events

The displays publish these events on [`haylen.events`](events.md#engine-events). A change that touches several displays publishes one event for each, the displays that went away first.

| Event | When | Data |
| --- | --- | --- |
| `displayConnected` | A display connected, or a browser showed the page another screen. | `{display, name}`, the id and the name of the display. |
| `displayDisconnected` | A display disconnected. | `{display, name}` |
| `displayChanged` | A display changed its bounds, work area, scale, refresh rate, modes, name or appearance, such as when the taskbar moved, the resolution changed or a car display turned to night. | `{display, name}` |
| `windowDisplayChanged` | The window moved to another display, as `display.current()` reports it. | `{display}`, the id of the display. |
| `outputShown` | The display shows an output, the first time or after it was hidden. | `{output, display, width, height, scale}`, where `output` is the `id` of the output and the size is in pixels. |
| `outputResized` | The target of an output that shows changed its size with its display. | `{output, display, width, height, scale}` |
| `outputHidden` | The platform holds an output back, such as while the app is in the background. | `{output}` |
| `outputClosed` | An output closed. | `{output, display, ending, reason}`, where `ending` is one of the endings of [`Output`](#output) and `reason` comes with `'unsupported'`. |
| `outputInput` | The pointer over the window of an output pressed, released, moved or scrolled. The input of the window of the app never hears it. | `{output, type, x, y}` in the points of the output, where `type` is `'mouseDown'`, `'mouseUp'`, `'mouseMove'`, `'mouseScroll'`, `'touchBegan'`, `'touchMoved'`, `'touchEnded'` or `'touchCancelled'`, with `button` for the presses of the mouse, `scrollX` and `scrollY` for a scroll, and `touches`, a list of `{id, x, y, changed}`, for the fingers. |

```lua
local display = require('haylen.display')
local events = require('haylen.events')

events.on('displayConnected', function(info)
    print('Connected:', info.name, display.list()[#display.list()].bounds)
end)
events.on('windowDisplayChanged', function(info)
    print('The window moved to', info.display)
end)
```

## C++

C++ code reads the displays through `platform::Displays` of `haylen/platform/Displays.hpp`, which `core::Engine::getDisplays()` returns, and a plugin adds its displays through its static `add`, `update`, `remove`, `setForeground` and `postInput`, or through the service `haylen.platform.Displays` of the [plugin contract](../reference/contract.md), and opens outputs through `platform::Outputs` of `haylen/platform/Outputs.hpp`, which `core::Engine::getOutputs()` returns. Its `open(id, options)` returns a `std::shared_ptr<platform::Output>` with the `getTarget()` that the app draws into. Its `getAll()` returns the `platform::Display` values of `haylen/platform/Display.hpp`, `find(id)` returns the display with an id or null, and `getWindowDisplay()` returns the display of the window. Its `requestEveryScreen(callback)` asks to list every display, as `display.requestEveryScreenAsync()` does. The platform reports its displays through the service `haylen.platform.SystemDisplays` of the plugin contract.

## Errors

These messages are raised by the functions of the module.

| Message | Cause |
| --- | --- |
| `There is no display "<id>" to open an output on. The function "display.list()" lists the displays.` | The function `display.open` got a display that is not connected. |
| `The display "<id>" shows the window of the app, so it shows no output.` | The function `display.open` got the display of the window. |
| `The display "<id>" shows another output already.` | The function `display.open` got a display that shows an open output. |
| `The window of an output needs a positive "width" and "height" in points.` | The options of `display.open` have a size that is not positive. |
